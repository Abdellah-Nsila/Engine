// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Room.h"

#include <algorithm>
#include <charconv>
#include <map>

using namespace Engine;

namespace Wickling
{

	static std::string_view Trim(std::string_view text)
	{
		const size_t start = text.find_first_not_of(" \t\r");
		if (start == std::string_view::npos)
			return {};
		return text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
	}

	static std::string_view TakeLine(std::string_view& text)
	{
		const size_t end = text.find('\n');
		const std::string_view line = text.substr(0, end);
		text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
		return line;
	}

	std::optional<Room> Room::Load(std::string_view name)
	{
		const std::filesystem::path path = FileSystem::GetAssetPath(std::format("wickling/rooms/{}.txt", name));
		const std::optional<std::string> text = FileSystem::ReadText(path);
		if (!text)
		{
			ENGINE_ERROR("There is no room '{}'", name);
			return {};
		}
		return Parse(name, *text);
	}

	std::optional<Room> Room::Parse(std::string_view name, std::string_view text)
	{
		Room room;
		room.m_Name = name;
		std::map<char, std::string> hints;
		bool hasMap = false;
		while (!text.empty() && !hasMap)
		{
			const std::string_view line = Trim(TakeLine(text));
			if (line.empty())
				continue;
			const size_t colon = line.find(':');
			if (colon == std::string_view::npos)
			{
				ENGINE_ERROR("Room '{}': '{}' has no colon", name, line);
				return {};
			}
			const std::string_view key = Trim(line.substr(0, colon));
			const std::string_view value = Trim(line.substr(colon + 1));
			if (key == "map")
				hasMap = true;
			else if (key == "name")
				room.m_Title = value;
			else if (key == "left")
				room.m_Neighbors[size_t(Side::Left)] = value;
			else if (key == "right")
				room.m_Neighbors[size_t(Side::Right)] = value;
			else if (key == "color")
			{
				uint32_t code = 0;
				std::from_chars(value.data(), value.data() + value.size(), code, 16);
				room.m_Color = Color::Hex(code);
			}
			else if (key.size() == 1 && key[0] >= '1' && key[0] <= '9')
				hints[key[0]] = value;
			else
			{
				ENGINE_ERROR("Room '{}' has an unknown line: '{}'", name, line);
				return {};
			}
		}

		std::vector<std::string_view> rows;
		while (!text.empty())
			if (const std::string_view line = Trim(TakeLine(text)); !line.empty())
				rows.push_back(line);
		if (rows.empty())
		{
			ENGINE_ERROR("Room '{}' has no map", name);
			return {};
		}
		room.m_Size = { static_cast<int>(rows.front().size()), static_cast<int>(rows.size()) };
		room.m_Tiles.assign(size_t(room.m_Size.x) * size_t(room.m_Size.y), '.');
		for (int y = 0; y < room.m_Size.y; y++)
		{
			const std::string_view row = rows[size_t(room.m_Size.y - 1 - y)];
			if (row.size() != size_t(room.m_Size.x))
			{
				ENGINE_ERROR(
					"Room '{}': row {} has {} letters, not {}", name, room.m_Size.y - y, row.size(), room.m_Size.x);
				return {};
			}
			for (int x = 0; x < room.m_Size.x; x++)
			{
				const char letter = row[size_t(x)];
				const glm::vec2 position(static_cast<float>(x) + 0.5f, static_cast<float>(y));
				if (letter == '#' || letter == '=' || letter == '^')
					room.m_Tiles[size_t(y * room.m_Size.x + x)] = letter;
				else if (hints.contains(letter))
					room.m_Hints.push_back({ position, hints[letter] });
				else if (std::string_view("@LWGBcmsQ").find(letter) != std::string_view::npos)
					room.m_Things.push_back({ letter, position });
				else if (letter != '.')
				{
					ENGINE_ERROR("Room '{}': nothing is called '{}'", name, letter);
					return {};
				}
			}
		}
		return room;
	}

	const Room::Thing* Room::Find(char letter) const
	{
		const auto thing = std::ranges::find(m_Things, letter, &Thing::Letter);
		return thing == m_Things.end() ? nullptr : &*thing;
	}

	char Room::GetTile(int x, int y) const
	{
		x = std::clamp(x, 0, m_Size.x - 1);
		y = std::clamp(y, 0, m_Size.y - 1);
		return m_Tiles[size_t(y * m_Size.x + x)];
	}

	std::optional<glm::vec2> Room::GetEntrance(Side side) const
	{
		const int x = side == Side::Left ? 0 : m_Size.x - 1;
		for (int y = 1; y < m_Size.y; y++)
			if (!IsRock(x, y) && IsRock(x, y - 1))
				return glm::vec2(static_cast<float>(x) + 0.5f, static_cast<float>(y));
		return {};
	}

	static void AddCollider(Scene& scene, Group group, const glm::vec2& start, const glm::vec2& end)
	{
		Entity entity = scene.CreateEntity("Collider");
		entity.GetTransform().Position = glm::vec3((start + end) * 0.5f, 0.0f);
		entity.Add<Collider2DComponent>({ .Size = end - start, .Group = static_cast<int>(group) });
	}

	void Room::CreateColliders(Scene& scene) const
	{
		// Large rectangles instead of single fields: less work, and no seams to get caught on.
		std::vector<bool> isDone(m_Tiles.size(), false);
		for (int y = 0; y < m_Size.y; y++)
		{
			for (int x = 0; x < m_Size.x; x++)
			{
				const char tile = GetTile(x, y);
				if (tile == '.' || isDone[size_t(y * m_Size.x + x)])
					continue;
				const auto isSame = [&](int column, int row)
				{ return GetTile(column, row) == tile && !isDone[size_t(row * m_Size.x + column)]; };
				int right = x + 1;
				while (right < m_Size.x && isSame(right, y))
					right++;
				int top = y + 1;
				const auto isRowSame = [&](int row)
				{
					for (int column = x; column < right; column++)
						if (!isSame(column, row))
							return false;
					return true;
				};
				while (tile == '#' && top < m_Size.y && isRowSame(top))
					top++;
				for (int row = y; row < top; row++)
					for (int column = x; column < right; column++)
						isDone[size_t(row * m_Size.x + column)] = true;

				glm::vec2 start(x, y);
				glm::vec2 end(right, top);
				// At the edge of the map, rock goes on for a while. Nobody falls off the world.
				if (tile == '#')
				{
					start -= glm::vec2(x == 0 ? 3.0f : 0.0f, y == 0 ? 3.0f : 0.0f);
					end += glm::vec2(right == m_Size.x ? 3.0f : 0.0f, top == m_Size.y ? 3.0f : 0.0f);
					AddCollider(scene, Group::Rock, start, end);
				}
				else if (tile == '=')
					AddCollider(scene, Group::Ledge, { start.x, end.y - 0.2f }, end);
				else // The points of the thorns are a little smaller than they look, which feels fair.
					AddCollider(scene, Group::Thorns, start + glm::vec2(0.15f, 0.0f), end - glm::vec2(0.15f, 0.5f));
			}
		}
	}

}

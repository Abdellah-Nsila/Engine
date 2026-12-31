// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Wickling
{

	// The groups of the colliders. Nothing pushes anything in this game, so they are only for searching.
	enum class Group : uint8_t
	{
		Rock,
		Ledge, // Solid from above only
		Thorns,
		Creature,
		Glob,
		Hero
	};

	template <typename... Groups>
	[[nodiscard]] constexpr uint32_t GetMask(Groups... groups)
	{
		return ((1u << static_cast<uint32_t>(groups)) | ...);
	}

	enum class Side : uint8_t
	{
		Left,
		Right
	};

	// The map of a room. One letter is one square meter, and (0, 0) is the bottom left corner:
	//
	//   name: The Cold Chimney
	//   color: 6FA8B8            the light on the rock
	//   right: well              the room behind the opening on the right
	//   1: {jump} to jump        the text at the place 1 of the map
	//   map:
	//   ############
	//   #..........
	//   #@..1..c...     # rock  = ledge  ^ thorns  @ start  L lantern  W wind  G gate  B beacon
	//   ############    c creeper  m moth  s spitter  Q queen  . nothing
	class Room
	{
		public:
			// Something that stands on the map. The position is the middle of the bottom of its field.
			struct Thing
			{
					char Letter = '.';
					glm::vec2 Position = { 0.0f, 0.0f };
			};

			struct Hint
			{
					glm::vec2 Position = { 0.0f, 0.0f };
					std::string Text;
			};

			// Reads a file in wickling/rooms/. Reports mistakes to the log.
			[[nodiscard]] static std::optional<Room> Load(std::string_view name);
			[[nodiscard]] static std::optional<Room> Parse(std::string_view name, std::string_view text);

			[[nodiscard]] const std::string& GetName() const { return m_Name; } // Of the file
			[[nodiscard]] const std::string& GetTitle() const { return m_Title; }
			[[nodiscard]] const glm::vec4& GetColor() const { return m_Color; }
			[[nodiscard]] glm::ivec2 GetSize() const { return m_Size; }
			// Empty without a neighbor
			[[nodiscard]] const std::string& GetNeighbor(Side side) const { return m_Neighbors[size_t(side)]; }
			[[nodiscard]] const std::vector<Thing>& GetThings() const { return m_Things; }
			[[nodiscard]] const std::vector<Hint>& GetHints() const { return m_Hints; }
			[[nodiscard]] const Thing* Find(char letter) const;

			// Outside of the map, it goes on like at its edge.
			[[nodiscard]] char GetTile(int x, int y) const;
			[[nodiscard]] bool IsRock(int x, int y) const { return GetTile(x, y) == '#'; }
			// Where the feet are after coming in from this side. There must be an opening.
			[[nodiscard]] std::optional<glm::vec2> GetEntrance(Side side) const;

			void CreateColliders(Engine::Scene& scene) const;

		private:
			std::string m_Name;
			std::string m_Title;
			glm::vec4 m_Color = { 1.0f, 1.0f, 1.0f, 1.0f };
			glm::ivec2 m_Size = { 0, 0 };
			std::array<std::string, 2> m_Neighbors;
			std::vector<char> m_Tiles; // Only rock, ledges, thorns and nothing. The bottom row first
			std::vector<Thing> m_Things;
			std::vector<Hint> m_Hints;
	};

}

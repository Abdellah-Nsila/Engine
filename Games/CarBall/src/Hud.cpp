// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Hud.h"
#include "MatchView.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

using namespace Engine;

namespace CarBall
{

	namespace
	{

		const glm::vec4 Panel = Color::Hex(0x0B111C, 0.72f);
		const glm::vec4 TextShadow = { 0.0f, 0.0f, 0.0f, 0.75f };

		glm::vec4 WithAlpha(const glm::vec4& color, float alpha)
		{
			return { color.x, color.y, color.z, color.w * alpha };
		}

		// Quickly in, slowly out
		float GetVisibility(float age, float duration)
		{
			return std::clamp(std::min(age / 0.12f, (duration - age) / 0.4f), 0.0f, 1.0f);
		}

		int FindPlayer(const Match& match, int human)
		{
			for (size_t i = 0; i < match.GetPlayers().size(); i++)
				if (human >= 0 && match.GetPlayers()[i].Human == human)
					return static_cast<int>(i);
			return -1;
		}

	}

	void Hud::Handle(const MatchEvent& event, const Match& match)
	{
		using Kind = MatchEvent::Kind;
		const bool isOwn = event.Player >= 0 && event.Player == FindPlayer(match, m_Human);
		const auto addPoints = [&](std::string text, int count)
		{
			if (isOwn)
				m_Points.push_back({ std::move(text), count, 0.0f });
		};
		switch (event.Type)
		{
			case Kind::Start:
				m_TimeSinceStart = 0.0f;
				m_IsFirstCountdown = false;
				break;
			case Kind::Overtime: m_TimeSinceOvertime = 0.0f; break;
			case Kind::Goal: addPoints("Goal", 100); break;
			case Kind::Save: addPoints("Save", 50); break;
			case Kind::Shot: addPoints("Shot on goal", 20); break;
			case Kind::Demolition: addPoints("Demolition", 25); break;
			case Kind::SmallPad:
			case Kind::LargePad:
				if (isOwn)
					m_TimeSincePad = 0.0f;
				break;
			default: break;
		}
	}

	void Hud::Update(float time)
	{
		m_TimeSinceStart += time;
		m_TimeSinceOvertime += time;
		m_TimeSincePad += time;
		for (Points& points : m_Points)
			points.Age += time;
		std::erase_if(m_Points, [](const Points& points) { return points.Age > 2.6f; });
	}

	void Hud::Draw(UiCanvas& canvas, const Match& match, const Camera& camera, bool followsBall) const
	{
		const int own = FindPlayer(match, m_Human);
		DrawNames(canvas, match, camera, own);
		if (own >= 0)
		{
			const Player& player = match.GetPlayers()[static_cast<size_t>(own)];
			DrawBallArrow(canvas, match, camera);
			DrawBoost(canvas, player.Car.Get<CarComponent>(), player.Side);
			canvas.DrawText(
				followsBall ? "Ball camera" : "Car camera", { canvas.GetWidth() - 150.0f, canvas.GetHeight() - 30.0f },
				{ .Color = { 1.0f, 1.0f, 1.0f, 0.65f },
				  .Size = 20.0f,
				  .Alignment = TextAlignment::Center,
				  .Shadow = TextShadow });
		}
		if (!match.GetOptions().IsPractice)
			DrawScore(canvas, match);
		DrawMessages(canvas, match);
	}

	void Hud::DrawScore(UiCanvas& canvas, const Match& match) const
	{
		const float middle = canvas.GetWidth() * 0.5f;
		const auto drawTeam = [&](Team team, float x)
		{
			const glm::vec4 color = GetTeamColor(team);
			canvas.DrawRectangle(
				{ { x - 62.0f, 22.0f }, { 124.0f, 76.0f } },
				{ .Color = WithAlpha(color, 0.88f), .CornerRadius = 10.0f });
			canvas.DrawText(
				std::to_string(match.GetScore(team)), { x, 60.0f },
				{ .Size = 58.0f, .Alignment = TextAlignment::Center, .Weight = 0.03f, .Shadow = TextShadow });
		};
		drawTeam(Team::Blue, middle - 184.0f);
		drawTeam(Team::Orange, middle + 184.0f);

		canvas.DrawRectangle(
			{ { middle - 116.0f, 22.0f }, { 232.0f, 76.0f } }, { .Color = Panel, .CornerRadius = 10.0f });
		const int seconds = static_cast<int>(match.IsOvertime() ? match.GetClock() : std::ceil(match.GetClock()));
		const std::string clock = std::format("{}{}:{:02}", match.IsOvertime() ? "+" : "", seconds / 60, seconds % 60);
		const bool isUrgent = !match.IsOvertime() && seconds <= 30;
		canvas.DrawText(
			clock, { middle, 60.0f },
			{ .Color = match.IsOvertime() ? Color::Hex(0xFFC040)
					   : isUrgent		  ? Color::Hex(0xFF6A5A)
										  : Color::White,
			  .Size = 52.0f,
			  .Alignment = TextAlignment::Center,
			  .Weight = 0.02f });
		if (match.IsOvertime())
			canvas.DrawText(
				"OVERTIME", { middle, 116.0f },
				{ .Color = Color::Hex(0xFFC040),
				  .Size = 22.0f,
				  .Alignment = TextAlignment::Center,
				  .Weight = 0.03f,
				  .Shadow = TextShadow });
	}

	void Hud::DrawBoost(UiCanvas& canvas, const CarComponent& car, Team side) const
	{
		constexpr float end = glm::radians(135.0f);
		constexpr float radius = 88.0f;
		const glm::vec2 center = { canvas.GetWidth() - 150.0f, canvas.GetHeight() - 152.0f };
		canvas.DrawCircle(center, radius + 18.0f, { .Color = Panel });
		canvas.DrawArc(center, radius, 16.0f, -end, end, { 1.0f, 1.0f, 1.0f, 0.12f });
		const float part = car.HasEndlessBoost ? 1.0f : car.Boost / CarComponent::MaxBoost;
		const glm::vec4 color = side == Team::Blue ? Color::Hex(0x35B6FF) : Color::Hex(0xFFA020);
		const float flash = std::max(1.0f - m_TimeSincePad * 2.5f, 0.0f);
		if (part > 0.005f)
			canvas.DrawArc(
				center, radius, 16.0f, -end, -end + 2.0f * end * part,
				glm::mix(car.IsBoosting ? Color::White : color, Color::White, flash));
		canvas.DrawText(
			car.HasEndlessBoost ? "MAX" : std::to_string(static_cast<int>(std::ceil(car.Boost))),
			center - glm::vec2(0.0f, 4.0f),
			{ .Size = car.HasEndlessBoost ? 44.0f : 60.0f, .Alignment = TextAlignment::Center, .Weight = 0.02f });
		canvas.DrawText(
			"BOOST", center + glm::vec2(0.0f, 48.0f),
			{ .Color = { 1.0f, 1.0f, 1.0f, 0.6f },
			  .Size = 19.0f,
			  .Alignment = TextAlignment::Center,
			  .Weight = 0.03f });
	}

	void Hud::DrawNames(UiCanvas& canvas, const Match& match, const Camera& camera, int ownPlayer) const
	{
		for (size_t i = 0; i < match.GetPlayers().size(); i++)
		{
			const Player& player = match.GetPlayers()[i];
			if (static_cast<int>(i) == ownPlayer || player.TimeToReturn > 0.0f)
				continue;
			const glm::vec3 place = glm::vec3(player.Car.GetSmoothTransform()[3]) + glm::vec3(0.0f, 0.95f, 0.0f);
			const float distance = glm::distance(place, camera.Position);
			const std::optional<glm::vec2> position = camera.WorldToScreen(place, canvas.GetSize());
			if (!position || distance < 1.5f)
				continue;
			const float size = std::clamp(30.0f - distance * 0.25f, 17.0f, 27.0f);
			const float width = canvas.MeasureText(player.Name, size) + size;
			canvas.DrawRectangle(
				{ *position - glm::vec2(width * 0.5f, size * 0.72f), { width, size * 1.44f } },
				{ .Color = WithAlpha(GetTeamColor(player.Side), 0.55f), .CornerRadius = 5.0f });
			canvas.DrawText(
				player.Name, *position, { .Size = size, .Alignment = TextAlignment::Center, .Shadow = TextShadow });
		}
	}

	// At the edge of the screen, towards a ball that the camera does not see
	void Hud::DrawBallArrow(UiCanvas& canvas, const Match& match, const Camera& camera) const
	{
		if (!match.HasBall())
			return;
		const glm::vec2 size = canvas.GetSize();
		const glm::vec3 ball = match.GetBallFocus();
		const std::optional<glm::vec2> position = camera.WorldToScreen(ball, size);
		if (position && position->x > 0.0f && position->y > 0.0f && position->x < size.x && position->y < size.y)
			return;
		const glm::vec3 way = ball - camera.Position;
		glm::vec2 direction(glm::dot(way, camera.GetRight()), -glm::dot(way, camera.GetUp()));
		if (glm::dot(way, camera.GetForward()) < 0.0f)
			direction.y = std::abs(direction.y) + 0.3f * std::abs(direction.x); // Behind is down.
		if (glm::length(direction) < 0.001f)
			direction = { 0.0f, 1.0f };
		direction = glm::normalize(direction);
		const glm::vec2 place = size * 0.5f + direction * glm::vec2(size.x * 0.36f, size.y * 0.34f);
		const glm::vec2 across(-direction.y, direction.x);
		canvas.DrawCircle(place, 17.0f, { .Color = { 1.0f, 1.0f, 1.0f, 0.85f } });
		const glm::vec2 tip = place + direction * 44.0f;
		canvas.DrawLine(tip, tip - direction * 18.0f + across * 18.0f, 6.0f);
		canvas.DrawLine(tip, tip - direction * 18.0f - across * 18.0f, 6.0f);
	}

	void Hud::DrawMessages(UiCanvas& canvas, const Match& match) const
	{
		const glm::vec2 size = canvas.GetSize();
		const glm::vec2 middle(size.x * 0.5f, size.y * 0.36f);
		if (match.GetPhase() == Phase::Countdown)
		{
			const float left = 3.0f - match.GetPhaseTime();
			const float number = std::ceil(left);
			const float part = number - left; // 0 when the number appears
			if (number > 0.0f)
				canvas.DrawText(
					std::to_string(static_cast<int>(number)), middle,
					{ .Color = { 1.0f, 1.0f, 1.0f, 1.0f - part * 0.6f },
					  .Size = 210.0f - 60.0f * part,
					  .Alignment = TextAlignment::Center,
					  .Weight = 0.04f,
					  .Shadow = TextShadow });
			if (m_IsFirstCountdown && m_Human >= 0)
			{
				const bool isAlone = match.GetOptions().HumanCount == 1;
				const std::string_view keys =
					m_Human == 1 ? "Arrows  drive      Enter  jump      Right Shift  boost      Right Ctrl  drift      "
								   "Backspace  camera"
					: isAlone
						? "W A S D  drive      Space  jump      Shift  boost      Ctrl  drift      C  camera      Esc  "
						  "menu"
						: "W A S D  drive      Space  jump      Left Shift  boost      Left Ctrl  drift      C  camera";
				const float width = canvas.MeasureText(keys, 26.0f) + 60.0f;
				canvas.DrawRectangle(
					{ { middle.x - width * 0.5f, size.y - 96.0f }, { width, 56.0f } },
					{ .Color = Panel, .CornerRadius = 10.0f });
				canvas.DrawText(
					keys, { middle.x, size.y - 68.0f }, { .Size = 26.0f, .Alignment = TextAlignment::Center });
			}
		}
		else if (m_TimeSinceStart < 0.9f)
			canvas.DrawText(
				"GO!", middle,
				{ .Color = { 1.0f, 1.0f, 1.0f, GetVisibility(m_TimeSinceStart, 0.9f) },
				  .Size = 200.0f + 50.0f * m_TimeSinceStart,
				  .Alignment = TextAlignment::Center,
				  .Weight = 0.04f,
				  .Shadow = TextShadow });

		if (match.GetPhase() == Phase::Goal)
		{
			// A little later, and high up, because everybody wants to see the explosion.
			const float alpha = GetVisibility(match.GetPhaseTime() - 0.35f, 3.4f);
			const int scorer = match.GetScorer();
			const Team team = match.GetBallFocus().z > 0.0f ? Team::Orange : Team::Blue;
			const std::string title =
				scorer >= 0 ? std::format("{} scored!", match.GetPlayers()[static_cast<size_t>(scorer)].Name)
							: std::string("Own goal!"); // Nobody in the right team has touched the ball.
			const float y = 196.0f;
			const float width = canvas.MeasureText(title, 72.0f) + 140.0f;
			canvas.DrawRectangle(
				{ { middle.x - width * 0.5f, y - 60.0f }, { width, 132.0f } },
				{ .Color = WithAlpha(GetTeamColor(team), 0.72f * alpha), .CornerRadius = 14.0f });
			canvas.DrawText(
				title, { middle.x, y - 14.0f },
				{ .Color = { 1.0f, 1.0f, 1.0f, alpha },
				  .Size = 72.0f,
				  .Alignment = TextAlignment::Center,
				  .Weight = 0.02f,
				  .Shadow = WithAlpha(TextShadow, alpha) });
			canvas.DrawText(
				std::format("{:.0f} km/h", match.GetGoalSpeed() * 3.6f), { middle.x, y + 44.0f },
				{ .Color = { 1.0f, 1.0f, 1.0f, 0.9f * alpha }, .Size = 30.0f, .Alignment = TextAlignment::Center });
		}
		if (m_TimeSinceOvertime < 2.6f)
			canvas.DrawText(
				"Overtime: the next goal wins", { middle.x, middle.y - 190.0f },
				{ .Color = WithAlpha(Color::Hex(0xFFC040), GetVisibility(m_TimeSinceOvertime, 2.6f)),
				  .Size = 56.0f,
				  .Alignment = TextAlignment::Center,
				  .Weight = 0.03f,
				  .Shadow = TextShadow });

		float y = match.GetPhase() == Phase::Goal ? 306.0f : 150.0f;
		for (const Points& points : m_Points)
		{
			const float alpha = GetVisibility(points.Age, 2.6f);
			canvas.DrawText(
				std::format("{}  +{}", points.Text, points.Count), { middle.x, y },
				{ .Color = { 1.0f, 1.0f, 1.0f, alpha },
				  .Size = 36.0f,
				  .Alignment = TextAlignment::Center,
				  .Weight = 0.02f,
				  .Shadow = WithAlpha(TextShadow, alpha) });
			y += 46.0f;
		}
		if (match.GetOptions().IsPractice)
			canvas.DrawText(
				"Practice      R  new ball      C  camera      Esc  menu", { middle.x, 44.0f },
				{ .Color = { 1.0f, 1.0f, 1.0f, 0.8f },
				  .Size = 26.0f,
				  .Alignment = TextAlignment::Center,
				  .Shadow = TextShadow });
	}

	void Hud::DrawTable(UiCanvas& canvas, const Match& match, const glm::vec2& center)
	{
		constexpr float width = 980.0f;
		constexpr float rowHeight = 58.0f;
		constexpr std::array<float, 5> columns = { 500.0f, 610.0f, 710.0f, 810.0f, 920.0f };
		constexpr std::array<std::string_view, 5> titles = { "Points", "Goals", "Shots", "Saves", "Demos" };
		std::vector<const Player*> players;
		for (const Player& player : match.GetPlayers())
			players.push_back(&player);
		std::ranges::stable_sort(
			players, std::ranges::greater{}, [](const Player* player) { return player->GetPoints(); });

		const float height = rowHeight * static_cast<float>(players.size() + 1) + 20.0f;
		const glm::vec2 start = center - glm::vec2(width, height) * 0.5f;
		canvas.DrawRectangle(
			{ start, { width, height } }, { .Color = Color::Hex(0x0B111C, 0.86f), .CornerRadius = 14.0f });
		for (size_t i = 0; i < columns.size(); i++)
			canvas.DrawText(
				titles[i], start + glm::vec2(columns[i], 34.0f),
				{ .Color = { 1.0f, 1.0f, 1.0f, 0.55f }, .Size = 22.0f, .Alignment = TextAlignment::Center });
		for (size_t row = 0; row < players.size(); row++)
		{
			const Player& player = *players[row];
			const float y = start.y + rowHeight * (static_cast<float>(row) + 1.0f) + 6.0f;
			canvas.DrawRectangle(
				{ { start.x + 12.0f, y + 2.0f }, { width - 24.0f, rowHeight - 6.0f } },
				{ .Color = WithAlpha(GetTeamColor(player.Side), player.Human >= 0 ? 0.75f : 0.32f),
				  .CornerRadius = 8.0f });
			const float middle = y + rowHeight * 0.5f - 1.0f;
			canvas.DrawText(player.Name, { start.x + 36.0f, middle }, { .Size = 30.0f, .Weight = 0.01f });
			const std::array<int, 5> values = { player.GetPoints(), player.Goals, player.Shots, player.Saves,
												player.Demolitions };
			for (size_t i = 0; i < columns.size(); i++)
				canvas.DrawText(
					std::to_string(values[i]), { start.x + columns[i], middle },
					{ .Size = 28.0f, .Alignment = TextAlignment::Center });
		}
	}

}

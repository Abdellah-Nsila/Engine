// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Session.h"
#include "Stadium.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <array>
#include <cmath>
#include <span>

using namespace Engine;

namespace CarBall
{

	Session::Session(const MatchOptions& options) : m_Scene(CreateScope<Scene>("Match"))
	{
		CreateStadium(*m_Scene);
		m_Match = CreateScope<Match>(*m_Scene, options);
		m_View = CreateScope<MatchView>(*m_Scene, *m_Match);
		m_Sounds = CreateScope<MatchSounds>(*m_Scene, *m_Match);
		for (int i = 0; i < options.HumanCount; i++)
			m_Viewers.push_back(
				{ .Input = PlayerInput(Application::Get().GetInputState(), i, options.HumanCount),
				  .Camera = {},
				  .Display = Hud(i),
				  .Renderer = CreateScope<SceneRenderer>(),
				  .Target = nullptr });
		if (m_Viewers.empty())
			m_ShowRenderer = CreateScope<SceneRenderer>();
	}

	const Player* Session::FindHuman(size_t number) const
	{
		for (const Player& player : m_Match->GetPlayers())
			if (player.Human == static_cast<int>(number))
				return &player;
		return nullptr;
	}

	void Session::FixedUpdate(float step)
	{
		for (size_t i = 0; i < m_Viewers.size(); i++)
			m_Match->SetControls(static_cast<int>(i), m_Viewers[i].Input.Read());
		m_Match->Update(step);
		HandleEvents();
		m_Scene->FixedUpdate(step);
	}

	void Session::HandleEvents()
	{
		for (const MatchEvent& event : m_Match->TakeEvents())
		{
			m_View->Handle(event);
			m_Sounds->Handle(event);
			for (size_t i = 0; i < m_Viewers.size(); i++)
			{
				Viewer& viewer = m_Viewers[i];
				viewer.Display.Handle(event, *m_Match);
				using Kind = MatchEvent::Kind;
				const Player* const player = FindHuman(i);
				if (!player)
					continue;
				const float distance = glm::distance(event.Position, player->Car.GetTransform().Position);
				if (event.Type == Kind::Goal)
					viewer.Camera.Shake(1.0f);
				else if (event.Type == Kind::Demolition)
					viewer.Camera.Shake(std::clamp(1.2f - distance * 0.04f, 0.0f, 0.8f));
				else if ((event.Type == Kind::Hit || event.Type == Kind::Bump) && distance < 3.0f)
					viewer.Camera.Shake(std::clamp(event.Strength * 0.018f, 0.0f, 0.5f));
				// Everybody is somewhere else after a goal.
				if (event.Type == Kind::Countdown && event.Strength == 3.0f)
					viewer.Camera.Reset();
				if (event.Type == Kind::Return && player == &m_Match->GetPlayers()[static_cast<size_t>(event.Player)])
					viewer.Camera.Reset();
			}
		}
	}

	void Session::Update(float time, const GameSettings& settings)
	{
		m_Time += time;
		for (Viewer& viewer : m_Viewers)
		{
			if (viewer.Input.IsCameraPressed())
				viewer.Camera.FollowsBall = !viewer.Camera.FollowsBall;
			if (m_Match->GetOptions().IsPractice && viewer.Input.IsBallPressed())
				PlaceNewBall();
			viewer.Display.Update(time);
		}
		m_View->Update(time);
		m_Sounds->Update(time);
		m_Scene->Update(time);
		UpdateCameras(time, settings);
	}

	// Practice: every ball comes from another direction, and always above the ground in front of the car.
	void Session::PlaceNewBall()
	{
		const Player* const player = FindHuman(0);
		if (!player)
			return;
		const TransformComponent& car = player->Car.GetTransform();
		const float angle = static_cast<float>(m_BallCount++) * 2.4f;
		const glm::vec3 wanted =
			car.Position + car.GetForward() * 11.0f + glm::vec3(std::cos(angle) * 3.0f, 4.0f, 0.0f);
		m_Match->PlaceBall(
			Field::KeepInside(wanted, 1.5f), glm::vec3(std::sin(angle) * 2.0f, 5.0f + 2.0f * std::cos(angle), 0.0f));
	}

	void Session::UpdateCameras(float time, const GameSettings& settings)
	{
		const Window& window = Application::Get().GetWindow();
		const float width = static_cast<float>(std::max(window.GetFramebufferWidth(), 1u));
		const float height = static_cast<float>(std::max(window.GetFramebufferHeight(), 1u));
		const glm::vec3 ball = m_Match->GetBallFocus();
		std::array<Listener, 2> listeners; // One for every person
		size_t listenerCount = 0;
		for (size_t i = 0; i < m_Viewers.size(); i++)
		{
			const Player* const player = FindHuman(i);
			if (!player)
				continue;
			ChaseCamera& camera = m_Viewers[i].Camera;
			// After a demolition, it stays and waits.
			if (player->TimeToReturn <= 0.0f)
			{
				const float aspectRatio = width / (height / static_cast<float>(m_Viewers.size()));
				camera.Update(
					{ .Car = player->Car.GetSmoothTransform(),
					  .Velocity = player->Car.Get<RigidBodyComponent>().Velocity,
					  .Ball = ball,
					  .IsOnGround = player->Car.Get<CarComponent>().IsOnGround },
					settings, aspectRatio, time);
			}
			const Camera& view = camera.GetCamera();
			listeners[listenerCount++] = { view.Position, view.GetForward(), view.GetUp() };
		}
		if (m_Viewers.empty())
		{
			// A slow round through the stadium
			const float angle = m_Time * 0.07f + 0.6f;
			m_ShowTarget = glm::mix(m_ShowTarget, ball * glm::vec3(0.75f, 0.4f, 0.75f), 1.0f - std::exp(-2.0f * time));
			m_ShowCamera.Position = { std::sin(angle) * 33.0f, 9.0f + 2.5f * std::sin(m_Time * 0.13f),
									  std::cos(angle) * 41.0f };
			m_ShowCamera.LookAt(m_ShowTarget);
			m_ShowCamera.FieldOfView = glm::radians(42.0f);
			listeners[listenerCount++] = { m_ShowCamera.Position, m_ShowCamera.GetForward(), m_ShowCamera.GetUp() };
		}
		Audio::SetListeners(std::span(listeners).first(listenerCount));
	}

	static Ref<Framebuffer> CreateTarget(uint32_t width, uint32_t height)
	{
		Device& device = Device::Get();
		return device.CreateFramebuffer(
			{ .Colors = { { device.CreateTexture(
				  { .Format = TextureFormat::SRGBA8, .Width = width, .Height = height, .Name = "Player" }) } },
			  .Name = "Player" });
	}

	void Session::Render(UiCanvas& canvas, const GameSettings& settings)
	{
		const RenderSettings quality = settings.GetRenderSettings();
		if (m_Viewers.empty())
		{
			m_ShowRenderer->Settings = quality;
			m_ShowRenderer->Render(*m_Scene, m_ShowCamera);
			return;
		}
		if (m_Viewers.size() == 1)
		{
			Viewer& viewer = m_Viewers.front();
			viewer.Renderer->Settings = quality;
			viewer.Renderer->Render(*m_Scene, viewer.Camera.GetCamera());
			canvas.Begin();
			viewer.Display.Draw(canvas, *m_Match, viewer.Camera.GetCamera(), viewer.Camera.FollowsBall);
			canvas.End();
			return;
		}

		const Window& window = Application::Get().GetWindow();
		const uint32_t width = std::max(window.GetFramebufferWidth(), 1u);
		const uint32_t height = std::max(window.GetFramebufferHeight() / static_cast<uint32_t>(m_Viewers.size()), 1u);
		for (Viewer& viewer : m_Viewers)
		{
			if (!viewer.Target || viewer.Target->GetWidth() != width || viewer.Target->GetHeight() != height)
				viewer.Target = CreateTarget(width, height);
			viewer.Renderer->Settings = quality;
			viewer.Renderer->Render(*m_Scene, viewer.Camera.GetCamera(), viewer.Target.get());
		}
		canvas.Begin();
		for (size_t i = 0; i < m_Viewers.size(); i++)
		{
			const Viewer& viewer = m_Viewers[i];
			const float part = 1.0f / static_cast<float>(m_Viewers.size());
			const float start = static_cast<float>(i) * part;
			canvas.SetPart({ 0.0f, start }, { 1.0f, start + part }, 0.72f);
			canvas.DrawImage(viewer.Target->GetColor(), { { 0.0f, 0.0f }, canvas.GetSize() });
			viewer.Display.Draw(canvas, *m_Match, viewer.Camera.GetCamera(), viewer.Camera.FollowsBall);
		}
		canvas.SetPart({ 0.0f, 0.0f }, { 1.0f, 1.0f });
		canvas.DrawRectangle(
			{ { 0.0f, canvas.GetHeight() * 0.5f - 3.0f }, { canvas.GetWidth(), 6.0f } }, { .Color = Color::Black });
		canvas.End();
	}

}

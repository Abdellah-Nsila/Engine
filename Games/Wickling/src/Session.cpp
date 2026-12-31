// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Session.h"

#include <algorithm>

using namespace Engine;

namespace Wickling
{

	Session::Session(Progress progress, const GameSettings& settings)
		: m_World(std::move(progress)), m_Settings(settings)
	{
		HandleEvents();
	}

	WorldView::Options Session::GetViewOptions() const
	{
		WorldView::Options options = {
			.Brightness = m_Settings.Brightness,
			.HasCameraShake = m_Settings.HasCameraShake,
			.HasHints = m_Settings.HasHints,
		};
		options.FillIn = [bindings = m_Settings.Bindings](std::string_view name)
		{
			for (size_t i = 0; i < ActionCount; i++)
				if (GetInfo(static_cast<Action>(i)).Name == name)
					return "[" + GetKeyName(bindings.Get(static_cast<Action>(i))) + "]";
			return std::string(name);
		};
		return options;
	}

	void Session::HandleEvents()
	{
		using Kind = WorldEvent::Kind;
		const std::vector<WorldEvent> events = m_World.TakeEvents();
		// The old view belongs to a scene that is gone.
		if (std::ranges::any_of(events, [](const WorldEvent& event) { return event.Type == Kind::RoomEntered; }))
			m_View = CreateScope<WorldView>(m_World, GetViewOptions());
		for (const WorldEvent& event : events)
		{
			m_View->Handle(event);
			m_Sounds.Handle(event, m_World);
			m_Hud.Handle(event, m_World);
			switch (event.Type)
			{
				case Kind::Hit: m_Freeze = std::max(m_Freeze, 0.045f); break;
				case Kind::Kill: m_Freeze = std::max(m_Freeze, 0.07f); break;
				case Kind::Hurt: m_Freeze = std::max(m_Freeze, 0.15f); break;
				case Kind::Death: m_Freeze = std::max(m_Freeze, 0.3f); break;
				case Kind::QueenDies: m_Freeze = std::max(m_Freeze, 0.4f); break;
				default: break;
			}
			m_WantsSave |= event.Type == Kind::Rest || event.Type == Kind::WindFound ||
						   event.Type == Kind::RoomEntered || event.Type == Kind::QueenDies ||
						   event.Type == Kind::BeaconLit || event.Type == Kind::Death;
		}
	}

	void Session::FixedUpdate(float time, const HeroControls& controls)
	{
		m_Controls = controls;
		if (m_Freeze > 0.0f)
		{
			m_Freeze -= time;
			m_World.Hold(time);
			return;
		}
		m_World.SetControls(controls);
		m_World.Update(time);
		HandleEvents();
	}

	void Session::Update(float time, const GameSettings& settings)
	{
		if (!(m_Settings == settings))
		{
			m_Settings = settings;
			m_View->SetOptions(GetViewOptions()); // Hints contain the names of keys, for example.
		}
		m_View->Update(m_Freeze > 0.0f ? 0.0f : time, m_Controls);
		m_Sounds.Update(m_World, time);
		m_Hud.Update(m_World, time);
		m_World.GetScene().Update(m_Freeze > 0.0f ? 0.0f : time);
		m_View->UpdateCamera(time);
	}

	void Session::Render()
	{
		m_Renderer.Render(m_World.GetScene());
	}

	void Session::Draw(UiCanvas& canvas, const GameSettings& settings, bool isPaused) const
	{
		if (const Ref<Texture> vignette = AssetManager::Get<Texture>(WorldView::GetPicture("Vignette")))
			canvas.DrawImage(
				vignette, { { 0.0f, 0.0f }, canvas.GetSize() }, { .Color = glm::vec4(1.0f, 1.0f, 1.0f, 0.8f) });
		if (const float darkness = m_World.GetDarkness(); darkness > 0.0f)
			canvas.DrawRectangle(
				{ { 0.0f, 0.0f }, canvas.GetSize() }, { .Color = glm::vec4(0.0f, 0.0f, 0.0f, darkness) });
		if (!isPaused && m_World.GetRoom().GetName() != "title")
			m_Hud.Draw(canvas, m_World, settings);
	}

}

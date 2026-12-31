// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Hud.h"
#include "WorldSounds.h"
#include "WorldView.h"

namespace Wickling
{

	// One game that somebody plays, or the picture behind the menu: the world with everything that shows it.
	class Session
	{
		public:
			explicit Session(Progress progress, const GameSettings& settings);

			void FixedUpdate(float time, const HeroControls& controls);
			void Update(float time, const GameSettings& settings);
			void Render();
			// On top of the scene, below the menu
			void Draw(Engine::UiCanvas& canvas, const GameSettings& settings, bool isPaused) const;

			[[nodiscard]] World& GetWorld() { return m_World; }
			[[nodiscard]] const World& GetWorld() const { return m_World; }
			// True once after something that must not get lost
			[[nodiscard]] bool TakeSaveWish() { return std::exchange(m_WantsSave, false); }

		private:
			void HandleEvents();
			[[nodiscard]] WorldView::Options GetViewOptions() const;

			World m_World;
			GameSettings m_Settings;
			Engine::Scope<WorldView> m_View; // Of the current room
			WorldSounds m_Sounds;
			Hud m_Hud;
			Engine::SceneRenderer m_Renderer;
			HeroControls m_Controls;
			float m_Freeze = 0.0f; // Seconds in which nothing moves
			bool m_WantsSave = false;
	};

}

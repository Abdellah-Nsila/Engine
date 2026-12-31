// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "ChaseCamera.h"
#include "Hud.h"
#include "Match.h"
#include "MatchSounds.h"
#include "MatchView.h"
#include "PlayerInput.h"

namespace CarBall
{

	// One match with everything that belongs to it: its scene, its pictures and sounds, and a camera
	// and controls for every person. Without people, it is a show for the menu.
	class Session
	{
		public:
			// The models must be loaded.
			explicit Session(const MatchOptions& options);

			void FixedUpdate(float step);
			void Update(float time, const GameSettings& settings);
			// Draws the scene to the window, and the displays of the players if somebody plays.
			void Render(Engine::UiCanvas& canvas, const GameSettings& settings);

			[[nodiscard]] Match& GetMatch() { return *m_Match; }

		private:
			struct Viewer
			{
					PlayerInput Input;
					ChaseCamera Camera;
					Hud Display;
					Engine::Scope<Engine::SceneRenderer> Renderer;
					Engine::Ref<Engine::Framebuffer> Target; // Only for a split screen
			};

			void HandleEvents();
			void UpdateCameras(float time, const GameSettings& settings);
			void PlaceNewBall();
			[[nodiscard]] const Player* FindHuman(size_t number) const;

			Engine::Scope<Engine::Scene> m_Scene;
			Engine::Scope<Match> m_Match;
			Engine::Scope<MatchView> m_View;
			Engine::Scope<MatchSounds> m_Sounds;
			std::vector<Viewer> m_Viewers;

			// For the show
			Engine::Camera m_ShowCamera;
			glm::vec3 m_ShowTarget = { 0.0f, 1.0f, 0.0f };
			Engine::Scope<Engine::SceneRenderer> m_ShowRenderer;
			float m_Time = 0.0f;
			int m_BallCount = 0;
	};

}

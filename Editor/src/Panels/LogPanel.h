// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{

	// The messages of the engine and the game.
	class LogPanel
	{
		public:
			static constexpr const char* Name = "Log";

			// Reads new messages. Call it once per frame, also while the panel is hidden.
			void Update();
			void Draw(bool& isOpen);

			// The newest warning or error, for a few seconds after it happened.
			[[nodiscard]] const Engine::LogMessage* GetNews() const;

		private:
			void ShowLevel(size_t group, const char* icon, const char* name);
			void FindVisible();

			uint64_t m_NextNumber = 0;
			std::vector<Engine::LogMessage> m_Messages;
			std::vector<size_t> m_Visible; // The messages that pass the filters
			std::array<int, 3> m_Counts = {}; // Of information, warnings and errors
			std::array<bool, 3> m_IsShown = { true, true, true };
			std::string m_Search;
			std::optional<Engine::LogMessage> m_News;
			Engine::Timer m_NewsAge;
	};

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Timer.h"
#include "Engine/Debug/FrameStatistics.h"

#include <cstdint>

namespace Engine
{

	// A small window with the speed of the program. Press F3 to see it in any application.
	class DebugOverlay
	{
		public:
			// Call it between ImGuiLayer::Begin and End.
			void Draw(const FrameStatistics& statistics);

		private:
			// Numbers that change in every frame cannot be read, so they are updated slowly.
			Timer m_LastUpdate;
			FrameStatistics::Times m_Times;
			float m_LongestFrame = 0.0f;
			uint64_t m_Memory = 0;
	};

}

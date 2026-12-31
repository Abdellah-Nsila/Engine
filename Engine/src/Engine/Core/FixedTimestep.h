// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Timestep.h"

namespace Engine
{

	// Turns uneven frame times into updates of equal length. Physics needs this to
	// behave the same on every computer. See https://gafferongames.com/post/fix_your_timestep/
	class FixedTimestep
	{
		public:
			explicit FixedTimestep(float updatesPerSecond, int maxUpdatesPerFrame = 8);

			// Adds the time of one frame and returns how many updates to run for it.
			// After a long stall the extra time is dropped, so the game slows down for
			// a moment instead of falling further and further behind.
			[[nodiscard]] int Advance(Timestep frameTime);

			[[nodiscard]] Timestep GetStep() const { return static_cast<float>(m_Step); }

			// Where we are between the last update (0) and the next one (1).
			// Blend the last two positions with it to draw smooth motion.
			[[nodiscard]] float GetInterpolation() const { return static_cast<float>(m_Accumulated / m_Step); }

		private:
			double m_Step;
			double m_Accumulated = 0.0;
			int m_MaxUpdatesPerFrame;
	};

}

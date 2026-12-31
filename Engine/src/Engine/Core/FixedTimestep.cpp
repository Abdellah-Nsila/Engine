// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/FixedTimestep.h"
#include "Engine/Core/Assert.h"

#include <cmath>

namespace Engine
{

	FixedTimestep::FixedTimestep(float updatesPerSecond, int maxUpdatesPerFrame)
		: m_Step(1.0 / static_cast<double>(updatesPerSecond)), m_MaxUpdatesPerFrame(maxUpdatesPerFrame)
	{
		ENGINE_CORE_ASSERT(updatesPerSecond > 0.0f);
		ENGINE_CORE_ASSERT(maxUpdatesPerFrame > 0);
	}

	int FixedTimestep::Advance(Timestep frameTime)
	{
		m_Accumulated += static_cast<double>(frameTime.GetSeconds());

		// A tiny tolerance keeps rounding errors from moving an update to the next frame.
		int updates = static_cast<int>(std::floor(m_Accumulated / m_Step + 1e-4));
		if (updates > m_MaxUpdatesPerFrame)
		{
			m_Accumulated = 0.0;
			return m_MaxUpdatesPerFrame;
		}

		m_Accumulated = std::max(0.0, m_Accumulated - updates * m_Step);
		return updates;
	}

}

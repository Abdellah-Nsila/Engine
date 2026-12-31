// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

namespace Engine
{

	// The time that passed, in seconds. Multiply speeds by it, so that movement
	// does not depend on the frame rate: position += velocity * timestep;
	class Timestep
	{
		public:
			constexpr Timestep(float seconds = 0.0f) : m_Seconds(seconds) {}

			constexpr operator float() const { return m_Seconds; }

			[[nodiscard]] constexpr float GetSeconds() const { return m_Seconds; }
			[[nodiscard]] constexpr float GetMilliseconds() const { return m_Seconds * 1000.0f; }

		private:
			float m_Seconds;
	};

}

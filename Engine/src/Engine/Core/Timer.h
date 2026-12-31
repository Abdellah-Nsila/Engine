// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <chrono>

namespace Engine
{

	// Measures real time from its creation or the last Reset.
	class Timer
	{
		public:
			void Reset() { m_Start = std::chrono::steady_clock::now(); }

			[[nodiscard]] float GetSeconds() const
			{
				return std::chrono::duration<float>(std::chrono::steady_clock::now() - m_Start).count();
			}
			[[nodiscard]] float GetMilliseconds() const { return GetSeconds() * 1000.0f; }

		private:
			std::chrono::steady_clock::time_point m_Start = std::chrono::steady_clock::now();
	};

}

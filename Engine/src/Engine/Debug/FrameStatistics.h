// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <array>
#include <cstddef>

namespace Engine
{

	// The speed of the last few seconds. The values are medians, because one slow frame says
	// little about the speed of a program.
	class FrameStatistics
	{
		public:
			struct Times
			{
					float Frame = 0.0f; // From one picture to the next, in milliseconds
					float Cpu = 0.0f; // Work of the processor, without waiting for the GPU or the monitor
					float Gpu = 0.0f;
			};

			void Add(const Times& times);

			[[nodiscard]] Times GetMedians() const;
			// The slowest frame, which shows if a game stutters.
			[[nodiscard]] float GetLongestFrame() const;
			[[nodiscard]] size_t GetCount() const { return m_Count; }

		private:
			static constexpr size_t Capacity = 240;

			std::array<Times, Capacity> m_Times;
			size_t m_Count = 0;
			size_t m_Next = 0;
	};

}

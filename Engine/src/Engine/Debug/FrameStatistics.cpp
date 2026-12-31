// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Debug/FrameStatistics.h"

namespace Engine
{

	void FrameStatistics::Add(const Times& times)
	{
		m_Times[m_Next] = times;
		m_Next = (m_Next + 1) % Capacity;
		m_Count = std::min(m_Count + 1, Capacity);
	}

	FrameStatistics::Times FrameStatistics::GetMedians() const
	{
		const auto median = [this](float Times::* value)
		{
			std::array<float, Capacity> values = {};
			for (size_t i = 0; i < m_Count; i++)
				values[i] = m_Times[i].*value;
			const auto middle = values.begin() + static_cast<std::ptrdiff_t>(m_Count / 2);
			std::nth_element(values.begin(), middle, values.begin() + static_cast<std::ptrdiff_t>(m_Count));
			return *middle;
		};
		if (m_Count == 0)
			return {};
		return { median(&Times::Frame), median(&Times::Cpu), median(&Times::Gpu) };
	}

	float FrameStatistics::GetLongestFrame() const
	{
		float longest = 0.0f;
		for (size_t i = 0; i < m_Count; i++)
			longest = std::max(longest, m_Times[i].Frame);
		return longest;
	}

}

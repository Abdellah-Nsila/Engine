// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <array>
#include <cstddef>

namespace CarBall
{

	// Straight lines between measured points, with the first and the last value outside of them.
	template <size_t Count>
	struct Curve
	{
			std::array<std::array<float, 2>, Count> Points;

			[[nodiscard]] constexpr float Get(float x) const
			{
				if (x <= Points[0][0])
					return Points[0][1];
				for (size_t i = 1; i < Count; i++)
				{
					const auto [endX, endY] = Points[i];
					const auto [startX, startY] = Points[i - 1];
					if (x < endX)
						return startY + (endY - startY) * (x - startX) / (endX - startX);
				}
				return Points[Count - 1][1];
			}
	};

}

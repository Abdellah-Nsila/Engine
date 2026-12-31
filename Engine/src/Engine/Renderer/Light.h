// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace Engine
{

	// A light so far away that it shines everywhere from the same direction.
	struct SunLight
	{
			glm::vec3 Direction = { -0.5f, -1.0f, -0.7f }; // Where the light goes, with any length
			glm::vec3 Color = { 1.0f, 1.0f, 1.0f }; // Linear
			// With an intensity of 1, a white surface that faces the sun is exactly white.
			float Intensity = 1.2f;

			bool operator==(const SunLight&) const = default;
	};

	// How the calculated sky looks. Its colors follow from the position of the sun.
	struct SkySettings
	{
			float Haze = 1.0f; // Dust and fog in the air. 0 is a very clear day, 10 is a gray one.
			float Clouds = 0.0f; // 0 is a blue sky, 1 is almost covered.
			// The ground far away, below the horizon. Linear.
			glm::vec3 GroundColor = { 0.2f, 0.2f, 0.2f };

			bool operator==(const SkySettings&) const = default;
	};

	// A light that shines in all directions, such as a lamp. It has no shadow.
	struct PointLight
	{
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Color = { 1.0f, 1.0f, 1.0f }; // Linear
			// With an intensity of 1, a white surface at a distance of 1 meter is exactly white.
			// At twice the distance only a quarter of the light arrives.
			float Intensity = 10.0f;
			// The light ends here. A small range is faster.
			float Range = 10.0f;
	};

	// A light that shines into one direction, such as a headlight. It has no shadow.
	struct SpotLight
	{
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Direction = { 0.0f, -1.0f, 0.0f }; // With any length
			glm::vec3 Color = { 1.0f, 1.0f, 1.0f }; // Linear
			float Intensity = 10.0f; // Like PointLight
			float Range = 10.0f;
			// From the direction to the side, in radians. The light has its full brightness up to
			// the inner angle and ends at the outer angle, which must be below 90 degrees.
			float InnerAngle = glm::radians(20.0f);
			float OuterAngle = glm::radians(30.0f);
	};

}

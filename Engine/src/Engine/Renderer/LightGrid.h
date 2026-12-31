// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/Light.h"

#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	// Divides the view of a camera into cells and finds the lights that reach each of them. A
	// pixel then needs to look only at the lights of its cell, so a scene can have hundreds.
	class LightGrid
	{
		public:
			// To the right, down and away from the camera. Must match Lights.glsl.
			static constexpr uint32_t Columns = 16;
			static constexpr uint32_t Rows = 9;
			static constexpr uint32_t Slices = 24;
			// The first slice ends at 1 meter and the last one starts at this distance. The ones
			// between get deeper with the distance.
			static constexpr float LastSliceStart = 500.0f;

			// The format of Lights.glsl.
			struct Light
			{
					glm::vec4 PositionAndRange; // Relative to the camera
					glm::vec4 Color; // Then the scale of the cone
					glm::vec4 Direction; // Then the offset of the cone
			};

			void Clear();
			void Add(const PointLight& light);
			void Add(const SpotLight& light);
			void Build(const Camera& camera, float aspectRatio);

			// Multiply with log2 of the distance and add 1 to get the slice.
			[[nodiscard]] static float GetSliceScale();

			[[nodiscard]] size_t GetLightCount() const { return m_Lights.size(); }
			// The results of Build
			[[nodiscard]] std::span<const Light> GetLights() const { return m_Lights; }
			// For each cell the place of its first number and how many follow
			[[nodiscard]] std::span<const glm::uvec2> GetCells() const { return m_Cells; }
			[[nodiscard]] std::span<const uint32_t> GetNumbers() const { return m_Numbers; }

		private:
			// The cells of one slice that a light reaches
			struct Area
			{
					uint32_t Light;
					uint32_t Slice;
					uint32_t Left, Right; // Both included
					uint32_t Top, Bottom;
			};

			void FindAreas(const Camera& camera, float aspectRatio);

			std::vector<Light> m_Lights;
			std::vector<glm::vec4> m_Spheres; // Position and radius of the lit space
			std::vector<Area> m_Areas;
			std::vector<glm::uvec2> m_Cells;
			std::vector<uint32_t> m_Numbers;
	};

}

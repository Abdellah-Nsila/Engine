// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/CommandList.h"
#include "Engine/Renderer/Light.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace Engine
{

	// The pixels of a photo that shows all directions, with 16-bit floating point channels
	struct SkyPhoto
	{
			std::string Name;
			uint32_t Width = 0;
			uint32_t Height = 0;
			std::vector<uint64_t> Pixels;

			// Any thread may read a file (.hdr). Empty if it is missing or damaged.
			[[nodiscard]] static std::optional<SkyPhoto> Read(const std::filesystem::path& path);
	};

	// Everything far away around a scene. It is the background, it shows up in reflections, and
	// it lights the scene from all sides.
	//
	// Renderer3D calculates a sky on its own. Use this class for a photo of real surroundings:
	//
	//   view.Environment = Environment::Load(FileSystem::GetAssetPath("mygame/skies/Stadium.hdr"));
	class Environment
	{
		public:
			// The reflections have one mip level for each roughness, from 0 to 1.
			static constexpr uint32_t ReflectionLevels = 7;

			Environment();

			// Reads a photo that shows all directions (.hdr, twice as wide as high). The angle
			// turns it around, in radians. Returns null if the file is missing or damaged.
			[[nodiscard]] static Ref<Environment> Load(const std::filesystem::path& path, float angle = 0.0f);
			// Null if the graphics card does not support the size.
			[[nodiscard]] static Ref<Environment> Create(const SkyPhoto& photo, float angle = 0.0f);

			void SetImage(Ref<const Texture> image, float angle = 0.0f);
			// The brightness is for a sun with an intensity of 1.
			void SetSky(const glm::vec3& sunDirection, const SkySettings& settings);

			// Draws the images again if something changed. Renderer3D does this. The first
			// time takes a few milliseconds.
			void Prepare(CommandList& commands);

			[[nodiscard]] bool IsSky() const { return !m_Image; }
			[[nodiscard]] const Ref<Texture>& GetBackground() const { return m_Background; }
			[[nodiscard]] const Ref<Texture>& GetReflections() const { return m_Reflections; }
			// The light that a white surface reflects, for each direction that it can face.
			[[nodiscard]] const Ref<Texture>& GetDiffuseLight() const { return m_DiffuseLight; }

		private:
			// A cube with one framebuffer for each side of each mip level.
			struct CubeTarget
			{
					Ref<Texture> Image;
					std::vector<Ref<Framebuffer>> Sides;
			};

			[[nodiscard]] static CubeTarget CreateCubeTarget(
				uint32_t size, uint32_t drawnLevels, uint32_t mipLevels, const char* name);
			void CreateTargets();
			void DrawSunlightTable(CommandList& commands);
			void DrawBackground(CommandList& commands);
			void DrawReflections(CommandList& commands);
			void DrawDiffuseLight(CommandList& commands);

			bool m_IsChanged = true;
			glm::vec3 m_SunDirection = { 0.0f, -1.0f, 0.0f };
			SkySettings m_Sky;
			Ref<const Texture> m_Image;
			float m_Angle = 0.0f;

			Ref<Texture> m_Background;
			Ref<Texture> m_Reflections;
			Ref<Texture> m_DiffuseLight;
			std::vector<Ref<Framebuffer>> m_BackgroundSides;
			std::vector<Ref<Framebuffer>> m_ReflectionSides;
			std::vector<Ref<Framebuffer>> m_DiffuseSides;

			Ref<Framebuffer> m_SunlightTable; // Only for a calculated sky

			Ref<Pipeline> m_TablePipeline;
			Ref<Pipeline> m_SkyPipeline;
			Ref<Pipeline> m_ImagePipeline;
			Ref<Pipeline> m_ReflectionPipeline;
			Ref<Pipeline> m_DiffusePipeline;
	};

}

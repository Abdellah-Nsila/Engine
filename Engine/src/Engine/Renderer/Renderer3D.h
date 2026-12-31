// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/CommandList.h"
#include "Engine/Renderer/Bounds.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/DebugLines.h"
#include "Engine/Renderer/Environment.h"
#include "Engine/Renderer/ImageEffects.h"
#include "Engine/Renderer/Light.h"
#include "Engine/Renderer/LightGrid.h"
#include "Engine/Renderer/Material.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Renderer/NumberTable.h"
#include "Engine/Renderer/RenderSettings.h"
#include "Engine/Renderer/Renderer2D.h"
#include "Engine/Renderer/SunShadow.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	// What one image of the scene shows.
	struct View3D
	{
			// Null draws to the window. Other targets must have one RGBA8 or SRGBA8 image.
			const Framebuffer* Target = nullptr;
			SunLight Sun = {};
			SkySettings Sky = {};
			// Replaces the calculated sky, for example with a photo.
			Ref<Engine::Environment> Environment = {};
			float SkyBrightness = 1.0f; // Of the background, the reflections and their light

			float Exposure = 1.0f; // Brightness of the whole image
			float Bloom = 0.05f; // How much bright things glow, from 0 to 1
			Engine::ToneMapping ToneMapping = ToneMapping::Film;
	};

	struct MeshDrawOptions
	{
			// Replaces all materials of the mesh.
			Ref<const Engine::Material> Material = {};
			// Replaces single materials. The place in this list is the material index of a part.
			// Null keeps the material of the mesh.
			std::span<const Ref<const Engine::Material>> Materials = {};
			glm::vec4 Color = { 1.0f, 1.0f, 1.0f, 1.0f }; // Multiplied with the base color
			bool CastsShadow = true;
	};

	struct Renderer3DStatistics
	{
			uint32_t MeshParts = 0; // Everything that was given to the renderer
			uint32_t VisibleParts = 0;
			uint32_t DrawCalls = 0;
			uint32_t Lights = 0;
	};

	// Draws a 3D scene with physically based materials and light. Call Begin, then draw
	// everything, then call End:
	//
	//   renderer.Begin(camera);
	//   renderer.DrawMesh(mesh, transform, { .Material = gold });
	//   renderer.End();
	//
	// The same mesh with the same material needs only one draw call, no matter how often it is
	// drawn. Use one renderer for every view of the scene that has its own size.
	class Renderer3D
	{
		public:
			Renderer3D();

			RenderSettings Settings;

			void Begin(const Camera& camera, const View3D& view = {});
			void DrawMesh(const Ref<const Mesh>& mesh, const glm::mat4& transform, const MeshDrawOptions& options = {});
			void AddLight(const PointLight& light);
			void AddLight(const SpotLight& light);
			void DrawLines(const DebugLines& lines);
			// Flat things in the world. Other things can cover them, but they get no light. Draw those
			// that are far away first.
			void DrawRectangle(const glm::mat4& transform, const ShapeStyle& style = {}, int layer = 0);
			void DrawSprites(
				std::span<const SpriteInstance> instances, const Sprite& sprite, const SpriteStyle& style = {},
				int layer = 0);
			void DrawSprite(
				const glm::mat4& transform, const Sprite& sprite, const SpriteStyle& style = {}, int layer = 0);
			void DrawText(
				const Font& font, std::string_view text, const glm::mat4& transform, const TextStyle& style = {});
			void End();

			// About the last call of End.
			[[nodiscard]] const Renderer3DStatistics& GetStatistics() const { return m_Statistics; }

		private:
			// Must match MeshVertex.glsl.
			struct Object
			{
					std::array<glm::vec4, 3> Rows;
					glm::vec4 Color;
			};

			// One part of one mesh.
			struct Item
			{
					glm::vec3 Center; // Relative to the camera
					uint32_t Object;
					glm::vec3 HalfSize;
					uint32_t Mesh;
					uint32_t Material;
					uint32_t Part;
					uint32_t Pipeline; // A combination of PipelineOption
					bool CastsShadow;
			};

			// The key puts items that need the same settings next to each other.
			struct SortedItem
			{
					uint64_t Key;
					uint32_t Item;
			};

			enum PipelineOption : uint32_t
			{
				OptionMask = 1,
				OptionBlend = 2,
				OptionDoubleSided = 4,
				OptionMirrored = 8,
				PipelineCount = 16
			};

			// What a list of items is drawn for.
			enum class Purpose : uint8_t
			{
				Opaque,
				Transparent,
				Shadow
			};

			void CreateTargets(uint32_t width, uint32_t height);
			void CreateShadowTargets();
			void DrawReflectionTable(CommandList& commands);
			[[nodiscard]] Engine::Environment& GetEnvironment() const;

			// Fills m_SortedItems. Things smaller than the size, in meters, are left out.
			void SelectItems(const Frustum& frustum, Purpose purpose, float smallestSize = 0.0f);
			void DrawSelectedItems(CommandList& commands, Purpose purpose);
			void BindMaterial(CommandList& commands, const Material& material) const;
			[[nodiscard]] const Pipeline& GetPipeline(uint32_t options, Purpose purpose);

			void DrawShadows(CommandList& commands);
			void DrawScene(CommandList& commands);
			void SetFrameUniforms(CommandList& commands);
			void DrawSky(CommandList& commands);
			void DrawDebugLines(CommandList& commands);
			[[nodiscard]] glm::mat4 GetRelative(const glm::mat4& transform) const;

			Camera m_Camera;
			View3D m_View;
			glm::uvec2 m_SceneSize = { 1, 1 };
			float m_AspectRatio = 1.0f;
			bool m_IsDrawing = false;

			std::vector<Object> m_Objects;
			std::vector<Item> m_Items;
			std::vector<Ref<const Mesh>> m_Meshes;
			std::vector<Ref<const Material>> m_Materials;
			NumberTable m_MeshNumbers;
			NumberTable m_MaterialNumbers;
			std::vector<SortedItem> m_SortedItems;
			LightGrid m_Lights;
			std::vector<DebugLines::Vertex> m_Lines;
			BufferRange m_ObjectBuffer;

			Ref<const Material> m_DefaultMaterial;
			Ref<Engine::Environment> m_Sky;
			Ref<Framebuffer> m_ReflectionTable; // Drawn once
			ShadowCascades m_Shadows;
			Ref<Texture> m_ShadowImages;
			std::vector<Ref<Framebuffer>> m_ShadowTargets;
			Ref<Framebuffer> m_Scene;
			Ref<Pipeline> m_SkyPipeline;
			std::array<Ref<Pipeline>, PipelineCount> m_ScenePipelines;
			std::array<Ref<Pipeline>, PipelineCount> m_ShadowPipelines;
			Ref<Pipeline> m_LinePipeline;
			Ref<Pipeline> m_HiddenLinePipeline; // For the parts behind other things
			Renderer2D m_FlatThings;
			ImageEffects m_Effects;

			Renderer3DStatistics m_Statistics;
	};

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/RHI/CommandList.h"
#include "Engine/Renderer/Color.h"
#include "Engine/Renderer/Sprite.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	class Camera2D;
	class Font;

	// Where a rectangle or a picture is.
	struct Placement
	{
			glm::vec2 Position = { 0.0f, 0.0f }; // The center
			glm::vec2 Size = { 1.0f, 1.0f };
			float Rotation = 0.0f; // In radians, counter-clockwise
			// Higher layers cover lower ones. Within a layer, the order of the calls counts.
			int Layer = 0;
	};

	struct ShapeStyle
	{
			glm::vec4 Color = Color::White; // Linear. See Engine/Renderer/Color.h.
			float CornerRadius = 0.0f;
			float Outline = 0.0f; // The width of the outline. Zero fills the shape.
	};

	struct SpriteStyle
	{
			glm::vec4 Color = Color::White; // Multiplied with the image
			glm::vec2 Repeat = { 1.0f, 1.0f }; // How often a whole image is repeated
			bool FlipX = false;
			bool FlipY = false;
			bool IsAdditive = false; // Adds light, for fire and glow
	};

	// One of many pictures that share an image, such as the sparks of a fire
	struct SpriteInstance
	{
			glm::vec3 Center;
			glm::vec3 AxisX; // From the center to the right edge
			glm::vec3 AxisY; // From the center to the top edge
			glm::vec4 Color = Color::White;
	};

	enum class TextAlignment : uint8_t
	{
		Left,
		Center,
		Right
	};

	struct TextStyle
	{
			glm::vec4 Color = Color::White;
			float Size = 1.0f;
			TextAlignment Alignment = TextAlignment::Left;
			// Makes letters bolder or, if negative, thinner. Useful values are up to 0.05.
			float Weight = 0.0f;
			// Blurs the edges, for shadows and glow. Useful values are up to 0.15.
			float Softness = 0.0f;
			int Layer = 0;
	};

	struct Pass2D
	{
			// Null draws to the window.
			const Framebuffer* Target = nullptr;
			// Without a value, the image keeps its old content.
			std::optional<glm::vec4> ClearColor = {};
			// Hides what is behind a 3D scene in the same target.
			bool HasDepthTest = false;
			std::string_view Name = "2D";
	};

	// Draws flat things with very few draw calls. Call Begin, then draw as much as you want,
	// then call End:
	//
	//   renderer.Begin(camera);
	//   renderer.DrawSprite({ .Position = ship.Position, .Rotation = ship.Angle }, shipSprite);
	//   renderer.DrawText(*Renderer::GetDefaultFont(), "Score 10", { 0.0f, 4.0f }, { .Size = 0.5f });
	//   renderer.End();
	class Renderer2D
	{
		public:
			Renderer2D();

			void Begin(const Camera2D& camera, const Pass2D& pass = {});
			void Begin(const glm::mat4& viewProjection, const Pass2D& pass = {});
			void End();

			void DrawRectangle(const Placement& placement, const ShapeStyle& style = {});
			void DrawCircle(const glm::vec2& center, float radius, const ShapeStyle& style = {}, int layer = 0);
			void DrawLine(
				const glm::vec2& from, const glm::vec2& to, float width, const glm::vec4& color = Color::White,
				int layer = 0);
			void DrawSprite(const Placement& placement, const Sprite& sprite, const SpriteStyle& style = {});
			// The position is the start, center or end of the first baseline, depending on the
			// alignment. A line break in the text starts a new line.
			void DrawText(
				const Font& font, std::string_view text, const glm::vec2& position, const TextStyle& style = {});

			// The same for any position in a 3D world. The transform places a rectangle of size 1
			// in the XY plane.
			void DrawRectangle(const glm::mat4& transform, const ShapeStyle& style = {}, int layer = 0);
			void DrawSprite(
				const glm::mat4& transform, const Sprite& sprite, const SpriteStyle& style = {}, int layer = 0);
			void DrawText(
				const Font& font, std::string_view text, const glm::mat4& transform, const TextStyle& style = {});
			// Much faster than one call for each. The offset is added to all centers.
			void DrawSprites(
				std::span<const SpriteInstance> instances, const Sprite& sprite, const SpriteStyle& style = {},
				int layer = 0, const glm::vec3& offset = glm::vec3(0.0f));

			// Draws everything since the last call into a pass that is already open. End does this
			// for you. The pass describes the target, and its clear color is ignored.
			void Submit(CommandList& commands, const glm::mat4& viewProjection, const Pass2D& pass);

		private:
			// Must match the vertex attributes in Renderer2D.glsl.
			struct Instance
			{
					glm::vec3 Center;
					glm::vec3 AxisX;
					glm::vec3 AxisY;
					glm::vec4 UV;
					glm::u16vec4 Color; // Half precision, so colors can be brighter than 1
					glm::u16vec4 Parameters; // Half precision
					glm::u8vec4 Options;
			};

			struct Picture
			{
					Ref<Texture> Image;
					SamplerDescription Sampler;
			};

			// Where the rectangle is and how it is drawn. The rest is the same for all kinds.
			struct Item
			{
					glm::vec3 Center;
					glm::vec3 AxisX;
					glm::vec3 AxisY;
					glm::vec4 UV = { 0.0f, 0.0f, 1.0f, 1.0f };
					glm::vec4 Color;
					glm::vec4 Parameters = {};
					uint8_t Kind = 0;
					bool IsAdditive = false;
					int Layer = 0;
			};

			static Item CreateItem(const glm::mat4& transform);
			static Item CreateItem(const Placement& placement);

			void Add(const Item& item, uint32_t picture);
			void AddShape(Item item, const ShapeStyle& style);
			void AddSprite(Item item, const Sprite& sprite, const SpriteStyle& style);
			// Everything of a sprite but its place. Returns the number of the picture.
			[[nodiscard]] uint32_t PrepareSprite(Item& item, const Sprite& sprite, const SpriteStyle& style);
			[[nodiscard]] uint32_t FindPicture(const Ref<Texture>& image, const SamplerDescription& sampler);
			[[nodiscard]] const Pipeline& GetPipeline(const Pass2D& pass) const;
			[[nodiscard]] static glm::vec2 GetTargetSize(const Pass2D& pass);

			static constexpr uint32_t NoPicture = ~0u;

			std::vector<Instance> m_Instances;
			std::vector<uint32_t> m_InstancePictures; // The picture of every instance
			std::vector<uint64_t> m_Order; // The layer, then the number of the instance
			bool m_IsSorted = true;
			std::vector<Picture> m_Pictures; // Every image that was used since the last call of Submit
			uint32_t m_LastPicture = 0;
			std::vector<uint8_t> m_PictureSlots;

			std::array<Ref<Pipeline>, 4> m_Pipelines;

			glm::mat4 m_ViewProjection = glm::mat4(1.0f);
			Pass2D m_Pass;
			std::string m_PassName; // The caller's text may be gone before End.
			bool m_IsDrawing = false;
	};

}

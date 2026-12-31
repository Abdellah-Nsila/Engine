// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Renderer2D.h"
#include "Engine/Core/Assert.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/Renderer.h"

#include <glm/gtc/packing.hpp>

namespace Engine
{

	// The same numbers as in Renderer2D.glsl
	enum Kind : uint8_t
	{
		KindImage,
		KindShape,
		KindText
	};

	static constexpr uint8_t NoSlot = 255;

	// A smaller version of an image mixes pixels: blocks of 2x2, then 4x4, and so on. Returns
	// the last version that does not mix a picture with its neighbours in a sprite sheet. The
	// corners of the picture are in pixels.
	static float GetLastCleanMip(const glm::vec4& corners, const glm::vec2& imageSize)
	{
		constexpr float allLevels = 32.0f;
		if (corners == glm::vec4(0.0f, 0.0f, imageSize))
			return allLevels;
		const glm::vec4 rounded = glm::round(corners);
		if (glm::any(glm::greaterThan(glm::abs(corners - rounded), glm::vec4(0.01f))))
			return 0.0f;
		const glm::ivec4 pixels = rounded;
		return static_cast<float>(std::countr_zero(static_cast<uint32_t>(pixels.x | pixels.y | pixels.z | pixels.w)));
	}

	Renderer2D::Renderer2D()
	{
		PipelineDescription description;
		description.VertexBuffers = {
			{ { VertexFormat::Float3, VertexFormat::Float3, VertexFormat::Float3, VertexFormat::Float4,
				VertexFormat::Half4, VertexFormat::Half4, VertexFormat::UByte4 },
			  0,
			  true },
		};
		ENGINE_CORE_ASSERT(description.VertexBuffers[0].Stride == sizeof(Instance));
		description.Topology = Topology::TriangleStrip;
		description.Cull = Cull::None; // A flipped or turned picture stays visible.
		description.DepthWrite = false;
		description.Blend = Blend::PremultipliedAlpha;
		description.Name = "2D";
		for (size_t i = 0; i < m_Pipelines.size(); i++)
		{
			const bool writesSrgb = i & 1;
			description.Shader = Renderer::GetShaders().Load(
				"engine/shaders/Renderer2D.glsl",
				writesSrgb ? std::vector<std::string>{ "WRITE_SRGB" } : std::vector<std::string>());
			description.DepthTest = i & 2;
			m_Pipelines[i] = Device::Get().CreatePipeline(description);
		}
	}

	const Pipeline& Renderer2D::GetPipeline(const Pass2D& pass) const
	{
		return *m_Pipelines[(Renderer::NeedsSrgbValues(pass.Target) ? 1u : 0u) | (pass.HasDepthTest ? 2u : 0u)];
	}

	glm::vec2 Renderer2D::GetTargetSize(const Pass2D& pass)
	{
		if (pass.Target)
			return { pass.Target->GetWidth(), pass.Target->GetHeight() };
		return Device::Get().GetWindowSize();
	}

	void Renderer2D::Begin(const Camera2D& camera, const Pass2D& pass)
	{
		const glm::vec2 size = GetTargetSize(pass);
		Begin(camera.GetViewProjection(size.x / size.y), pass);
	}

	void Renderer2D::Begin(const glm::mat4& viewProjection, const Pass2D& pass)
	{
		ENGINE_CORE_ASSERT(!m_IsDrawing, "Call End before the next Begin.");
		m_IsDrawing = true;
		m_ViewProjection = viewProjection;
		m_Pass = pass;
		m_PassName = pass.Name;
		m_Pass.Name = m_PassName;
	}

	void Renderer2D::End()
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_IsDrawing = false;

		RenderPassDescription description;
		description.Name = m_Pass.Name;
		description.Target = m_Pass.Target;
		description.Color = m_Pass.ClearColor ? LoadOperation::Clear : LoadOperation::Keep;
		description.ClearColor = m_Pass.ClearColor.value_or(Color::Transparent);
		if (Renderer::NeedsSrgbValues(m_Pass.Target))
			description.ClearColor = { Color::LinearToSrgb(description.ClearColor), description.ClearColor.a };
		description.Depth = LoadOperation::Keep; // A later pass may need the depth of the 3D scene.

		CommandList& commands = Device::Get().GetCommandList();
		commands.BeginRenderPass(description);
		Submit(commands, m_ViewProjection, m_Pass);
		commands.EndRenderPass();
	}

	void Renderer2D::Submit(CommandList& commands, const glm::mat4& viewProjection, const Pass2D& pass)
	{
		ENGINE_PROFILE_FUNCTION();
		if (m_Instances.empty())
			return;
		if (!m_IsSorted)
			std::ranges::sort(m_Order);

		struct PassUniforms
		{
				glm::mat4 ViewProjection;
				glm::vec2 TargetSize;
				glm::vec2 Padding = {};
		};
		commands.SetPipeline(GetPipeline(pass));
		commands.SetUniforms(0, PassUniforms{ viewProjection, GetTargetSize(pass) });

		const TransientAllocation memory = Device::Get().AllocateTransient(m_Instances.size() * sizeof(Instance));
		auto* target = reinterpret_cast<Instance*>(memory.Data.data());
		commands.SetVertexBuffer(0, memory.Range);

		// A draw call can use a limited number of images. When they are used up, draw what we
		// have and start again.
		m_PictureSlots.assign(m_Pictures.size(), NoSlot);
		BindGroup images;
		uint8_t slotCount = 0;
		uint32_t firstInstance = 0;
		uint32_t count = 0;
		const auto draw = [&]
		{
			commands.SetBindGroup(images);
			commands.Draw(4, count - firstInstance, 0, firstInstance);
			firstInstance = count;
		};
		for (const uint64_t key : m_Order)
		{
			const auto index = static_cast<uint32_t>(key);
			Instance instance = m_Instances[index];
			if (const uint32_t picture = m_InstancePictures[index]; picture != NoPicture)
			{
				if (m_PictureSlots[picture] == NoSlot)
				{
					if (slotCount == BindGroup::MaxTextures)
					{
						draw();
						m_PictureSlots.assign(m_Pictures.size(), NoSlot);
						slotCount = 0;
					}
					images.SetTexture(slotCount, m_Pictures[picture].Image, m_Pictures[picture].Sampler);
					m_PictureSlots[picture] = slotCount++;
				}
				instance.Options.y = m_PictureSlots[picture];
			}
			target[count++] = instance;
		}
		draw();

		m_Instances.clear();
		m_InstancePictures.clear();
		m_Order.clear();
		m_Pictures.clear();
		m_LastPicture = 0;
		m_IsSorted = true;
	}

	uint32_t Renderer2D::FindPicture(const Ref<Texture>& image, const SamplerDescription& sampler)
	{
		const auto isSame = [&](const Picture& picture)
		{ return picture.Image == image && picture.Sampler == sampler; };
		// Most calls use the same image as the one before.
		if (m_LastPicture < m_Pictures.size() && isSame(m_Pictures[m_LastPicture]))
			return m_LastPicture;

		const auto found = std::ranges::find_if(m_Pictures, isSame);
		m_LastPicture = static_cast<uint32_t>(found - m_Pictures.begin());
		if (found == m_Pictures.end())
			m_Pictures.push_back({ image, sampler });
		return m_LastPicture;
	}

	void Renderer2D::Add(const Item& item, uint32_t picture)
	{
		Instance instance;
		instance.Center = item.Center;
		instance.AxisX = item.AxisX;
		instance.AxisY = item.AxisY;
		instance.UV = item.UV;
		instance.Color = glm::packHalf(item.Color);
		instance.Parameters = glm::packHalf(item.Parameters);
		instance.Options = { item.Kind, 0, item.IsAdditive ? 1 : 0, 0 };

		// Moves negative layers in front of the positive ones when compared without a sign.
		const uint64_t layer = static_cast<uint32_t>(item.Layer) ^ 0x80000000u;
		const uint64_t key = layer << 32 | m_Instances.size();
		m_IsSorted = m_IsSorted && (m_Order.empty() || m_Order.back() < key);
		m_Order.push_back(key);
		m_Instances.push_back(instance);
		m_InstancePictures.push_back(picture);
	}

	Renderer2D::Item Renderer2D::CreateItem(const glm::mat4& transform)
	{
		Item item;
		item.Center = transform[3];
		item.AxisX = glm::vec3(transform[0]) * 0.5f;
		item.AxisY = glm::vec3(transform[1]) * 0.5f;
		return item;
	}

	Renderer2D::Item Renderer2D::CreateItem(const Placement& placement)
	{
		const float cosine = std::cos(placement.Rotation);
		const float sine = std::sin(placement.Rotation);
		const glm::vec2 halfSize = placement.Size * 0.5f;
		Item item;
		item.Center = { placement.Position, 0.0f };
		item.AxisX = { cosine * halfSize.x, sine * halfSize.x, 0.0f };
		item.AxisY = { -sine * halfSize.y, cosine * halfSize.y, 0.0f };
		item.Layer = placement.Layer;
		return item;
	}

	void Renderer2D::AddShape(Item item, const ShapeStyle& style)
	{
		const float smallestSide = std::min(glm::length(item.AxisX), glm::length(item.AxisY));
		item.Kind = KindShape;
		item.Color = style.Color;
		item.Parameters = { std::min(style.CornerRadius, smallestSide), style.Outline, 0.0f, 0.0f };
		Add(item, NoPicture);
	}

	void Renderer2D::DrawRectangle(const Placement& placement, const ShapeStyle& style)
	{
		AddShape(CreateItem(placement), style);
	}

	void Renderer2D::DrawRectangle(const glm::mat4& transform, const ShapeStyle& style, int layer)
	{
		Item item = CreateItem(transform);
		item.Layer = layer;
		AddShape(item, style);
	}

	void Renderer2D::DrawCircle(const glm::vec2& center, float radius, const ShapeStyle& style, int layer)
	{
		ShapeStyle circle = style;
		circle.CornerRadius = radius;
		DrawRectangle({ .Position = center, .Size = glm::vec2(radius * 2.0f), .Layer = layer }, circle);
	}

	void Renderer2D::DrawLine(
		const glm::vec2& from, const glm::vec2& to, float width, const glm::vec4& color, int layer)
	{
		const glm::vec2 direction = to - from;
		const Placement placement = {
			.Position = (from + to) * 0.5f,
			.Size = { glm::length(direction), width },
			.Rotation = std::atan2(direction.y, direction.x),
			.Layer = layer,
		};
		DrawRectangle(placement, { .Color = color });
	}

	uint32_t Renderer2D::PrepareSprite(Item& item, const Sprite& sprite, const SpriteStyle& style)
	{
		item.Kind = KindImage;
		item.Color = style.Color;
		item.IsAdditive = style.IsAdditive;
		item.UV = { sprite.TopLeft, sprite.BottomRight };

		const Ref<Texture>& image = sprite.Image ? sprite.Image : Renderer::GetWhiteTexture();
		const glm::vec2 imageSize = { image->GetWidth(), image->GetHeight() };
		SamplerDescription sampler;
		sampler.Magnify = sprite.Filtering;
		sampler.Minify = sprite.Filtering;
		sampler.Mipmap = sprite.Filtering;
		item.Parameters = { 1.0f / imageSize, GetLastCleanMip(item.UV * glm::vec4(imageSize, imageSize), imageSize),
							0.0f };
		if (style.Repeat != glm::vec2(1.0f))
			item.UV *= glm::vec4(style.Repeat, style.Repeat);
		else
		{
			sampler.WrapU = Wrap::ClampToEdge;
			sampler.WrapV = Wrap::ClampToEdge;
			item.Parameters.w = 1.0f;
		}
		if (style.FlipX)
			std::swap(item.UV.x, item.UV.z);
		if (style.FlipY)
			std::swap(item.UV.y, item.UV.w);
		return FindPicture(image, sampler);
	}

	void Renderer2D::AddSprite(Item item, const Sprite& sprite, const SpriteStyle& style)
	{
		const uint32_t picture = PrepareSprite(item, sprite, style);
		Add(item, picture);
	}

	void Renderer2D::DrawSprites(
		std::span<const SpriteInstance> instances, const Sprite& sprite, const SpriteStyle& style, int layer,
		const glm::vec3& offset)
	{
		if (instances.empty())
			return;
		Item item;
		const uint32_t picture = PrepareSprite(item, sprite, style);
		item.Layer = layer;
		for (const SpriteInstance& instance : instances)
		{
			item.Center = instance.Center + offset;
			item.AxisX = instance.AxisX;
			item.AxisY = instance.AxisY;
			item.Color = instance.Color * style.Color;
			Add(item, picture);
		}
	}

	void Renderer2D::DrawSprite(const Placement& placement, const Sprite& sprite, const SpriteStyle& style)
	{
		AddSprite(CreateItem(placement), sprite, style);
	}

	void Renderer2D::DrawSprite(const glm::mat4& transform, const Sprite& sprite, const SpriteStyle& style, int layer)
	{
		Item item = CreateItem(transform);
		item.Layer = layer;
		AddSprite(item, sprite, style);
	}

	void Renderer2D::DrawText(
		const Font& font, std::string_view text, const glm::vec2& position, const TextStyle& style)
	{
		glm::mat4 transform(1.0f);
		transform[3] = { position, 0.0f, 1.0f };
		DrawText(font, text, transform, style);
	}

	void Renderer2D::DrawText(
		const Font& font, std::string_view text, const glm::mat4& transform, const TextStyle& style)
	{
		const glm::vec3 right = glm::vec3(transform[0]) * style.Size;
		const glm::vec3 up = glm::vec3(transform[1]) * style.Size;
		const float scale = glm::length(up);

		Item item;
		item.Kind = KindText;
		item.Color = style.Color;
		item.Layer = style.Layer;
		item.Parameters = { font.GetDistanceRange() * scale, style.Weight * scale, style.Softness * scale, 0.0f };
		const uint32_t picture =
			FindPicture(font.GetImage(), { .WrapU = Wrap::ClampToEdge, .WrapV = Wrap::ClampToEdge });

		float y = 0.0f;
		for (const auto part : std::views::split(text, '\n'))
		{
			const std::string_view line(part.begin(), part.end());
			float start = 0.0f;
			if (style.Alignment != TextAlignment::Left)
				start = -font.MeasureLine(line) * (style.Alignment == TextAlignment::Center ? 0.5f : 1.0f);

			font.ForEachGlyph(
				line,
				[&](const Font::Glyph& glyph, float x)
				{
					const glm::vec2 center = (glyph.Min + glyph.Max) * 0.5f + glm::vec2(start + x, y);
					const glm::vec2 halfSize = (glyph.Max - glyph.Min) * 0.5f;
					item.Center = glm::vec3(transform[3]) + right * center.x + up * center.y;
					item.AxisX = right * halfSize.x;
					item.AxisY = up * halfSize.y;
					item.UV = glyph.UV;
					Add(item, picture);
				});
			y -= font.GetLineHeight();
		}
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/ImageEffects.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Renderer.h"

namespace Engine
{

	namespace
	{

		constexpr SamplerDescription Clamped = { .WrapU = Wrap::ClampToEdge, .WrapV = Wrap::ClampToEdge };

		// Must match ToneMap.glsl.
		struct ToneMapUniforms
		{
				float Exposure;
				float Bloom;
				uint32_t ToneMapping;
		};

		// Must match BloomUp.glsl.
		struct BloomUniforms
		{
				glm::vec2 PixelSize;
				float Part;
		};

		Ref<Pipeline> CreateEffectPipeline(
			const std::string& shader, const std::vector<std::string>& defines, Blend blend = Blend::None)
		{
			PipelineDescription description;
			description.Shader = Renderer::GetShaders().Load("engine/shaders/" + shader, defines);
			description.DepthTest = false;
			description.DepthWrite = false;
			description.Blend = blend;
			description.Name = shader;
			return Device::Get().CreatePipeline(description);
		}

		Ref<Framebuffer> CreateColorTarget(TextureFormat format, const glm::uvec2& size, const char* name)
		{
			const Ref<Texture> image =
				Device::Get().CreateTexture({ .Format = format, .Width = size.x, .Height = size.y, .Name = name });
			return Device::Get().CreateFramebuffer({ .Colors = { { image } }, .Name = name });
		}

		glm::uvec2 GetSize(const Texture& texture)
		{
			return { texture.GetWidth(), texture.GetHeight() };
		}

	}

	ImageEffects::ImageEffects()
		: m_ToneMapPipelines{ CreateEffectPipeline("ToneMap.glsl", {}),
							  CreateEffectPipeline("ToneMap.glsl", { "WRITE_SRGB" }) },
		  m_EdgePipelines{ CreateEffectPipeline("SmoothEdges.glsl", {}),
						   CreateEffectPipeline("SmoothEdges.glsl", { "WRITE_SRGB" }) },
		  m_BloomDownPipelines{ CreateEffectPipeline("BloomDown.glsl", {}),
								CreateEffectPipeline("BloomDown.glsl", { "FIRST_STEP" }) },
		  m_BloomUpPipeline(CreateEffectPipeline("BloomUp.glsl", {}, Blend::Alpha))
	{
	}

	void ImageEffects::Draw(
		CommandList& commands, const Ref<Texture>& scene, const Framebuffer* target, const Settings& settings)
	{
		ENGINE_PROFILE_FUNCTION();
		if (settings.Bloom > 0.0f)
			DrawBloom(commands, scene);

		const glm::uvec2 size =
			target ? glm::uvec2(target->GetWidth(), target->GetHeight()) : Device::Get().GetWindowSize();
		if (settings.HasSmoothEdges && (!m_Colors || GetSize(*m_Colors->GetColor()) != size))
			m_Colors = CreateColorTarget(TextureFormat::RGBA8, size, "Colors");
		const bool needsSrgb = Renderer::NeedsSrgbValues(target);

		commands.BeginRenderPass(
			{
				.Name = "Tone mapping",
				.Target = settings.HasSmoothEdges ? m_Colors.get() : target,
				.Color = LoadOperation::Discard,
				.Depth = LoadOperation::Keep,
			});
		commands.SetPipeline(*m_ToneMapPipelines[settings.HasSmoothEdges || needsSrgb ? 1 : 0]);
		BindGroup images;
		images.SetTexture(0, scene, Clamped);
		if (settings.Bloom > 0.0f)
			images.SetTexture(1, m_BloomLevels.front()->GetColor(), Clamped);
		commands.SetBindGroup(images);
		commands.SetUniforms(
			0, ToneMapUniforms{ settings.Exposure, settings.Bloom, static_cast<uint32_t>(settings.ToneMapping) });
		commands.Draw(3);
		commands.EndRenderPass();

		if (!settings.HasSmoothEdges)
			return;
		commands.BeginRenderPass(
			{
				.Name = "Smooth edges",
				.Target = target,
				.Color = LoadOperation::Discard,
				.Depth = LoadOperation::Keep,
			});
		commands.SetPipeline(*m_EdgePipelines[needsSrgb ? 1 : 0]);
		commands.SetBindGroup(BindGroup().SetTexture(0, m_Colors->GetColor(), Clamped));
		commands.SetUniforms(0, 1.0f / glm::vec2(size));
		commands.Draw(3);
		commands.EndRenderPass();
	}

	void ImageEffects::DrawBloom(CommandList& commands, const Ref<Texture>& scene)
	{
		constexpr size_t maxLevels = 6;
		constexpr uint32_t smallestSize = 4;
		glm::uvec2 size = glm::max(GetSize(*scene) / 2u, 1u);
		if (m_BloomLevels.empty() || GetSize(*m_BloomLevels.front()->GetColor()) != size)
		{
			m_BloomLevels.clear();
			do
			{
				m_BloomLevels.push_back(CreateColorTarget(TextureFormat::R11G11B10F, size, "Bloom"));
				size = glm::max(size / 2u, 1u);
			} while (m_BloomLevels.size() < maxLevels && std::min(size.x, size.y) >= smallestSize);
		}

		for (size_t i = 0; i < m_BloomLevels.size(); i++)
		{
			const Ref<Texture>& source = i == 0 ? scene : m_BloomLevels[i - 1]->GetColor();
			commands.BeginRenderPass(
				{ .Name = "Bloom", .Target = m_BloomLevels[i].get(), .Color = LoadOperation::Discard });
			commands.SetPipeline(*m_BloomDownPipelines[i == 0 ? 1 : 0]);
			commands.SetBindGroup(BindGroup().SetTexture(0, source, Clamped));
			commands.SetUniforms(0, 1.0f / glm::vec2(GetSize(*source)));
			commands.Draw(3);
			commands.EndRenderPass();
		}
		for (size_t i = m_BloomLevels.size() - 1; i > 0; i--)
		{
			const Ref<Texture>& source = m_BloomLevels[i]->GetColor();
			commands.BeginRenderPass(
				{ .Name = "Bloom", .Target = m_BloomLevels[i - 1].get(), .Color = LoadOperation::Keep });
			commands.SetPipeline(*m_BloomUpPipeline);
			commands.SetBindGroup(BindGroup().SetTexture(0, source, Clamped));
			commands.SetUniforms(0, BloomUniforms{ .PixelSize = 1.0f / glm::vec2(GetSize(*source)), .Part = 0.7f });
			commands.Draw(3);
			commands.EndRenderPass();
		}
	}

}

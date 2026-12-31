// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Font.h"

#include <glm/geometric.hpp>

namespace Engine
{

	namespace
	{

		struct RendererData
		{
				ShaderLibrary Shaders;
				Ref<Texture> White;
				Ref<Texture> SoftDot;
				Ref<Font> DefaultFont;
				Ref<Pipeline> CopyEncoded;
				Ref<Pipeline> CopyLinear;
		};

		Scope<RendererData> s_Data;

		Ref<Pipeline> CreateCopyPipeline(const std::vector<std::string>& defines)
		{
			PipelineDescription description;
			description.Shader = s_Data->Shaders.Load("engine/shaders/Copy.glsl", defines);
			description.DepthTest = false;
			description.DepthWrite = false;
			description.Name = "Copy";
			return Device::Get().CreatePipeline(description);
		}

	}

	void Renderer::Init()
	{
		ENGINE_CORE_ASSERT(!s_Data, "The renderer is already running.");
		s_Data = CreateScope<RendererData>();

		Image white(1, 1, 4);
		std::ranges::fill(white.GetPixels(), uint8_t(255));
		s_Data->White = Device::Get().CreateTexture(white, false, "White");
		s_Data->CopyEncoded = CreateCopyPipeline({});
		s_Data->CopyLinear = CreateCopyPipeline({ "FROM_LINEAR" });
	}

	void Renderer::Shutdown()
	{
		s_Data.reset();
	}

	ShaderLibrary& Renderer::GetShaders()
	{
		ENGINE_CORE_ASSERT(s_Data, "The renderer is not running.");
		return s_Data->Shaders;
	}

	const Ref<Texture>& Renderer::GetWhiteTexture()
	{
		return s_Data->White;
	}

	const Ref<Texture>& Renderer::GetSoftDot()
	{
		if (!s_Data->SoftDot)
		{
			constexpr uint32_t size = 64;
			Image image(size, size, 4);
			const std::span<uint8_t> pixels = image.GetPixels();
			std::ranges::fill(pixels, uint8_t(255));
			for (uint32_t i = 0; i < size * size; i++)
			{
				const glm::vec2 position = (glm::vec2(i % size, i / size) + 0.5f) * 2.0f / float(size) - 1.0f;
				const float light = std::max(1.0f - glm::dot(position, position), 0.0f);
				pixels[i * 4 + 3] = static_cast<uint8_t>(light * light * 255.0f + 0.5f);
			}
			s_Data->SoftDot = Device::Get().CreateTexture(image, false, "Soft dot");
		}
		return s_Data->SoftDot;
	}

	const Ref<Font>& Renderer::GetDefaultFont()
	{
		if (!s_Data->DefaultFont)
		{
			const std::filesystem::path path = FileSystem::GetAssetPath("engine/fonts/Roboto-Medium.ttf");
			s_Data->DefaultFont = Font::Load(path);
			if (!s_Data->DefaultFont)
				Log::Exit(std::format("The font '{}' is missing or damaged.", path.string()));
		}
		return s_Data->DefaultFont;
	}

	bool Renderer::NeedsSrgbValues(const Framebuffer* target)
	{
		return !target ||
			   (!target->GetDescription().Colors.empty() && target->GetColor()->GetFormat() == TextureFormat::RGBA8);
	}

	void Renderer::DrawToWindow(const Ref<const Texture>& image)
	{
		CommandList& commands = Device::Get().GetCommandList();
		commands.BeginRenderPass({ .Name = "Copy to window", .Color = LoadOperation::Discard });
		commands.SetPipeline(image->GetFormat() == TextureFormat::RGBA8 ? *s_Data->CopyEncoded : *s_Data->CopyLinear);
		commands.SetBindGroup(
			BindGroup().SetTexture(0, image, { .WrapU = Wrap::ClampToEdge, .WrapV = Wrap::ClampToEdge }));
		commands.Draw(3);
		commands.EndRenderPass();
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Environment.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Renderer.h"

#include <glm/glm.hpp>
#include <glm/gtc/packing.hpp>
#include <stb_image.h>

namespace Engine
{

	namespace
	{

		constexpr uint32_t SkySize = 512;
		constexpr uint32_t MaxBackgroundSize = 1024;
		constexpr uint32_t ReflectionSize = 256;
		constexpr uint32_t DiffuseSize = 16;

		// Must match SkyImage.glsl.
		struct SkyUniforms
		{
				glm::vec4 SunDirection;
				glm::vec4 GroundColor;
				float Haze;
				float Clouds;
				float Angle;
				uint32_t Face;
		};

		// Must match EnvironmentFilter.glsl.
		struct FilterUniforms
		{
				uint32_t Face;
				float Roughness;
				float SourceSize;
				float Padding = 0.0f;
		};

		Ref<Pipeline> CreateImagePipeline(const std::string& shader, const std::vector<std::string>& defines)
		{
			PipelineDescription description;
			description.Shader = Renderer::GetShaders().Load("engine/shaders/" + shader, defines);
			description.DepthTest = false;
			description.DepthWrite = false;
			description.Name = "Environment";
			return Device::Get().CreatePipeline(description);
		}

	}

	std::optional<SkyPhoto> SkyPhoto::Read(const std::filesystem::path& path)
	{
		const std::optional<std::vector<std::byte>> file = FileSystem::ReadBinary(path);
		if (!file)
			return std::nullopt;

		int width = 0;
		int height = 0;
		int channels = 0;
		const std::unique_ptr<float, decltype(&stbi_image_free)> pixels(
			stbi_loadf_from_memory(
				reinterpret_cast<const stbi_uc*>(file->data()), static_cast<int>(file->size()), &width, &height,
				&channels, 3),
			&stbi_image_free);
		if (!pixels)
		{
			ENGINE_CORE_ERROR("Could not read the image '{}': {}", path.string(), stbi_failure_reason());
			return std::nullopt;
		}

		// The sun in a photo can be brighter than the largest number of the format.
		constexpr float brightest = 60000.0f;
		SkyPhoto photo;
		photo.Name = path.filename().string();
		photo.Width = static_cast<uint32_t>(width);
		photo.Height = static_cast<uint32_t>(height);
		photo.Pixels.resize(size_t(photo.Width) * photo.Height);
		for (size_t i = 0; i < photo.Pixels.size(); i++)
		{
			const float* pixel = pixels.get() + i * 3;
			const glm::vec3 color = glm::min(glm::vec3(pixel[0], pixel[1], pixel[2]), brightest);
			photo.Pixels[i] = glm::packHalf4x16(glm::vec4(color, 1.0f));
		}
		return photo;
	}

	Environment::Environment()
		: m_TablePipeline(CreateImagePipeline("SunlightTable.glsl", {})),
		  m_SkyPipeline(CreateImagePipeline("SkyImage.glsl", {})),
		  m_ImagePipeline(CreateImagePipeline("SkyImage.glsl", { "FROM_IMAGE" })),
		  m_ReflectionPipeline(CreateImagePipeline("EnvironmentFilter.glsl", {})),
		  m_DiffusePipeline(CreateImagePipeline("EnvironmentFilter.glsl", { "DIFFUSE" }))
	{
	}

	Ref<Environment> Environment::Load(const std::filesystem::path& path, float angle)
	{
		const std::optional<SkyPhoto> photo = SkyPhoto::Read(path);
		return photo ? Create(*photo, angle) : nullptr;
	}

	Ref<Environment> Environment::Create(const SkyPhoto& photo, float angle)
	{
		const uint32_t largest = Device::Get().GetInfo().MaxTextureSize;
		if (photo.Width > largest || photo.Height > largest)
		{
			ENGINE_CORE_ERROR(
				"The image '{}' has {}x{} pixels, but the graphics card supports only {}.", photo.Name, photo.Width,
				photo.Height, largest);
			return nullptr;
		}
		const Ref<Texture> texture = Device::Get().CreateTexture(
			{
				.Format = TextureFormat::RGBA16F,
				.Width = photo.Width,
				.Height = photo.Height,
				.MipLevels = 0,
				.Name = photo.Name,
			});
		texture->Write(std::as_bytes(std::span(photo.Pixels)));
		texture->GenerateMipmaps();
		Ref<Environment> environment = CreateRef<Environment>();
		environment->SetImage(texture, angle);
		return environment;
	}

	void Environment::SetImage(Ref<const Texture> image, float angle)
	{
		ENGINE_CORE_ASSERT(image);
		m_Image = std::move(image);
		m_Angle = angle;
		m_IsChanged = true;
	}

	void Environment::SetSky(const glm::vec3& sunDirection, const SkySettings& settings)
	{
		const glm::vec3 direction = glm::normalize(sunDirection);
		m_IsChanged |= m_Image || direction != m_SunDirection || settings != m_Sky;
		m_Image = nullptr;
		m_SunDirection = direction;
		m_Sky = settings;
	}

	void Environment::Prepare(CommandList& commands)
	{
		if (!m_IsChanged)
			return;
		ENGINE_PROFILE_FUNCTION();
		m_IsChanged = false;
		CreateTargets();
		if (!m_Image)
			DrawSunlightTable(commands);
		DrawBackground(commands);
		m_Background->GenerateMipmaps();
		DrawReflections(commands);
		DrawDiffuseLight(commands);
	}

	Environment::CubeTarget Environment::CreateCubeTarget(
		uint32_t size, uint32_t drawnLevels, uint32_t mipLevels, const char* name)
	{
		CubeTarget target;
		TextureDescription description;
		description.Type = TextureType::TextureCube;
		description.Format = TextureFormat::RGBA16F;
		description.Width = size;
		description.Height = size;
		description.MipLevels = mipLevels;
		description.Name = name;
		target.Image = Device::Get().CreateTexture(description);
		for (uint32_t level = 0; level < drawnLevels; level++)
		{
			for (uint32_t face = 0; face < 6; face++)
				target.Sides.push_back(
					Device::Get().CreateFramebuffer({ .Colors = { { target.Image, level, face } }, .Name = name }));
		}
		return target;
	}

	void Environment::CreateTargets()
	{
		// A quarter of the width of a photo shows as much as one side of the cube.
		const uint32_t size =
			m_Image ? std::clamp(std::bit_floor(m_Image->GetWidth() / 4), 16u, MaxBackgroundSize) : SkySize;
		if (!m_Background || m_Background->GetWidth() != size)
		{
			CubeTarget target = CreateCubeTarget(size, 1, 0, "Environment");
			m_Background = std::move(target.Image);
			m_BackgroundSides = std::move(target.Sides);
		}
		if (!m_Reflections)
		{
			CubeTarget target =
				CreateCubeTarget(ReflectionSize, ReflectionLevels, ReflectionLevels, "Environment reflections");
			m_Reflections = std::move(target.Image);
			m_ReflectionSides = std::move(target.Sides);
			target = CreateCubeTarget(DiffuseSize, 1, 1, "Environment diffuse light");
			m_DiffuseLight = std::move(target.Image);
			m_DiffuseSides = std::move(target.Sides);
		}
	}

	void Environment::DrawSunlightTable(CommandList& commands)
	{
		if (!m_SunlightTable)
		{
			const Ref<Texture> image = Device::Get().CreateTexture(
				{ .Format = TextureFormat::RGBA16F, .Width = 256, .Height = 64, .Name = "Sunlight table" });
			m_SunlightTable = Device::Get().CreateFramebuffer({ .Colors = { { image } }, .Name = "Sunlight table" });
		}
		commands.BeginRenderPass(
			{ .Name = "Sky image", .Target = m_SunlightTable.get(), .Color = LoadOperation::Discard });
		commands.SetPipeline(*m_TablePipeline);
		commands.SetUniforms(0, m_Sky.Haze);
		commands.Draw(3);
		commands.EndRenderPass();
	}

	void Environment::DrawBackground(CommandList& commands)
	{
		BindGroup images;
		if (m_Image)
			images.SetTexture(0, m_Image, { .WrapV = Wrap::ClampToEdge });
		else
			images.SetTexture(
				0, m_SunlightTable->GetColor(), { .WrapU = Wrap::ClampToEdge, .WrapV = Wrap::ClampToEdge });

		for (uint32_t face = 0; face < 6; face++)
		{
			commands.BeginRenderPass(
				{ .Name = "Sky image", .Target = m_BackgroundSides[face].get(), .Color = LoadOperation::Discard });
			commands.SetPipeline(m_Image ? *m_ImagePipeline : *m_SkyPipeline);
			commands.SetBindGroup(images);
			commands.SetUniforms(
				0, SkyUniforms{
					   .SunDirection = glm::vec4(-m_SunDirection, 0.0f),
					   .GroundColor = glm::vec4(m_Sky.GroundColor, 0.0f),
					   .Haze = m_Sky.Haze,
					   .Clouds = m_Sky.Clouds,
					   .Angle = m_Angle,
					   .Face = face,
				   });
			commands.Draw(3);
			commands.EndRenderPass();
		}
	}

	void Environment::DrawReflections(CommandList& commands)
	{
		for (uint32_t i = 0; i < m_ReflectionSides.size(); i++)
		{
			commands.BeginRenderPass(
				{ .Name = "Sky reflections", .Target = m_ReflectionSides[i].get(), .Color = LoadOperation::Discard });
			commands.SetPipeline(*m_ReflectionPipeline);
			commands.SetBindGroup(BindGroup().SetTexture(0, m_Background));
			commands.SetUniforms(
				0, FilterUniforms{
					   .Face = i % 6,
					   .Roughness = static_cast<float>(i / 6) / (ReflectionLevels - 1),
					   .SourceSize = static_cast<float>(m_Background->GetWidth()),
				   });
			commands.Draw(3);
			commands.EndRenderPass();
		}
	}

	void Environment::DrawDiffuseLight(CommandList& commands)
	{
		for (uint32_t face = 0; face < 6; face++)
		{
			commands.BeginRenderPass(
				{ .Name = "Sky light", .Target = m_DiffuseSides[face].get(), .Color = LoadOperation::Discard });
			commands.SetPipeline(*m_DiffusePipeline);
			commands.SetBindGroup(BindGroup().SetTexture(0, m_Background));
			commands.SetUniforms(
				0, FilterUniforms{
					   .Face = face, .Roughness = 1.0f, .SourceSize = static_cast<float>(m_Background->GetWidth()) });
			commands.Draw(3);
			commands.EndRenderPass();
		}
	}

}

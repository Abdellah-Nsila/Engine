// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/RHI/Device.h"
#include "Engine/Core/Assert.h"

#include "Platform/OpenGL/OpenGLDevice.h"

namespace Engine
{

	Device* Device::s_Instance = nullptr;

	Scope<Device> Device::Create(Window& window)
	{
		// This is the one place that chooses a graphics API.
		return OpenGLDevice::Create(window);
	}

	Device& Device::Get()
	{
		ENGINE_CORE_ASSERT(s_Instance, "There is no graphics device yet.");
		return *s_Instance;
	}

	Device::Device()
	{
		ENGINE_CORE_ASSERT(!s_Instance, "Only one graphics device can exist at a time.");
		s_Instance = this;
	}

	Device::~Device()
	{
		s_Instance = nullptr;
	}

	Ref<Texture> Device::CreateTexture(const Image& image, bool isSrgb, std::string name)
	{
		// GPUs have no format with three 8-bit channels, and none for gray colors in sRGB. One and
		// two channels stay as they are if they contain data.
		const uint32_t channels = image.GetChannels();
		if (channels == 3 || (isSrgb && channels < 3))
		{
			Image expanded(image.GetWidth(), image.GetHeight(), 4);
			const std::span<const uint8_t> source = image.GetPixels();
			const std::span<uint8_t> target = expanded.GetPixels();
			for (size_t from = 0, to = 0; from < source.size(); from += channels, to += 4)
			{
				const bool isGray = channels < 3;
				target[to] = source[from];
				target[to + 1] = source[isGray ? from : from + 1];
				target[to + 2] = source[isGray ? from : from + 2];
				target[to + 3] = channels == 2 ? source[from + 1] : 255;
			}
			return CreateTexture(expanded, isSrgb, std::move(name));
		}

		TextureDescription description;
		description.Width = image.GetWidth();
		description.Height = image.GetHeight();
		description.MipLevels = 0;
		description.Name = std::move(name);
		switch (image.GetChannels())
		{
			case 1: description.Format = TextureFormat::R8; break;
			case 2: description.Format = TextureFormat::RG8; break;
			default: description.Format = isSrgb ? TextureFormat::SRGBA8 : TextureFormat::RGBA8; break;
		}

		Ref<Texture> texture = CreateTexture(description);
		texture->Write(std::as_bytes(image.GetPixels()));
		texture->GenerateMipmaps();
		return texture;
	}

}

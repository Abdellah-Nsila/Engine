// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestGraphics.h"

#include <doctest/doctest.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <numeric>

using namespace Engine;
using Tests::GraphicsFixture;

static std::vector<std::byte> CreateBytes(uint64_t size, uint8_t first)
{
	std::vector<std::byte> bytes(size);
	for (size_t i = 0; i < bytes.size(); i++)
		bytes[i] = static_cast<std::byte>(first + i * 7);
	return bytes;
}

TEST_CASE("Texture formats: sizes")
{
	CHECK(GetImageSize(TextureFormat::RGBA8, 3, 5) == 60);
	CHECK(GetImageSize(TextureFormat::RGBA16F, 2, 2) == 32);
	// Compressed images consist of blocks of 4x4 pixels.
	CHECK(GetImageSize(TextureFormat::BC1, 4, 4) == 8);
	CHECK(GetImageSize(TextureFormat::BC1, 5, 1) == 16);
	CHECK(GetImageSize(TextureFormat::BC7SRGB, 1, 1) == 16);

	CHECK(GetFullMipCount(1, 1) == 1);
	CHECK(GetFullMipCount(256, 16) == 9);
	CHECK(GetFullMipCount(300, 200) == 9);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Buffer: write and read")
{
	const std::array<int, 4> numbers = { 1, 2, 3, 4 };
	const Ref<Buffer> buffer = m_Device->CreateBuffer(
		{ .Size = sizeof(numbers), .Usage = BufferUsage::Storage, .IsDynamic = true },
		std::as_bytes(std::span(numbers)));
	const int nine = 9;
	buffer->Write(std::as_bytes(std::span(&nine, 1)), 2 * sizeof(int));

	std::array<int, 3> result = {};
	buffer->Read(std::as_writable_bytes(std::span(result)), sizeof(int));
	CHECK(result == std::array{ 2, 9, 4 });
	CHECK(HasUsage(BufferUsage::Vertex | BufferUsage::Index, BufferUsage::Index));
	CHECK_FALSE(HasUsage(BufferUsage::Vertex | BufferUsage::Index, BufferUsage::Storage));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Texture: every format keeps its data")
{
	for (const TextureFormat format :
		 { TextureFormat::R8, TextureFormat::RG8, TextureFormat::RGBA8, TextureFormat::SRGBA8, TextureFormat::R32F,
		   TextureFormat::RGBA32F, TextureFormat::R32UI })
	{
		CAPTURE(static_cast<int>(format));
		// An odd width finds mistakes in the alignment of rows.
		const Ref<Texture> texture = m_Device->CreateTexture({ .Format = format, .Width = 7, .Height = 3 });
		std::vector<std::byte> pixels(GetImageSize(format, 7, 3));
		if (format == TextureFormat::R32F || format == TextureFormat::RGBA32F)
		{
			std::vector<float> values(pixels.size() / sizeof(float));
			std::iota(values.begin(), values.end(), -5.5f);
			std::memcpy(pixels.data(), values.data(), pixels.size());
		}
		else
			pixels = CreateBytes(pixels.size(), 3);
		texture->Write(pixels);
		CHECK(texture->Read() == pixels);
	}
}

TEST_CASE_FIXTURE(GraphicsFixture, "Texture: mip levels, layers and cubes")
{
	const Ref<Texture> array = m_Device->CreateTexture(
		{ .Type = TextureType::Texture2DArray, .Width = 8, .Height = 4, .Layers = 3, .MipLevels = 0 });
	CHECK(array->GetDescription().MipLevels == 4);
	CHECK(array->GetLayerCount() == 3);
	CHECK(array->GetMemorySize() == (8 * 4 + 4 * 2 + 2 * 1 + 1) * 4 * 3);
	const std::vector<std::byte> small = CreateBytes(4 * 2 * 4, 50);
	array->Write(small, 1, 2);
	CHECK(array->Read(1, 2) == small);

	const Ref<Texture> cube = m_Device->CreateTexture({ .Type = TextureType::TextureCube, .Width = 4, .Height = 4 });
	CHECK(cube->GetLayerCount() == 6);
	for (uint32_t side = 0; side < 6; side++)
		cube->Write(CreateBytes(64, static_cast<uint8_t>(side * 30)), 0, side);
	CHECK(cube->Read(0, 4) == CreateBytes(64, 120));

	// A white and a black pixel become gray.
	const Ref<Texture> gray =
		m_Device->CreateTexture({ .Format = TextureFormat::R8, .Width = 2, .Height = 1, .MipLevels = 0 });
	gray->Write(std::array{ std::byte(0), std::byte(200) });
	gray->GenerateMipmaps();
	CHECK(std::to_integer<int>(gray->Read(1)[0]) == 100);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Texture: an image with three channels gets a fourth one")
{
	Image image(2, 1, 3);
	std::ranges::copy(std::array<uint8_t, 6>{ 1, 2, 3, 4, 5, 6 }, image.GetPixels().begin());
	const Ref<Texture> texture = m_Device->CreateTexture(image, true);
	CHECK(texture->GetFormat() == TextureFormat::SRGBA8);
	const Image result = ReadImage(*texture);
	CHECK(std::ranges::equal(result.GetPixels(), std::array<uint8_t, 8>{ 1, 2, 3, 255, 4, 5, 6, 255 }));
	// ImGui needs a version of the texture without the conversion from sRGB.
	CHECK(texture->GetNativeHandle() != 0);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Texture: gray images are gray, not red")
{
	Image gray(1, 1, 1);
	gray.GetPixel(0, 0)[0] = 90;
	CHECK(
		std::ranges::equal(
			ReadImage(*m_Device->CreateTexture(gray, true)).GetPixels(), std::array<uint8_t, 4>{ 90, 90, 90, 255 }));

	Image transparentGray(1, 1, 2);
	std::ranges::copy(std::array<uint8_t, 2>{ 90, 20 }, transparentGray.GetPixels().begin());
	CHECK(
		std::ranges::equal(
			ReadImage(*m_Device->CreateTexture(transparentGray, true)).GetPixels(),
			std::array<uint8_t, 4>{ 90, 90, 90, 20 }));

	// Data, such as roughness, keeps its single channel.
	CHECK(m_Device->CreateTexture(gray, false)->GetFormat() == TextureFormat::R8);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Sampler: equal descriptions share one object")
{
	const Sampler& smooth = m_Device->GetSampler({});
	const Sampler& sharp = m_Device->GetSampler({ .Magnify = Filter::Nearest });
	CHECK(&smooth != &sharp);
	for (int i = 1; i < 20; i++)
		(void)m_Device->GetSampler({ .Anisotropy = static_cast<float>(i % 8 + 1) });
	CHECK(&m_Device->GetSampler({}) == &smooth);
	CHECK(&m_Device->GetSampler({ .Magnify = Filter::Nearest }) == &sharp);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Framebuffer: refuses images of different kinds")
{
	const auto createTexture = [this](TextureFormat format, uint32_t samples)
	{ return m_Device->CreateTexture({ .Format = format, .Width = 8, .Height = 8, .Samples = samples }); };
	CHECK(m_Device->CreateFramebuffer({}) == nullptr);
	CHECK(
		m_Device->CreateFramebuffer(
			{ .Colors = { { createTexture(TextureFormat::RGBA8, 1) } },
			  .Depth = { createTexture(TextureFormat::Depth32F, 4) } }) == nullptr);

	// OpenGL itself accepts different sizes.
	const Ref<Texture> larger = m_Device->CreateTexture({ .Width = 16, .Height = 8, .MipLevels = 2 });
	CHECK(
		m_Device->CreateFramebuffer(
			{ .Colors = { { larger } }, .Depth = { createTexture(TextureFormat::Depth32F, 1) } }) == nullptr);

	const Ref<Framebuffer> shadow =
		m_Device->CreateFramebuffer({ .Depth = { createTexture(TextureFormat::Depth32F, 1) } });
	REQUIRE(shadow);
	CHECK(shadow->GetWidth() == 8);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Pipeline: too many vertex buffers are an error, not a crash")
{
	PipelineDescription description;
	description.Shader = CompileShader(Tests::FullscreenVertex, "void main() {}");
	for (uint32_t i = 0; i < Pipeline::MaxVertexBuffers + 1; i++)
		description.VertexBuffers.push_back({ { VertexFormat::Float }, i });
	CHECK(m_Device->CreatePipeline(description)->GetDescription().VertexBuffers.size() == Pipeline::MaxVertexBuffers);
}

TEST_CASE_FIXTURE(GraphicsFixture, "Framebuffer: can draw into one side and mip level of a cube")
{
	const Ref<Texture> cube =
		m_Device->CreateTexture({ .Type = TextureType::TextureCube, .Width = 8, .Height = 8, .MipLevels = 0 });
	const Ref<Framebuffer> target = m_Device->CreateFramebuffer({ .Colors = { { cube, 1, 3 } } });
	REQUIRE(target);
	CHECK(target->GetWidth() == 4);
	m_Device->BeginFrame();
	m_Commands.BeginRenderPass({ .Target = target.get(), .ClearColor = { 1.0f, 1.0f, 1.0f, 1.0f } });
	m_Commands.EndRenderPass();
	m_Device->EndFrame();
	CHECK(std::ranges::all_of(cube->Read(1, 3), [](std::byte value) { return value == std::byte(255); }));
}

TEST_CASE("Device: counts memory, and resources may outlive it")
{
	Ref<Texture> texture;
	{
		GraphicsFixture fixture;
		Device& device = Device::Get();
		device.BeginFrame();
		device.EndFrame();
		const uint64_t before = device.GetMemoryUsage();
		texture = device.CreateTexture({ .Width = 256, .Height = 256 });
		Ref<Buffer> buffer = device.CreateBuffer({ .Size = 1000 });
		device.BeginFrame();
		device.EndFrame();
		CHECK(device.GetMemoryUsage() - before == 256 * 256 * 4 + 1000);
		buffer.reset();
		device.BeginFrame();
		device.EndFrame();
		CHECK(device.GetMemoryUsage() - before == 256 * 256 * 4);
	}
	// The log shows an error, but nothing crashes.
	texture.reset();
}

TEST_CASE_FIXTURE(GraphicsFixture, "Device: errors of the driver are counted")
{
	const Ref<Texture> texture = m_Device->CreateTexture({ .Width = 4, .Height = 4 });
	// There is no mip level 9. This call has no assert, because only tests and tools use it.
	(void)texture->Read(9);
	CHECK(m_Device->GetErrorCount() > 0);
	m_ExpectedErrors = m_Device->GetErrorCount();
}

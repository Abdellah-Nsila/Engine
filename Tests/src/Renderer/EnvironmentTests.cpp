// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestFiles.h"
#include "TestGraphics.h"

#include "Engine/Renderer/Environment.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/packing.hpp>

#include <cstring>
#include <fstream>
#include <functional>

using namespace Engine;
using Tests::GraphicsFixture;

namespace
{

	// The directions of the six sides, in the order of the layers
	constexpr std::array<glm::vec3, 6> Sides = {
		{ { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } }
	};

	class EnvironmentFixture : public GraphicsFixture
	{
		protected:
			// An image of all directions. The function returns the light from a direction.
			Ref<Texture> CreatePanorama(const std::function<glm::vec3(const glm::vec3&)>& getLight)
			{
				constexpr uint32_t width = 256;
				constexpr uint32_t height = 128;
				std::vector<uint64_t> pixels;
				for (uint32_t y = 0; y < height; y++)
				{
					for (uint32_t x = 0; x < width; x++)
					{
						// The center of the image is -Z, and +X is to the right of it.
						const float yaw = ((float(x) + 0.5f) / width - 0.5f) * glm::two_pi<float>();
						const float pitch = (0.5f - (float(y) + 0.5f) / height) * glm::pi<float>();
						const glm::vec3 direction = { std::sin(yaw) * std::cos(pitch), std::sin(pitch),
													  -std::cos(yaw) * std::cos(pitch) };
						pixels.push_back(glm::packHalf4x16(glm::vec4(getLight(direction), 1.0f)));
					}
				}
				const Ref<Texture> texture = m_Device->CreateTexture(
					{ .Format = TextureFormat::RGBA16F, .Width = width, .Height = height, .MipLevels = 0 });
				texture->Write(std::as_bytes(std::span(pixels)));
				texture->GenerateMipmaps();
				return texture;
			}

			uint32_t Prepare(Environment& environment)
			{
				m_Device->BeginFrame();
				environment.Prepare(m_Commands);
				m_Device->EndFrame();
				return m_Device->GetStatistics().RenderPasses;
			}

			// The average of the four pixels around a position. The center is (0.5, 0.5).
			static glm::vec3 Read(const Texture& cube, uint32_t side, uint32_t level = 0, glm::vec2 uv = { 0.5f, 0.5f })
			{
				const std::vector<std::byte> bytes = cube.Read(level, side);
				const uint32_t size = std::max(cube.GetWidth() >> level, 1u);
				glm::vec3 sum(0.0f);
				for (const glm::vec2 offset :
					 { glm::vec2(-0.5f, -0.5f), { 0.5f, -0.5f }, { -0.5f, 0.5f }, { 0.5f, 0.5f } })
				{
					const glm::uvec2 place = glm::clamp(uv * float(size) + offset, 0.0f, float(size) - 0.5f);
					uint64_t pixel = 0;
					std::memcpy(&pixel, bytes.data() + (size_t(place.y) * size + place.x) * 8, 8);
					sum += glm::vec3(glm::unpackHalf4x16(pixel));
				}
				return sum / 4.0f;
			}
	};

	bool IsNear(const glm::vec3& a, const glm::vec3& b, float tolerance)
	{
		return glm::all(glm::lessThanEqual(glm::abs(a - b), glm::vec3(tolerance)));
	}

}

TEST_CASE_FIXTURE(EnvironmentFixture, "Environment: the same light from all sides stays the same")
{
	const glm::vec3 light = { 0.25f, 1.0f, 4.0f };
	Environment environment;
	environment.SetImage(CreatePanorama([&](const glm::vec3&) { return light; }));
	CHECK_FALSE(environment.IsSky());
	CHECK(Prepare(environment) > 0);
	for (uint32_t side = 0; side < 6; side++)
	{
		CHECK(IsNear(Read(*environment.GetBackground(), side), light, 0.01f));
		CHECK(IsNear(Read(*environment.GetDiffuseLight(), side) / light, glm::vec3(1.0f), 0.01f));
		for (uint32_t level = 0; level < Environment::ReflectionLevels; level++)
			CHECK(IsNear(Read(*environment.GetReflections(), side, level) / light, glm::vec3(1.0f), 0.01f));
	}
	// Nothing changed, so nothing is drawn again.
	CHECK(Prepare(environment) == 0);
}

TEST_CASE_FIXTURE(EnvironmentFixture, "Environment: directions of a photo are correct")
{
	const auto getLight = [](const glm::vec3& direction) { return direction * 0.5f + 0.5f; };
	Environment environment;
	environment.SetImage(CreatePanorama(getLight));
	(void)Prepare(environment);
	for (uint32_t side = 0; side < 6; side++)
	{
		CHECK(IsNear(Read(*environment.GetBackground(), side), getLight(Sides[side]), 0.03f));
		CHECK(IsNear(Read(*environment.GetReflections(), side), getLight(Sides[side]), 0.03f));
		// Rough surfaces see a mix, but most of it from the front.
		const glm::vec3 rough = Read(*environment.GetReflections(), side, Environment::ReflectionLevels - 1);
		const glm::vec3 diffuse = Read(*environment.GetDiffuseLight(), side);
		for (const glm::vec3& mix : { rough, diffuse })
		{
			const glm::vec3 direction = mix * 2.0f - 1.0f;
			CHECK(glm::dot(direction, Sides[side]) > 0.3f);
			CHECK(glm::dot(direction, Sides[side]) < 0.9f);
			CHECK(glm::length(direction - Sides[side] * glm::dot(direction, Sides[side])) < 0.05f);
		}
		// For this light the result is known: two thirds of the difference are left.
		CHECK(IsNear(diffuse, Sides[side] / 3.0f + 0.5f, 0.02f));
	}
	// The upper left corner of the -Z side. Cubes store their sides as seen from outside, so +X
	// is on the left there.
	const glm::vec3 corner = Read(*environment.GetBackground(), 5, 0, { 0.01f, 0.01f });
	CHECK(IsNear(corner, getLight(glm::normalize(glm::vec3(1.0f, 1.0f, -1.0f))), 0.03f));

	// A quarter turn
	environment.SetImage(CreatePanorama(getLight), glm::half_pi<float>());
	(void)Prepare(environment);
	const glm::vec3 turned = Read(*environment.GetBackground(), 5) * 2.0f - 1.0f;
	CHECK(IsNear(turned, { 1.0f, 0.0f, 0.0f }, 0.05f));
}

TEST_CASE_FIXTURE(EnvironmentFixture, "Environment: uses every pixel of a photo")
{
	// The columns are dark and bright in turn. This photo has 2.5 pixels for each one of the cube.
	constexpr uint32_t width = 248;
	constexpr uint32_t height = 124;
	std::vector<uint64_t> pixels(size_t(width) * height);
	for (size_t i = 0; i < pixels.size(); i++)
		pixels[i] = glm::packHalf4x16(glm::vec4(i % 2 == 0 ? 0.0f : 2.0f));
	const Ref<Texture> photo =
		m_Device->CreateTexture({ .Format = TextureFormat::RGBA16F, .Width = width, .Height = height, .MipLevels = 0 });
	photo->Write(std::as_bytes(std::span(pixels)));
	photo->GenerateMipmaps();

	Environment environment;
	environment.SetImage(photo);
	(void)Prepare(environment);
	for (float x = 0.35f; x < 0.65f; x += 0.03f)
		CHECK(IsNear(Read(*environment.GetBackground(), 5, 0, { x, 0.5f }), glm::vec3(1.0f), 0.1f));
}

TEST_CASE_FIXTURE(EnvironmentFixture, "Environment: the sky is blue at noon and red in the evening")
{
	Environment environment;
	CHECK(environment.IsSky());
	environment.SetSky({ -0.5f, -1.0f, 0.0f }, {});
	(void)Prepare(environment);
	const glm::vec3 zenith = Read(*environment.GetBackground(), 2);
	CHECK(zenith.b > zenith.g * 1.5f);
	CHECK(zenith.g > zenith.r * 1.2f);
	// The sky is much weaker than a white surface in the sun, but not dark.
	const glm::vec3 fromAbove = Read(*environment.GetDiffuseLight(), 2);
	CHECK(fromAbove.g > 0.05f);
	CHECK(fromAbove.g < 0.3f);
	// Close to the horizon it is brighter and less blue.
	const glm::vec3 horizon = Read(*environment.GetBackground(), 5, 0, { 0.5f, 0.48f });
	CHECK(horizon.g > zenith.g * 2.0f);
	CHECK(horizon.b / horizon.r < zenith.b / zenith.r * 0.6f);

	// The sun stands low in the direction of +X.
	environment.SetSky({ -1.0f, -0.03f, 0.0f }, {});
	CHECK(Prepare(environment) > 0);
	const glm::vec3 sunset = Read(*environment.GetBackground(), 0, 0, { 0.5f, 0.48f });
	const glm::vec3 opposite = Read(*environment.GetBackground(), 1, 0, { 0.5f, 0.48f });
	CHECK(sunset.r > sunset.b * 2.0f);
	CHECK(sunset.r > opposite.r);

	// The same settings again
	environment.SetSky({ -2.0f, -0.06f, 0.0f }, {});
	CHECK(Prepare(environment) == 0);
	environment.SetSky({ -1.0f, -0.03f, 0.0f }, { .Clouds = 0.5f });
	CHECK(Prepare(environment) > 0);

	// After midnight there is no light.
	environment.SetSky({ 0.0f, 1.0f, 0.0f }, {});
	(void)Prepare(environment);
	CHECK(IsNear(Read(*environment.GetBackground(), 2), glm::vec3(0.0f), 0.001f));
}

TEST_CASE_FIXTURE(EnvironmentFixture, "Environment: reads HDR files")
{
	// Four equal pixels with 8 bits for each color and a common exponent
	const TemporaryFolder folder("environment");
	const std::string header = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 4\n";
	const std::array<char, 4> pixel = { char(128), char(64), char(32), char(128 + 3) };
	{
		std::ofstream file(folder / "Test.hdr", std::ios::binary);
		file << header;
		for (int i = 0; i < 4; i++)
			file.write(pixel.data(), pixel.size());
	}
	const Ref<Environment> environment = Environment::Load(folder / "Test.hdr");
	REQUIRE(environment);
	(void)Prepare(*environment);
	CHECK(IsNear(Read(*environment->GetBackground(), 5), { 4.0f, 2.0f, 1.0f }, 0.05f));

	CHECK(Environment::Load(folder / "Missing.hdr") == nullptr);
	{
		std::ofstream file(folder / "Damaged.hdr", std::ios::binary);
		file << "This is not an image.";
	}
	CHECK(Environment::Load(folder / "Damaged.hdr") == nullptr);
}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Demos/Lighting.h"
#include "Demos/Materials.h"
#include "TestGraphics.h"

#include "Engine/Renderer/Color.h"
#include "Engine/Renderer/MeshShapes.h"
#include "Engine/Renderer/Renderer3D.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/packing.hpp>

#include <functional>

using namespace Engine;
using Tests::GraphicsFixture;
using Tests::MatchesReference;

namespace
{

	// Draws without a sky, tone mapping and effects, so the light of a pixel can be calculated
	// by hand. The camera looks down at the center of the world from a height of 5 meters.
	class SceneFixture : public GraphicsFixture
	{
		protected:
			SceneFixture()
			{
				m_Renderer.Settings.HasBloom = false;
				m_Renderer.Settings.HasSmoothEdges = false;
				m_View.ToneMapping = ToneMapping::None;
				m_View.SkyBrightness = 0.0f;
				m_View.Sun = { .Direction = { 0.0f, -1.0f, 0.0f }, .Intensity = 1.0f };
				m_Camera.Position = { 0.0f, 5.0f, 0.0f };
				m_Camera.LookAt({ 0.0f, 0.0f, 0.0f });
			}

			void Draw(const std::function<void()>& drawScene, TextureFormat format = TextureFormat::RGBA8)
			{
				const Ref<Framebuffer> target = CreateTarget(format);
				m_View.Target = target.get();
				m_Device->BeginFrame();
				m_Renderer.Begin(m_Camera, m_View);
				drawScene();
				m_Renderer.End();
				m_Device->EndFrame();
				m_Image = ReadImage(*target->GetColor());
			}

			// The linear color at a pixel, by default in the center.
			glm::vec3 GetLight(uint32_t x = Width / 2, uint32_t y = Height / 2) const
			{
				const std::span<const uint8_t> pixel = m_Image.GetPixel(x, y);
				return Color::SrgbToLinear(glm::vec3(pixel[0], pixel[1], pixel[2]) / 255.0f);
			}

			// The linear color where a point of the world is visible.
			glm::vec3 GetLightAt(const glm::vec3& position) const
			{
				const std::optional<glm::vec2> pixel = m_Camera.WorldToScreen(position, { Width, Height });
				REQUIRE(pixel);
				return GetLight(static_cast<uint32_t>(pixel->x), static_cast<uint32_t>(pixel->y));
			}

			Ref<Material> CreateMaterial(const glm::vec3& color)
			{
				return CreateRef<Material>(Material{ .BaseColor = glm::vec4(color, 1.0f), .Roughness = 1.0f });
			}

			Ref<Texture> CreatePixel(const glm::vec4& color)
			{
				Image image(1, 1, 4);
				for (int i = 0; i < 4; i++)
					image.GetPixels()[size_t(i)] = static_cast<uint8_t>(color[i] * 255.0f + 0.5f);
				return m_Device->CreateTexture(image, false);
			}

			Renderer3D m_Renderer;
			View3D m_View;
			Camera m_Camera;
			Image m_Image;
			Ref<Mesh> m_Plane = CreateRef<Mesh>(CreatePlane({ 20.0f, 20.0f }));
			Ref<Mesh> m_Box = CreateRef<Mesh>(CreateBox());
			Ref<Mesh> m_Sphere = CreateRef<Mesh>(CreateSphere(1.0f, 48));
			glm::mat4 m_Identity = glm::mat4(1.0f);
	};

	bool IsNear(const glm::vec3& a, const glm::vec3& b, float tolerance = 0.02f)
	{
		const bool isNear = glm::all(glm::lessThanEqual(glm::abs(a - b), glm::vec3(tolerance)));
		if (!isNear)
		{
			const std::string message =
				std::format("({:.3f} {:.3f} {:.3f}) is not ({:.3f} {:.3f} {:.3f})", a.r, a.g, a.b, b.r, b.g, b.b);
			MESSAGE(message);
		}
		return isNear;
	}

}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: the sun has the documented strength")
{
	const glm::vec3 color = { 0.2f, 0.5f, 0.8f };
	const Ref<Material> material = CreateMaterial(color);
	const auto draw = [&] { Draw([&] { m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = material }); }); };
	draw();
	CHECK(IsNear(GetLight(), color));

	m_View.Sun.Intensity = 0.5f;
	draw();
	CHECK(IsNear(GetLight(), color * 0.5f));

	// At 60 degrees half of the light arrives.
	m_View.Sun = { .Direction = { std::sqrt(3.0f), -1.0f, 0.0f }, .Intensity = 1.0f };
	draw();
	CHECK(IsNear(GetLight(), color * 0.5f));

	m_View.Exposure = 0.5f;
	draw();
	CHECK(IsNear(GetLight(), color * 0.25f));
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: lamps and spotlights have the documented strength")
{
	m_View.Sun.Intensity = 0.0f;
	const Ref<Material> gray = CreateMaterial(glm::vec3(0.5f));
	const auto draw = [&](const auto& light)
	{
		Draw(
			[&]
			{
				m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = gray });
				m_Renderer.AddLight(light);
			});
	};
	draw(PointLight{ .Position = { 0.0f, 1.0f, 0.0f }, .Intensity = 1.0f });
	CHECK(IsNear(GetLight(), glm::vec3(0.5f)));
	draw(PointLight{ .Position = { 0.0f, 2.0f, 0.0f }, .Color = { 1.0f, 0.5f, 0.0f }, .Intensity = 1.0f });
	CHECK(IsNear(GetLight(), glm::vec3(0.125f, 0.0625f, 0.0f)));
	draw(PointLight{ .Position = { 0.0f, 2.0f, 0.0f }, .Intensity = 100.0f, .Range = 1.9f });
	CHECK(IsNear(GetLight(), glm::vec3(0.0f)));

	const SpotLight spot = { .Position = { 0.0f, 2.0f, 0.0f }, .Intensity = 4.0f, .Range = 50.0f };
	draw(spot);
	CHECK(IsNear(GetLight(), glm::vec3(0.5f)));
	CHECK(IsNear(GetLightAt({ 1.4f, 0.0f, 0.0f }), glm::vec3(0.0f))); // 35 degrees
	CHECK(GetLightAt({ 0.6f, 0.0f, 0.0f }).r > 0.35f); // 17 degrees
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: surfaces reflect exactly the light that arrives")
{
	// In surroundings with the same light everywhere, a perfectly white object is invisible.
	const std::vector<uint64_t> pixels(64 * 32, glm::packHalf4x16(glm::vec4(1.0f)));
	const Ref<Texture> image = m_Device->CreateTexture({ .Format = TextureFormat::RGBA16F, .Width = 64, .Height = 32 });
	image->Write(std::as_bytes(std::span(pixels)));
	m_View.Environment = CreateRef<Environment>();
	m_View.Environment->SetImage(image);
	m_View.SkyBrightness = 0.5f;
	m_View.Sun.Intensity = 0.0f;
	for (const float metallic : { 0.0f, 1.0f })
	{
		for (const float roughness : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
		{
			CAPTURE(metallic);
			CAPTURE(roughness);
			const Ref<Material> white = CreateRef<Material>(Material{ .Metallic = metallic, .Roughness = roughness });
			Draw([&] { m_Renderer.DrawMesh(m_Sphere, m_Identity, { .Material = white }); });
			CHECK(IsNear(GetLight(2, 2), glm::vec3(0.5f)));
			for (const float x : { 0.0f, 0.5f, 0.9f })
				CHECK(IsNear(GetLightAt({ x, std::sqrt(1.0f - x * x), 0.0f }), glm::vec3(0.5f), 0.04f));
		}
	}
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: things throw shadows")
{
	m_View.Sun.Direction = { 1.0f, -1.0f, 0.0f };
	const Ref<Material> white = CreateMaterial(glm::vec3(1.0f));
	// The box is at a height of 20 meters, above the camera. Its shadow is 20 meters away from it.
	const glm::mat4 box = glm::translate(m_Identity, { -21.0f, 20.0f, 0.0f });
	bool castsShadow = true;
	const auto draw = [&]
	{
		Draw(
			[&]
			{
				m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = white });
				m_Renderer.DrawMesh(m_Box, box, { .Material = white, .CastsShadow = castsShadow });
			});
	};
	const glm::vec3 inShadow = { -1.0f, 0.0f, 0.0f };
	const float lit = std::sqrt(0.5f);
	for (const uint32_t softness : { 1u, 2u, 3u })
	{
		for (const uint32_t cascades : { 1u, 4u })
		{
			m_Renderer.Settings.ShadowSoftness = softness;
			m_Renderer.Settings.ShadowCascades = cascades;
			draw();
			CHECK(IsNear(GetLightAt(inShadow), glm::vec3(0.0f)));
			for (const float offset : { -2.0f, 2.0f })
			{
				CHECK(IsNear(GetLightAt(inShadow + glm::vec3(offset, 0.0f, 0.0f)), glm::vec3(lit)));
				CHECK(IsNear(GetLightAt(inShadow + glm::vec3(0.0f, 0.0f, offset)), glm::vec3(lit)));
			}
		}
	}
	castsShadow = false;
	draw();
	CHECK(IsNear(GetLightAt(inShadow), glm::vec3(lit)));
	castsShadow = true;
	m_Renderer.Settings.ShadowCascades = 0;
	draw();
	CHECK(IsNear(GetLightAt(inShadow), glm::vec3(lit)));
	// Turning it on again works too.
	m_Renderer.Settings.ShadowCascades = 2;
	draw();
	CHECK(IsNear(GetLightAt(inShadow), glm::vec3(0.0f)));
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: lit surfaces have no shadow on themselves")
{
	const Ref<Material> white = CreateMaterial(glm::vec3(1.0f));
	for (const float angle : { 5.0f, 20.0f, 45.0f, 80.0f })
	{
		const float radians = glm::radians(angle);
		m_View.Sun.Direction = { std::cos(radians), -std::sin(radians), 0.3f * std::cos(radians) };
		const float expected = -glm::normalize(m_View.Sun.Direction).y;
		Draw([&] { m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = white }); });
		int wrong = 0;
		for (uint32_t y = 0; y < Height; y += 3)
		{
			for (uint32_t x = 0; x < Width; x += 3)
				wrong += std::abs(GetLight(x, y).g - expected) > 0.04f ? 1 : 0;
		}
		CAPTURE(angle);
		CHECK(wrong == 0);
	}
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: far away from the center of the world nothing changes")
{
	const Ref<Material> material = CreateMaterial({ 0.7f, 0.4f, 0.2f });
	m_View.Sun.Direction = { 0.4f, -1.0f, 0.2f };
	m_Camera.Position = { 2.0f, 4.0f, 5.0f };
	m_Camera.LookAt({ 0.0f, 0.0f, 0.0f });
	const auto draw = [&](const glm::vec3& offset)
	{
		Camera camera = m_Camera;
		m_Camera.Position += offset;
		Draw(
			[&]
			{
				const glm::mat4 transform = glm::translate(m_Identity, offset);
				m_Renderer.DrawMesh(m_Plane, transform, { .Material = material });
				m_Renderer.DrawMesh(m_Box, glm::translate(transform, { 0.0f, 0.5f, 0.0f }), { .Material = material });
			});
		m_Camera = camera;
		return m_Image;
	};
	const Image near = draw(glm::vec3(0.0f));
	// These positions have no rounding error.
	const Image far = draw({ 65536.0f, 0.0f, -65536.0f });
	CHECK(Tests::CompareImages(near, far).IsSame());
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: equal meshes share a draw call and hidden ones cost nothing")
{
	m_Renderer.Settings.ShadowCascades = 0;
	const std::array materials = { CreateMaterial(glm::vec3(1.0f)), CreateMaterial(glm::vec3(0.5f)) };
	Draw(
		[&]
		{
			for (int i = 0; i < 100; i++)
			{
				const glm::vec3 position = { float(i % 10) * 0.2f - 1.0f, 0.0f, float(i / 10) * 0.2f - 1.0f };
				m_Renderer.DrawMesh(
					i % 3 ? m_Box : m_Sphere, glm::translate(m_Identity, position),
					{ .Material = materials[size_t(i % 2)] });
			}
			for (int i = 0; i < 20; i++)
				m_Renderer.DrawMesh(m_Box, glm::translate(m_Identity, { 0.0f, 20.0f + float(i), 0.0f }));
		});
	CHECK(m_Renderer.GetStatistics().MeshParts == 120);
	CHECK(m_Renderer.GetStatistics().VisibleParts == 100);
	CHECK(m_Renderer.GetStatistics().DrawCalls == 4);

	Draw([] {});
	CHECK(m_Renderer.GetStatistics().MeshParts == 0);
	CHECK(m_Renderer.GetStatistics().DrawCalls == 0);
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: chooses the material of each part")
{
	MeshData data = CreatePlane({ 1.0f, 4.0f });
	const MeshData other = data;
	data.Append(other, glm::translate(m_Identity, { 1.0f, 0.0f, 0.0f }), 1);
	const Ref<Mesh> mesh = CreateRef<Mesh>(data);
	const glm::vec3 red = { 1.0f, 0.0f, 0.0f };
	const glm::vec3 green = { 0.0f, 1.0f, 0.0f };
	const glm::vec3 blue = { 0.0f, 0.0f, 1.0f };
	const auto createUnlit = [](const glm::vec3& color)
	{ return CreateRef<Material>(Material{ .BaseColor = glm::vec4(color, 1.0f), .IsUnlit = true }); };
	mesh->Materials = { createUnlit(red), createUnlit(green) };
	const auto check = [&](const MeshDrawOptions& options, const glm::vec3& first, const glm::vec3& second)
	{
		Draw([&] { m_Renderer.DrawMesh(mesh, m_Identity, options); });
		CHECK(IsNear(GetLightAt({ 0.0f, 0.0f, 0.0f }), first));
		CHECK(IsNear(GetLightAt({ 1.0f, 0.0f, 0.0f }), second));
	};
	check({}, red, green);
	check({ .Material = createUnlit(blue) }, blue, blue);
	const std::array<Ref<const Material>, 2> replaced = { nullptr, createUnlit(blue) };
	check({ .Materials = replaced }, red, blue);
	check({ .Color = { 0.5f, 0.25f, 1.0f, 1.0f } }, red * 0.5f, green * 0.25f);
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: transparent things mix from far to near")
{
	const auto createGlass = [](const glm::vec3& color)
	{
		return CreateRef<Material>(
			Material{ .BaseColor = glm::vec4(color, 0.5f), .Alpha = AlphaMode::Blend, .IsUnlit = true });
	};
	const Ref<Material> red = createGlass({ 1.0f, 0.0f, 0.0f });
	const Ref<Material> blue = createGlass({ 0.0f, 0.0f, 1.0f });
	const Ref<Material> white = CreateRef<Material>(Material{ .IsUnlit = true });
	for (const bool redFirst : { true, false })
	{
		Draw(
			[&]
			{
				const glm::mat4 top = glm::translate(m_Identity, { 0.0f, 2.0f, 0.0f });
				const glm::mat4 middle = glm::translate(m_Identity, { 0.0f, 1.0f, 0.0f });
				if (redFirst)
					m_Renderer.DrawMesh(m_Plane, top, { .Material = red });
				m_Renderer.DrawMesh(m_Plane, middle, { .Material = blue });
				m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = white });
				if (!redFirst)
					m_Renderer.DrawMesh(m_Plane, top, { .Material = red });
			});
		CHECK(IsNear(GetLight(), { 0.75f, 0.25f, 0.5f }));
	}
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: opaque materials ignore alpha")
{
	Material material = *CreateMaterial({ 1.0f, 0.5f, 0.25f });
	material.BaseColor.a = 0.5f;
	material.BaseColorImage = CreatePixel({ 1.0f, 1.0f, 1.0f, 0.0f });
	for (const bool isUnlit : { false, true })
	{
		material.IsUnlit = isUnlit;
		const MeshDrawOptions options = { .Material = CreateRef<Material>(material),
										  .Color = { 1.0f, 1.0f, 1.0f, 0.5f } };
		Draw([&] { m_Renderer.DrawMesh(m_Plane, m_Identity, options); });
		CHECK(IsNear(GetLight(), { 1.0f, 0.5f, 0.25f }));
	}
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: alpha masks cut holes, also into shadows")
{
	// The left half of the image is a hole.
	Image image(2, 1, 4);
	std::ranges::fill(image.GetPixels(), uint8_t(255));
	image.GetPixel(0, 0)[3] = 0;
	const Ref<Material> mask = CreateRef<Material>(Material{
		.BaseColor = { 1.0f, 0.0f, 0.0f, 1.0f },
		.BaseColorImage = m_Device->CreateTexture(image, true),
		.Roughness = 1.0f,
		.Alpha = AlphaMode::Mask,
	});
	const Ref<Material> white = CreateMaterial(glm::vec3(1.0f));
	const Ref<Mesh> small = CreateRef<Mesh>(CreatePlane({ 2.0f, 2.0f }));
	Draw(
		[&]
		{
			m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = white });
			m_Renderer.DrawMesh(small, glm::translate(m_Identity, { 0.0f, 0.5f, 0.0f }), { .Material = mask });
		});
	CHECK(IsNear(GetLightAt({ -0.7f, 0.0f, 0.0f }), glm::vec3(1.0f)));
	CHECK(IsNear(GetLightAt({ 0.7f, 0.5f, 0.0f }), { 1.0f, 0.0f, 0.0f }));

	m_View.Sun.Direction = { 0.0f, -1.0f, 1.0f };
	Draw(
		[&]
		{
			m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = white });
			m_Renderer.DrawMesh(small, glm::translate(m_Identity, { 0.0f, 2.5f, -1.5f }), { .Material = mask });
		});
	CHECK(IsNear(GetLightAt({ -0.6f, 0.0f, 1.0f }), glm::vec3(std::sqrt(0.5f))));
	CHECK(IsNear(GetLightAt({ 0.6f, 0.0f, 1.0f }), glm::vec3(0.0f)));
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: light is correct on turned, mirrored and stretched objects")
{
	m_Renderer.Settings.ShadowCascades = 0;
	const Ref<Material> white = CreateMaterial(glm::vec3(1.0f));
	const auto draw = [&](const glm::mat4& transform)
	{
		Draw([&] { m_Renderer.DrawMesh(m_Plane, transform, { .Material = white }); });
		return GetLight();
	};
	CHECK(IsNear(draw(glm::scale(m_Identity, { -1.0f, 1.0f, 1.0f })), glm::vec3(1.0f)));

	const glm::mat4 slope = glm::rotate(m_Identity, glm::radians(45.0f), { 1.0f, 0.0f, 0.0f });
	CHECK(IsNear(draw(slope), glm::vec3(std::sqrt(0.5f))));
	CHECK(IsNear(draw(glm::scale(m_Identity, { 1.0f, 0.5f, 1.0f }) * slope), glm::vec3(0.894f)));
	CHECK(IsNear(draw(glm::scale(m_Identity, { -1.0f, 0.5f, 1.0f }) * slope), glm::vec3(0.894f)));

	// From below, a plane is invisible unless its material has two sides.
	const glm::mat4 upsideDown = glm::rotate(m_Identity, glm::radians(180.0f), { 1.0f, 0.0f, 0.0f });
	CHECK(IsNear(draw(upsideDown), glm::vec3(0.0f)));
	white->IsDoubleSided = true;
	CHECK(IsNear(draw(upsideDown), glm::vec3(1.0f)));

	// A flat object must not create invalid pixels.
	Draw([&] { m_Renderer.DrawMesh(m_Sphere, glm::scale(m_Identity, { 1.0f, 0.0f, 1.0f }), { .Material = white }); });
	CHECK(IsNear(GetLight(), glm::vec3(1.0f)));
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: images of a material")
{
	Material material = *CreateMaterial(glm::vec3(1.0f));
	const auto draw = [&]
	{
		Draw([&] { m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = CreateRef<Material>(material) }); });
		return GetLight();
	};
	// The bump leans to the top of the image, which is -Z on this plane.
	material.NormalImage = CreatePixel({ 0.5f, 0.75f, 0.933f, 1.0f });
	const float down = std::cos(glm::radians(30.0f));
	m_View.Sun.Direction = { 0.0f, -down, 0.5f };
	CHECK(IsNear(draw(), glm::vec3(1.0f)));
	m_View.Sun.Direction = { 0.0f, -down, -0.5f };
	CHECK(IsNear(draw(), glm::vec3(0.5f)));
	material.NormalStrength = 0.0f;
	CHECK(IsNear(draw(), glm::vec3(down)));
	material.NormalImage = nullptr;

	m_View.Sun.Intensity = 0.0f;
	material.Emissive = { 0.5f, 1.0f, 0.25f };
	CHECK(IsNear(draw(), { 0.5f, 1.0f, 0.25f }));
	material.EmissiveImage = CreatePixel({ 1.0f, 0.0f, 1.0f, 1.0f });
	CHECK(IsNear(draw(), { 0.5f, 0.0f, 0.25f }));
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: a bump is a dent on the other side")
{
	Material material = *CreateMaterial(glm::vec3(1.0f));
	material.IsDoubleSided = true;
	const float up = std::cos(glm::radians(30.0f));
	const glm::mat4 upsideDown = glm::rotate(m_Identity, glm::radians(180.0f), { 1.0f, 0.0f, 0.0f });
	const glm::mat4 mirrored = glm::scale(m_Identity, { -1.0f, 1.0f, 1.0f });
	// Where the surface leans: to +X and to -Z. The other side leans to the opposite direction.
	const std::array bumps = { std::pair(glm::vec4(0.75f, 0.5f, 0.933f, 1.0f), glm::vec3(0.5f, up, 0.0f)),
							   std::pair(glm::vec4(0.5f, 0.75f, 0.933f, 1.0f), glm::vec3(0.0f, up, -0.5f)) };
	for (const auto& [color, lean] : bumps)
	{
		material.NormalImage = CreatePixel(color);
		const Ref<Material> bump = CreateRef<Material>(material);
		for (const glm::mat4& transform : { m_Identity, mirrored, upsideDown, mirrored * upsideDown })
		{
			// The side that the camera sees
			glm::vec3 normal = transform * glm::vec4(lean, 0.0f);
			normal *= glm::sign(normal.y);
			for (const glm::vec3& toSun : { normal, glm::vec3(-normal.x, normal.y, -normal.z) })
			{
				m_View.Sun.Direction = -toSun;
				Draw([&] { m_Renderer.DrawMesh(m_Plane, transform, { .Material = bump }); });
				CHECK(IsNear(GetLight(), glm::vec3(glm::dot(normal, toSun))));
			}
		}
	}
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: targets, sizes and effects")
{
	const Ref<Material> gray = CreateMaterial({ 0.2f, 0.4f, 0.6f });
	const auto draw = [&] { m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = gray }); };
	for (const bool hasEffects : { false, true })
	{
		m_Renderer.Settings.HasSmoothEdges = hasEffects;
		m_Renderer.Settings.HasBloom = hasEffects;
		for (const float scale : { 1.0f, 0.5f, 1.5f })
		{
			m_Renderer.Settings.RenderScale = scale;
			for (const TextureFormat format : { TextureFormat::RGBA8, TextureFormat::SRGBA8 })
			{
				Draw(draw, format);
				CHECK(IsNear(GetLight(), { 0.2f, 0.4f, 0.6f }));
			}
		}
	}
	m_View.Target = nullptr;
	m_Device->BeginFrame();
	m_Renderer.Begin(m_Camera, m_View);
	draw();
	m_Renderer.End();
	m_Image = m_Device->ReadWindow();
	m_Device->EndFrame();
	CHECK(IsNear(GetLight(), { 0.2f, 0.4f, 0.6f }));
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: bright things glow, and edges become smooth")
{
	m_View.Sun.Intensity = 0.0f;
	const Ref<Material> lamp = CreateRef<Material>(Material{ .BaseColor = Color::Black, .Emissive = glm::vec3(50.0f) });
	const glm::mat4 turned = glm::rotate(m_Identity, 0.1f, { 0.0f, 1.0f, 0.0f });
	const auto draw = [&] { m_Renderer.DrawMesh(m_Box, turned, { .Material = lamp }); };
	const glm::vec3 beside = { 1.0f, 0.0f, 0.0f };
	const auto countBetween = [&]
	{
		int count = 0;
		for (uint32_t y = 0; y < Height; y++)
		{
			for (uint32_t x = 0; x < Width; x++)
				count += m_Image.GetPixel(x, y)[0] > 40 && m_Image.GetPixel(x, y)[0] < 215 ? 1 : 0;
		}
		return count;
	};
	Draw(draw);
	CHECK(GetLightAt(beside).r == 0.0f);
	CHECK(countBetween() == 0);
	m_Renderer.Settings.HasSmoothEdges = true;
	Draw(draw);
	CHECK(countBetween() > 50);
	m_Renderer.Settings.HasBloom = true;
	Draw(draw);
	CHECK(GetLightAt(beside).r > 0.02f);
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: debug lines are weaker behind other things")
{
	const Ref<Material> black = CreateRef<Material>(Material{ .BaseColor = Color::Black, .IsUnlit = true });
	m_View.Exposure = 4.0f; // Lines keep their color.
	DebugLines lines;
	const auto draw = [&](float height)
	{
		lines.Clear();
		for (int i = -5; i <= 5; i++) // Several lines, so the pixel in the center is certainly covered
			lines.AddLine(
				{ -3.0f, height, float(i) * 0.01f }, { 3.0f, height, float(i) * 0.01f }, { 0.0f, 1.0f, 0.0f });
		Draw(
			[&]
			{
				m_Renderer.DrawMesh(m_Box, m_Identity, { .Material = black });
				m_Renderer.DrawLines(lines);
			});
		return GetLight();
	};
	CHECK(IsNear(draw(1.0f), { 0.0f, 1.0f, 0.0f }));
	const glm::vec3 hidden = draw(-1.0f);
	CHECK(hidden.g > 0.05f);
	CHECK(hidden.g < 0.9f);
}

TEST_CASE_FIXTURE(SceneFixture, "Renderer3D: directions without a length do no harm")
{
	m_View.Sun.Direction = { 0.0f, 0.0f, 0.0f };
	const Ref<Material> white = CreateMaterial(glm::vec3(1.0f));
	Draw(
		[&]
		{
			m_Renderer.DrawMesh(m_Plane, m_Identity, { .Material = white });
			m_Renderer.AddLight(SpotLight{ .Direction = { 0.0f, 0.0f, 0.0f } });
		});
	CHECK(IsNear(GetLight(), glm::vec3(1.0f)));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Image: materials and lighting")
{
	const Ref<Framebuffer> target = CreateTarget(TextureFormat::RGBA8, 480, 270);
	const auto draw = [&](auto& demo)
	{
		m_Device->BeginFrame();
		demo.Render(target.get());
		m_Device->EndFrame();
		return ReadImage(*target->GetColor());
	};
	Materials materials;
	materials.OnAttach();
	CHECK(MatchesReference(draw(materials), "Materials"));
	for (const auto& [height, name] : { std::pair(35.0f, "LightingDay"), std::pair(1.0f, "LightingEvening") })
	{
		Lighting lighting(height);
		lighting.OnAttach();
		CHECK(MatchesReference(draw(lighting), name));
	}
}

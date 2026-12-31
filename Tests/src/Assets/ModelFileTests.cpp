// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Assets/ModelFile.h"
#include "Engine/Core/FileSystem.h"
#include "TestFiles.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <format>

using namespace Engine;

// The file comes from Blender, see Tests/models/create_features.py.
static const std::filesystem::path FeaturesPath = std::filesystem::path(ENGINE_TEST_DIRECTORY) / "models/Features.glb";

static bool IsNear(const glm::vec3& a, const glm::vec3& b)
{
	return glm::distance(a, b) < 1.0e-4f;
}

TEST_CASE("ModelFile: reads everything that Blender exports")
{
	const std::optional<ModelFile> model = ModelFile::Read(FeaturesPath);
	REQUIRE(model);
	const auto findObject = [&](std::string_view name) -> const ModelFile::Object&
	{
		const auto found = std::ranges::find(model->Objects, name, &ModelFile::Object::Name);
		REQUIRE(found != model->Objects.end());
		return *found;
	};
	const auto findSurface = [&](std::string_view name) -> const ModelFile::Surface&
	{
		const auto found = std::ranges::find_if(
			model->Surfaces, [&](const ModelFile::Surface& surface) { return surface.Values.Name == name; });
		REQUIRE(found != model->Surfaces.end());
		return *found;
	};
	const auto getShape = [&](std::string_view object) -> const ModelFile::Shape&
	{
		REQUIRE(findObject(object).Shape != ModelFile::None);
		return model->Shapes[static_cast<size_t>(findObject(object).Shape)];
	};

	// Objects. Blender's Z is our Y, and its Y is our -Z.
	const ModelFile::Object& body = findObject("Body");
	CHECK(body.Parent == ModelFile::None);
	CHECK(IsNear(body.Transform.Position, { 0.0f, 1.0f, 0.0f }));
	const ModelFile::Object& wheel = findObject("Wheel L");
	REQUIRE(wheel.Parent != ModelFile::None);
	CHECK(&model->Objects[static_cast<size_t>(wheel.Parent)] == &body);
	CHECK(IsNear(wheel.Transform.Position, { -1.2f, -0.5f, -1.5f }));
	// The cylinder stands upright in its own space and lies on its side here.
	CHECK(IsNear(glm::abs(wheel.Transform.Rotation * glm::vec3(0.0f, 1.0f, 0.0f)), { 1.0f, 0.0f, 0.0f }));
	CHECK(findObject("Wheel R").Shape == wheel.Shape);
	CHECK(body.Properties.find("PointLight.Range") != std::string::npos);

	// Meshes
	const ModelFile::Shape& bodyShape = getShape("Body");
	CHECK(bodyShape.Name == "BodyMesh");
	CHECK(bodyShape.Data.Indices.size() == 36);
	REQUIRE(bodyShape.Data.Parts.size() == 2);
	REQUIRE(bodyShape.Surfaces.size() == 2);
	for (const MeshPart& part : bodyShape.Data.Parts)
	{
		const auto surface = static_cast<size_t>(bodyShape.Surfaces[part.MaterialIndex]);
		const bool isBottom = part.IndexCount == 6;
		CHECK(model->Surfaces[surface].Values.Name == (isBottom ? "Rubber" : "Paint"));
		const MeshVertex& vertex = bodyShape.Data.Vertices[bodyShape.Data.Indices[part.FirstIndex]];
		if (isBottom)
			CHECK(IsNear(vertex.Normal, { 0.0f, -1.0f, 0.0f }));
		CHECK(IsNear(glm::abs(vertex.Position), { 1.0f, 0.5f, 2.0f }));
	}
	const ModelFile::Shape& ground = getShape("Ground");
	const auto isRed = [](const MeshVertex& vertex)
	{ return IsNear(vertex.Color, { 0.4f, 0.1f, 0.1f }) && IsNear(vertex.Position, { 7.0f, 0.0f, 7.0f }); };
	CHECK(std::ranges::any_of(ground.Data.Vertices, isRed));

	// Materials
	const ModelFile::Surface& paint = findSurface("Paint");
	CHECK(IsNear(paint.Values.BaseColor, { 0.8f, 0.05f, 0.02f }));
	CHECK(paint.Values.Metallic == doctest::Approx(0.5));
	CHECK(paint.Values.Roughness == doctest::Approx(0.4));
	CHECK(paint.Values.Clearcoat == doctest::Approx(1.0));
	CHECK(paint.Values.ClearcoatRoughness == doctest::Approx(0.1));
	CHECK_FALSE(paint.Values.IsDoubleSided);
	CHECK(paint.Values.Alpha == AlphaMode::Opaque);
	const ModelFile::Surface& sign = findSurface("Sign");
	CHECK(sign.Values.Alpha == AlphaMode::Mask);
	CHECK(sign.Values.IsDoubleSided);
	CHECK(IsNear(sign.Values.Emissive, glm::vec3(0.5f)));
	REQUIRE(sign.BaseColorImage != ModelFile::None);
	CHECK(sign.EmissiveImage == sign.BaseColorImage);
	const ModelFile::Picture& picture = model->Pictures[static_cast<size_t>(sign.BaseColorImage)];
	CHECK(picture.IsColor);
	CHECK(picture.Pixels.GetWidth() == 32);
	CHECK(picture.Pixels.GetPixel(2, 2)[0] == 255); // The top left corner is red.
	CHECK(picture.Pixels.GetPixel(2, 30)[2] == 255);
	CHECK(picture.Pixels.GetPixel(30, 30)[3] == 0);
	const ModelFile::Surface& glass = findSurface("Glass");
	CHECK(glass.Values.Alpha == AlphaMode::Blend);
	CHECK(glass.Values.BaseColor.a == doctest::Approx(0.3));
	const ModelFile::Surface& plate = findSurface("Plate");
	REQUIRE(plate.NormalImage != ModelFile::None);
	REQUIRE(plate.SurfaceImage != ModelFile::None);
	CHECK(plate.Values.NormalStrength == doctest::Approx(0.75));
	CHECK(plate.Values.OcclusionStrength == doctest::Approx(1.0));
	CHECK_FALSE(model->Pictures[static_cast<size_t>(plate.NormalImage)].IsColor);
	// Red is the light in corners, green the roughness and blue the metal. The top is metal.
	const std::span<const uint8_t> top = model->Pictures[static_cast<size_t>(plate.SurfaceImage)].Pixels.GetPixel(2, 2);
	CHECK(top[0] == 255);
	CHECK(top[1] == doctest::Approx(0.2 * 255).epsilon(0.03));
	CHECK(top[2] == 255);

	// Lights and the camera. A lamp of 100 watts lights a white wall at 1 meter with 100 / (4 pi^2).
	const ModelFile::Object& lamp = findObject("Lamp");
	REQUIRE(lamp.PointLight);
	CHECK(lamp.PointLight->Intensity == doctest::Approx(2.533).epsilon(0.001));
	CHECK(IsNear(lamp.PointLight->Color, { 1.0f, 0.5f, 0.25f }));
	CHECK(lamp.PointLight->Range > 5.0f);
	const ModelFile::Object& spot = findObject("Spot");
	REQUIRE(spot.SpotLight);
	CHECK(spot.SpotLight->OuterAngle == doctest::Approx(glm::radians(30.0f)));
	CHECK(spot.Transform.GetForward().y < -0.7f);
	REQUIRE(findObject("Sun").SunLight);
	CHECK(findObject("Sun").SunLight->Intensity == doctest::Approx(3.0 / 3.14159).epsilon(0.001));
	const ModelFile::Object& camera = findObject("Camera");
	REQUIRE(camera.Camera);
	CHECK(camera.Camera->FieldOfView == doctest::Approx(glm::radians(40.0f)));
	CHECK(camera.Transform.GetForward().z < -0.9f);
}

TEST_CASE("ModelFile: damaged files do not crash")
{
	const TemporaryFolder folder("model");
	CHECK_FALSE(ModelFile::Read(folder / "Missing.glb"));
	const std::optional<std::vector<std::byte>> file = FileSystem::ReadBinary(FeaturesPath);
	REQUIRE(file);

	// A file that ends too early
	for (const size_t length : { size_t(0), size_t(3), size_t(11), size_t(500), file->size() / 2, file->size() - 5 })
	{
		CAPTURE(length);
		REQUIRE(FileSystem::WriteBinary(folder / "Short.glb", std::span(*file).first(length)));
		CHECK_FALSE(ModelFile::Read(folder / "Short.glb"));
	}

	// Wrong numbers in the description: whatever happens, it must not read outside of the file.
	std::string text(reinterpret_cast<const char*>(file->data()), file->size());
	const auto replace = [&](std::string_view from, std::string_view to)
	{
		REQUIRE(from.size() == to.size());
		std::string changed = text;
		size_t count = 0;
		for (size_t i = changed.find(from); i != std::string::npos; i = changed.find(from, i + 1), count++)
			changed.replace(i, from.size(), to);
		CHECK(count > 0);
		REQUIRE(FileSystem::WriteText(folder / "Wrong.glb", changed));
		(void)ModelFile::Read(folder / "Wrong.glb");
	};
	replace("\"count\":144", "\"count\":999");
	replace("\"count\":276", "\"count\":999");
	replace("\"count\":144,\"type\":\"VEC3\"", "\"count\":144,\"type\":\"VEC2\"");
	replace(
		"\"bufferView\":3,\"componentType\":5123", "\"bufferView\":0,\"componentType\":5125"); // Indices from positions
	replace("\"componentType\":5123", "\"componentType\":5120");
	replace("\"index\":2", "\"index\":9");
	replace("\"count\":4,", "\"count\":9,");
	replace("\"mesh\":1", "\"mesh\":9");
	replace("\"children\":[0,1]", "\"children\":[2,2]");
	replace("\"byteOffset\":0", "\"byteOffset\":9");
	replace("\"indices\":3", "\"indices\":0");
}

// A .gltf file with one triangle for each material. The images are files next to it.
static std::string MakeModel(const std::string& materials, int materialCount, const std::string& images)
{
	std::string primitives;
	for (int i = 0; i < materialCount; i++)
		primitives += std::format(R"({}{{"attributes": {{"POSITION": 0}}, "material": {}}})", i > 0 ? ", " : "", i);
	std::string textures;
	const auto imageCount = std::ranges::count(images, '{');
	for (std::ptrdiff_t i = 0; i < imageCount; i++)
		textures += std::format(R"({}{{"source": {}}})", i > 0 ? ", " : "", i);
	// Three corners: (0, 0, 0), (1, 0, 0) and (0, 1, 0)
	return std::format(
		R"({{"asset": {{"version": "2.0"}}, "scene": 0, "scenes": [{{"nodes": [0]}}],
			"nodes": [{{"mesh": 0, "name": "Thing"}}], "meshes": [{{"name": "Thing", "primitives": [{}]}}],
			"buffers": [{{"byteLength": 36,
				"uri": "data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAA"}}],
			"bufferViews": [{{"buffer": 0, "byteLength": 36}}],
			"accessors": [{{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3",
				"min": [0, 0, 0], "max": [1, 1, 0]}}],
			"materials": [{}], "textures": [{}], "images": [{}]}})",
		primitives, materials, textures, images);
}

TEST_CASE("ModelFile: materials do not disturb each other")
{
	const TemporaryFolder folder("model");
	Image image(4, 4, 4);
	for (size_t i = 0; i < image.GetPixels().size(); i++)
		image.GetPixels()[i] = static_cast<uint8_t>(60 + i % 4 * 10); // 60, 70, 80, 90
	REQUIRE(image.SavePng(folder / "Surface.png"));
	const std::string both = R"({"name": "Both", "occlusionTexture": {"index": 0},
		"pbrMetallicRoughness": {"metallicRoughnessTexture": {"index": 0}}})";
	const std::string onlyOcclusion = R"({"name": "Only", "occlusionTexture": {"index": 0}})";
	for (const std::string& materials : { both + ", " + onlyOcclusion, onlyOcclusion + ", " + both })
	{
		REQUIRE(FileSystem::WriteText(folder / "Model.gltf", MakeModel(materials, 2, R"({"uri": "Surface.png"})")));
		const std::optional<ModelFile> model = ModelFile::Read(folder / "Model.gltf");
		REQUIRE(model);
		REQUIRE(model->Surfaces.size() == 2);
		for (const ModelFile::Surface& surface : model->Surfaces)
		{
			CAPTURE(surface.Values.Name);
			REQUIRE(surface.SurfaceImage != ModelFile::None);
			const Image& pixels = model->Pictures[static_cast<size_t>(surface.SurfaceImage)].Pixels;
			const std::span<const uint8_t> pixel = pixels.GetPixel(1, 1);
			CHECK(pixel[0] == 60);
			CHECK(pixel[1] == (surface.Values.Name == "Both" ? 70 : 255));
			CHECK(pixel[2] == (surface.Values.Name == "Both" ? 80 : 255));
		}
	}
}

TEST_CASE("ModelFile: a missing image costs only this image")
{
	const TemporaryFolder folder("model");
	REQUIRE(Image(4, 4, 4).SavePng(folder / "Present image.png"));
	const std::string materials =
		R"({"name": "Lost", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}},
		   {"name": "Fine", "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}}})";
	const std::string images = R"({"uri": "Missing.png"}, {"uri": "Present%20image.png"})";
	REQUIRE(FileSystem::WriteText(folder / "Model.gltf", MakeModel(materials, 2, images)));
	const std::optional<ModelFile> model = ModelFile::Read(folder / "Model.gltf");
	REQUIRE(model);
	REQUIRE(model->Shapes.size() == 1);
	CHECK(model->Shapes[0].Data.Indices.size() == 6);
	CHECK(model->Surfaces[0].BaseColorImage == ModelFile::None);
	CHECK(model->Surfaces[1].BaseColorImage != ModelFile::None);
}

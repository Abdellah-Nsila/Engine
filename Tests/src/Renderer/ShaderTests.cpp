// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "TestFiles.h"
#include "TestGraphics.h"

#include "Engine/Core/FileSystem.h"
#include "Engine/Renderer/ShaderPreprocessor.h"

#include <doctest/doctest.h>

#include <glm/glm.hpp>

#include <chrono>

using namespace Engine;
using Tests::GraphicsFixture;

TEST_CASE("Shader files: stages, shared code, includes and defines")
{
	const TemporaryFolder folder("shader");
	FileSystem::WriteText(folder / "Light.glsl", "float light;\n");
	FileSystem::WriteText(folder / "Common.glsl", "#include \"Light.glsl\"\nfloat common;\n");
	FileSystem::WriteText(
		folder / "Test.glsl", "float shared_value;\n"
							  "#type vertex\n"
							  "#include \"Common.glsl\"\n"
							  "#include \"Light.glsl\"\n"
							  "float vertex_value;\n"
							  "  #type fragment  \n"
							  "#include \"Light.glsl\"\n"
							  "float fragment_value;");

	const std::vector<std::string> defines = { "SHADOWS", "LIGHTS 4" };
	const ShaderFile file = LoadShaderFile(folder / "Test.glsl", "Test", defines);
	REQUIRE(file.IsComplete);
	const std::string header = "#define SHADOWS\n#define LIGHTS 4\n#line 1 0\nfloat shared_value;\n";
	const std::string light = "#ifndef ENGINE_INCLUDED_2\n#define ENGINE_INCLUDED_2\n"
							  "#line 1 2\nfloat light;\n\n#endif\n";
	const std::string common = "#ifndef ENGINE_INCLUDED_1\n#define ENGINE_INCLUDED_1\n#line 1 1\n" + light +
							   "#line 2 1\nfloat common;\n\n#endif\n";
	CHECK(
		file.Source.Vertex ==
		header + "#line 3 0\n" + common + "#line 4 0\n" + light + "#line 5 0\nfloat vertex_value;\n");
	CHECK(file.Source.Fragment == header + "#line 7 0\n" + light + "#line 8 0\nfloat fragment_value;\n");
	CHECK(file.Source.Files == std::vector<std::string>{ "Test.glsl", "Common.glsl", "Light.glsl" });
}

TEST_CASE("Shader files: mistakes are reported")
{
	const TemporaryFolder folder("shader");
	const auto load = [&](std::string_view text)
	{
		FileSystem::WriteText(folder / "Test.glsl", text);
		return LoadShaderFile(folder / "Test.glsl", "Test");
	};
	CHECK_FALSE(LoadShaderFile(folder / "Missing.glsl", "Missing").IsComplete);
	CHECK_FALSE(load("void main() {}").IsComplete);
	CHECK_FALSE(load("#type geometry\n").IsComplete);
	CHECK_FALSE(load("#type vertex\n#include Light.glsl\n").IsComplete);

	// Both places for the missing file are listed, so the shader loads again when it appears.
	const ShaderFile missing = load("#type vertex\n#include \"Missing.glsl\"\nvoid main() {}\n");
	CHECK_FALSE(missing.IsComplete);
	REQUIRE(missing.Inputs.size() == 3);
	CHECK(missing.Inputs[1].Path == folder / "Missing.glsl");
	CHECK(missing.Inputs[2].Path == FileSystem::GetAssetPath("Missing.glsl"));

	FileSystem::WriteText(folder / "Stage.glsl", "#type fragment\n");
	CHECK_FALSE(load("#type vertex\n#include \"Stage.glsl\"\nvoid main() {}\n").IsComplete);
}

TEST_CASE("Shader files: two files can include each other")
{
	const TemporaryFolder folder("shader");
	FileSystem::WriteText(folder / "A.glsl", "#include \"B.glsl\"\nfloat a;\n");
	FileSystem::WriteText(folder / "B.glsl", "#include \"A.glsl\"\nfloat b;\n");
	FileSystem::WriteText(folder / "Test.glsl", "#type vertex\n#include \"A.glsl\"\nvoid main() {}\n");
	const ShaderFile file = LoadShaderFile(folder / "Test.glsl", "Test");
	CHECK(file.IsComplete);
	CHECK(file.Source.Vertex.find("float a;") != std::string::npos);
	CHECK(file.Source.Vertex.find("float b;") != std::string::npos);
}

TEST_CASE("Shader files: the time of a file is taken before it is read")
{
	// Otherwise a change while the shader compiles would never be noticed.
	const TemporaryFolder folder("shader");
	FileSystem::WriteText(folder / "Test.glsl", "#type vertex\nvoid main() {}\n");
	const auto time = GetFileTime(folder / "Test.glsl");
	const ShaderFile file = LoadShaderFile(folder / "Test.glsl", "Test");
	std::filesystem::last_write_time(folder / "Test.glsl", time + std::chrono::seconds(1));
	REQUIRE(file.Inputs.size() == 1);
	CHECK((file.Inputs[0].Time == time));
	CHECK((GetFileTime(folder / "Missing.glsl") < time));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Shader files: an include inside #ifdef does not hide a later one")
{
	const TemporaryFolder folder("shader");
	FileSystem::WriteText(folder / "Light.glsl", "const float Light = 1.0;\n");
	FileSystem::WriteText(
		folder / "Test.glsl", "#type vertex\n#include \"engine/shaders/Fullscreen.glsl\"\n#type fragment\n"
							  "#ifdef SHADOWS\n#include \"Light.glsl\"\n#endif\n#include \"Light.glsl\"\n"
							  "layout(location = 0) out vec4 o_Color;\nvoid main() { o_Color = vec4(Light); }\n");
	ShaderLibrary library;
	const std::string path = (folder / "Test.glsl").string();
	CHECK(library.Load(path)->IsValid());
	CHECK(library.Load(path, { "SHADOWS" })->IsValid());
}

// Colors the whole target.
static std::string CreateColorShader(const std::string& color)
{
	return "#type vertex\n#include \"engine/shaders/Fullscreen.glsl\"\n"
		   "#type fragment\n#include \"Color.glsl\"\n"
		   "layout(location = 0) out vec4 o_Color;\n"
		   "void main() { o_Color = " +
		   color + "; }\n";
}

TEST_CASE_FIXTURE(GraphicsFixture, "Shader library: changed files are compiled again")
{
	// Outside of the assets folder. An absolute path replaces it.
	const TemporaryFolder folder("shader");
	const std::filesystem::path path = folder / "Test.glsl";
	auto time = std::filesystem::file_time_type::clock::now();
	const auto write = [&](const std::filesystem::path& file, const std::string& text)
	{
		FileSystem::WriteText(file, text);
		// Two writes within one tick of the clock of the file system would look the same.
		std::filesystem::last_write_time(file, time += std::chrono::seconds(1));
	};
	const Ref<Framebuffer> target = CreateTarget();

	ShaderLibrary library;
	const Ref<Shader> shader = library.Load(path.string());
	CHECK_FALSE(shader->IsValid());
	CHECK(library.Load(path.string()) == shader);
	CHECK(library.Load(path.string(), { "OTHER" }) != shader);

	PipelineDescription description;
	description.Shader = shader;
	const Ref<Pipeline> pipeline = m_Device->CreatePipeline(description);
	const auto draw = [&]
	{
		m_Device->BeginFrame();
		m_Commands.BeginRenderPass({ .Target = target.get() });
		m_Commands.SetPipeline(*pipeline);
		m_Commands.Draw(3);
		m_Commands.EndRenderPass();
		m_Device->EndFrame();
		const Image image = ReadImage(*target->GetColor());
		return glm::ivec3(image.GetPixel(3, 3)[0], image.GetPixel(3, 3)[1], image.GetPixel(3, 3)[2]);
	};
	CHECK(draw() == glm::ivec3(0)); // Drawing without a program does nothing.

	write(folder / "Color.glsl", "const float Green = 0.0;\n");
	write(path, CreateColorShader("vec4(1.0, Green, 0.0, 1.0)"));
	CHECK(library.ReloadChanged() == 2);
	CHECK(library.ReloadChanged() == 0);
	CHECK(shader->IsValid());
	CHECK(draw() == glm::ivec3(255, 0, 0));

	// A mistake keeps the last working version.
	write(path, CreateColorShader("nonsense"));
	CHECK(library.ReloadChanged() == 0);
	CHECK(draw() == glm::ivec3(255, 0, 0));

	// A change of an included file counts too.
	write(path, CreateColorShader("vec4(1.0, Green, 0.0, 1.0)"));
	write(folder / "Color.glsl", "const float Green = 1.0;\n");
	CHECK(library.ReloadChanged() == 2);
	CHECK(draw() == glm::ivec3(255, 255, 0));
}

TEST_CASE_FIXTURE(GraphicsFixture, "Shaders of the engine compile")
{
	int count = 0;
	for (const auto& entry : std::filesystem::directory_iterator(FileSystem::GetAssetPath("engine/shaders")))
	{
		const std::optional<std::string> text = FileSystem::ReadText(entry.path());
		REQUIRE(text);
		if (text->find("#type vertex") == std::string::npos)
			continue; // Only for including
		const std::string path = "engine/shaders/" + entry.path().filename().string();
		CAPTURE(path);
		CHECK(Renderer::GetShaders().Load(path)->IsValid());
		count++;
	}
	CHECK(count > 0);
}

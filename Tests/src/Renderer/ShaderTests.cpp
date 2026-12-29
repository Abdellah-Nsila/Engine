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
	CHECK(
		file.Source.Vertex == "#define SHADOWS\n#define LIGHTS 4\n"
							  "#line 1 0\nfloat shared_value;\n#line 3 0\n"
							  "#line 1 1\n#line 1 2\nfloat light;\n\n#line 2 1\nfloat common;\n\n#line 4 0\n"
							  "#line 5 0\nfloat vertex_value;\n");
	CHECK(
		file.Source.Fragment == "#define SHADOWS\n#define LIGHTS 4\n"
								"#line 1 0\nfloat shared_value;\n"
								"#line 7 0\n#line 1 2\nfloat light;\n\n#line 8 0\nfloat fragment_value;\n");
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

	// The missing file is listed, so the shader loads again when the file appears.
	const ShaderFile missing = load("#type vertex\n#include \"Missing.glsl\"\nvoid main() {}\n");
	CHECK_FALSE(missing.IsComplete);
	CHECK(missing.Files.size() == 2);

	FileSystem::WriteText(folder / "Stage.glsl", "#type fragment\n");
	CHECK_FALSE(load("#type vertex\n#include \"Stage.glsl\"\nvoid main() {}\n").IsComplete);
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

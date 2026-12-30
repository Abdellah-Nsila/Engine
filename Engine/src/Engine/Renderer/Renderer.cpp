#include "enginepch.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Font.h"

namespace Engine
{

	namespace
	{

		struct RendererData
		{
				ShaderLibrary Shaders;
				Ref<Texture> White;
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

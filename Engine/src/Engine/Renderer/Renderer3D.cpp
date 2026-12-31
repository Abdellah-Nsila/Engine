// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/Renderer3D.h"
#include "Engine/Core/Assert.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Renderer.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_access.hpp>

namespace Engine
{

	namespace
	{

		// Must match Frame.glsl.
		struct FrameUniforms
		{
				glm::mat4 ViewProjection = {};
				glm::vec4 CameraPosition = {};
				glm::vec4 SunDirection = {};
				glm::vec4 SunColor = {};
				glm::vec4 Environment = {};
				glm::vec4 LightGrid = {};
				glm::mat4 ShadowRotation = {};
				std::array<glm::vec4, ShadowCascades::MaxCount> Cascades = {};
				glm::vec4 ShadowSettings = {};
		};

		// Must match Sky.glsl.
		struct SkyUniforms
		{
				glm::vec4 Right;
				glm::vec4 Up;
				glm::vec4 Forward;
				glm::vec4 SunDisc;
		};

		// Must match Material.glsl.
		struct MaterialUniforms
		{
				glm::vec4 BaseColor;
				glm::vec4 Emissive;
				glm::vec4 UVTransform;
				glm::vec4 SurfaceValues;
				glm::vec4 Clearcoat;
				glm::uvec4 Features;
		};

		enum MaterialFeature : uint32_t
		{
			FeatureBaseColorImage = 1,
			FeatureSurfaceImage = 2,
			FeatureNormalImage = 4,
			FeatureEmissiveImage = 8,
			FeatureUnlit = 16,
			FeatureBlend = 32
		};

		// Must match DebugLines.glsl.
		struct LineUniforms
		{
				float Alpha;
				float Brightness;
		};

		// The parts of a sort key. The distance is last, so near things come first among equals.
		constexpr uint32_t PartBits = 8;
		constexpr uint32_t MeshBits = 16;
		constexpr uint32_t MaterialBits = 16;
		constexpr uint32_t DistanceBits = 16;

		// Closer things have a smaller number. The steps grow with the distance.
		uint64_t GetDistanceNumber(const glm::vec3& position)
		{
			const float distance = std::log2(1.0f + glm::dot(position, position)) / 64.0f;
			return static_cast<uint64_t>(glm::clamp(distance, 0.0f, 1.0f) * float((1u << DistanceBits) - 1));
		}

	}

	Renderer3D::Renderer3D() : m_DefaultMaterial(CreateRef<Material>()), m_Sky(CreateRef<Engine::Environment>())
	{
		PipelineDescription description;
		description.Shader = Renderer::GetShaders().Load("engine/shaders/Sky.glsl");
		description.DepthWrite = false;
		description.Name = "Sky";
		m_SkyPipeline = Device::Get().CreatePipeline(description);

		description.Shader = Renderer::GetShaders().Load("engine/shaders/DebugLines.glsl");
		description.VertexBuffers = { { VertexFormat::Float3, VertexFormat::UByte4Normalized } };
		description.Topology = Topology::Lines;
		description.Blend = Blend::PremultipliedAlpha;
		description.Name = "Debug lines";
		m_LinePipeline = Device::Get().CreatePipeline(description);
		description.DepthCompare = Compare::Less;
		m_HiddenLinePipeline = Device::Get().CreatePipeline(description);
	}

	void Renderer3D::Begin(const Camera& camera, const View3D& view)
	{
		ENGINE_CORE_ASSERT(!m_IsDrawing, "Call End before the next Begin.");
		m_IsDrawing = true;
		m_Camera = camera;
		m_View = view;
		if (glm::length(m_View.Sun.Direction) < 1.0e-6f)
			m_View.Sun.Direction = { 0.0f, -1.0f, 0.0f };
		const glm::uvec2 targetSize =
			view.Target ? glm::uvec2(view.Target->GetWidth(), view.Target->GetHeight()) : Device::Get().GetWindowSize();
		const glm::vec2 size = glm::max(targetSize, 1u); // A minimized window has no pixels.
		m_SceneSize = glm::max(glm::round(size * std::clamp(Settings.RenderScale, 0.1f, 2.0f)), 1.0f);
		m_AspectRatio = size.x / size.y;
	}

	// Numbers near the camera are exact, no matter how large the world is.
	glm::mat4 Renderer3D::GetRelative(const glm::mat4& transform) const
	{
		glm::mat4 relative = transform;
		relative[3] -= glm::vec4(m_Camera.Position, 0.0f);
		return relative;
	}

	void Renderer3D::DrawMesh(const Ref<const Mesh>& mesh, const glm::mat4& transform, const MeshDrawOptions& options)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		ENGINE_CORE_ASSERT(mesh);

		const glm::mat4 relative = GetRelative(transform);
		const auto object = static_cast<uint32_t>(m_Objects.size());
		m_Objects.push_back({ { glm::row(relative, 0), glm::row(relative, 1), glm::row(relative, 2) }, options.Color });

		const uint32_t meshNumber = m_MeshNumbers.Find(mesh.get(), static_cast<uint32_t>(m_Meshes.size()));
		if (meshNumber == m_Meshes.size())
			m_Meshes.push_back(mesh);

		const bool isMirrored = glm::determinant(glm::mat3(relative)) < 0.0f;
		const std::span<const MeshPart> parts = mesh->GetParts();
		for (uint32_t i = 0; i < parts.size(); i++)
		{
			const auto choose = [&]() -> const Ref<const Material>&
			{
				const size_t index = parts[i].MaterialIndex;
				if (options.Material)
					return options.Material;
				if (index < options.Materials.size() && options.Materials[index])
					return options.Materials[index];
				if (index < mesh->Materials.size() && mesh->Materials[index])
					return mesh->Materials[index];
				return m_DefaultMaterial;
			};
			const Ref<const Material>& material = choose();
			const uint32_t materialNumber =
				m_MaterialNumbers.Find(material.get(), static_cast<uint32_t>(m_Materials.size()));
			if (materialNumber == m_Materials.size())
				m_Materials.push_back(material);

			uint32_t pipeline = isMirrored ? OptionMirrored : 0u;
			if (material->Alpha == AlphaMode::Mask)
				pipeline |= OptionMask;
			else if (material->Alpha == AlphaMode::Blend)
				pipeline |= OptionBlend;
			if (material->IsDoubleSided)
				pipeline |= OptionDoubleSided;

			const Bounds bounds = parts[i].Box.Transform(relative);
			m_Items.push_back(
				{
					.Center = bounds.GetCenter(),
					.Object = object,
					.HalfSize = bounds.GetSize() * 0.5f,
					.Mesh = meshNumber,
					.Material = materialNumber,
					.Part = i,
					.Pipeline = pipeline,
					.CastsShadow = options.CastsShadow && material->Alpha != AlphaMode::Blend,
				});
		}
	}

	void Renderer3D::AddLight(const PointLight& light)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_Lights.Add(light);
	}

	void Renderer3D::AddLight(const SpotLight& light)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_Lights.Add(light);
	}

	void Renderer3D::DrawLines(const DebugLines& lines)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_Lines.insert(m_Lines.end(), lines.GetVertices().begin(), lines.GetVertices().end());
	}

	void Renderer3D::DrawRectangle(const glm::mat4& transform, const ShapeStyle& style, int layer)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_FlatThings.DrawRectangle(GetRelative(transform), style, layer);
	}

	void Renderer3D::DrawSprite(const glm::mat4& transform, const Sprite& sprite, const SpriteStyle& style, int layer)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_FlatThings.DrawSprite(GetRelative(transform), sprite, style, layer);
	}

	void Renderer3D::DrawSprites(
		std::span<const SpriteInstance> instances, const Sprite& sprite, const SpriteStyle& style, int layer)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_FlatThings.DrawSprites(instances, sprite, style, layer, -m_Camera.Position);
	}

	void Renderer3D::DrawText(
		const Font& font, std::string_view text, const glm::mat4& transform, const TextStyle& style)
	{
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_FlatThings.DrawText(font, text, GetRelative(transform), style);
	}

	void Renderer3D::End()
	{
		ENGINE_PROFILE_FUNCTION();
		ENGINE_CORE_ASSERT(m_IsDrawing, "Begin is missing.");
		m_IsDrawing = false;
		m_Statistics = {
			.MeshParts = static_cast<uint32_t>(m_Items.size()),
			.Lights = static_cast<uint32_t>(m_Lights.GetLightCount()),
		};

		CreateTargets(m_SceneSize.x, m_SceneSize.y);
		m_Lights.Build(m_Camera, m_AspectRatio);
		CommandList& commands = Device::Get().GetCommandList();
		if (!m_ReflectionTable)
			DrawReflectionTable(commands);
		if (!m_View.Environment)
			m_Sky->SetSky(m_View.Sun.Direction, m_View.Sky);
		GetEnvironment().Prepare(commands);
		m_ObjectBuffer = Device::Get().UploadTransient(std::span<const Object>(m_Objects));
		DrawShadows(commands);
		DrawScene(commands);
		m_Effects.Draw(
			commands, m_Scene->GetColor(), m_View.Target,
			{
				.Exposure = m_View.Exposure,
				.Bloom = Settings.HasBloom ? m_View.Bloom : 0.0f,
				.ToneMapping = m_View.ToneMapping,
				.HasSmoothEdges = Settings.HasSmoothEdges,
			});

		m_ObjectBuffer = {};
		m_Objects.clear();
		m_Items.clear();
		m_Meshes.clear();
		m_Materials.clear();
		m_MeshNumbers.Clear();
		m_MaterialNumbers.Clear();
		m_Lights.Clear();
		m_Lines.clear();
	}

	void Renderer3D::CreateTargets(uint32_t width, uint32_t height)
	{
		if (m_Scene && m_Scene->GetWidth() == width && m_Scene->GetHeight() == height)
			return;
		Device& device = Device::Get();
		FramebufferDescription description;
		description.Colors = { { device.CreateTexture(
			{ .Format = TextureFormat::R11G11B10F, .Width = width, .Height = height, .Name = "Scene light" }) } };
		description.Depth.Target = device.CreateTexture(
			{ .Format = TextureFormat::Depth32F, .Width = width, .Height = height, .Name = "Scene depth" });
		description.Name = "Scene";
		m_Scene = device.CreateFramebuffer(description);
	}

	void Renderer3D::DrawReflectionTable(CommandList& commands)
	{
		constexpr uint32_t size = 64;
		Device& device = Device::Get();
		const Ref<Texture> image = device.CreateTexture(
			{ .Format = TextureFormat::RG16F, .Width = size, .Height = size, .Name = "Reflection table" });
		m_ReflectionTable = device.CreateFramebuffer({ .Colors = { { image } }, .Name = "Reflection table" });

		PipelineDescription description;
		description.Shader = Renderer::GetShaders().Load("engine/shaders/ReflectionTable.glsl");
		description.DepthTest = false;
		description.DepthWrite = false;
		description.Name = "Reflection table";
		const Ref<Pipeline> pipeline = device.CreatePipeline(description);
		commands.BeginRenderPass(
			{ .Name = "Environment", .Target = m_ReflectionTable.get(), .Color = LoadOperation::Discard });
		commands.SetPipeline(*pipeline);
		commands.Draw(3);
		commands.EndRenderPass();
	}

	Environment& Renderer3D::GetEnvironment() const
	{
		return m_View.Environment ? *m_View.Environment : *m_Sky;
	}

	void Renderer3D::CreateShadowTargets()
	{
		const uint32_t count = std::min(Settings.ShadowCascades, ShadowCascades::MaxCount);
		const uint32_t size = std::clamp(Settings.ShadowSize, 16u, Device::Get().GetInfo().MaxTextureSize);
		if (count == 0)
		{
			m_ShadowImages = nullptr;
			m_ShadowTargets.clear();
			return;
		}
		if (m_ShadowImages && m_ShadowTargets.size() == count && m_ShadowImages->GetWidth() == size)
			return;

		TextureDescription description;
		description.Type = TextureType::Texture2DArray;
		description.Format = TextureFormat::Depth16;
		description.Width = size;
		description.Height = size;
		description.Layers = count;
		description.Name = "Sun shadow";
		m_ShadowImages = Device::Get().CreateTexture(description);
		m_ShadowTargets.clear();
		for (uint32_t i = 0; i < count; i++)
			m_ShadowTargets.push_back(
				Device::Get().CreateFramebuffer({ .Depth = { m_ShadowImages, 0, i }, .Name = "Sun shadow" }));
	}

	void Renderer3D::SelectItems(const Frustum& frustum, Purpose purpose, float smallestSize)
	{
		ENGINE_PROFILE_FUNCTION();
		m_SortedItems.clear();
		for (uint32_t i = 0; i < m_Items.size(); i++)
		{
			const Item& item = m_Items[i];
			const bool isTransparent = item.Pipeline & OptionBlend;
			if (purpose == Purpose::Shadow ? !item.CastsShadow : isTransparent != (purpose == Purpose::Transparent))
				continue;
			if (std::max({ item.HalfSize.x, item.HalfSize.y, item.HalfSize.z }) * 2.0f < smallestSize ||
				!frustum.IsVisible(item.Center, item.HalfSize))
				continue;

			const uint64_t distance = GetDistanceNumber(item.Center);
			if (purpose == Purpose::Transparent)
			{
				// From far to near, because each one covers what lies behind it.
				m_SortedItems.push_back({ ~distance, i });
				continue;
			}
			// Shadows do not depend on the material, except for its holes.
			const bool needsMaterial = purpose == Purpose::Opaque || item.Pipeline & OptionMask;
			uint64_t key = item.Pipeline;
			key = key << MaterialBits | (needsMaterial ? item.Material & ((1u << MaterialBits) - 1) : 0u);
			key = key << MeshBits | (item.Mesh & ((1u << MeshBits) - 1));
			key = key << PartBits | (item.Part & ((1u << PartBits) - 1));
			key = key << DistanceBits | (purpose == Purpose::Opaque ? distance : 0u);
			m_SortedItems.push_back({ key, i });
		}
		std::ranges::sort(
			m_SortedItems,
			[](const SortedItem& a, const SortedItem& b) { return a.Key != b.Key ? a.Key < b.Key : a.Item < b.Item; });
	}

	void Renderer3D::DrawShadows(CommandList& commands)
	{
		ENGINE_PROFILE_FUNCTION();
		CreateShadowTargets();
		m_Shadows = {};
		if (m_ShadowTargets.empty() || m_View.Sun.Intensity <= 0.0f)
			return;

		m_Shadows = CalculateShadowCascades(
			m_Camera, m_AspectRatio, m_View.Sun.Direction, static_cast<uint32_t>(m_ShadowTargets.size()),
			Settings.ShadowDistance, m_ShadowImages->GetWidth());
		for (uint32_t i = 0; i < m_Shadows.Count; i++)
		{
			const ShadowCascade& cascade = m_Shadows.Items[i];
			// Things smaller than a pixel would only flicker.
			SelectItems(Frustum(cascade.ViewProjection, false), Purpose::Shadow, cascade.PixelSize);
			commands.BeginRenderPass({ .Name = "Sun shadow", .Target = m_ShadowTargets[i].get() });
			commands.SetUniforms(0, FrameUniforms{ .ViewProjection = cascade.ViewProjection });
			commands.SetBindGroup(BindGroup().SetStorageBuffer(0, m_ObjectBuffer));
			DrawSelectedItems(commands, Purpose::Shadow);
			commands.EndRenderPass();
		}
	}

	void Renderer3D::SetFrameUniforms(CommandList& commands)
	{
		const glm::vec2 size = m_SceneSize;
		glm::mat4 view = m_Camera.GetView();
		view[3] = { 0.0f, 0.0f, 0.0f, 1.0f };
		// A calculated sky is as bright as its sun.
		const float brightness = m_View.SkyBrightness * (GetEnvironment().IsSky() ? m_View.Sun.Intensity : 1.0f);
		const float shadowSize = m_ShadowImages ? static_cast<float>(m_ShadowImages->GetWidth()) : 1.0f;
		const float shadowDistance = std::max(Settings.ShadowDistance, 1.0e-3f);
		FrameUniforms uniforms = {
			.ViewProjection = m_Camera.GetProjection(m_AspectRatio) * view,
			.CameraPosition = glm::vec4(m_Camera.Position, 0.0f),
			.SunDirection = glm::vec4(-glm::normalize(m_View.Sun.Direction), 0.0f),
			// A white surface spreads its light over a half sphere, which divides it by pi.
			.SunColor = glm::vec4(m_View.Sun.Color * m_View.Sun.Intensity * glm::pi<float>(), 0.0f),
			.Environment = { brightness, float(Environment::ReflectionLevels - 1), 0.0f, 0.0f },
			.LightGrid = { float(LightGrid::Columns) / size.x, float(LightGrid::Rows) / size.y,
						   LightGrid::GetSliceScale(), float(m_Lights.GetLightCount()) },
			.ShadowRotation = glm::transpose(
				glm::mat4(
					glm::vec4(m_Shadows.Right, 0.0f), glm::vec4(m_Shadows.Down, 0.0f), glm::vec4(m_Shadows.ToSun, 0.0f),
					glm::vec4(0.0f, 0.0f, 0.0f, 1.0f))),
			.ShadowSettings = { 1.0f / shadowSize, float(Settings.ShadowSoftness), float(m_Shadows.Count),
								1.0f / shadowDistance },
		};
		for (size_t i = 0; i < m_Shadows.Items.size(); i++)
			uniforms.Cascades[i] = glm::vec4(m_Shadows.Items[i].Offset, m_Shadows.Items[i].Scale);
		commands.SetUniforms(0, uniforms);
	}

	void Renderer3D::DrawScene(CommandList& commands)
	{
		ENGINE_PROFILE_FUNCTION();
		Camera camera = m_Camera;
		camera.Position = { 0.0f, 0.0f, 0.0f };
		const Frustum frustum(camera.GetViewProjection(m_AspectRatio));

		commands.BeginRenderPass({ .Name = "Scene", .Target = m_Scene.get(), .Color = LoadOperation::Discard });
		SetFrameUniforms(commands);
		constexpr SamplerDescription clamped = { .WrapU = Wrap::ClampToEdge, .WrapV = Wrap::ClampToEdge };
		constexpr SamplerDescription compared = { .WrapU = Wrap::ClampToEdge,
												  .WrapV = Wrap::ClampToEdge,
												  .IsShadow = true };
		const Engine::Environment& environment = GetEnvironment();
		BindGroup images;
		images.SetStorageBuffer(0, m_ObjectBuffer)
			.SetStorageBuffer(1, Device::Get().UploadTransient(m_Lights.GetLights()))
			.SetStorageBuffer(2, Device::Get().UploadTransient(m_Lights.GetCells()))
			.SetStorageBuffer(3, Device::Get().UploadTransient(m_Lights.GetNumbers()))
			.SetTexture(1, environment.GetReflections())
			.SetTexture(2, environment.GetDiffuseLight())
			.SetTexture(3, m_ReflectionTable->GetColor(), clamped)
			.SetTexture(4, environment.GetBackground());
		if (m_ShadowImages)
			images.SetTexture(0, m_ShadowImages, compared);
		commands.SetBindGroup(images);

		SelectItems(frustum, Purpose::Opaque);
		m_Statistics.VisibleParts += static_cast<uint32_t>(m_SortedItems.size());
		DrawSelectedItems(commands, Purpose::Opaque);
		DrawSky(commands);
		SelectItems(frustum, Purpose::Transparent);
		m_Statistics.VisibleParts += static_cast<uint32_t>(m_SortedItems.size());
		DrawSelectedItems(commands, Purpose::Transparent);
		DrawDebugLines(commands);
		// The last step, because it replaces the uniforms of the frame.
		m_FlatThings.Submit(
			commands, camera.GetViewProjection(m_AspectRatio), { .Target = m_Scene.get(), .HasDepthTest = true });
		commands.EndRenderPass();
	}

	void Renderer3D::DrawDebugLines(CommandList& commands)
	{
		if (m_Lines.empty())
			return;
		// Lines should look the same in dark and in bright scenes.
		const float brightness = 1.0f / std::max(m_View.Exposure, 1.0e-3f);
		commands.SetVertexBuffer(0, Device::Get().UploadTransient(std::span<const DebugLines::Vertex>(m_Lines)));
		commands.SetPipeline(*m_HiddenLinePipeline);
		commands.SetUniforms(1, LineUniforms{ .Alpha = 0.15f, .Brightness = brightness });
		commands.Draw(static_cast<uint32_t>(m_Lines.size()));
		commands.SetPipeline(*m_LinePipeline);
		commands.SetUniforms(1, LineUniforms{ .Alpha = 1.0f, .Brightness = brightness });
		commands.Draw(static_cast<uint32_t>(m_Lines.size()));
	}

	void Renderer3D::DrawSky(CommandList& commands)
	{
		const float height = glm::tan(m_Camera.FieldOfView * 0.5f);
		const float width = height * m_AspectRatio;
		// The real sun is too bright for the image format, and only half as wide.
		constexpr float brightness = 200.0f;
		constexpr float radius = glm::radians(0.5f);
		commands.SetPipeline(*m_SkyPipeline);
		commands.SetUniforms(
			1, SkyUniforms{
				   .Right = glm::vec4(m_Camera.GetRight() * width, 0.0f),
				   .Up = glm::vec4(m_Camera.GetUp() * height, 0.0f),
				   .Forward = glm::vec4(m_Camera.GetForward(), 0.0f),
				   .SunDisc = glm::vec4(m_View.Sun.Color * m_View.Sun.Intensity * brightness, glm::cos(radius)),
			   });
		commands.Draw(3);
	}

	void Renderer3D::DrawSelectedItems(CommandList& commands, Purpose purpose)
	{
		const std::span<const SortedItem> items = m_SortedItems;
		if (items.empty())
			return;

		const TransientAllocation memory = Device::Get().AllocateTransient(items.size() * sizeof(uint32_t));
		auto* objects = reinterpret_cast<uint32_t*>(memory.Data.data());
		for (size_t i = 0; i < items.size(); i++)
			objects[i] = m_Items[items[i].Item].Object;

		constexpr uint32_t none = ~0u;
		uint32_t lastPipeline = none;
		uint32_t lastMaterial = none;
		uint32_t lastMesh = none;
		for (size_t first = 0; first < items.size();)
		{
			const Item& item = m_Items[items[first].Item];
			const bool needsMaterial = purpose != Purpose::Shadow || item.Pipeline & OptionMask;
			size_t end = first + 1;
			while (end < items.size())
			{
				const Item& next = m_Items[items[end].Item];
				if (next.Mesh != item.Mesh || next.Part != item.Part || next.Pipeline != item.Pipeline ||
					(needsMaterial && next.Material != item.Material))
					break;
				end++;
			}

			if (item.Pipeline != lastPipeline)
			{
				commands.SetPipeline(GetPipeline(item.Pipeline, purpose));
				commands.SetVertexBuffer(1, memory.Range);
				lastPipeline = item.Pipeline;
				lastMesh = none;
			}
			if (needsMaterial && item.Material != lastMaterial)
			{
				BindMaterial(commands, *m_Materials[item.Material]);
				lastMaterial = item.Material;
			}
			const Mesh& mesh = *m_Meshes[item.Mesh];
			if (item.Mesh != lastMesh)
			{
				commands.SetVertexBuffer(0, mesh.GetPositions());
				if (needsMaterial)
					commands.SetVertexBuffer(2, mesh.GetAttributes());
				commands.SetIndexBuffer(mesh.GetIndices(), mesh.GetIndexFormat());
				lastMesh = item.Mesh;
			}
			const MeshPart& part = mesh.GetParts()[item.Part];
			commands.DrawIndexed(
				{
					.IndexCount = part.IndexCount,
					.InstanceCount = static_cast<uint32_t>(end - first),
					.FirstIndex = part.FirstIndex,
					.FirstInstance = static_cast<uint32_t>(first),
				});
			m_Statistics.DrawCalls++;
			first = end;
		}
	}

	void Renderer3D::BindMaterial(CommandList& commands, const Material& material) const
	{
		BindGroup images;
		uint32_t features = material.IsUnlit ? FeatureUnlit : 0u;
		features |= material.Alpha == AlphaMode::Blend ? FeatureBlend : 0u;
		const auto addImage = [&](uint32_t slot, const Ref<Texture>& image, MaterialFeature feature)
		{
			if (!image)
				return;
			images.SetTexture(slot, image, { .Anisotropy = Settings.Anisotropy });
			features |= feature;
		};
		addImage(8, material.BaseColorImage, FeatureBaseColorImage);
		addImage(9, material.SurfaceImage, FeatureSurfaceImage);
		addImage(10, material.NormalImage, FeatureNormalImage);
		addImage(11, material.EmissiveImage, FeatureEmissiveImage);
		commands.SetBindGroup(images);

		commands.SetUniforms(
			1, MaterialUniforms{
				   .BaseColor = material.BaseColor,
				   .Emissive = glm::vec4(material.Emissive, material.AlphaCutoff),
				   .UVTransform = glm::vec4(material.UVScale, material.UVOffset),
				   .SurfaceValues = { material.Metallic, material.Roughness, material.OcclusionStrength,
									  material.NormalStrength },
				   .Clearcoat = { material.Clearcoat, material.ClearcoatRoughness, 0.0f, 0.0f },
				   .Features = { features, 0u, 0u, 0u },
			   });
	}

	const Pipeline& Renderer3D::GetPipeline(uint32_t options, Purpose purpose)
	{
		const bool isShadow = purpose == Purpose::Shadow;
		Ref<Pipeline>& pipeline = isShadow ? m_ShadowPipelines[options] : m_ScenePipelines[options];
		if (pipeline)
			return *pipeline;

		PipelineDescription description;
		description.Shader = Renderer::GetShaders().Load(
			isShadow ? "engine/shaders/MeshDepth.glsl" : "engine/shaders/Mesh.glsl",
			options & OptionMask ? std::vector<std::string>{ "ALPHA_MASK" } : std::vector<std::string>());
		description.VertexBuffers = { Mesh::GetPositionLayout(), { { VertexFormat::UInt }, 8, true } };
		if (!isShadow || options & OptionMask)
			description.VertexBuffers.push_back(Mesh::GetAttributeLayout());
		if (options & OptionDoubleSided)
			description.Cull = Cull::None;
		else // Mirroring turns the triangles around.
			description.Cull = options & OptionMirrored ? Cull::Front : Cull::Back;
		if (isShadow)
		{
			// Things between the sun and the image belong into the image too.
			description.DepthClamp = true;
			description.DepthBias = 1.0f;
			description.DepthBiasSlope = 2.0f;
		}
		else if (options & OptionBlend)
		{
			description.Blend = Blend::PremultipliedAlpha;
			description.DepthWrite = false;
		}
		description.Name = isShadow ? "Mesh depth" : "Mesh";
		pipeline = Device::Get().CreatePipeline(description);
		return *pipeline;
	}

}

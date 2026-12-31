// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Thumbnails.h"
#include "Picking.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <utility>

using namespace Engine;

namespace Editor
{

	Thumbnails::Thumbnails() : m_Worker(1)
	{
		m_Renderer.Settings = RenderSettings::Low();
	}

	Thumbnails::~Thumbnails() = default;

	Ref<Texture> Thumbnails::Get(const std::string& assetName, int64_t fileTime)
	{
		// Images come directly from the file. Everything else comes from the asset manager, which
		// notices a changed file later than the panels do.
		const bool isImage = AssetManager::GetType(assetName) == AssetType::Texture;
		const int64_t version = isImage ? fileTime : AssetManager::GetVersion(AssetManager::GetHandle(assetName));
		const auto [item, isNew] = m_Items.try_emplace(assetName);
		if (isNew || item->second.Version != version)
		{
			item->second.Version = version;
			Refresh(assetName);
		}
		return item->second.Picture;
	}

	void Thumbnails::Refresh(const std::string& assetName)
	{
		switch (AssetManager::GetType(assetName))
		{
			case AssetType::Texture: LoadImage(assetName); break;
			case AssetType::Material:
			case AssetType::Mesh:
			case AssetType::Scene:
				// Levels can be very large. Only models get a picture.
				if (!assetName.ends_with(SceneSerializer::FileExtension) &&
					std::ranges::find(m_Waiting, assetName) == m_Waiting.end())
					m_Waiting.push_back(assetName);
				break;
			default: break;
		}
	}

	void Thumbnails::LoadImage(const std::string& assetName)
	{
		m_LoadingCount++;
		m_Worker.Run(
			[this, assetName, path = AssetManager::GetPath(AssetManager::GetHandle(assetName))]
			{
				LoadedImage result = { .Name = assetName, .Pixels = {} };
				if (const std::optional<Image> image = Image::Load(path, 4))
					result.Pixels = image->Shrink(Size);
				const std::scoped_lock lock(m_Mutex);
				m_Loaded.push_back(std::move(result));
			});
	}

	void Thumbnails::Update()
	{
		std::vector<LoadedImage> loaded;
		{
			const std::scoped_lock lock(m_Mutex);
			loaded.swap(m_Loaded);
		}
		for (const LoadedImage& image : loaded)
		{
			m_LoadingCount--;
			if (!image.Pixels.IsEmpty())
				m_Items[image.Name].Picture = Device::Get().CreateTexture(image.Pixels, false, image.Name);
		}

		// One picture per frame, so the editor stays smooth. Files that still load wait at the end.
		for (size_t i = 0; i < m_Waiting.size(); i++)
		{
			std::string name = std::move(m_Waiting.front());
			m_Waiting.pop_front();
			if (DrawAsset(name))
				break;
			m_Waiting.push_back(std::move(name));
		}
	}

	bool Thumbnails::DrawAsset(const std::string& assetName)
	{
		const AssetHandle asset = AssetManager::GetHandle(assetName);
		Scene scene;
		Entity shown;
		switch (AssetManager::GetType(assetName))
		{
			case AssetType::Material:
				if (!AssetManager::Get<Material>(asset))
					return false;
				shown = scene.CreateEntity();
				shown.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere, .Materials = { asset } });
				break;
			case AssetType::Mesh:
				if (!AssetManager::Get<Mesh>(asset))
					return false;
				shown = scene.CreateEntity();
				shown.Add<MeshComponent>({ .Mesh = asset });
				break;
			default:
			{
				const Ref<Scene> model = AssetManager::Get<Scene>(asset);
				if (!model)
					return AssetManager::GetState(asset) == AssetState::Failed; // It has no picture then.
				shown = scene.Instantiate(*model);
				// The lamps and cameras of the model would change the picture.
				scene.Each<PointLightComponent>([](Entity entity, PointLightComponent&)
												{ entity.Remove<PointLightComponent>(); });
				scene.Each<SpotLightComponent>([](Entity entity, SpotLightComponent&)
											   { entity.Remove<SpotLightComponent>(); });
				scene.Each<SunLightComponent>([](Entity entity, SunLightComponent&)
											  { entity.Remove<SunLightComponent>(); });
				break;
			}
		}
		Entity sun = scene.CreateEntity();
		sun.Add<SunLightComponent>();
		sun.GetTransform().LookAlong({ -0.5f, -1.0f, -0.7f });

		const Bounds bounds = GetWorldBounds(shown);
		const float radius = std::max(glm::length(bounds.GetSize()) * 0.5f, 0.01f);
		Camera camera;
		camera.FieldOfView = glm::radians(30.0f);
		const float distance = radius / std::sin(camera.FieldOfView * 0.5f) * 0.95f;
		camera.Position = bounds.GetCenter() + glm::normalize(glm::vec3(0.6f, 0.45f, 1.0f)) * distance;
		camera.NearPlane = std::max((distance - radius) * 0.5f, 0.001f);
		camera.LookAt(bounds.GetCenter());

		Device& device = Device::Get();
		const Ref<Texture> picture = device.CreateTexture(
			{ .Format = TextureFormat::RGBA8, .Width = Size, .Height = Size, .MipLevels = 1, .Name = assetName });
		const Ref<Framebuffer> target = device.CreateFramebuffer({ .Colors = { { picture } }, .Name = "Thumbnail" });
		m_Renderer.Render(scene, camera, target.get());
		m_Items[assetName] = { .Picture = picture, .Version = AssetManager::GetVersion(asset) };
		return true;
	}

}

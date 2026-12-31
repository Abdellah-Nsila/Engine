// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EntityTemplates.h"
#include "Icons.h"
#include "Widgets.h"

#include <array>

using namespace Engine;

namespace Editor
{

	namespace
	{

		template <const AssetHandle& Shape>
		void AddShape(Entity entity)
		{
			entity.Add<MeshComponent>({ .Mesh = Shape });
		}

		template <typename Light>
		void AddLight(Entity entity)
		{
			entity.Add<Light>();
			// Without this, it would shine to the side.
			if constexpr (!std::same_as<Light, PointLightComponent>)
				entity.GetTransform().LookAlong({ -0.5f, -1.0f, -0.6f });
		}

		constexpr std::array templates = {
			EntityTemplate{ "Empty", Icon::Component, true, true, false, [](Entity) {} },
			EntityTemplate{ "Box", Icon::Box, true, false, true, AddShape<BasicShapes::Box> },
			EntityTemplate{ "Sphere", Icon::Box, true, false, false, AddShape<BasicShapes::Sphere> },
			EntityTemplate{ "Cylinder", Icon::Box, true, false, false, AddShape<BasicShapes::Cylinder> },
			EntityTemplate{ "Cone", Icon::Box, true, false, false, AddShape<BasicShapes::Cone> },
			EntityTemplate{ "Capsule", Icon::Box, true, false, false, AddShape<BasicShapes::Capsule> },
			EntityTemplate{ "Plane", Icon::Box, true, false, false, AddShape<BasicShapes::Plane> },
			EntityTemplate{ "Sun", Icon::Sun, true, false, true, AddLight<SunLightComponent> },
			EntityTemplate{ "Point light", Icon::PointLight, true, false, false, AddLight<PointLightComponent> },
			EntityTemplate{ "Spot light", Icon::SpotLight, true, false, false, AddLight<SpotLightComponent> },
			EntityTemplate{ "Sprite", Icon::Image, true, true, true,
							[](Entity entity) { entity.Add<SpriteComponent>(); } },
			EntityTemplate{ "Text", Icon::Text, true, true, false, [](Entity entity) { entity.Add<TextComponent>(); } },
			EntityTemplate{ "Camera", Icon::Camera, true, false, true,
							[](Entity entity) { entity.Add<CameraComponent>(); } },
			EntityTemplate{ "2D camera", Icon::Camera, false, true, true, [](Entity entity)
							{ entity.Add<CameraComponent>({ .View = CameraComponent::ViewType::Flat }); } },
			EntityTemplate{ "Sound", Icon::Audio, true, true, false,
							[](Entity entity) { entity.Add<SoundSourceComponent>(); } },
			EntityTemplate{ "Particles", Icon::Particles, true, true, false,
							[](Entity entity) { entity.Add<ParticleEmitterComponent>(); } },
		};

	}

	std::span<const EntityTemplate> GetEntityTemplates()
	{
		return templates;
	}

	bool CanBePlaced(AssetType type)
	{
		return type == AssetType::Scene || type == AssetType::Mesh || type == AssetType::Texture ||
			   type == AssetType::Sound;
	}

	Entity CreateFromAsset(Scene& scene, AssetHandle asset, Entity parent)
	{
		const std::string& name = AssetManager::GetName(asset);
		const std::string fileName = Widgets::GetShortName(name);
		const std::string title = fileName.substr(0, fileName.rfind('.'));
		switch (AssetManager::GetType(name))
		{
			case AssetType::Scene:
			{
				const Ref<Scene> model = AssetManager::Load<Scene>(asset);
				return model ? scene.Instantiate(*model, parent) : Entity();
			}
			case AssetType::Mesh:
			{
				Entity entity = scene.CreateEntity(title, parent);
				entity.Add<MeshComponent>({ .Mesh = asset });
				return entity;
			}
			case AssetType::Texture:
			{
				Entity entity = scene.CreateEntity(title, parent);
				entity.Add<SpriteComponent>({ .Image = asset });
				return entity;
			}
			case AssetType::Sound:
			{
				Entity entity = scene.CreateEntity(title, parent);
				entity.Add<SoundSourceComponent>({ .Sound = asset });
				return entity;
			}
			default: return {};
		}
	}

}

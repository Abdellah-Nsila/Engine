// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/ComponentRegistry.h"
#include "Engine/Audio/SoundSourceComponent.h"
#include "Engine/Core/Log.h"
#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/ParticleEmitterComponent.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/UnknownComponents.h"

namespace Engine
{

	static std::vector<Scope<ComponentType>>& GetList()
	{
		static std::vector<Scope<ComponentType>> s_List;
		return s_List;
	}

	void ComponentRegistry::RegisterEngineTypes()
	{
		static bool s_IsDone = false;
		if (std::exchange(s_IsDone, true))
			return;
		Register<TransformComponent>("Transform");
		Register<CameraComponent>("Camera");
		Register<MeshComponent>("Mesh");
		Register<SunLightComponent>("SunLight");
		Register<PointLightComponent>("PointLight");
		Register<SpotLightComponent>("SpotLight");
		Register<SpriteComponent>("Sprite");
		Register<TextComponent>("Text");
		Register<ParticleEmitterComponent>("ParticleEmitter");
		Register<RigidBodyComponent>("RigidBody");
		Register<ColliderComponent>("Collider");
		Register<RigidBody2DComponent>("RigidBody2D");
		Register<Collider2DComponent>("Collider2D");
		Register<SoundSourceComponent>("SoundSource");
		Register<UnknownComponents>("Unknown"); // Not saved by itself, but copied with its entity
	}

	std::span<const Scope<ComponentType>> ComponentRegistry::GetTypes()
	{
		RegisterEngineTypes();
		return GetList();
	}

	const ComponentType* ComponentRegistry::Find(std::string_view name)
	{
		for (const Scope<ComponentType>& type : GetTypes())
		{
			if (type->Name == name)
				return type.get();
		}
		return nullptr;
	}

	ComponentType& ComponentRegistry::AddType(ComponentType type)
	{
		return *GetList().emplace_back(CreateScope<ComponentType>(std::move(type)));
	}

	void ComponentRegistry::Rename(ComponentType& type, std::string name)
	{
		if (type.Name == name)
			return;
		if (Find(name))
			ENGINE_CORE_ERROR("There are two components with the name '{}'. Scene files will mix them up.", name);
		type.Name = std::move(name);
	}

}

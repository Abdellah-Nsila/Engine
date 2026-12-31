// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Core/Timestep.h"

#include <span>
#include <string>
#include <string_view>

namespace Engine
{

	class Entity;
	class FieldVisitor;
	class Scene;
	struct Contact;

	// What the engine can do with a component without knowing its C++ type. Functions that do
	// not exist for a type are null.
	struct ComponentType
	{
			std::string Name; // In scene files and in the editor

			bool (*Has)(Entity entity) = nullptr;
			void (*Add)(Entity entity) = nullptr;
			void (*Remove)(Entity entity) = nullptr;
			void (*Copy)(Entity from, Entity to) = nullptr;
			// Only components with this function are saved and shown in the editor.
			void (*VisitFields)(Entity entity, FieldVisitor& fields) = nullptr;

			// Call the function of the same name for every component of this type.
			void (*Start)(Scene& scene) = nullptr;
			void (*FixedUpdate)(Scene& scene, Timestep step) = nullptr;
			void (*Update)(Scene& scene, Timestep timestep) = nullptr;
			void (*Destroy)(Scene& scene) = nullptr;
			// The same for one component. It does nothing if the component has not started yet.
			void (*DestroyOne)(Entity entity) = nullptr;
			void (*ContactBegin)(Entity entity, const Contact& contact) = nullptr;
			void (*ContactEnd)(Entity entity, const Contact& contact) = nullptr;
	};

	// All types of components. Those of the engine are always there. Register the ones of your
	// game when it starts, or scene files cannot contain them:
	//
	//   ComponentRegistry::Register<Spin>("Spin");
	//
	// Components are updated in the order of registration: first everything that has the first
	// type, then everything that has the second one. Within a type, the order can be any.
	class ComponentRegistry
	{
		public:
			template <typename T>
			static void Register(std::string name);

			[[nodiscard]] static std::span<const Scope<ComponentType>> GetTypes();
			// Null if no component has this name.
			[[nodiscard]] static const ComponentType* Find(std::string_view name);

			// Registers the type under its C++ name if nobody did it yet.
			template <typename T>
			static const ComponentType& GetType();

		private:
			template <typename T>
			static ComponentType* s_Type;

			template <typename T>
			static ComponentType CreateType();

			static void RegisterEngineTypes();
			static ComponentType& AddType(ComponentType type);
			static void Rename(ComponentType& type, std::string name);
	};

	template <typename T>
	ComponentType* ComponentRegistry::s_Type = nullptr;

}

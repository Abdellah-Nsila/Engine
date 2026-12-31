// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Assert.h"
#include "Engine/Core/Base.h"
#include "Engine/Core/Timestep.h"
#include "Engine/Core/UUID.h"
#include "Engine/Scene/ComponentRegistry.h"
#include "Engine/Scene/FieldVisitor.h"
#include "Engine/Scene/SceneSettings.h"

#include <concepts>
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include <entt/entity/registry.hpp>
#include <glm/mat4x4.hpp>

namespace Engine
{

	class ContactList;
	class EntityRange;
	class PhysicsWorld;
	class PhysicsWorld2D;
	class Scene;
	template <typename Library>
	class SceneBodies;
	struct Contact;
	struct TransformComponent;

	// One thing in a scene: a car, a lamp, a sound. It is only a name and a place, and gets
	// everything else from its components. This class is as small as a pointer and works like
	// one: copies refer to the same entity, and it must not be used after the scene is gone.
	class Entity
	{
		public:
			// No entity
			Entity() = default;

			// False for "no entity" and for one that was destroyed.
			[[nodiscard]] explicit operator bool() const;

			// Adds a component, or replaces the one that is already there:
			//
			//   entity.Add<PointLightComponent>({ .Intensity = 5.0f });
			template <typename T>
			T& Add(T component = {});
			// The component must exist. The reference is valid until a component of the same type
			// is removed from any entity, so do not keep it for the next frame.
			template <typename T>
			[[nodiscard]] T& Get() const;
			// Null if the entity has no such component.
			template <typename T>
			[[nodiscard]] T* TryGet() const;
			template <typename T>
			[[nodiscard]] bool Has() const;
			template <typename T>
			void Remove();

			// Stays the same after saving and loading. Keep this and not an Entity in a component.
			[[nodiscard]] UUID GetId() const;
			[[nodiscard]] const std::string& GetName() const;
			void SetName(std::string name);

			// The place relative to the parent
			[[nodiscard]] TransformComponent& GetTransform() const;
			// The place in the world. This follows all parents, so call it only once per use.
			[[nodiscard]] glm::mat4 GetWorldTransform() const;
			void SetWorldTransform(const glm::mat4& transform);
			// Where the entity is drawn in this frame. Things that move in fixed updates are drawn
			// between their last two places, because frames come at other times. A camera that
			// follows such a thing has to use this place, or the thing seems to shake.
			[[nodiscard]] glm::mat4 GetSmoothTransform() const;

			// Children move with their parent and disappear with it.
			[[nodiscard]] Entity GetParent() const;
			[[nodiscard]] EntityRange GetChildren() const;
			// The entity becomes the last child and stays at its place in the world. No entity as
			// parent puts it at the top of the scene. Fails if the parent is below this entity.
			bool SetParent(Entity parent);
			[[nodiscard]] bool IsBelow(Entity other) const;

			// Removes the entity and all its children. During an update, this happens when the
			// update ends.
			void Destroy();

			[[nodiscard]] Scene& GetScene() const { return *m_Scene; }

			bool operator==(const Entity&) const = default;

		private:
			friend class ComponentRegistry;
			friend class EntityRange;
			friend class Scene;
			template <typename Library>
			friend class SceneBodies;

			Entity(entt::entity number, Scene* scene) : m_Number(number), m_Scene(scene) {}

			entt::entity m_Number = entt::null;
			Scene* m_Scene = nullptr;
	};

	// Entities one after the other, for loops: for (Entity child : entity.GetChildren()).
	// The loop may destroy or move its current entity.
	class EntityRange
	{
		public:
			class Iterator
			{
				public:
					using value_type = Entity;
					using difference_type = std::ptrdiff_t;

					Iterator() = default;
					explicit Iterator(Entity first);

					[[nodiscard]] Entity operator*() const { return m_Current; }
					Iterator& operator++();
					Iterator operator++(int);
					bool operator==(const Iterator& other) const { return m_Current == other.m_Current; }

				private:
					Entity m_Current;
					Entity m_Next;
			};

			[[nodiscard]] Iterator begin() const { return Iterator(m_First); }
			[[nodiscard]] Iterator end() const { return Iterator(); }
			[[nodiscard]] bool IsEmpty() const { return begin() == end(); }

		private:
			friend class Entity;
			friend class Scene;

			explicit EntityRange(Entity first) : m_First(first) {}

			Entity m_First;
	};

	// A world made of entities: a level, a menu, or a part that is used again and again.
	//
	//   Scene scene;
	//   Entity ball = scene.CreateEntity("Ball");
	//   ball.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere });
	//   ball.GetTransform().Position.y = 3.0f;
	//
	// Components can contain logic. The scene calls these functions if they exist:
	//
	//   struct Spin
	//   {
	//       float Speed = 1.0f;
	//
	//       void OnStart(Entity entity);                          // Before the first update
	//       void OnFixedUpdate(Entity entity, Timestep step);     // For physics and movement
	//       void OnUpdate(Entity entity, Timestep timestep);      // Once per frame
	//       void OnDestroy(Entity entity);                        // If it was started
	//       void OnContactBegin(Entity entity, const Contact& contact); // See Contact
	//       void OnContactEnd(Entity entity, const Contact& contact);
	//       void VisitFields(FieldVisitor& fields);               // Makes it part of scene files
	//   };
	class Scene
	{
		public:
			explicit Scene(std::string name = "Scene");
			~Scene();

			Scene(const Scene&) = delete;
			Scene& operator=(const Scene&) = delete;

			std::string Name;
			SceneSettings Settings;

			Entity CreateEntity(std::string name = "Entity", Entity parent = {});
			// With an id from a file. If the id is taken, the entity gets another one.
			Entity CreateEntity(UUID id, std::string name, Entity parent = {});

			// No entity if there is none with this id.
			[[nodiscard]] Entity FindEntity(UUID id);
			// The first one with this name. This looks at all entities, so keep the result.
			[[nodiscard]] Entity FindEntity(std::string_view name);
			// The first active one in the tree, or no entity.
			[[nodiscard]] Entity FindActiveCamera();

			// True if the active camera shows a 2D scene, where only x and y count.
			[[nodiscard]] bool IsFlat();

			// Calls the function for every entity that has all of the components:
			//
			//   scene.Each<TransformComponent, Spin>([](Entity entity, TransformComponent& transform, Spin& spin) {});
			//
			// The function may leave out the entity. The order can be any.
			template <typename... Components, typename Function>
			void Each(Function&& function);

			// Those without a parent
			[[nodiscard]] EntityRange GetRootEntities();
			[[nodiscard]] size_t GetEntityCount() const { return m_EntitiesById.size(); }

			// Call the functions of the components. A scene that is only edited needs none of them.
			// Physics moves things at the end of the fixed update.
			void FixedUpdate(Timestep step);
			void Update(Timestep timestep);

			// To search with rays and to push things. The components do everything else.
			[[nodiscard]] PhysicsWorld& GetPhysics();
			[[nodiscard]] PhysicsWorld2D& GetPhysics2D();

			// Calculates every WorldTransformComponent. SceneRenderer does this before it draws.
			void UpdateWorldTransforms();

			// An independent copy with the same ids, for example to play a scene and return to it.
			// The components of the copy have not started yet.
			[[nodiscard]] Scope<Scene> Copy() const;
			// Puts a copy of another scene into this one, with new ids. Use it for everything that
			// appears many times, such as a car. Returns the entity that contains all others.
			Entity Instantiate(const Scene& source, Entity parent = {});
			// Copies an entity with everything below it. The copy has the same parent.
			Entity Duplicate(Entity entity);
			// The opposite of Instantiate: a new scene that contains only this entity.
			[[nodiscard]] Scope<Scene> Extract(Entity entity) const;

		private:
			friend class ComponentRegistry;
			friend class ContactList;
			friend class Entity;
			friend class EntityRange;
			template <typename Library>
			friend class SceneBodies;

			struct IdComponent
			{
					UUID Id;
			};

			struct NameComponent
			{
					std::string Name;
			};

			// The neighbours in the tree of entities. The children of one parent are a linked list,
			// which keeps their order and makes every change fast.
			struct TreeComponent
			{
					entt::entity Parent = entt::null;
					entt::entity FirstChild = entt::null;
					entt::entity LastChild = entt::null;
					entt::entity Previous = entt::null;
					entt::entity Next = entt::null;
			};

			struct MotionComponent; // See MotionComponent.h

			// Marks a component whose OnStart was called.
			template <typename T>
			struct StartedComponent
			{
			};

			// While one exists, nothing disappears from the scene.
			class Busy
			{
				public:
					explicit Busy(Scene& scene) : m_Scene(scene) { m_Scene.m_BusyDepth++; }
					~Busy()
					{
						if (--m_Scene.m_BusyDepth == 0)
							m_Scene.RemoveWaiting();
					}

					Busy(const Busy&) = delete;
					Busy& operator=(const Busy&) = delete;

				private:
					Scene& m_Scene;
			};

			struct WaitingComponent
			{
					entt::entity Number;
					const ComponentType* Type;
			};

			using IdMap = std::unordered_map<UUID, UUID>;

			// Entity gives write access like a pointer. Functions with a constant scene only read.
			[[nodiscard]] Entity GetHandle(entt::entity number) const
			{
				return number == entt::null ? Entity() : Entity(number, const_cast<Scene*>(this));
			}

			// Everything that every entity has. The constant EnTT registry expects that a whole type can
			// be missing, and GCC warns about that.
			template <typename T>
			[[nodiscard]] const T& Read(entt::entity number) const
			{
				return const_cast<entt::registry&>(m_Registry).get<T>(number);
			}

			// Calls function(type) for all types of components. The function may register new ones.
			template <typename Function>
			static void ForTypes(Function&& function);
			// Calls function(entity, component) for all components of a type. They are in the order in
			// which they were added, until one is removed: then the last one takes its place.
			// New ones have to wait for the next call.
			template <typename T, typename Function>
			void ForAll(Function&& function);
			// The same without those that wait for OnStart.
			template <typename T, typename Function>
			void ForStarted(Function&& function);

			// Calls function(number) for an entity and everything below it, parents first.
			template <typename Function>
			void ForTree(entt::entity root, Function&& function) const;

			void Link(entt::entity number, entt::entity parent);
			void Unlink(entt::entity number);
			void DestroyNow(entt::entity number);
			void RemoveWaiting();
			void StartComponents();
			[[nodiscard]] bool NeedsPhysics() const;
			[[nodiscard]] bool NeedsPhysics2D() const;
			void SendContact(entt::entity number, entt::entity other, Contact contact, bool isBegin);
			// The transform between the last two fixed updates, or the real one if the game changed it.
			[[nodiscard]] glm::mat4 GetSmoothMatrix(entt::entity number) const;

			// Copies one entity with everything below it. The map gets the new id for every old one.
			Entity CopyTree(const Scene& source, entt::entity root, Entity parent, bool keepIds, IdMap& newIds);
			void ReplaceIds(entt::entity root, const IdMap& newIds);

			// Bodies disappear with their components, so the worlds have to outlive the registry.
			Scope<PhysicsWorld> m_Physics;
			Scope<PhysicsWorld2D> m_Physics2D;
			entt::registry m_Registry;
			std::unordered_map<UUID, entt::entity> m_EntitiesById;
			entt::entity m_FirstRoot = entt::null;
			entt::entity m_LastRoot = entt::null;

			int m_BusyDepth = 0;
			std::vector<entt::entity> m_WaitingEntities; // To be destroyed
			std::vector<WaitingComponent> m_WaitingComponents; // To be removed
			std::vector<entt::entity> m_TransformStack;
			float m_FixedStep = 0.0f;
			float m_TimeSinceFixedUpdate = 0.0f;
			float m_MotionPart = 1.0f; // 0 draws things before the last fixed update, 1 after it.
	};

	// ---- The templates ------------------------------------------------------------------------

	namespace ComponentFunctions
	{

		// Finds functions with a wrong signature, which would otherwise never be called.
		template <typename T>
		concept MentionsOnStart = requires { &T::OnStart; };
		template <typename T>
		concept MentionsOnFixedUpdate = requires { &T::OnFixedUpdate; };
		template <typename T>
		concept MentionsOnUpdate = requires { &T::OnUpdate; };
		template <typename T>
		concept MentionsOnDestroy = requires { &T::OnDestroy; };
		template <typename T>
		concept MentionsOnContactBegin = requires { &T::OnContactBegin; };
		template <typename T>
		concept MentionsOnContactEnd = requires { &T::OnContactEnd; };
		template <typename T>
		concept MentionsVisitFields = requires { &T::VisitFields; };

		template <typename T>
		concept HasOnStart = requires(T& component, Entity entity) { component.OnStart(entity); };
		template <typename T>
		concept HasOnFixedUpdate =
			requires(T& component, Entity entity, Timestep step) { component.OnFixedUpdate(entity, step); };
		template <typename T>
		concept HasOnUpdate =
			requires(T& component, Entity entity, Timestep timestep) { component.OnUpdate(entity, timestep); };
		template <typename T>
		concept HasOnDestroy = requires(T& component, Entity entity) { component.OnDestroy(entity); };
		template <typename T>
		concept HasOnContactBegin = requires(T& component, Entity entity, const Contact& contact) {
			component.OnContactBegin(entity, contact);
		};
		template <typename T>
		concept HasOnContactEnd =
			requires(T& component, Entity entity, const Contact& contact) { component.OnContactEnd(entity, contact); };

		// Only these need to know whether they have started.
		template <typename T>
		concept HasBeginning = HasOnStart<T> || HasOnDestroy<T>;

	}

	template <typename T>
	T& Entity::Add(T component)
	{
		static_assert(std::move_constructible<T>);
		ENGINE_CORE_ASSERT(*this, "The entity does not exist.");
		const ComponentType& type = ComponentRegistry::GetType<T>();
		if (type.DestroyOne)
		{
			// The old component may destroy the entity. That has to wait until the next update ends,
			// because the caller gets a reference to the new component.
			m_Scene->m_BusyDepth++;
			type.DestroyOne(*this);
			m_Scene->m_BusyDepth--;
		}
		if constexpr (ComponentFunctions::HasBeginning<T>)
			m_Scene->m_Registry.remove<Scene::StartedComponent<T>>(m_Number);
		std::erase_if(
			m_Scene->m_WaitingComponents, [&](const Scene::WaitingComponent& waiting)
			{ return waiting.Number == m_Number && waiting.Type == &type; });
		return m_Scene->m_Registry.emplace_or_replace<T>(m_Number, std::move(component));
	}

	template <typename T>
	T& Entity::Get() const
	{
		ENGINE_CORE_ASSERT(Has<T>(), "The entity has no such component.");
		return m_Scene->m_Registry.get<T>(m_Number);
	}

	template <typename T>
	T* Entity::TryGet() const
	{
		ENGINE_CORE_ASSERT(*this, "The entity does not exist.");
		return m_Scene->m_Registry.try_get<T>(m_Number);
	}

	template <typename T>
	bool Entity::Has() const
	{
		ENGINE_CORE_ASSERT(*this, "The entity does not exist.");
		return m_Scene->m_Registry.all_of<T>(m_Number);
	}

	template <typename T>
	void Entity::Remove()
	{
		static_assert(!std::same_as<T, TransformComponent>, "Every entity needs a transform.");
		if (!Has<T>())
			return;
		const ComponentType& type = ComponentRegistry::GetType<T>();
		if (m_Scene->m_BusyDepth > 0)
			m_Scene->m_WaitingComponents.push_back({ m_Number, &type });
		else
			type.Remove(*this);
	}

	template <typename... Components, typename Function>
	void Scene::Each(Function&& function)
	{
		const Busy busy(*this);
		m_Registry.view<Components...>().each(
			[&](entt::entity number, Components&... components)
			{
				if constexpr (std::invocable<Function&, Entity, Components&...>)
					function(Entity(number, this), components...);
				else
					function(components...);
			});
	}

	template <typename Function>
	void Scene::ForTypes(Function&& function)
	{
		for (size_t i = 0; i < ComponentRegistry::GetTypes().size(); i++)
			function(*ComponentRegistry::GetTypes()[i]);
	}

	template <typename T, typename Function>
	void Scene::ForAll(Function&& function)
	{
		auto& storage = m_Registry.storage<T>();
		const size_t count = storage.size();
		for (size_t i = 0; i < count; i++)
		{
			const entt::entity number = storage.data()[i];
			function(Entity(number, this), storage.get(number));
		}
	}

	template <typename T, typename Function>
	void Scene::ForStarted(Function&& function)
	{
		ForAll<T>(
			[&](Entity entity, T& component)
			{
				if constexpr (ComponentFunctions::HasBeginning<T>)
				{
					if (!m_Registry.all_of<StartedComponent<T>>(entity.m_Number))
						return;
				}
				function(entity, component);
			});
	}

	template <typename Function>
	void Scene::ForTree(entt::entity root, Function&& function) const
	{
		entt::entity current = root;
		while (true)
		{
			function(current);
			const TreeComponent* tree = &Read<TreeComponent>(current);
			if (tree->FirstChild != entt::null)
			{
				current = tree->FirstChild;
				continue;
			}
			while (current != root && tree->Next == entt::null)
			{
				current = tree->Parent;
				tree = &Read<TreeComponent>(current);
			}
			if (current == root)
				return;
			current = tree->Next;
		}
	}

	template <typename T>
	ComponentType ComponentRegistry::CreateType()
	{
		using namespace ComponentFunctions;
		static_assert(HasOnStart<T> || !MentionsOnStart<T>, "OnStart must be public and have the parameter (Entity).");
		static_assert(
			HasOnFixedUpdate<T> || !MentionsOnFixedUpdate<T>,
			"OnFixedUpdate must be public and have the parameters (Entity, Timestep).");
		static_assert(
			HasOnUpdate<T> || !MentionsOnUpdate<T>,
			"OnUpdate must be public and have the parameters (Entity, Timestep).");
		static_assert(
			HasOnDestroy<T> || !MentionsOnDestroy<T>, "OnDestroy must be public and have the parameter (Entity).");
		static_assert(
			(HasOnContactBegin<T> || !MentionsOnContactBegin<T>) && (HasOnContactEnd<T> || !MentionsOnContactEnd<T>),
			"OnContactBegin and OnContactEnd must be public and have the parameters (Entity, const Contact&).");
		static_assert(
			HasFields<T> || !MentionsVisitFields<T>,
			"VisitFields must be public and have the parameter (FieldVisitor&).");

		ComponentType type;
		type.Has = [](Entity entity) { return entity.Has<T>(); };
		if constexpr (std::default_initializable<T>)
			type.Add = [](Entity entity) { entity.Add<T>(); };
		type.Remove = [](Entity entity)
		{
			Scene& scene = entity.GetScene();
			const Scene::Busy busy(scene); // OnDestroy may destroy the entity.
			if constexpr (HasOnDestroy<T>)
				GetType<T>().DestroyOne(entity);
			if constexpr (HasBeginning<T>)
				scene.m_Registry.remove<Scene::StartedComponent<T>>(entity.m_Number);
			scene.m_Registry.remove<T>(entity.m_Number);
		};
		if constexpr (std::copy_constructible<T>)
			type.Copy = [](Entity from, Entity to) { to.Add<T>(from.Get<T>()); };
		if constexpr (HasFields<T>)
			type.VisitFields = [](Entity entity, FieldVisitor& fields) { entity.Get<T>().VisitFields(fields); };

		if constexpr (HasBeginning<T>)
		{
			type.Start = [](Scene& scene)
			{
				scene.ForAll<T>(
					[&](Entity entity, T& component)
					{
						if (scene.m_Registry.all_of<Scene::StartedComponent<T>>(entity.m_Number))
							return;
						scene.m_Registry.emplace<Scene::StartedComponent<T>>(entity.m_Number);
						if constexpr (HasOnStart<T>)
							component.OnStart(entity);
					});
			};
		}
		if constexpr (HasOnFixedUpdate<T>)
			type.FixedUpdate = [](Scene& scene, Timestep step)
			{ scene.ForStarted<T>([&](Entity entity, T& component) { component.OnFixedUpdate(entity, step); }); };
		if constexpr (HasOnUpdate<T>)
			type.Update = [](Scene& scene, Timestep timestep)
			{ scene.ForStarted<T>([&](Entity entity, T& component) { component.OnUpdate(entity, timestep); }); };
		if constexpr (HasOnDestroy<T>)
		{
			type.Destroy = [](Scene& scene)
			{ scene.ForStarted<T>([&](Entity entity, T& component) { component.OnDestroy(entity); }); };
			type.DestroyOne = [](Entity entity)
			{
				if (entity.GetScene().m_Registry.template all_of<T, Scene::StartedComponent<T>>(entity.m_Number))
					entity.Get<T>().OnDestroy(entity);
			};
		}
		// Things can touch before a component has started, for example if it was just added.
		[[maybe_unused]] static constexpr auto hasStarted = [](Entity entity)
		{
			if constexpr (HasBeginning<T>)
				return entity.GetScene().m_Registry.template all_of<Scene::StartedComponent<T>>(entity.m_Number);
			else
				return true;
		};
		if constexpr (HasOnContactBegin<T>)
			type.ContactBegin = [](Entity entity, const Contact& contact)
			{
				if (hasStarted(entity))
					entity.Get<T>().OnContactBegin(entity, contact);
			};
		if constexpr (HasOnContactEnd<T>)
			type.ContactEnd = [](Entity entity, const Contact& contact)
			{
				if (hasStarted(entity))
					entity.Get<T>().OnContactEnd(entity, contact);
			};
		return type;
	}

	template <typename T>
	void ComponentRegistry::Register(std::string name)
	{
		RegisterEngineTypes();
		if (!s_Type<T>)
			s_Type<T> = &AddType(CreateType<T>());
		Rename(*s_Type<T>, std::move(name));
	}

	template <typename T>
	const ComponentType& ComponentRegistry::GetType()
	{
		if (!s_Type<T>) [[unlikely]]
		{
			RegisterEngineTypes();
			if (!s_Type<T>)
			{
				s_Type<T> = &AddType(CreateType<T>());
				const std::string_view name = entt::type_name<T>::value();
				Rename(*s_Type<T>, std::string(name.substr(name.rfind(':') + 1)));
			}
		}
		return *s_Type<T>;
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Audio/SoundSourceComponent.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"
#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Physics/PhysicsWorld.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/MotionComponent.h"
#include "Engine/Scene/ParticleEmitterComponent.h"

namespace Engine
{

	namespace
	{

		// Changes the ids of other entities in a component.
		class IdReplacer : public FieldVisitor
		{
			public:
				explicit IdReplacer(const std::unordered_map<UUID, UUID>& newIds) : m_NewIds(newIds) {}

			protected:
				void OnEntity(std::string_view /*name*/, UUID& entity) override
				{
					// An entity outside of the copied part keeps its id.
					const auto found = m_NewIds.find(entity);
					if (found != m_NewIds.end())
						entity = found->second;
				}

			private:
				const std::unordered_map<UUID, UUID>& m_NewIds;
		};

	}

	// ---- Entity --------------------------------------------------------------------------------

	Entity::operator bool() const
	{
		return m_Scene && m_Scene->m_Registry.valid(m_Number);
	}

	UUID Entity::GetId() const
	{
		return Get<Scene::IdComponent>().Id;
	}

	const std::string& Entity::GetName() const
	{
		return Get<Scene::NameComponent>().Name;
	}

	void Entity::SetName(std::string name)
	{
		Get<Scene::NameComponent>().Name = std::move(name);
	}

	TransformComponent& Entity::GetTransform() const
	{
		return Get<TransformComponent>();
	}

	glm::mat4 Entity::GetWorldTransform() const
	{
		glm::mat4 matrix = GetTransform().GetMatrix();
		for (Entity parent = GetParent(); parent; parent = parent.GetParent())
			matrix = parent.GetTransform().GetMatrix() * matrix;
		return matrix;
	}

	// Something without size has no inverse. Its scale counts as 1 then, so its children are at the
	// right place when it grows.
	static glm::mat4 InvertPlace(const glm::mat4& place)
	{
		if (std::abs(glm::determinant(glm::mat3(place))) > 1.0e-16f)
			return glm::inverse(place);
		TransformComponent parts;
		parts.SetMatrix(place);
		for (int i = 0; i < 3; i++)
		{
			if (std::abs(parts.Scale[i]) < 1.0e-5f)
				parts.Scale[i] = 1.0f;
		}
		return glm::inverse(parts.GetMatrix());
	}

	void Entity::SetWorldTransform(const glm::mat4& transform)
	{
		const Entity parent = GetParent();
		GetTransform().SetMatrix(parent ? InvertPlace(parent.GetWorldTransform()) * transform : transform);
	}

	glm::mat4 Entity::GetSmoothTransform() const
	{
		glm::mat4 matrix = m_Scene->GetSmoothMatrix(m_Number);
		for (Entity parent = GetParent(); parent; parent = parent.GetParent())
			matrix = m_Scene->GetSmoothMatrix(parent.m_Number) * matrix;
		return matrix;
	}

	Entity Entity::GetParent() const
	{
		return m_Scene->GetHandle(Get<Scene::TreeComponent>().Parent);
	}

	EntityRange Entity::GetChildren() const
	{
		return EntityRange(m_Scene->GetHandle(Get<Scene::TreeComponent>().FirstChild));
	}

	bool Entity::SetParent(Entity parent)
	{
		ENGINE_CORE_ASSERT(!parent || &parent.GetScene() == m_Scene, "The parent is in another scene.");
		if (!parent) // Also if it was destroyed
			parent = {};
		if (parent && (parent == *this || parent.IsBelow(*this)))
		{
			ENGINE_CORE_WARN("'{}' cannot be a child of '{}', which is below it.", GetName(), parent.GetName());
			return false;
		}
		if (parent == GetParent())
			return true;
		const glm::mat4 place = GetWorldTransform();
		m_Scene->Unlink(m_Number);
		m_Scene->Link(m_Number, parent.m_Number);
		SetWorldTransform(place);
		return true;
	}

	bool Entity::IsBelow(Entity other) const
	{
		for (Entity parent = GetParent(); parent; parent = parent.GetParent())
		{
			if (parent == other)
				return true;
		}
		return false;
	}

	void Entity::Destroy()
	{
		ENGINE_CORE_ASSERT(*this, "The entity does not exist.");
		if (m_Scene->m_BusyDepth > 0)
			m_Scene->m_WaitingEntities.push_back(m_Number);
		else
			m_Scene->DestroyNow(m_Number);
	}

	// ---- EntityRange ---------------------------------------------------------------------------

	EntityRange::Iterator::Iterator(Entity first) : m_Next(first)
	{
		++*this;
	}

	EntityRange::Iterator& EntityRange::Iterator::operator++()
	{
		// Look ahead, because the loop may destroy the current entity.
		m_Current = m_Next;
		if (m_Current)
			m_Next = m_Current.m_Scene->GetHandle(m_Current.Get<Scene::TreeComponent>().Next);
		return *this;
	}

	EntityRange::Iterator EntityRange::Iterator::operator++(int)
	{
		const Iterator old = *this;
		++*this;
		return old;
	}

	// ---- Scene ---------------------------------------------------------------------------------

	Scene::Scene(std::string name) : Name(std::move(name)) {}

	Scene::~Scene()
	{
		const Busy busy(*this);
		ForTypes(
			[this](const ComponentType& type)
			{
				if (type.Destroy)
					type.Destroy(*this);
			});
		// The scene goes away as a whole.
		m_WaitingEntities.clear();
		m_WaitingComponents.clear();
	}

	Entity Scene::CreateEntity(std::string name, Entity parent)
	{
		return CreateEntity(UUID(), std::move(name), parent);
	}

	Entity Scene::CreateEntity(UUID id, std::string name, Entity parent)
	{
		ENGINE_CORE_ASSERT(!parent || &parent.GetScene() == this, "The parent is in another scene.");
		if (!id.IsValid() || m_EntitiesById.contains(id))
		{
			ENGINE_CORE_WARN("The id {} of '{}' is taken or invalid. It gets a new one.", id.GetValue(), name);
			id = UUID();
		}
		const entt::entity number = m_Registry.create();
		m_Registry.emplace<IdComponent>(number, id);
		m_Registry.emplace<NameComponent>(number, std::move(name));
		m_Registry.emplace<TransformComponent>(number);
		m_Registry.emplace<WorldTransformComponent>(number);
		m_Registry.emplace<TreeComponent>(number);
		m_EntitiesById.emplace(id, number);
		Link(number, parent ? parent.m_Number : entt::null);
		return Entity(number, this);
	}

	Entity Scene::FindEntity(UUID id)
	{
		const auto found = m_EntitiesById.find(id);
		return found == m_EntitiesById.end() ? Entity() : Entity(found->second, this);
	}

	Entity Scene::FindEntity(std::string_view name)
	{
		Entity result;
		ForAll<NameComponent>(
			[&](Entity entity, const NameComponent& component)
			{
				if (!result && component.Name == name)
					result = entity;
			});
		return result;
	}

	bool Scene::IsFlat()
	{
		const Entity camera = FindActiveCamera();
		return camera && camera.Get<CameraComponent>().View == CameraComponent::ViewType::Flat;
	}

	Entity Scene::FindActiveCamera()
	{
		Entity result;
		int count = 0;
		ForAll<CameraComponent>(
			[&](Entity entity, const CameraComponent& camera)
			{
				if (!camera.IsActive)
					return;
				result = entity;
				count++;
			});
		if (count < 2)
			return result;

		// Only the order in the tree is the same in every copy of the scene.
		result = {};
		for (Entity root = GetHandle(m_FirstRoot); root && !result;
			 root = GetHandle(m_Registry.get<TreeComponent>(root.m_Number).Next))
		{
			ForTree(
				root.m_Number,
				[&](entt::entity number)
				{
					const CameraComponent* camera = result ? nullptr : m_Registry.try_get<CameraComponent>(number);
					if (camera && camera->IsActive)
						result = GetHandle(number);
				});
		}
		return result;
	}

	EntityRange Scene::GetRootEntities()
	{
		return EntityRange(GetHandle(m_FirstRoot));
	}

	void Scene::Link(entt::entity number, entt::entity parent)
	{
		TreeComponent& tree = m_Registry.get<TreeComponent>(number);
		TreeComponent* above = parent == entt::null ? nullptr : &m_Registry.get<TreeComponent>(parent);
		entt::entity& first = above ? above->FirstChild : m_FirstRoot;
		entt::entity& last = above ? above->LastChild : m_LastRoot;
		tree.Parent = parent;
		tree.Previous = last;
		tree.Next = entt::null;
		if (last == entt::null)
			first = number;
		else
			m_Registry.get<TreeComponent>(last).Next = number;
		last = number;
	}

	void Scene::Unlink(entt::entity number)
	{
		TreeComponent& tree = m_Registry.get<TreeComponent>(number);
		TreeComponent* above = tree.Parent == entt::null ? nullptr : &m_Registry.get<TreeComponent>(tree.Parent);
		entt::entity& first = above ? above->FirstChild : m_FirstRoot;
		entt::entity& last = above ? above->LastChild : m_LastRoot;
		if (tree.Previous == entt::null)
			first = tree.Next;
		else
			m_Registry.get<TreeComponent>(tree.Previous).Next = tree.Next;
		if (tree.Next == entt::null)
			last = tree.Previous;
		else
			m_Registry.get<TreeComponent>(tree.Next).Previous = tree.Previous;
		tree.Parent = entt::null;
		tree.Previous = entt::null;
		tree.Next = entt::null;
	}

	void Scene::DestroyNow(entt::entity number)
	{
		std::vector<entt::entity> tree;
		ForTree(number, [&](entt::entity entity) { tree.push_back(entity); });
		{
			// OnDestroy may destroy more entities. They have to wait until this is done.
			const Busy busy(*this);
			for (const entt::entity entity : tree)
			{
				ForTypes(
					[&](const ComponentType& type)
					{
						if (type.DestroyOne)
							type.DestroyOne(Entity(entity, this));
					});
			}
			// A component may have added a child to an entity that is about to disappear.
			tree.clear();
			ForTree(number, [&](entt::entity entity) { tree.push_back(entity); });
			Unlink(number);
			for (const entt::entity entity : tree)
			{
				m_EntitiesById.erase(m_Registry.get<IdComponent>(entity).Id);
				m_Registry.destroy(entity);
			}
		}
	}

	void Scene::RemoveWaiting()
	{
		// Removing something can add more to the lists.
		while (!m_WaitingComponents.empty() || !m_WaitingEntities.empty())
		{
			for (const WaitingComponent& waiting : std::exchange(m_WaitingComponents, {}))
			{
				if (m_Registry.valid(waiting.Number))
					waiting.Type->Remove(Entity(waiting.Number, this));
			}
			for (const entt::entity number : std::exchange(m_WaitingEntities, {}))
			{
				// It may be gone already, together with its parent.
				if (m_Registry.valid(number))
					DestroyNow(number);
			}
		}
	}

	void Scene::StartComponents()
	{
		ForTypes(
			[this](const ComponentType& type)
			{
				if (type.Start)
					type.Start(*this);
			});
	}

	void Scene::FixedUpdate(Timestep step)
	{
		ENGINE_PROFILE_FUNCTION();
		const Busy busy(*this);
		m_FixedStep = step;
		m_TimeSinceFixedUpdate -= step;
		m_MotionPart = 1.0f; // For programs that never draw between two fixed updates
		StartComponents();
		// Searches have to find everything where it is now.
		if (NeedsPhysics())
			GetPhysics().ReadScene(step);
		if (NeedsPhysics2D())
			GetPhysics2D().ReadScene(step);
		ForTypes(
			[&](const ComponentType& type)
			{
				if (type.FixedUpdate)
					type.FixedUpdate(*this, step);
			});
		if (NeedsPhysics())
			GetPhysics().Update(step);
		if (NeedsPhysics2D())
			GetPhysics2D().Update(step);
	}

	// Most scenes need only one of the two worlds, or none.
	bool Scene::NeedsPhysics() const
	{
		return m_Physics || !m_Registry.view<ColliderComponent>().empty() ||
			   !m_Registry.view<RigidBodyComponent>().empty();
	}

	bool Scene::NeedsPhysics2D() const
	{
		return m_Physics2D || !m_Registry.view<Collider2DComponent>().empty() ||
			   !m_Registry.view<RigidBody2DComponent>().empty();
	}

	PhysicsWorld& Scene::GetPhysics()
	{
		if (!m_Physics)
			m_Physics = CreateScope<PhysicsWorld>(*this);
		return *m_Physics;
	}

	PhysicsWorld2D& Scene::GetPhysics2D()
	{
		if (!m_Physics2D)
			m_Physics2D = CreateScope<PhysicsWorld2D>(*this);
		return *m_Physics2D;
	}

	void Scene::SendContact(entt::entity number, entt::entity other, Contact contact, bool isBegin)
	{
		if (!m_Registry.valid(number))
			return;
		const Entity entity(number, this);
		if (m_Registry.valid(other))
			contact.Other = Entity(other, this);
		ForTypes(
			[&](const ComponentType& type)
			{
				const auto function = isBegin ? type.ContactBegin : type.ContactEnd;
				if (function && type.Has(entity))
					function(entity, contact);
			});
	}

	void Scene::Update(Timestep timestep)
	{
		ENGINE_PROFILE_FUNCTION();
		const Busy busy(*this);
		if (m_FixedStep > 0.0f)
		{
			m_TimeSinceFixedUpdate = std::clamp(m_TimeSinceFixedUpdate + timestep, 0.0f, m_FixedStep);
			m_MotionPart = m_TimeSinceFixedUpdate / m_FixedStep;
		}
		StartComponents();
		ForTypes(
			[&](const ComponentType& type)
			{
				if (type.Update)
					type.Update(*this, timestep);
			});
		UpdateParticles(*this, timestep);
		UpdateSounds(*this);
	}

	glm::mat4 Scene::GetSmoothMatrix(entt::entity number) const
	{
		const TransformComponent& transform = Read<TransformComponent>(number);
		const MotionComponent* motion = m_Registry.try_get<MotionComponent>(number);
		if (!motion || motion->After != transform)
			return transform.GetMatrix();
		TransformComponent smooth = transform;
		smooth.Position = glm::mix(motion->Before.Position, motion->After.Position, m_MotionPart);
		smooth.Rotation = glm::slerp(motion->Before.Rotation, motion->After.Rotation, m_MotionPart);
		return smooth.GetMatrix();
	}

	void Scene::UpdateWorldTransforms()
	{
		ENGINE_PROFILE_FUNCTION();
		// Most entities have no parent, so this loop does almost all of the work.
		m_TransformStack.clear();
		for (const auto& [number, tree, transform, world] :
			 m_Registry.view<TreeComponent, TransformComponent, WorldTransformComponent>().each())
		{
			if (tree.Parent != entt::null)
				continue;
			world.Matrix = transform.GetMatrix();
			if (tree.FirstChild != entt::null)
				m_TransformStack.push_back(number);
		}
		const auto motions = m_Registry.view<MotionComponent>();
		for (const entt::entity number : motions)
		{
			if (m_Registry.get<TreeComponent>(number).Parent == entt::null)
				m_Registry.get<WorldTransformComponent>(number).Matrix = GetSmoothMatrix(number);
		}
		while (!m_TransformStack.empty())
		{
			const entt::entity parent = m_TransformStack.back();
			m_TransformStack.pop_back();
			const glm::mat4 matrix = m_Registry.get<WorldTransformComponent>(parent).Matrix;
			for (entt::entity child = m_Registry.get<TreeComponent>(parent).FirstChild; child != entt::null;)
			{
				const auto [tree, transform, world] =
					m_Registry.get<TreeComponent, TransformComponent, WorldTransformComponent>(child);
				world.Matrix = matrix * (motions.contains(child) ? GetSmoothMatrix(child) : transform.GetMatrix());
				if (tree.FirstChild != entt::null)
					m_TransformStack.push_back(child);
				child = tree.Next;
			}
		}
	}

	Entity Scene::CopyTree(const Scene& source, entt::entity root, Entity parent, bool keepIds, IdMap& newIds)
	{
		Entity result;
		std::vector<std::pair<entt::entity, entt::entity>> parents; // The old and the new number
		source.ForTree(
			root,
			[&](entt::entity number)
			{
				const Entity from = source.GetHandle(number);
				const entt::entity oldParent = source.Read<TreeComponent>(number).Parent;
				while (!parents.empty() && parents.back().first != oldParent)
					parents.pop_back();
				const Entity above = parents.empty() ? parent : Entity(parents.back().second, this);
				const Entity to = CreateEntity(keepIds ? from.GetId() : UUID(), from.GetName(), above);
				if (!result)
					result = to;
				parents.emplace_back(number, to.m_Number);
				newIds.emplace(from.GetId(), to.GetId());
				ForTypes(
					[&](const ComponentType& type)
					{
						if (type.Copy && type.Has(from))
							type.Copy(from, to);
					});
			});
		return result;
	}

	void Scene::ReplaceIds(entt::entity root, const IdMap& newIds)
	{
		IdReplacer replacer(newIds);
		ForTree(
			root,
			[&](entt::entity number)
			{
				const Entity entity(number, this);
				ForTypes(
					[&](const ComponentType& type)
					{
						if (type.VisitFields && type.Has(entity))
							type.VisitFields(entity, replacer);
					});
			});
	}

	Scope<Scene> Scene::Copy() const
	{
		Scope<Scene> copy = CreateScope<Scene>(Name);
		copy->Settings = Settings;
		IdMap ids;
		for (entt::entity root = m_FirstRoot; root != entt::null; root = Read<TreeComponent>(root).Next)
			(void)copy->CopyTree(*this, root, {}, true, ids);
		return copy;
	}

	Entity Scene::Instantiate(const Scene& source, Entity parent)
	{
		ENGINE_CORE_ASSERT(&source != this, "Use Duplicate to copy a part of the same scene.");
		if (source.m_FirstRoot == entt::null)
		{
			ENGINE_CORE_WARN("The scene '{}' is empty, so there is nothing to copy from it.", source.Name);
			return CreateEntity(source.Name, parent);
		}
		// Several entities at the top get a common parent, so the caller can move them together.
		const bool hasOneRoot = source.m_FirstRoot == source.m_LastRoot;
		Entity result = hasOneRoot ? Entity() : CreateEntity(source.Name, parent);
		IdMap newIds;
		for (entt::entity root = source.m_FirstRoot; root != entt::null; root = source.Read<TreeComponent>(root).Next)
		{
			const Entity copy = CopyTree(source, root, hasOneRoot ? parent : result, false, newIds);
			if (hasOneRoot)
				result = copy;
		}
		ReplaceIds(result.m_Number, newIds);
		return result;
	}

	Entity Scene::Duplicate(Entity entity)
	{
		ENGINE_CORE_ASSERT(entity && &entity.GetScene() == this, "The entity is not in this scene.");
		IdMap newIds;
		const Entity copy = CopyTree(*this, entity.m_Number, entity.GetParent(), false, newIds);
		ReplaceIds(copy.m_Number, newIds);
		return copy;
	}

	Scope<Scene> Scene::Extract(Entity entity) const
	{
		ENGINE_CORE_ASSERT(entity && &entity.GetScene() == this, "The entity is not in this scene.");
		Scope<Scene> result = CreateScope<Scene>(entity.GetName());
		IdMap ids;
		(void)result->CopyTree(*this, entity.m_Number, {}, true, ids);
		return result;
	}

}

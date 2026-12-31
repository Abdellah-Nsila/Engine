// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"
#include "Engine/Physics/ContactList.h"
#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/MotionComponent.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include <entt/entity/storage.hpp>

namespace Engine
{

	// One collider of a body
	template <typename Collider>
	struct BodyPart
	{
			entt::entity Number = entt::null;
			Collider Values = {};
			glm::mat4 Place = glm::mat4(1.0f); // Relative to the body, before the scale of the body
			Ref<Engine::Mesh> Mesh = {}; // Only for shapes that need one

			bool operator==(const BodyPart&) const = default;
	};

	// A body as the library knows it. Comparing it with the scene shows what the game has changed.
	template <typename RigidBody, typename Collider, typename Id>
	struct SceneBody : PhysicsBody
	{
			// For EnTT: the address stays the same, because the libraries keep it.
			static constexpr bool in_place_delete = true;

			// Empty if the library does not have the body, for example while a mesh is loading.
			std::optional<Id> Handle;
			RigidBody Settings = {};
			TransformComponent Place = {}; // In the world
			std::vector<BodyPart<Collider>> Parts;

			std::vector<BodyPart<Collider>> NewParts;
			bool IsNeeded = false;
			bool IsReady = false;
			bool IsCarried = false; // The game has moved this kinematic body itself.
			bool IsBroken = false;
	};

	// The part of physics that is the same in 3D and 2D: it tells the library what the game has
	// changed in the scene, and copies the results back.
	//
	// Only the Library knows Jolt or Box2D. It has the types RigidBody, Collider and Id, and the
	// functions that this class calls.
	template <typename Library>
	class SceneBodies
	{
		public:
			using RigidBody = typename Library::RigidBody;
			using Collider = typename Library::Collider;
			using Body = SceneBody<RigidBody, Collider, typename Library::Id>;

			explicit SceneBodies(Scene& scene) : m_Scene(scene) {}

			[[nodiscard]] Library& GetLibrary() { return m_Library; }
			[[nodiscard]] const Library& GetLibrary() const { return m_Library; }
			[[nodiscard]] Entity GetEntity(entt::entity number) const { return Entity(number, &m_Scene); }

			// The body that an entity belongs to. Null if there is none.
			[[nodiscard]] Body* FindBody(Entity entity)
			{
				if (!entity)
					return nullptr;
				const entt::entity owner = FindOwner(entity.m_Number);
				const entt::entity number = owner == entt::null ? entity.m_Number : owner;
				return m_Solids.contains(number) ? &m_Solids.get(number) : nullptr;
			}

			// A search must not find what it should ignore, or what was destroyed a moment ago.
			[[nodiscard]] bool IsFound(const PhysicsBody& body, Entity ignored) const
			{
				if (body.IsTrigger || !m_Scene.m_Registry.valid(body.Number))
					return false;
				if (!ignored)
					return true;
				const entt::entity owner = FindOwner(ignored.m_Number);
				return body.Number != (owner == entt::null ? ignored.m_Number : owner);
			}

			// Things in these two groups collide or not from now on.
			void SetCollision(int groupA, int groupB, bool collides)
			{
				if (!m_Library.SetCollision(groupA, groupB, collides))
					return;
				const auto isAffected = [&](const BodyPart<Collider>& part)
				{
					const int group = std::clamp(part.Values.Group, 0, 15);
					return group == groupA || group == groupB;
				};
				for (Storage* bodies : { &m_Solids, &m_Triggers })
					ForBodies(
						*bodies,
						[&](Body& body)
						{
							if (body.Handle && std::ranges::any_of(body.Parts, isAffected))
								m_Library.UpdateGroups(*body.Handle);
						});
			}

			[[nodiscard]] Timestep GetStep() const { return m_Step; }

			void Read(Timestep step)
			{
				ENGINE_PROFILE_SCOPE("Read bodies");
				m_Step = step;
				Collect(m_Solids, m_Triggers);
				m_Moving.clear();
				for (Storage* bodies : { &m_Solids, &m_Triggers })
				{
					ForBodies(
						*bodies,
						[this](Body& body)
						{
							if (!body.IsNeeded)
							{
								m_Unneeded.push_back(body.Number);
								return;
							}
							ReadBody(body);
							if (body.Handle && !body.IsTrigger && body.Settings.Type != BodyType::Static)
								m_Moving.push_back(&body);
						});
					RemoveUnneeded(*bodies);
				}
				if (std::exchange(m_Gravity, m_Scene.Settings.Gravity) != m_Scene.Settings.Gravity)
				{
					m_Library.SetGravity(m_Gravity);
					for (const Body* body : m_Moving)
						m_Library.Wake(*body->Handle);
				}
				m_Library.FinishReading();
			}

			void Update(Timestep step)
			{
				Read(step);
				entt::registry& registry = m_Scene.m_Registry;
				for (const Body* body : m_Moving)
				{
					const TransformComponent& transform = registry.get<TransformComponent>(body->Number);
					auto& motion = registry.get_or_emplace<Scene::MotionComponent>(body->Number, transform, transform);
					motion.Before = body->IsCarried ? motion.After : transform;
				}
				m_Contacts.RemoveBodies(m_Removed);
				m_Removed.clear();
				{
					ENGINE_PROFILE_SCOPE("Move bodies");
					m_Library.Step(step, m_Contacts);
				}
				Write();
				for (const Body* body : m_Moving)
					registry.get<Scene::MotionComponent>(body->Number).After =
						registry.get<TransformComponent>(body->Number);
				m_Contacts.Send(m_Scene);
			}

		private:
			using Storage = entt::storage<Body>;

			struct NestedBody
			{
					int Depth;
					Body* Target;
					TransformComponent Place;
			};

			// EnTT leaves holes where something was removed, so that nothing has to move.
			template <typename Function>
			static void ForBodies(Storage& bodies, Function&& function)
			{
				for (size_t i = 0; i < bodies.size(); i++)
				{
					if (bodies.data()[i] != entt::tombstone)
						function(bodies.get(bodies.data()[i]));
				}
			}

			// The next entity upwards with a rigid body, which can also be the entity itself
			[[nodiscard]] entt::entity FindOwner(entt::entity number) const
			{
				entt::registry& registry = m_Scene.m_Registry;
				for (; number != entt::null; number = registry.get<Scene::TreeComponent>(number).Parent)
				{
					if (registry.all_of<RigidBody>(number))
						return number;
				}
				return entt::null;
			}

			[[nodiscard]] glm::mat4 GetPlaceBelow(entt::entity number, entt::entity owner) const
			{
				glm::mat4 place(1.0f);
				for (; number != owner; number = m_Scene.m_Registry.get<Scene::TreeComponent>(number).Parent)
					place = m_Scene.m_Registry.get<TransformComponent>(number).GetMatrix() * place;
				return place;
			}

			[[nodiscard]] TransformComponent GetPlace(entt::entity number) const
			{
				TransformComponent place = m_Scene.m_Registry.get<TransformComponent>(number);
				if (m_Scene.m_Registry.get<Scene::TreeComponent>(number).Parent != entt::null)
					place.SetMatrix(GetEntity(number).GetWorldTransform());
				return place;
			}

			// Finds out which bodies there should be, and what they are made of.
			void Collect(Storage& solids, Storage& triggers)
			{
				entt::registry& registry = m_Scene.m_Registry;
				for (Storage* bodies : { &solids, &triggers })
				{
					ForBodies(
						*bodies,
						[&](Body& body)
						{
							body.IsNeeded = false;
							body.IsReady = true;
							body.NewParts.clear();
							// Its number may belong to a new entity by now, so it has to go first.
							if (!registry.valid(body.Number))
								m_Unneeded.push_back(body.Number);
						});
					RemoveUnneeded(*bodies);
				}
				for (const entt::entity number : registry.view<RigidBody>())
					Need(solids, number, number);
				for (const auto& [number, collider] : registry.view<Collider>().each())
				{
					const entt::entity owner = FindOwner(number);
					BodyPart<Collider> part = { .Number = number, .Values = collider };
					if (!collider.IsTrigger && owner != entt::null && owner != number)
						part.Place = GetPlaceBelow(number, owner);
					const bool isReady = Library::FindMesh(GetEntity(number), collider, part.Mesh);
					// Every trigger is a body for itself and follows its entity.
					Body& body = collider.IsTrigger	   ? Need(triggers, number, owner)
								 : owner == entt::null ? Need(solids, number, owner)
													   : Need(solids, owner, owner);
					body.IsReady &= isReady;
					body.NewParts.push_back(std::move(part));
				}
			}

			Body& Need(Storage& bodies, entt::entity number, entt::entity owner)
			{
				if (!bodies.contains(number))
				{
					Body& body = bodies.emplace(number);
					body.Serial = ++m_LastSerial;
					body.Number = number;
					body.IsTrigger = &bodies == &m_Triggers;
					body.IsReady = true;
				}
				Body& body = bodies.get(number);
				body.Owner = owner;
				body.IsNeeded = true;
				return body;
			}

			void RemoveUnneeded(Storage& bodies)
			{
				for (const entt::entity number : m_Unneeded)
				{
					RemoveFromLibrary(bodies.get(number));
					bodies.erase(number);
				}
				m_Unneeded.clear();
			}

			void RemoveFromLibrary(Body& body)
			{
				if (!body.Handle)
					return;
				m_Removed.push_back(body.Serial);
				m_Library.Destroy(*body.Handle);
				body.Handle.reset();
				if (!body.IsTrigger && m_Scene.m_Registry.valid(body.Number))
					m_Scene.m_Registry.remove<Scene::MotionComponent>(body.Number);
			}

			void ReadBody(Body& body)
			{
				static const RigidBody noBody = { .Type = BodyType::Static };
				static const RigidBody triggerBody = { .Type = BodyType::Kinematic };
				const RigidBody* component =
					body.IsTrigger ? &triggerBody : m_Scene.m_Registry.template try_get<RigidBody>(body.Number);
				const RigidBody& settings = component ? *component : noBody;
				const TransformComponent place = GetPlace(body.Number);
				// Their order depends on what else was removed.
				if (body.NewParts.size() > 1)
					std::ranges::sort(body.NewParts, {}, &BodyPart<Collider>::Number);

				const bool hasSameParts = body.NewParts == body.Parts;
				if (body.Handle && body.IsReady && hasSameParts && place == body.Place && settings == body.Settings)
					return;

				const bool isBroken = !IsUsable(place) || !IsUsable(settings);
				if (isBroken && !body.IsBroken)
					ENGINE_CORE_ERROR(
						"'{}' has a place or a speed that is not a number. Physics leaves it out.",
						GetEntity(body.Number).GetName());
				body.IsBroken = isBroken;
				if (isBroken || !body.IsReady)
					return RemoveFromLibrary(body);

				if (!body.Handle || !hasSameParts || !HasSameScale(place, body.Place) ||
					Library::NeedsNewBody(settings, body.Settings))
				{
					RemoveFromLibrary(body);
					body.Parts = body.NewParts;
					body.Settings = settings;
					body.Place = place;
					body.IsCarried = false;
					body.Handle = m_Library.Create(body, GetEntity(body.Number).GetName());
					return;
				}
				const bool wasCarried = body.IsCarried;
				if (place != body.Place)
				{
					// A lift pushes what is in its way. If it jumps far away, it does not.
					const float distance = glm::distance(place.Position, body.Place.Position);
					body.IsCarried = !body.IsTrigger && settings.Type == BodyType::Kinematic &&
									 distance < 100.0f * m_Step.GetSeconds();
					if (body.IsCarried)
						m_Library.MoveTo(*body.Handle, place, m_Step);
					else
						m_Library.SetPlace(*body.Handle, place);
					body.Place = place;
				}
				// While the game carries something, the library has the speed of that movement.
				if (settings != body.Settings || wasCarried != body.IsCarried)
				{
					if (!body.IsCarried)
						m_Library.SetSettings(*body.Handle, settings);
					body.Settings = settings;
				}
			}

			void Write()
			{
				entt::registry& registry = m_Scene.m_Registry;
				m_Nested.clear();
				for (Body* body : m_Moving)
				{
					body->IsAwake = m_Library.IsAwake(*body->Handle);
					RigidBody& settings = registry.get<RigidBody>(body->Number);
					if (std::exchange(body->IsCarried, false))
					{
						m_Library.SetSettings(*body->Handle, settings);
						continue;
					}
					TransformComponent place = body->Place;
					m_Library.GetPlace(*body->Handle, place);
					if (place != body->Place)
					{
						int depth = 0;
						for (entt::entity parent = body->Number; parent != entt::null; depth++)
							parent = registry.get<Scene::TreeComponent>(parent).Parent;
						if (depth > 1)
							m_Nested.push_back({ depth, body, place });
						else
						{
							registry.get<TransformComponent>(body->Number) = place;
							body->Place = place;
						}
					}
					if (settings.Type == BodyType::Dynamic)
					{
						m_Library.GetVelocity(*body->Handle, settings);
						body->Settings = settings;
					}
				}
				// A parent has to be at its new place before its children.
				std::ranges::stable_sort(m_Nested, {}, &NestedBody::Depth);
				for (const NestedBody& nested : m_Nested)
				{
					Entity entity = GetEntity(nested.Target->Number);
					TransformComponent parent;
					parent.SetMatrix(entity.GetParent().GetWorldTransform());
					TransformComponent& transform = entity.GetTransform();
					// The scale stays exactly the same, or the body would get a new shape every time.
					const glm::vec3 scale = transform.Scale;
					entity.SetWorldTransform(nested.Place.GetMatrix());
					transform.Rotation = glm::normalize(glm::inverse(parent.Rotation) * nested.Place.Rotation);
					transform.Scale = scale;
					nested.Target->Place = GetPlace(nested.Target->Number);
				}
			}

			[[nodiscard]] static bool IsUsable(const TransformComponent& place)
			{
				// If one part is not a number, the sum is not a number either.
				const glm::quat& rotation = place.Rotation;
				return std::isfinite(glm::dot(place.Position + place.Scale, glm::vec3(1.0f))) &&
					   std::isfinite(rotation.x + rotation.y + rotation.z + rotation.w) &&
					   glm::dot(rotation, rotation) > 1.0e-6f;
			}

			[[nodiscard]] static bool IsUsable(const RigidBody& settings)
			{
				return std::isfinite(
					glm::dot(settings.Velocity, settings.Velocity) +
					glm::dot(settings.AngularVelocity, settings.AngularVelocity) + settings.Mass +
					settings.GravityFactor + settings.LinearDamping + settings.AngularDamping);
			}

			// A turned parent changes the last digits of the scale all the time.
			[[nodiscard]] static bool HasSameScale(const TransformComponent& a, const TransformComponent& b)
			{
				return glm::all(
					glm::lessThanEqual(glm::abs(a.Scale - b.Scale), glm::abs(b.Scale) * 1.0e-4f + glm::vec3(1.0e-6f)));
			}

			Scene& m_Scene;
			Library m_Library;
			Storage m_Solids;
			Storage m_Triggers;
			ContactList m_Contacts;
			uint32_t m_LastSerial = 0;
			glm::vec3 m_Gravity = { 0.0f, 0.0f, 0.0f };
			Timestep m_Step = Timestep(1.0f / 60.0f);

			std::vector<Body*> m_Moving; // Only valid during an update
			std::vector<NestedBody> m_Nested;
			std::vector<entt::entity> m_Unneeded;
			std::vector<uint32_t> m_Removed;
	};

}

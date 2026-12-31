// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Physics/PhysicsWorld.h"
#include "Engine/Physics/SceneBodies.h"

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <thread>

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

namespace Engine
{

	namespace
	{

		JPH::Vec3 ToJolt(const glm::vec3& v)
		{
			return { v.x, v.y, v.z };
		}

		JPH::Quat ToJolt(const glm::quat& q)
		{
			return JPH::Quat(q.x, q.y, q.z, q.w).Normalized();
		}

		glm::vec3 FromJolt(JPH::Vec3Arg v)
		{
			return { v.GetX(), v.GetY(), v.GetZ() };
		}

		glm::quat FromJolt(JPH::QuatArg q)
		{
			return { q.GetW(), q.GetX(), q.GetY(), q.GetZ() };
		}

		// ---- Layers ----------------------------------------------------------------------------

		// Jolt gives every body a number, its layer, and asks which layers touch each other. Ours
		// contains the group of the collider and these two bits.
		constexpr JPH::ObjectLayer GroupBits = 15;
		constexpr JPH::ObjectLayer IsMovingBit = 16;
		constexpr JPH::ObjectLayer IsTriggerBit = 32;

		// Things that never move get a search tree for themselves, which never has to change.
		const JPH::BroadPhaseLayer StaticTree(0);
		const JPH::BroadPhaseLayer MovingTree(1);

		class TreeChoice final : public JPH::BroadPhaseLayerInterface
		{
			public:
				JPH::uint GetNumBroadPhaseLayers() const override { return 2; }
				JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
				{
					return layer & IsMovingBit ? MovingTree : StaticTree;
				}
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
				const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
				{
					return layer == StaticTree ? "Static" : "Moving";
				}
#endif
		};

		class TreeFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
		{
			public:
				bool ShouldCollide(JPH::ObjectLayer layer, JPH::BroadPhaseLayer tree) const override
				{
					return tree == MovingTree || (layer & (IsMovingBit | IsTriggerBit)) == IsMovingBit;
				}
		};

		class GroupFilter final : public JPH::ObjectLayerPairFilter
		{
			public:
				GroupFilter() { m_Groups.fill(0xFFFF); }

				// False if it was like that before.
				bool Set(int groupA, int groupB, bool collides)
				{
					if ((m_Groups[groupA] >> groupB & 1) == (collides ? 1 : 0))
						return false;
					const auto set = [&](int from, int to)
					{
						const auto bit = uint16_t(1u << to);
						m_Groups[from] = uint16_t(collides ? m_Groups[from] | bit : m_Groups[from] & ~bit);
					};
					set(groupA, groupB);
					set(groupB, groupA);
					return true;
				}

				bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override
				{
					// Triggers notice only things that can move, and no other triggers.
					const bool isPossible = (a & b & IsMovingBit) != 0
												? (a & b & IsTriggerBit) == 0
												: ((a | b) & IsMovingBit) != 0 && ((a | b) & IsTriggerBit) == 0;
					return isPossible && (m_Groups[a & GroupBits] >> (b & GroupBits) & 1) != 0;
				}

			private:
				std::array<uint16_t, 16> m_Groups; // Bit b of number a: these two groups touch each other.
		};

		// ---- What all worlds share ---------------------------------------------------------------

		void Trace(const char* format, ...)
		{
			std::array<char, 1024> text;
			va_list values;
			va_start(values, format);
			(void)std::vsnprintf(text.data(), text.size(), format, values);
			va_end(values);
			ENGINE_CORE_WARN("Jolt: {}", text.data());
		}

#ifdef JPH_ENABLE_ASSERTS
		bool OnFailedAssert(const char* expression, const char* message, const char* file, JPH::uint line)
		{
			// Happens when other programs use all of the processor. Jolt waits then, which is right.
			if (message && std::string_view(message) == "No jobs available!")
				return false;
			ENGINE_CORE_FATAL("Jolt: {} {} ({}:{})", expression, message ? message : "", file, line);
			return true; // Stop here, so a debugger shows the reason.
		}
#endif

		// Jolt has some global variables and needs threads. They exist while there is a world.
		class JoltRuntime
		{
			public:
				static Ref<JoltRuntime> Get()
				{
					static std::weak_ptr<JoltRuntime> s_Runtime;
					Ref<JoltRuntime> runtime = s_Runtime.lock();
					if (!runtime)
					{
						runtime = CreateRef<JoltRuntime>();
						s_Runtime = runtime;
					}
					return runtime;
				}

				JoltRuntime()
				{
					JPH::RegisterDefaultAllocator();
					JPH::Trace = Trace;
#ifdef JPH_ENABLE_ASSERTS
					JPH::AssertFailed = OnFailedAssert;
#endif
					JPH::Factory::sInstance = new JPH::Factory();
					JPH::RegisterTypes();
					// The main thread helps. More threads than this only wait for each other.
					const int threads = std::clamp(int(std::thread::hardware_concurrency()) - 1, 0, 3);
					m_Threads =
						CreateScope<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, threads);
					m_MainThread = CreateScope<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);
				}

				~JoltRuntime()
				{
					m_Threads.reset();
					m_MainThread.reset();
					JPH::UnregisterTypes();
					delete JPH::Factory::sInstance;
					JPH::Factory::sInstance = nullptr;
				}

				JoltRuntime(const JoltRuntime&) = delete;
				JoltRuntime& operator=(const JoltRuntime&) = delete;

				// Waking up threads takes longer than moving a few bodies. The result is the same.
				[[nodiscard]] JPH::JobSystem& GetJobs(JPH::uint movingBodies)
				{
					if (movingBodies < 48)
						return *m_MainThread;
					return *m_Threads;
				}

			private:
				Scope<JPH::JobSystemThreadPool> m_Threads;
				Scope<JPH::JobSystemSingleThreaded> m_MainThread;
		};

		// ---- The library -------------------------------------------------------------------------

		class JoltLibrary final : private JPH::ContactListener
		{
			public:
				using RigidBody = RigidBodyComponent;
				using Collider = ColliderComponent;
				using Id = JPH::BodyID;
				using Body = SceneBody<RigidBody, Collider, Id>;
				using Part = BodyPart<Collider>;

				JoltLibrary()
				{
					// A level should have fewer things than this. The memory is needed even if it has none.
					constexpr JPH::uint maxBodies = 16384;
					constexpr JPH::uint maxPairs = 16384;
					constexpr JPH::uint maxContacts = 8192;
					m_System.Init(maxBodies, 0, maxPairs, maxContacts, m_TreeChoice, m_TreeFilter, m_Groups);
					// How far things may sink into each other, in meters. The default is easy to see.
					JPH::PhysicsSettings settings;
					settings.mPenetrationSlop = 0.005f;
					m_System.SetPhysicsSettings(settings);
					m_System.SetContactListener(this);
					m_System.SetGravity(JPH::Vec3::sZero());
				}

				[[nodiscard]] const JPH::PhysicsSystem& GetSystem() const { return m_System; }

				void SetSurface(int groupA, int groupB, float friction, float bounciness)
				{
					m_Surfaces[groupA * 16 + groupB] = { friction, bounciness };
					m_Surfaces[groupB * 16 + groupA] = { friction, bounciness };
				}

				// ---- For SceneBodies -----------------------------------------------------------------

				bool SetCollision(int groupA, int groupB, bool collides)
				{
					return m_Groups.Set(groupA, groupB, collides);
				}

				// Jolt asks the filter in every step, but not for things that sleep.
				void UpdateGroups(Id id) { Wake(id); }

				// False while the mesh is still loading.
				static bool FindMesh(Entity entity, const Collider& collider, Ref<Mesh>& mesh)
				{
					if (collider.Shape != Collider::ShapeType::Hull && collider.Shape != Collider::ShapeType::Mesh)
						return true;
					AssetHandle handle = collider.Mesh;
					if (!handle.IsValid())
					{
						if (const MeshComponent* visible = entity.TryGet<MeshComponent>())
							handle = visible->Mesh;
					}
					mesh = AssetManager::Get<Mesh>(handle);
					return mesh || !handle.IsValid();
				}

				static bool NeedsNewBody(const RigidBody& a, const RigidBody& b)
				{
					return a.Type != b.Type || a.LocksRotation != b.LocksRotation || a.IsCentered != b.IsCentered;
				}

				std::optional<Id> Create(const Body& body, const std::string& name)
				{
					const RigidBody& values = body.Settings;
					const bool isStatic = values.Type == BodyType::Static;
					static const Collider noCollider;
					const Collider& surface = body.Parts.empty() ? noCollider : body.Parts.front().Values;
					const bool isMixed = std::ranges::any_of(
						body.Parts,
						[&](const Part& part)
						{
							return part.Values.Group != surface.Group || part.Values.Friction != surface.Friction ||
								   part.Values.Bounciness != surface.Bounciness;
						});
					if (isMixed)
						ENGINE_CORE_WARN(
							"The colliders of '{}' have different groups, friction or bounciness. All of them use the "
							"values of the first one.",
							name);

					auto layer = JPH::ObjectLayer(std::clamp(surface.Group, 0, 15));
					layer |= isStatic ? 0 : IsMovingBit;
					layer |= body.IsTrigger ? IsTriggerBit : 0;
					JPH::BodyCreationSettings settings(
						CreateShape(body, name), ToJolt(body.Place.Position), ToJolt(body.Place.Rotation),
						isStatic						   ? JPH::EMotionType::Static
						: values.Type == BodyType::Dynamic ? JPH::EMotionType::Dynamic
														   : JPH::EMotionType::Kinematic,
						layer);
					settings.mUserData = reinterpret_cast<uintptr_t>(static_cast<const PhysicsBody*>(&body));
					settings.mFriction = surface.Friction;
					settings.mRestitution = surface.Bounciness;
					settings.mIsSensor = body.IsTrigger;
					settings.mCollideKinematicVsNonDynamic = body.IsTrigger;
					settings.mLinearDamping = std::max(values.LinearDamping, 0.0f);
					settings.mAngularDamping = std::max(values.AngularDamping, 0.0f);
					settings.mGravityFactor = values.GravityFactor;
					settings.mMotionQuality = GetQuality(values);
					// Without this, wheels and balls bump into the edges between flat triangles.
					settings.mEnhancedInternalEdgeRemoval = values.Type == BodyType::Dynamic;
					if (values.LocksRotation)
						settings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY |
												JPH::EAllowedDOFs::TranslationZ;
					if (values.Type == BodyType::Dynamic)
					{
						settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
						settings.mMassPropertiesOverride.mMass = GetMass(values);
						settings.mLinearVelocity = ToJolt(values.Velocity);
						settings.mAngularVelocity = ToJolt(values.AngularVelocity);
					}
					else if (!isStatic)
					{
						// Nothing can push it, so this is only here because Jolt wants to have it.
						settings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
						settings.mMassPropertiesOverride.SetMassAndInertiaOfSolidBox(JPH::Vec3::sOne(), 1000.0f);
						settings.mLinearVelocity = ToJolt(values.Velocity);
						settings.mAngularVelocity = ToJolt(values.AngularVelocity);
					}

					const Id id = GetBodies().CreateAndAddBody(
						settings, isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
					m_CreatedCount++;
					if (!id.IsInvalid())
						return id;
					if (!std::exchange(m_HasTooManyBodies, true))
						ENGINE_CORE_ERROR("The scene has too many colliders. Some of them do not work.");
					return std::nullopt;
				}

				void Destroy(Id id)
				{
					WakeAround(id);
					GetBodies().RemoveBody(id);
					GetBodies().DestroyBody(id);
				}

				void SetPlace(Id id, const TransformComponent& place)
				{
					const bool isStatic = GetBodies().GetMotionType(id) == JPH::EMotionType::Static;
					if (isStatic)
						WakeAround(id);
					GetBodies().SetPositionAndRotation(
						id, ToJolt(place.Position), ToJolt(place.Rotation),
						isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
					if (isStatic)
						WakeAround(id);
				}

				void MoveTo(Id id, const TransformComponent& place, Timestep step)
				{
					GetBodies().MoveKinematic(id, ToJolt(place.Position), ToJolt(place.Rotation), step);
				}

				void SetSettings(Id id, const RigidBody& settings)
				{
					JPH::Body* body = m_System.GetBodyLockInterfaceNoLock().TryGetBody(id);
					if (!body || body->IsStatic())
						return;
					JPH::MotionProperties* motion = body->GetMotionProperties();
					motion->SetGravityFactor(settings.GravityFactor);
					motion->SetLinearDamping(std::max(settings.LinearDamping, 0.0f));
					motion->SetAngularDamping(std::max(settings.AngularDamping, 0.0f));
					if (settings.Type == BodyType::Dynamic)
						motion->ScaleToMass(GetMass(settings));
					GetBodies().SetMotionQuality(id, GetQuality(settings));
					GetBodies().SetLinearAndAngularVelocity(
						id, ToJolt(settings.Velocity), ToJolt(settings.AngularVelocity));
					GetBodies().ActivateBody(id);
				}

				void GetPlace(Id id, TransformComponent& place) const
				{
					JPH::RVec3 position;
					JPH::Quat rotation;
					m_System.GetBodyInterfaceNoLock().GetPositionAndRotation(id, position, rotation);
					place.Position = FromJolt(position);
					place.Rotation = FromJolt(rotation);
				}

				void GetVelocity(Id id, RigidBody& settings) const
				{
					JPH::Vec3 velocity;
					JPH::Vec3 angularVelocity;
					m_System.GetBodyInterfaceNoLock().GetLinearAndAngularVelocity(id, velocity, angularVelocity);
					settings.Velocity = FromJolt(velocity);
					settings.AngularVelocity = FromJolt(angularVelocity);
				}

				[[nodiscard]] bool IsAwake(Id id) const { return m_System.GetBodyInterfaceNoLock().IsActive(id); }
				void Wake(Id id) { GetBodies().ActivateBody(id); }
				void SetGravity(const glm::vec3& gravity) { m_System.SetGravity(ToJolt(gravity)); }

				void FinishReading()
				{
					// After a level was loaded, its search tree is a long list.
					if (std::exchange(m_CreatedCount, 0) > 100)
						m_System.OptimizeBroadPhase();
				}

				void Step(Timestep step, ContactList& contacts)
				{
					// Jolt needs steps of 1/60 second or less.
					const int parts = std::max(1, int(std::ceil(step * 60.0f - 0.01f)));
					JPH::JobSystem& jobs = m_Runtime->GetJobs(m_System.GetNumActiveBodies(JPH::EBodyType::RigidBody));
					const JPH::EPhysicsUpdateError error = m_System.Update(step, parts, &m_Memory, &jobs);
					if (error != JPH::EPhysicsUpdateError::None && !std::exchange(m_HasTooManyContacts, true))
						ENGINE_CORE_ERROR("Too many things touch each other. Some of them can fall through others.");

					for (const Event& event : m_Events)
					{
						const JPH::Body* first = m_System.GetBodyLockInterfaceNoLock().TryGetBody(event.First);
						const JPH::Body* second = m_System.GetBodyLockInterfaceNoLock().TryGetBody(event.Second);
						if (!first || !second)
							continue; // Destroyed. SceneBodies has already told the list.
						if (event.IsBegin)
							contacts.Add(GetSceneBody(*first), GetSceneBody(*second), event.Values);
						else
							contacts.Remove(
								GetSceneBody(*first), GetSceneBody(*second), !first->IsActive() && !second->IsActive());
					}
					m_Events.clear();
				}

				[[nodiscard]] static const PhysicsBody& GetSceneBody(const JPH::Body& body)
				{
					return *reinterpret_cast<const PhysicsBody*>(uintptr_t(body.GetUserData()));
				}

				[[nodiscard]] static JPH::ConvexHullShapeSettings GetHullSettings(const Mesh& mesh)
				{
					JPH::Array<JPH::Vec3> points;
					points.reserve(mesh.GetShape().Vertices.size());
					for (const glm::vec3& vertex : mesh.GetShape().Vertices)
						points.push_back(ToJolt(vertex));
					return JPH::ConvexHullShapeSettings(points);
				}

			private:
				struct Event
				{
						Id First;
						Id Second;
						bool IsBegin = false;
						Contact Values = {}; // How the first one sees it
				};

				struct Surface
				{
						float Friction;
						float Bounciness;
				};

				static constexpr float SmallestSize = 0.001f;

				[[nodiscard]] JPH::BodyInterface& GetBodies() { return m_System.GetBodyInterfaceNoLock(); }

				[[nodiscard]] static float GetMass(const RigidBody& settings)
				{
					return std::max(settings.Mass, 0.001f);
				}

				[[nodiscard]] static JPH::EMotionQuality GetQuality(const RigidBody& settings)
				{
					return settings.IsFast && settings.Type == BodyType::Dynamic ? JPH::EMotionQuality::LinearCast
																				 : JPH::EMotionQuality::Discrete;
				}

				// Sleeping things do not notice that the ground below them is gone.
				void WakeAround(Id id)
				{
					const JPH::Body* body = m_System.GetBodyLockInterfaceNoLock().TryGetBody(id);
					if (!body || body->IsSensor())
						return;
					JPH::AABox bounds = body->GetWorldSpaceBounds();
					bounds.ExpandBy(JPH::Vec3::sReplicate(0.05f));
					GetBodies().ActivateBodiesInAABox(bounds, JPH::BroadPhaseLayerFilter(), JPH::ObjectLayerFilter());
				}

				// ---- Shapes --------------------------------------------------------------------------

				[[nodiscard]] JPH::RefConst<JPH::Shape> CreateShape(const Body& body, const std::string& name)
				{
					JPH::RefConst<JPH::Shape> shape;
					if (body.Parts.empty())
						shape = new JPH::EmptyShape();
					else if (body.Parts.size() == 1)
					{
						TransformComponent place;
						const JPH::RefConst<JPH::Shape> part = CreatePart(body, body.Parts.front(), name, place);
						if (place.Position == glm::vec3(0.0f) && place.Rotation == glm::identity<glm::quat>())
							shape = part;
						else
							shape =
								new JPH::RotatedTranslatedShape(ToJolt(place.Position), ToJolt(place.Rotation), part);
					}
					else
					{
						JPH::StaticCompoundShapeSettings settings;
						for (const Part& source : body.Parts)
						{
							TransformComponent place;
							const JPH::RefConst<JPH::Shape> part = CreatePart(body, source, name, place);
							settings.AddShape(ToJolt(place.Position), ToJolt(place.Rotation), part);
						}
						shape = Finish(settings, name);
					}
					if (body.Settings.IsCentered)
						shape = new JPH::OffsetCenterOfMassShape(shape, -shape->GetCenterOfMass());
					return shape;
				}

				// Also returns the place of the shape in the body.
				[[nodiscard]] JPH::RefConst<JPH::Shape> CreatePart(
					const Body& body, const Part& part, const std::string& name, TransformComponent& place)
				{
					using enum Collider::ShapeType;
					const Collider& collider = part.Values;
					place.Scale = body.Place.Scale;
					if (part.Place != glm::mat4(1.0f))
						place.SetMatrix(glm::scale(glm::mat4(1.0f), body.Place.Scale) * part.Place);
					place.Position += place.Rotation * (collider.Center * place.Scale);

					const glm::vec3 scale = glm::max(glm::abs(place.Scale), glm::vec3(1.0e-4f));
					const float width = std::max(scale.x, scale.z); // Round shapes cannot be oval.
					switch (collider.Shape)
					{
						case Box:
						{
							const glm::vec3 half = glm::max(collider.Size * scale * 0.5f, glm::vec3(SmallestSize));
							return new JPH::BoxShape(ToJolt(half), GetRounding(std::min({ half.x, half.y, half.z })));
						}
						case Sphere:
							return new JPH::SphereShape(
								std::max(collider.Radius * std::max(width, scale.y), SmallestSize));
						case Capsule:
						{
							const float radius = std::max(collider.Radius * width, SmallestSize);
							const float half = collider.Height * scale.y * 0.5f - radius;
							if (half < SmallestSize)
								return new JPH::SphereShape(radius);
							return new JPH::CapsuleShape(half, radius);
						}
						case Cylinder:
						{
							const float radius = std::max(collider.Radius * width, SmallestSize);
							const float half = std::max(collider.Height * scale.y * 0.5f, SmallestSize);
							return new JPH::CylinderShape(half, radius, GetRounding(std::min(half, radius)));
						}
						case Hull:
						case Mesh: break;
					}

					const bool isHull = collider.Shape == Hull || body.Settings.Type == BodyType::Dynamic;
					if (isHull && collider.Shape == Mesh)
						ENGINE_CORE_WARN("'{}' is dynamic, so its collider uses the hull of the mesh.", name);
					if (!part.Mesh)
					{
						ENGINE_CORE_WARN("The collider of '{}' has no mesh. It is a box instead.", name);
						return new JPH::BoxShape(ToJolt(scale * 0.5f), GetRounding(0.5f));
					}
					// Small copies of a mesh share its triangles.
					JPH::RefConst<JPH::Shape>& shape = (isHull ? m_Hulls : m_Meshes)[part.Mesh];
					if (!shape)
						shape = isHull ? CreateHull(*part.Mesh, name) : CreateMesh(*part.Mesh, name);
					if (place.Scale == glm::vec3(1.0f))
						return shape;
					return new JPH::ScaledShape(shape, ToJolt(glm::sign(place.Scale + 1.0e-9f) * scale));
				}

				// Jolt is faster if boxes have slightly round edges.
				[[nodiscard]] static float GetRounding(float half)
				{
					return std::min(JPH::cDefaultConvexRadius, half * 0.2f);
				}

				[[nodiscard]] static JPH::RefConst<JPH::Shape> CreateHull(const Mesh& mesh, const std::string& name)
				{
					return Finish(GetHullSettings(mesh), name, mesh.GetBounds());
				}

				[[nodiscard]] static JPH::RefConst<JPH::Shape> CreateMesh(const Mesh& mesh, const std::string& name)
				{
					JPH::VertexList vertices;
					vertices.reserve(mesh.GetShape().Vertices.size());
					for (const glm::vec3& vertex : mesh.GetShape().Vertices)
						vertices.emplace_back(vertex.x, vertex.y, vertex.z);
					JPH::IndexedTriangleList triangles;
					const std::vector<uint32_t>& indices = mesh.GetShape().Indices;
					triangles.reserve(indices.size() / 3);
					for (size_t i = 0; i + 2 < indices.size(); i += 3)
						triangles.emplace_back(indices[i], indices[i + 1], indices[i + 2]);
					return Finish(
						JPH::MeshShapeSettings(std::move(vertices), std::move(triangles)), name, mesh.GetBounds());
				}

				// Some meshes cannot be used, for example if all of their points are in one place.
				[[nodiscard]] static JPH::RefConst<JPH::Shape> Finish(
					const JPH::ShapeSettings& settings, const std::string& name, const Bounds& bounds = {})
				{
					const JPH::ShapeSettings::ShapeResult result = settings.Create();
					if (result.IsValid())
						return result.Get();
					ENGINE_CORE_WARN(
						"The collider of '{}' is a box, because its mesh does not work: {}", name,
						std::string_view(result.GetError()));
					const glm::vec3 half =
						bounds.IsEmpty() ? glm::vec3(0.5f) : glm::max(bounds.GetSize() * 0.5f, glm::vec3(SmallestSize));
					const JPH::RefConst<JPH::Shape> box =
						new JPH::BoxShape(ToJolt(half), GetRounding(std::min({ half.x, half.y, half.z })));
					if (bounds.IsEmpty())
						return box;
					return new JPH::RotatedTranslatedShape(ToJolt(bounds.GetCenter()), JPH::Quat::sIdentity(), box);
				}

				// ---- Contacts. Several threads call these functions during a step. -------------------------

				void OnContactAdded(
					const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold,
					JPH::ContactSettings& settings) override
				{
					ChooseSurface(first, second, settings);
					Event event = { .First = first.GetID(), .Second = second.GetID(), .IsBegin = true };
					event.Values.IsTrigger = first.IsSensor() || second.IsSensor();
					if (!event.Values.IsTrigger)
					{
						JPH::RVec3 position = JPH::RVec3::sZero();
						const JPH::uint count = manifold.mRelativeContactPointsOn2.size();
						for (JPH::uint i = 0; i < count; i++)
							position += manifold.GetWorldSpaceContactPointOn2(i);
						position /= float(count);
						const JPH::Vec3 speed = first.GetPointVelocity(position) - second.GetPointVelocity(position);
						event.Values.Position = FromJolt(position);
						event.Values.Normal = -FromJolt(manifold.mWorldSpaceNormal);
						event.Values.Speed = std::max(speed.Dot(manifold.mWorldSpaceNormal), 0.0f);
					}
					const std::scoped_lock lock(m_EventMutex);
					m_Events.push_back(event);
				}

				void OnContactPersisted(
					const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& /*manifold*/,
					JPH::ContactSettings& settings) override
				{
					ChooseSurface(first, second, settings);
				}

				void OnContactRemoved(const JPH::SubShapeIDPair& pair) override
				{
					const std::scoped_lock lock(m_EventMutex);
					m_Events.push_back({ .First = pair.GetBody1ID(), .Second = pair.GetBody2ID() });
				}

				void ChooseSurface(
					const JPH::Body& first, const JPH::Body& second, JPH::ContactSettings& settings) const
				{
					const std::optional<Surface>& surface =
						m_Surfaces[(first.GetObjectLayer() & GroupBits) * 16 + (second.GetObjectLayer() & GroupBits)];
					if (!surface)
						return;
					settings.mCombinedFriction = surface->Friction;
					settings.mCombinedRestitution = surface->Bounciness;
				}

				Ref<JoltRuntime> m_Runtime = JoltRuntime::Get(); // The first one to exist and the last one to go
				TreeChoice m_TreeChoice;
				TreeFilter m_TreeFilter;
				GroupFilter m_Groups;
				std::array<std::optional<Surface>, 256> m_Surfaces; // For two groups
				JPH::TempAllocatorImplWithMallocFallback m_Memory = JPH::TempAllocatorImplWithMallocFallback(8 << 20);
				std::unordered_map<Ref<Mesh>, JPH::RefConst<JPH::Shape>> m_Hulls;
				std::unordered_map<Ref<Mesh>, JPH::RefConst<JPH::Shape>> m_Meshes;
				JPH::PhysicsSystem m_System;
				int m_CreatedCount = 0;
				bool m_HasTooManyBodies = false;
				bool m_HasTooManyContacts = false;

				std::mutex m_EventMutex;
				std::vector<Event> m_Events;
		};

		// Which bodies a search can find
		class LayerQuery final : public JPH::ObjectLayerFilter
		{
			public:
				explicit LayerQuery(uint32_t groups) : m_Groups(groups) {}

				bool ShouldCollide(JPH::ObjectLayer layer) const override
				{
					return (layer & IsTriggerBit) == 0 && (m_Groups >> (layer & GroupBits) & 1) != 0;
				}

			private:
				uint32_t m_Groups;
		};

		class BodyQuery final : public JPH::BodyFilter
		{
			public:
				BodyQuery(const SceneBodies<JoltLibrary>& bodies, Entity ignored) : m_Bodies(bodies), m_Ignored(ignored)
				{
				}

				bool ShouldCollideLocked(const JPH::Body& body) const override
				{
					return m_Bodies.IsFound(JoltLibrary::GetSceneBody(body), m_Ignored);
				}

			private:
				const SceneBodies<JoltLibrary>& m_Bodies;
				Entity m_Ignored;
		};

		bool IsGroup(int group)
		{
			ENGINE_CORE_ASSERT(group >= 0 && group < 16, "A group is a number from 0 to 15.");
			return group >= 0 && group < 16;
		}

	}

	// ---- PhysicsWorld --------------------------------------------------------------------------

	struct PhysicsWorld::Data
	{
			explicit Data(Scene& scene) : Bodies(scene) {}

			SceneBodies<JoltLibrary> Bodies;

			// The body, which gets created if the entity is new
			SceneBodies<JoltLibrary>::Body* FindBody(Entity entity)
			{
				auto* body = Bodies.FindBody(entity);
				if (!body || !body->Handle)
				{
					Bodies.Read(Bodies.GetStep());
					body = Bodies.FindBody(entity);
				}
				return body && body->Handle ? body : nullptr;
			}
	};

	PhysicsWorld::PhysicsWorld(Scene& scene) : m_Data(CreateScope<Data>(scene)) {}

	PhysicsWorld::~PhysicsWorld() = default;

	void PhysicsWorld::SetCollision(int groupA, int groupB, bool collides)
	{
		if (IsGroup(groupA) && IsGroup(groupB))
			m_Data->Bodies.SetCollision(groupA, groupB, collides);
	}

	void PhysicsWorld::SetSurface(int groupA, int groupB, float friction, float bounciness)
	{
		if (IsGroup(groupA) && IsGroup(groupB))
			m_Data->Bodies.GetLibrary().SetSurface(groupA, groupB, friction, bounciness);
	}

	std::optional<CastHit> PhysicsWorld::CastRay(const Ray& ray, float distance, const QueryOptions& options) const
	{
		const JPH::PhysicsSystem& system = m_Data->Bodies.GetLibrary().GetSystem();
		const JPH::RRayCast cast(ToJolt(ray.Origin), ToJolt(ray.Direction * distance));
		JPH::RayCastSettings settings;
		settings.mTreatConvexAsSolid = false;
		JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> collector;
		system.GetNarrowPhaseQueryNoLock().CastRay(
			cast, settings, collector, {}, LayerQuery(options.Groups), BodyQuery(m_Data->Bodies, options.Ignored));
		if (!collector.HadHit())
			return std::nullopt;

		const JPH::RVec3 position = cast.GetPointOnRay(collector.mHit.mFraction);
		const JPH::Body* body = system.GetBodyLockInterfaceNoLock().TryGetBody(collector.mHit.mBodyID);
		if (!body)
			return std::nullopt;
		return CastHit{
			.Other = m_Data->Bodies.GetEntity(JoltLibrary::GetSceneBody(*body).Number),
			.Position = FromJolt(position),
			.Normal = FromJolt(body->GetWorldSpaceSurfaceNormal(collector.mHit.mSubShapeID2, position)),
			.Distance = collector.mHit.mFraction * distance,
		};
	}

	void PhysicsWorld::AddImpulse(Entity entity, const glm::vec3& impulse, const glm::vec3& position)
	{
		const auto* body = m_Data->FindBody(entity);
		if (!body || body->Settings.Type != BodyType::Dynamic)
			return;
		// The component always has the true velocity, so the game sees the change immediately.
		RigidBodyComponent& component = m_Data->Bodies.GetEntity(body->Number).Get<RigidBodyComponent>();
		const JPH::BodyInterface& bodies = m_Data->Bodies.GetLibrary().GetSystem().GetBodyInterfaceNoLock();
		component.Velocity += impulse / std::max(component.Mass, 0.001f);
		const glm::vec3 arm = position - FromJolt(bodies.GetCenterOfMassPosition(*body->Handle));
		if (!component.LocksRotation)
			component.AngularVelocity +=
				FromJolt(bodies.GetInverseInertia(*body->Handle).Multiply3x3(ToJolt(glm::cross(arm, impulse))));
	}

	glm::vec3 PhysicsWorld::GetVelocityAt(Entity entity, const glm::vec3& position) const
	{
		const auto* body = m_Data->FindBody(entity);
		if (!body || body->Settings.Type == BodyType::Static)
			return glm::vec3(0.0f);
		const RigidBodyComponent& component = m_Data->Bodies.GetEntity(body->Number).Get<RigidBodyComponent>();
		const JPH::BodyInterface& bodies = m_Data->Bodies.GetLibrary().GetSystem().GetBodyInterfaceNoLock();
		const glm::vec3 arm = position - FromJolt(bodies.GetCenterOfMassPosition(*body->Handle));
		return component.Velocity + glm::cross(component.AngularVelocity, arm);
	}

	void PhysicsWorld::ReadScene(Timestep step)
	{
		m_Data->Bodies.Read(step);
	}

	void PhysicsWorld::Update(Timestep step)
	{
		m_Data->Bodies.Update(step);
	}

	std::vector<glm::vec3> GetHullEdges(const Mesh& mesh)
	{
		const Ref<JoltRuntime> runtime = JoltRuntime::Get();
		const JPH::ShapeSettings::ShapeResult result = JoltLibrary::GetHullSettings(mesh).Create();
		std::vector<glm::vec3> edges;
		if (!result.IsValid())
			return edges;
		const auto& hull = static_cast<const JPH::ConvexHullShape&>(*result.Get());
		std::vector<JPH::uint> corners;
		for (JPH::uint face = 0; face < hull.GetNumFaces(); face++)
		{
			corners.resize(hull.GetNumVerticesInFace(face));
			hull.GetFaceVertices(face, JPH::uint(corners.size()), corners.data());
			for (size_t i = 0; i < corners.size(); i++)
			{
				// Every edge belongs to two faces, which go through it in opposite directions.
				const JPH::uint from = corners[i];
				const JPH::uint to = corners[(i + 1) % corners.size()];
				if (from > to)
					continue;
				edges.push_back(FromJolt(hull.GetPoint(from) + hull.GetCenterOfMass()));
				edges.push_back(FromJolt(hull.GetPoint(to) + hull.GetCenterOfMass()));
			}
		}
		return edges;
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Physics/PhysicsWorld.h"
#include "Engine/Physics/SceneBodies.h"

#include <box2d/box2d.h>

namespace Engine
{

	namespace
	{

		b2Vec2 ToBox2D(const glm::vec2& v)
		{
			return { v.x, v.y };
		}

		glm::vec2 FromBox2D(b2Vec2 v)
		{
			return { v.x, v.y };
		}

		// How far something is turned in the picture, counter-clockwise
		float GetAngle(const glm::quat& rotation)
		{
			const glm::vec3 axis = rotation * glm::vec3(1.0f, 0.0f, 0.0f);
			return std::atan2(axis.y, axis.x);
		}

		// Box2D compares these bits of two shapes. The first 16 are the groups of solid shapes, and
		// the next 16 are those of triggers.
		constexpr uint64_t SearchBit = uint64_t(1) << 32;

		class Box2DLibrary
		{
			public:
				using RigidBody = RigidBody2DComponent;
				using Collider = Collider2DComponent;
				using Id = b2BodyId;
				using Body = SceneBody<RigidBody, Collider, Id>;
				using Part = BodyPart<Collider>;

				Box2DLibrary()
				{
					m_Groups.fill(0xFFFF);
					b2WorldDef definition = b2DefaultWorldDef();
					definition.gravity = { 0.0f, 0.0f };
					m_World = b2CreateWorld(&definition);
				}

				~Box2DLibrary() { b2DestroyWorld(m_World); }

				Box2DLibrary(const Box2DLibrary&) = delete;
				Box2DLibrary& operator=(const Box2DLibrary&) = delete;

				[[nodiscard]] b2WorldId GetWorld() const { return m_World; }

				[[nodiscard]] static const PhysicsBody& GetSceneBody(b2ShapeId shape)
				{
					return *static_cast<const PhysicsBody*>(b2Shape_GetUserData(shape));
				}

				// ---- For SceneBodies -----------------------------------------------------------------

				// False if it was like that before.
				bool SetCollision(int groupA, int groupB, bool collides)
				{
					if ((m_Groups[groupA] >> groupB & 1) == (collides ? 1u : 0u))
						return false;
					const auto set = [&](int from, int to)
					{
						const uint32_t bit = 1u << to;
						m_Groups[from] = collides ? m_Groups[from] | bit : m_Groups[from] & ~bit;
					};
					set(groupA, groupB);
					set(groupB, groupA);
					return true;
				}

				// Every shape has a copy of the groups that it touches.
				void UpdateGroups(Id id) const
				{
					std::vector<b2ShapeId> shapes(size_t(b2Body_GetShapeCount(id)));
					(void)b2Body_GetShapes(id, shapes.data(), int(shapes.size()));
					for (const b2ShapeId shape : shapes)
					{
						const int group = std::countr_zero(b2Shape_GetFilter(shape).categoryBits) % 16;
						b2Shape_SetFilter(shape, GetShapeFilter(group, b2Shape_IsSensor(shape)));
					}
					b2Body_SetAwake(id, true);
				}

				static bool FindMesh(Entity /*entity*/, const Collider& /*collider*/, Ref<Mesh>& /*mesh*/)
				{
					return true;
				}

				static bool NeedsNewBody(const RigidBody& a, const RigidBody& b)
				{
					return a.Type != b.Type || a.LocksRotation != b.LocksRotation;
				}

				std::optional<Id> Create(const Body& body, const std::string& /*name*/)
				{
					const RigidBody& settings = body.Settings;
					b2BodyDef definition = b2DefaultBodyDef();
					definition.type = settings.Type == BodyType::Static	   ? b2_staticBody
									  : settings.Type == BodyType::Dynamic ? b2_dynamicBody
																		   : b2_kinematicBody;
					definition.position = b2ToPos(ToBox2D(body.Place.Position));
					definition.rotation = b2MakeRot(GetAngle(body.Place.Rotation));
					definition.linearVelocity = ToBox2D(settings.Velocity);
					definition.angularVelocity = settings.AngularVelocity;
					definition.linearDamping = std::max(settings.LinearDamping, 0.0f);
					definition.angularDamping = std::max(settings.AngularDamping, 0.0f);
					definition.gravityScale = settings.GravityFactor;
					definition.motionLocks.angularZ = settings.LocksRotation;
					definition.isBullet = settings.IsFast;
					const Id id = b2CreateBody(m_World, &definition);
					for (const Part& part : body.Parts)
						CreateShape(id, body, part);
					if (settings.Type == BodyType::Dynamic)
						SetMass(id, settings.Mass);
					return id;
				}

				static void Destroy(Id id) { b2DestroyBody(id); }

				static void SetPlace(Id id, const TransformComponent& place)
				{
					// Sleeping things do not notice that the ground below them is gone.
					if (b2Body_GetType(id) == b2_staticBody)
						b2Body_WakeTouching(id);
					b2Body_SetTransform(id, b2ToPos(ToBox2D(place.Position)), b2MakeRot(GetAngle(place.Rotation)));
					b2Body_SetAwake(id, true);
				}

				static void MoveTo(Id id, const TransformComponent& place, Timestep step)
				{
					const b2WorldTransform target = { .p = b2ToPos(ToBox2D(place.Position)),
													  .q = b2MakeRot(GetAngle(place.Rotation)) };
					b2Body_SetTargetTransform(id, target, step, true);
				}

				static void SetSettings(Id id, const RigidBody& settings)
				{
					if (settings.Type == BodyType::Static)
						return;
					b2Body_SetGravityScale(id, settings.GravityFactor);
					b2Body_SetLinearDamping(id, std::max(settings.LinearDamping, 0.0f));
					b2Body_SetAngularDamping(id, std::max(settings.AngularDamping, 0.0f));
					b2Body_SetBullet(id, settings.IsFast);
					if (settings.Type == BodyType::Dynamic)
						SetMass(id, settings.Mass);
					b2Body_SetLinearVelocity(id, ToBox2D(settings.Velocity));
					b2Body_SetAngularVelocity(id, settings.AngularVelocity);
					b2Body_SetAwake(id, true);
				}

				static void GetPlace(Id id, TransformComponent& place)
				{
					const glm::vec2 position = FromBox2D(b2ToVec2(b2Body_GetPosition(id)));
					place.Position.x = position.x;
					place.Position.y = position.y;
					// Something that is only tilted into the picture has to stay like that.
					const float angle = b2Rot_GetAngle(b2Body_GetRotation(id));
					if (std::abs(angle - GetAngle(place.Rotation)) > 1.0e-5f)
						place.Rotation = glm::angleAxis(angle, glm::vec3(0.0f, 0.0f, 1.0f));
				}

				static void GetVelocity(Id id, RigidBody& settings)
				{
					settings.Velocity = FromBox2D(b2Body_GetLinearVelocity(id));
					settings.AngularVelocity = b2Body_GetAngularVelocity(id);
				}

				[[nodiscard]] static bool IsAwake(Id id) { return b2Body_IsAwake(id); }
				static void Wake(Id id) { b2Body_SetAwake(id, true); }
				void SetGravity(const glm::vec3& gravity) { b2World_SetGravity(m_World, { gravity.x, gravity.y }); }
				static void FinishReading() {}

				void Step(Timestep step, ContactList& contacts)
				{
					b2World_Step(m_World, step, 4);

					const b2ContactEvents events = b2World_GetContactEvents(m_World);
					for (const b2ContactBeginTouchEvent& event :
						 std::span(events.beginEvents, size_t(events.beginCount)))
					{
						if (b2Shape_IsValid(event.shapeIdA) && b2Shape_IsValid(event.shapeIdB))
							contacts.Add(GetSceneBody(event.shapeIdA), GetSceneBody(event.shapeIdB), GetContact(event));
					}
					// Shapes that are gone have no body. SceneBodies has already told the list.
					for (const b2ContactEndTouchEvent& event : std::span(events.endEvents, size_t(events.endCount)))
					{
						if (b2Shape_IsValid(event.shapeIdA) && b2Shape_IsValid(event.shapeIdB))
							contacts.Remove(GetSceneBody(event.shapeIdA), GetSceneBody(event.shapeIdB), false);
					}

					const b2SensorEvents triggers = b2World_GetSensorEvents(m_World);
					for (const b2SensorBeginTouchEvent& event :
						 std::span(triggers.beginEvents, size_t(triggers.beginCount)))
					{
						if (IsNoticed(event.sensorShapeId, event.visitorShapeId))
							contacts.Add(
								GetSceneBody(event.sensorShapeId), GetSceneBody(event.visitorShapeId),
								{ .IsTrigger = true });
					}
					for (const b2SensorEndTouchEvent& event : std::span(triggers.endEvents, size_t(triggers.endCount)))
					{
						if (IsNoticed(event.sensorShapeId, event.visitorShapeId))
							contacts.Remove(
								GetSceneBody(event.sensorShapeId), GetSceneBody(event.visitorShapeId), false);
					}
				}

			private:
				static constexpr float SmallestSize = 0.01f; // Box2D ignores details that are smaller than 0.005.

				[[nodiscard]] b2Filter GetShapeFilter(int group, bool isTrigger) const
				{
					b2Filter filter = b2DefaultFilter();
					filter.categoryBits = uint64_t(1) << (isTrigger ? group + 16 : group);
					filter.maskBits = m_Groups[group] | SearchBit;
					if (!isTrigger)
						filter.maskBits |= uint64_t(m_Groups[group]) << 16;
					return filter;
				}

				void CreateShape(Id id, const Body& body, const Part& part) const
				{
					const Collider& collider = part.Values;
					TransformComponent place;
					place.Scale = body.Place.Scale;
					if (part.Place != glm::mat4(1.0f))
						place.SetMatrix(glm::scale(glm::mat4(1.0f), body.Place.Scale) * part.Place);
					place.Position += place.Rotation * (glm::vec3(collider.Center, 0.0f) * place.Scale);
					const glm::vec2 scale = glm::abs(glm::vec2(place.Scale));
					const b2Vec2 center = ToBox2D(place.Position);
					const b2Rot rotation = b2MakeRot(GetAngle(place.Rotation));

					b2ShapeDef definition = b2DefaultShapeDef();
					definition.userData = const_cast<PhysicsBody*>(static_cast<const PhysicsBody*>(&body));
					definition.material.friction = collider.Friction;
					definition.material.restitution = collider.Bounciness;
					definition.isSensor = collider.IsTrigger;
					definition.enableSensorEvents = true;
					definition.enableContactEvents = true;
					definition.enableHitEvents = true; // Or contacts have no speed.
					definition.filter = GetShapeFilter(std::clamp(collider.Group, 0, 15), collider.IsTrigger);

					const glm::vec2 half = glm::max(collider.Size * scale * 0.5f, glm::vec2(SmallestSize));
					using enum Collider::ShapeType;
					switch (collider.Shape)
					{
						case Box:
						{
							const b2Polygon box = b2MakeOffsetBox(half.x, half.y, center, rotation);
							b2CreatePolygonShape(id, &definition, &box);
							break;
						}
						case Circle:
						{
							const float radius = std::max(collider.Radius * std::max(scale.x, scale.y), SmallestSize);
							const b2Circle circle = { .center = center, .radius = radius };
							b2CreateCircleShape(id, &definition, &circle);
							break;
						}
						case Capsule:
						{
							const float length = half.y - half.x;
							if (length < SmallestSize)
							{
								const b2Circle circle = { .center = center, .radius = half.x };
								b2CreateCircleShape(id, &definition, &circle);
								break;
							}
							const b2Vec2 up = b2RotateVector(rotation, { 0.0f, length });
							const b2Capsule capsule = { .center1 = b2Sub(center, up),
														.center2 = b2Add(center, up),
														.radius = half.x };
							b2CreateCapsuleShape(id, &definition, &capsule);
							break;
						}
					}
				}

				// The shapes only decide how the mass is spread.
				static void SetMass(Id id, float mass)
				{
					mass = std::max(mass, 0.001f);
					b2MassData data = b2Body_GetMassData(id);
					data.rotationalInertia = data.mass > 0.0f ? data.rotationalInertia * mass / data.mass : mass;
					data.mass = mass;
					b2Body_SetMassData(id, data);
				}

				[[nodiscard]] static bool IsNoticed(b2ShapeId trigger, b2ShapeId visitor)
				{
					return b2Shape_IsValid(trigger) && b2Shape_IsValid(visitor) &&
						   b2Body_GetType(b2Shape_GetBody(visitor)) != b2_staticBody;
				}

				[[nodiscard]] static Contact GetContact(const b2ContactBeginTouchEvent& event)
				{
					Contact contact;
					if (!b2Contact_IsValid(event.contactId))
						return contact;
					const b2Manifold manifold = b2Contact_GetData(event.contactId).manifold;
					const b2Pos center = b2Body_GetWorldCenter(b2Shape_GetBody(event.shapeIdA));
					for (const b2ManifoldPoint& point : std::span(manifold.points, size_t(manifold.pointCount)))
					{
						const glm::vec2 position = FromBox2D(b2ToVec2(b2OffsetPos(center, point.anchorA)));
						contact.Position += glm::vec3(position, 0.0f) / float(manifold.pointCount);
						contact.Speed = std::max(contact.Speed, -point.normalVelocity);
					}
					contact.Normal = -glm::vec3(FromBox2D(manifold.normal), 0.0f);
					return contact;
				}

				b2WorldId m_World = b2_nullWorldId;
				std::array<uint32_t, 16> m_Groups; // Bit b of number a: these two groups touch each other.
		};

		using Bodies2D = SceneBodies<Box2DLibrary>;

		// What Box2D gets for a search
		struct Search
		{
				const Bodies2D& Bodies;
				Entity Ignored;
				float Distance = 0.0f;
				std::optional<CastHit> Hit = {};
				std::vector<Entity> Found = {};

				static float OnHit(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context)
				{
					Search& search = *static_cast<Search*>(context);
					const PhysicsBody& body = Box2DLibrary::GetSceneBody(shape);
					if (!search.Bodies.IsFound(body, search.Ignored))
						return -1.0f; // Go on as if it was not there.
					search.Hit = { .Other = search.Bodies.GetEntity(body.Number),
								   .Position = glm::vec3(FromBox2D(b2ToVec2(point)), 0.0f),
								   .Normal = glm::vec3(FromBox2D(normal), 0.0f),
								   .Distance = fraction * search.Distance };
					return fraction; // From now on, only what is nearer
				}

				static bool OnOverlap(b2ShapeId shape, void* context)
				{
					Search& search = *static_cast<Search*>(context);
					const PhysicsBody& body = Box2DLibrary::GetSceneBody(shape);
					const Entity entity = search.Bodies.GetEntity(body.Number);
					const bool isKnown = std::ranges::find(search.Found, entity) != search.Found.end();
					if (!isKnown && search.Bodies.IsFound(body, search.Ignored))
						search.Found.push_back(entity);
					return true;
				}
		};

		b2QueryFilter GetFilter(const QueryOptions& options)
		{
			b2QueryFilter filter = b2DefaultQueryFilter();
			filter.categoryBits = SearchBit;
			filter.maskBits = options.Groups & 0xFFFF;
			return filter;
		}

		b2ShapeProxy GetBox(const glm::vec2& size)
		{
			const glm::vec2 half = size * 0.5f;
			const std::array<b2Vec2, 4> corners = {
				{ { -half.x, -half.y }, { half.x, -half.y }, { half.x, half.y }, { -half.x, half.y } }
			};
			return b2MakeProxy(corners.data(), int(corners.size()), 0.0f);
		}

	}

	struct PhysicsWorld2D::Data
	{
			explicit Data(Scene& scene) : Bodies(scene) {}

			Bodies2D Bodies;
	};

	PhysicsWorld2D::PhysicsWorld2D(Scene& scene) : m_Data(CreateScope<Data>(scene)) {}

	PhysicsWorld2D::~PhysicsWorld2D() = default;

	void PhysicsWorld2D::SetCollision(int groupA, int groupB, bool collides)
	{
		ENGINE_CORE_ASSERT(std::min(groupA, groupB) >= 0 && std::max(groupA, groupB) < 16, "Groups are 0 to 15.");
		if (std::min(groupA, groupB) < 0 || std::max(groupA, groupB) > 15)
			return;
		m_Data->Bodies.SetCollision(groupA, groupB, collides);
	}

	std::optional<CastHit> PhysicsWorld2D::CastRay(
		const glm::vec2& origin, const glm::vec2& direction, float distance, const QueryOptions& options) const
	{
		Search search = { .Bodies = m_Data->Bodies, .Ignored = options.Ignored, .Distance = distance };
		b2World_CastRay(
			m_Data->Bodies.GetLibrary().GetWorld(), b2ToPos(ToBox2D(origin)), ToBox2D(direction * distance),
			GetFilter(options), Search::OnHit, &search);
		return search.Hit;
	}

	std::optional<CastHit> PhysicsWorld2D::CastBox(
		const glm::vec2& center, const glm::vec2& size, const glm::vec2& direction, float distance,
		const QueryOptions& options) const
	{
		Search search = { .Bodies = m_Data->Bodies, .Ignored = options.Ignored, .Distance = distance };
		const b2ShapeProxy box = GetBox(size);
		b2World_CastShape(
			m_Data->Bodies.GetLibrary().GetWorld(), b2ToPos(ToBox2D(center)), &box, ToBox2D(direction * distance),
			GetFilter(options), Search::OnHit, &search);
		return search.Hit;
	}

	std::vector<Entity> PhysicsWorld2D::FindInBox(
		const glm::vec2& center, const glm::vec2& size, const QueryOptions& options) const
	{
		Search search = { .Bodies = m_Data->Bodies, .Ignored = options.Ignored };
		const b2ShapeProxy box = GetBox(size);
		b2World_OverlapShape(
			m_Data->Bodies.GetLibrary().GetWorld(), b2ToPos(ToBox2D(center)), &box, GetFilter(options),
			Search::OnOverlap, &search);
		return std::move(search.Found);
	}

	void PhysicsWorld2D::AddImpulse(Entity entity, const glm::vec2& impulse, const glm::vec2& position)
	{
		Bodies2D& bodies = m_Data->Bodies;
		Bodies2D::Body* body = bodies.FindBody(entity);
		if (!body || !body->Handle)
		{
			bodies.Read(bodies.GetStep()); // The entity can be new.
			body = bodies.FindBody(entity);
		}
		if (!body || !body->Handle || body->Settings.Type != BodyType::Dynamic)
			return;
		// The component always has the true velocity, so the game sees the change immediately.
		RigidBody2DComponent& component = bodies.GetEntity(body->Number).Get<RigidBody2DComponent>();
		component.Velocity += impulse / std::max(component.Mass, 0.001f);
		const float inertia = b2Body_GetRotationalInertia(*body->Handle);
		const glm::vec2 arm = position - FromBox2D(b2ToVec2(b2Body_GetWorldCenter(*body->Handle)));
		if (!component.LocksRotation && inertia > 0.0f)
			component.AngularVelocity += (arm.x * impulse.y - arm.y * impulse.x) / inertia;
	}

	void PhysicsWorld2D::ReadScene(Timestep step)
	{
		m_Data->Bodies.Read(step);
	}

	void PhysicsWorld2D::Update(Timestep step)
	{
		m_Data->Bodies.Update(step);
	}

}

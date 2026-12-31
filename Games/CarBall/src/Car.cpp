// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Car.h"
#include "Curve.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>

#include <cmath>

using namespace Engine;

// The order of the steps and all numbers are explained in docs/CARBALL.md.
namespace CarBall
{

	namespace
	{

		struct WheelPlace
		{
				glm::vec3 Position; // Where the spring is fixed, seen from the center of mass
				float Radius;
				float SpringLength; // Without any load
				float SpringScale;
		};

		constexpr std::array<WheelPlace, 4> WheelPlaces = { {
			{ { -0.259f, 0.208f, -0.5125f }, 0.125f, 0.268f, 35.75f },
			{ { 0.259f, 0.208f, -0.5125f }, 0.125f, 0.268f, 35.75f },
			{ { -0.295f, 0.208f, 0.3375f }, 0.15f, 0.251f, 54.265f },
			{ { 0.295f, 0.208f, 0.3375f }, 0.15f, 0.251f, 54.265f },
		} };

		constexpr float SpringTravel = 0.12f;
		constexpr float SpringStiffness = 500.0f;
		constexpr float SpringDampingIn = 25.0f;
		constexpr float SpringDampingOut = 40.0f;
		constexpr float HardStop = 0.025f; // Beyond this, the ground pushes back like a wall.

		constexpr float MaxTurnSpeed = 5.5f;
		constexpr float SlowSpeed = 0.25f; // Below this speed, a car without throttle stops at once.
		constexpr float CoastingBrake = 0.15f;
		constexpr float DriftStart = 5.0f; // Per second
		constexpr float DriftEnd = 2.0f;

		constexpr float BoostPerSecond = 100.0f / 3.0f;
		constexpr float ShortestBoost = 0.1f;

		constexpr float ShortestJump = 0.025f;
		constexpr float LongestJump = 0.2f;
		constexpr float SecondJumpLimit = 1.25f;

		constexpr float DodgeTurnTime = 0.65f;
		constexpr float DodgePitchLock = 0.95f;
		constexpr float DodgeRollForce = 260.0f;
		constexpr float DodgePitchForce = 224.0f;
		constexpr float DodgeDeadZone = 0.5f;

		constexpr float AirThrottle = 0.667f;
		constexpr glm::vec3 AirTurnForce = { 12.46f, 9.11f, 38.34f }; // Pitch, yaw and roll
		constexpr glm::vec3 AirTurnDamping = { 2.88f, 1.92f, 4.79f };

		constexpr Curve<3> EngineFactor = { { { { 0.0f, 1.0f }, { 14.0f, 0.1f }, { 14.1f, 0.0f } } } };
		constexpr Curve<6> SteeringAngle = { { {
			{ 0.0f, 0.53356f },
			{ 5.0f, 0.3193f },
			{ 10.0f, 0.18203f },
			{ 15.0f, 0.1057f },
			{ 17.5f, 0.08507f },
			{ 30.0f, 0.03454f },
		} } };
		constexpr Curve<2> DriftSteeringAngle = { { { { 0.0f, 0.39235f }, { 25.0f, 0.1261f } } } };
		constexpr Curve<2> GripFactor = { { { { 0.0f, 1.0f }, { 1.0f, 0.2f } } } };
		constexpr Curve<2> DriftEngineFactor = { { { { 0.0f, 0.5f }, { 1.0f, 0.9f } } } };
		constexpr Curve<3> CoastingGrip = { { { { 0.0f, 0.1f }, { 0.7075f, 0.5f }, { 1.0f, 1.0f } } } };

		// The car during one step. Forces are collected first and change the velocity together.
		class CarStep
		{
			public:
				CarStep(Entity entity, CarComponent& car, float time)
					: m_Entity(entity), m_Car(car), m_Body(entity.Get<RigidBodyComponent>()),
					  m_Transform(entity.GetTransform()), m_Time(time), m_Axes(glm::mat3_cast(m_Transform.Rotation)),
					  m_Right(m_Axes[0]), m_Up(m_Axes[1]), m_Forward(-m_Axes[2])
				{
					// A solid box
					const glm::vec3 square = CarComponent::BoxSize * CarComponent::BoxSize;
					const glm::vec3 inertia = CarComponent::Mass / 12.0f *
											  glm::vec3(square.y + square.z, square.x + square.z, square.x + square.y);
					m_InverseInertia =
						m_Axes *
						glm::mat3(
							glm::vec3(1.0f / inertia.x, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f / inertia.y, 0.0f),
							glm::vec3(0.0f, 0.0f, 1.0f / inertia.z)) *
						glm::transpose(m_Axes);
				}

				void Run()
				{
					m_Body.Velocity += m_Car.AddedVelocity;
					m_Car.AddedVelocity = glm::vec3(0.0f);
					Limit(m_Body.Velocity, m_Car.Tuning.MaxSpeed);
					Limit(m_Body.AngularVelocity, MaxTurnSpeed);
					UpdateSupersonic();

					const CarControls& controls = m_Car.Controls;
					m_ForwardSpeed = glm::dot(m_Body.Velocity, m_Forward);
					m_IsJumpPressed = controls.Jump && !m_Car.WasJumpHeld;
					m_Car.WasJumpHeld = controls.Jump;

					FindGround();
					UpdateWheels();
					if (m_WheelCount < 3)
						TurnInAir();
					else
						m_Car.IsDodging = false;
					UpdateJump();
					UpdateTurningOver();
					UpdateSecondJump();
					if (controls.Throttle != 0.0f && ((m_WheelCount > 0 && m_WheelCount < 4) || m_Car.TouchesGround))
						PullOntoWheels();
					UpdateBoost();

					m_Body.Velocity += m_Push / CarComponent::Mass + m_Acceleration * m_Time;
					m_Body.AngularVelocity += m_InverseInertia * m_Turn + m_TurnAcceleration * m_Time;
				}

			private:
				static void Limit(glm::vec3& vector, float length)
				{
					const float current = glm::length(vector);
					if (current > length)
						vector *= length / current;
				}

				void AddPush(const glm::vec3& push, const glm::vec3& arm)
				{
					m_Push += push;
					m_Turn += glm::cross(arm, push);
				}

				[[nodiscard]] glm::vec3 GetVelocityAt(const glm::vec3& arm) const
				{
					return m_Body.Velocity + glm::cross(m_Body.AngularVelocity, arm);
				}

				// The mass that a push at this place seems to have
				[[nodiscard]] float GetMassAt(const glm::vec3& arm, const glm::vec3& direction) const
				{
					const glm::vec3 turn = glm::cross(m_InverseInertia * glm::cross(arm, direction), arm);
					return 1.0f / (1.0f / CarComponent::Mass + glm::dot(turn, direction));
				}

				void UpdateSupersonic()
				{
					const float speed = glm::length(m_Body.Velocity);
					if (speed >= CarComponent::SupersonicSpeed)
					{
						m_Car.IsSupersonic = true;
						m_Car.SlowTime = 0.0f;
					}
					else if (m_Car.IsSupersonic)
					{
						m_Car.SlowTime += m_Time;
						if (m_Car.SlowTime > 1.0f || speed < CarComponent::SupersonicSpeed - 1.0f)
							m_Car.IsSupersonic = false;
					}
				}

				void FindGround()
				{
					const PhysicsWorld& physics = m_Entity.GetScene().GetPhysics();
					glm::vec3 normals(0.0f);
					m_WheelCount = 0;
					for (size_t i = 0; i < WheelPlaces.size(); i++)
					{
						const WheelPlace& place = WheelPlaces[i];
						CarComponent::Wheel& wheel = m_Car.Wheels[i];
						const glm::vec3 start = m_Transform.Position + m_Axes * place.Position;
						const float reach = place.SpringLength + SpringTravel + place.Radius - HardStop;
						const auto hit = physics.CastRay({ start, -m_Up }, reach, { .Ignored = m_Entity });
						wheel.HasContact = hit.has_value();
						if (!hit)
						{
							wheel.Length = place.SpringLength + SpringTravel;
							wheel.Normal = m_Up;
							continue;
						}
						m_WheelCount++;
						wheel.Position = hit->Position;
						wheel.Normal = hit->Normal;
						wheel.Length = std::clamp(
							hit->Distance - place.Radius, place.SpringLength - SpringTravel,
							place.SpringLength + SpringTravel);
						normals += hit->Normal;

						const glm::vec3 arm = hit->Position - m_Transform.Position;
						const float speed = glm::dot(hit->Normal, GetVelocityAt(arm));
						const float slope = glm::dot(hit->Normal, m_Up);
						const float factor = slope > 0.1f ? 1.0f / slope : 10.0f;
						const float springSpeed = slope > 0.1f ? speed * factor : 0.0f;
						const float damping = springSpeed < 0.0f ? SpringDampingIn : SpringDampingOut;
						const float force =
							((place.SpringLength - wheel.Length) * SpringStiffness * factor - damping * springSpeed) *
							place.SpringScale;
						if (force <= 0.0f)
							continue;
						float push = force * m_Time;
						const float excess = place.SpringLength + place.Radius - HardStop - hit->Distance;
						if (excess > 0.0f)
						{
							const float stop = 0.2f * excess / m_Time - speed;
							push += std::max(stop, 0.0f) * GetMassAt(arm, hit->Normal) * 0.25f;
						}
						AddPush(hit->Normal * push, arm);
					}
					m_Car.IsOnGround = m_WheelCount >= 3;
					m_GroundNormal = m_WheelCount > 0 ? glm::normalize(normals) : glm::vec3(0.0f, 1.0f, 0.0f);

					m_Car.TouchesGround = false;
					float closest = 0.03f;
					for (int i = 0; i < 8; i++)
					{
						const glm::vec3 corner((i & 1) ? 0.5f : -0.5f, (i & 2) ? 0.5f : -0.5f, (i & 4) ? 0.5f : -0.5f);
						const Field::Surface surface = Field::GetSurface(
							m_Transform.Position + m_Axes * (CarComponent::BoxCenter + CarComponent::BoxSize * corner));
						if (surface.Distance < closest)
						{
							closest = surface.Distance;
							m_Car.TouchesGround = true;
							m_BodyNormal = surface.Normal;
						}
					}
				}

				void UpdateWheels()
				{
					const CarControls& controls = m_Car.Controls;
					const CarTuning& tuning = m_Car.Tuning;
					const float speed = std::abs(m_ForwardSpeed);
					m_Car.DriftAmount =
						std::clamp(m_Car.DriftAmount + (controls.Drift ? DriftStart : -DriftEnd) * m_Time, 0.0f, 1.0f);
					const float drift = m_Car.DriftAmount;

					const float throttle = controls.Boost && HasBoost() ? 1.0f : controls.Throttle;
					float engine = throttle;
					float brake = 0.0f;
					if (!controls.Drift)
					{
						if (std::abs(throttle) < 0.001f)
						{
							engine = 0.0f;
							brake = speed < SlowSpeed ? 1.0f : CoastingBrake;
						}
						else if (speed > SlowSpeed && (throttle > 0.0f) != (m_ForwardSpeed > 0.0f))
						{
							engine = 0.0f;
							brake = 1.0f;
						}
					}
					float engineForce = engine * tuning.EngineForce * EngineFactor.Get(speed);
					if (m_WheelCount < 3)
						engineForce *= 0.25f;

					const float turn = glm::mix(SteeringAngle.Get(speed), DriftSteeringAngle.Get(speed), drift) *
									   controls.Steer * tuning.Steering;
					for (size_t i = 0; i < m_Car.Wheels.size(); i++)
					{
						CarComponent::Wheel& wheel = m_Car.Wheels[i];
						wheel.Turn = i < 2 ? turn : 0.0f;
						wheel.Slip = 0.0f;
						if (!wheel.HasContact)
						{
							wheel.Roll += throttle * 30.0f * m_Time;
							continue;
						}
						const glm::vec3 axle = glm::angleAxis(-wheel.Turn, m_Up) * m_Right;
						const glm::vec3 side = glm::normalize(axle - wheel.Normal * glm::dot(axle, wheel.Normal));
						const glm::vec3 ahead = glm::normalize(glm::cross(wheel.Normal, side));
						const glm::vec3 arm = wheel.Position - m_Transform.Position;
						const glm::vec3 velocity = GetVelocityAt(arm);
						const float sideSpeed = glm::dot(velocity, side);
						const float aheadSpeed = glm::dot(velocity, ahead);
						wheel.Slip = std::abs(sideSpeed);
						wheel.Roll += aheadSpeed / WheelPlaces[i].Radius * m_Time;

						// The more it slides sideways, the less it holds.
						const glm::vec3 top = GetVelocityAt(m_Axes * WheelPlaces[i].Position);
						const float topSide = std::abs(glm::dot(top, axle));
						const float slide =
							topSide > 0.05f ? topSide / (std::abs(glm::dot(top, ahead)) + topSide) : 0.0f;
						float grip = GripFactor.Get(slide) * glm::mix(1.0f, tuning.DriftGrip, drift);
						float traction = glm::mix(1.0f, DriftEngineFactor.Get(slide), drift);
						if (throttle == 0.0f)
						{
							const float factor = CoastingGrip.Get(wheel.Normal.y);
							grip *= factor;
							traction *= factor;
						}

						float push = 0.0f;
						if (engine != 0.0f)
							push = engineForce * 0.25f * m_Time;
						else if (brake > 0.0f)
						{
							const float most = brake * tuning.BrakeForce * 0.25f * m_Time;
							push = std::clamp(-aheadSpeed * 0.25f, -most, most);
						}
						const float hold = -0.1f * sideSpeed * GetMassAt(arm, side) * grip * tuning.Grip;
						// At the height of the center of mass, so the car does not lean over.
						AddPush(
							ahead * (push * traction * CarComponent::Mass) + side * hold,
							arm - m_Up * glm::dot(arm, m_Up));
					}

					if (m_WheelCount > 0) // Wheels stick to walls.
					{
						float stick = 0.5f;
						if (throttle != 0.0f || speed > SlowSpeed)
							stick += 1.0f - std::abs(m_GroundNormal.y);
						m_Acceleration -= m_GroundNormal * (stick * Field::Gravity);
					}
				}

				void TurnInAir()
				{
					const CarControls& controls = m_Car.Controls;
					if (m_Car.IsDodging && m_Car.DodgeTime >= DodgeTurnTime)
						m_Car.IsDodging = false;

					bool hasControl = true;
					if (m_Car.IsDodging)
					{
						float pitch = m_Car.DodgeTurn.x;
						hasControl = false;
						if (pitch * controls.Pitch < 0.0f) // Against it, which cancels the turn.
						{
							pitch *= 1.0f - std::abs(controls.Pitch);
							hasControl = true;
						}
						m_TurnAcceleration +=
							m_Right * (pitch * DodgePitchForce) + m_Forward * (m_Car.DodgeTurn.y * DodgeRollForce);
					}

					if (hasControl && !m_Car.IsTurningOver && m_WheelCount == 0)
					{
						const bool isLocked = m_Car.IsDodging || (m_Car.HasDodged && m_Car.DodgeTime < DodgePitchLock);
						const float pitch = isLocked ? 0.0f : controls.Pitch;
						const glm::vec3 turn(
							glm::dot(m_Body.AngularVelocity, m_Right), glm::dot(m_Body.AngularVelocity, m_Up),
							glm::dot(m_Body.AngularVelocity, m_Forward));
						m_TurnAcceleration +=
							m_Right * (pitch * AirTurnForce.x - turn.x * AirTurnDamping.x * (1.0f - std::abs(pitch)));
						m_TurnAcceleration += m_Up * (-controls.Yaw * AirTurnForce.y -
													  turn.y * AirTurnDamping.y * (1.0f - std::abs(controls.Yaw)));
						m_TurnAcceleration += m_Forward * (controls.Roll * AirTurnForce.z - turn.z * AirTurnDamping.z);
					}
					m_Acceleration += m_Forward * (controls.Throttle * AirThrottle);
				}

				void UpdateJump()
				{
					const CarTuning& tuning = m_Car.Tuning;
					if (m_Car.IsOnGround && !m_Car.IsJumping && m_Car.JumpTime >= ShortestJump * 2.0f)
					{
						m_Car.HasJumped = false;
						m_Car.JumpTime = 0.0f;
					}

					if (m_Car.IsJumping)
						m_Car.IsJumping =
							m_Car.JumpTime < ShortestJump || (m_Car.Controls.Jump && m_Car.JumpTime < LongestJump);
					else if (m_Car.IsOnGround && m_IsJumpPressed)
					{
						m_Car.IsJumping = true;
						m_Car.JumpTime = 0.0f;
						m_Car.JumpCount++;
						m_Body.Velocity += m_Up * tuning.JumpSpeed;
					}
					if (m_Car.IsJumping)
					{
						m_Car.HasJumped = true;
						m_Acceleration += m_Up * (tuning.JumpForce * (m_Car.JumpTime < ShortestJump ? 0.62f : 1.0f));
					}
					if (m_Car.HasJumped)
						m_Car.JumpTime += m_Time;
				}

				// A jump on the roof puts the car back onto its wheels.
				void UpdateTurningOver()
				{
					if (m_IsJumpPressed && m_Car.TouchesGround && m_BodyNormal.y > 0.707f)
					{
						const float roll = std::atan2(-m_Right.y, m_Up.y);
						if (std::abs(roll) > 2.8f)
						{
							m_Car.IsTurningOver = true;
							m_Car.TurnOverTime = 0.4f * std::abs(roll) / 3.14159265f;
							m_Car.TurnOverSide = roll > 0.0f ? -1.0f : 1.0f;
							m_Body.Velocity -= m_Up * 2.0f;
						}
					}
					if (m_Car.IsTurningOver)
					{
						m_Car.IsTurningOver = m_Car.TurnOverTime > 0.0f;
						if (m_Car.IsTurningOver)
							m_TurnAcceleration += m_Forward * (50.0f * m_Car.TurnOverSide);
						m_Car.TurnOverTime -= m_Time;
					}
				}

				void UpdateSecondJump()
				{
					if (m_Car.IsOnGround)
					{
						m_Car.HasDoubleJumped = false;
						m_Car.HasDodged = false;
						m_Car.TimeSinceJump = 0.0f;
						m_Car.DodgeTime = 0.0f;
					}
					else
					{
						m_Car.TimeSinceJump = m_Car.HasJumped && !m_Car.IsJumping ? m_Car.TimeSinceJump + m_Time : 0.0f;
						if (m_IsJumpPressed && m_Car.CanDodge() && !m_Car.IsTurningOver)
						{
							const CarControls& controls = m_Car.Controls;
							const float stick =
								std::abs(controls.Yaw) + std::abs(controls.Pitch) + std::abs(controls.Roll);
							if (stick >= DodgeDeadZone)
								StartDodge();
							else
							{
								m_Body.Velocity += m_Up * m_Car.Tuning.JumpSpeed;
								m_Car.HasDoubleJumped = true;
								m_Car.JumpCount++;
							}
						}
					}

					if (m_Car.HasDodged)
					{
						m_Car.DodgeTime += m_Time;
						if (m_Car.IsDodging && m_Car.DodgeTime >= 0.15f && m_Car.DodgeTime <= DodgeTurnTime &&
							(m_Body.Velocity.y < 0.0f || m_Car.DodgeTime < 0.21f))
							m_Body.Velocity.y *= std::pow(0.65f, m_Time * 120.0f);
					}
				}

				void StartDodge()
				{
					const CarControls& controls = m_Car.Controls;
					m_Car.HasDodged = true;
					m_Car.IsDodging = true;
					m_Car.DodgeTime = 0.0f;
					m_Car.DodgeCount++;

					glm::vec2 direction(controls.Yaw + controls.Roll, -controls.Pitch); // To the right and ahead
					if (std::abs(direction.x) < 0.1f && std::abs(direction.y) < 0.1f)
						direction = glm::vec2(0.0f);
					else
						direction = glm::normalize(direction);
					m_Car.DodgeTurn = { -direction.y, direction.x };
					if (std::abs(direction.x) < 0.1f)
						direction.x = 0.0f;
					if (std::abs(direction.y) < 0.1f)
						direction.y = 0.0f;
					if (direction == glm::vec2(0.0f))
						return;

					const float speed = std::abs(m_ForwardSpeed) / 23.0f;
					const bool isBackwards = std::abs(m_ForwardSpeed) < 1.0f
												 ? direction.y < 0.0f
												 : (direction.y >= 0.0f) != (m_ForwardSpeed >= 0.0f);
					glm::vec2 push = direction * m_Car.Tuning.DodgeSpeed;
					push.x *= 1.0f + 0.9f * speed;
					if (isBackwards)
						push.y *= (1.0f + 1.5f * speed) * 16.0f / 15.0f;
					glm::vec3 ahead(m_Forward.x, 0.0f, m_Forward.z);
					const float length = glm::length(ahead);
					ahead = length > 0.001f ? ahead / length : glm::vec3(0.0f, 0.0f, -1.0f);
					const glm::vec3 right(-ahead.z, 0.0f, ahead.x);
					m_Body.Velocity += ahead * push.y + right * push.x;
				}

				void PullOntoWheels()
				{
					const glm::vec3 up = m_WheelCount > 0 ? m_GroundNormal : m_BodyNormal;
					// Both turn the up axis of the car towards the ground's.
					const glm::vec3 right = glm::cross(m_Forward, up);
					const glm::vec3 ahead = glm::cross(up, right);
					const float rollPart = 1.0f - std::clamp(glm::dot(m_Right, right), 0.0f, 1.0f);
					const float pitchPart = 1.0f - std::clamp(glm::dot(m_Forward, ahead), 0.0f, 1.0f);
					const float rollSide = glm::dot(m_Right, up) >= 0.0f ? 1.0f : -1.0f;
					const float pitchSide = glm::dot(m_Forward, up) >= 0.0f ? -1.0f : 1.0f;
					m_Acceleration -= up;
					m_TurnAcceleration +=
						(m_Forward * (rollSide * rollPart) + m_Right * (pitchSide * pitchPart)) * 80.0f;
				}

				[[nodiscard]] bool HasBoost() const { return m_Car.Boost > 0.0f || m_Car.HasEndlessBoost; }

				void UpdateBoost()
				{
					const bool wants = m_Car.Controls.Boost || (m_Car.IsBoosting && m_Car.BoostTime < ShortestBoost);
					m_Car.IsBoosting = wants && HasBoost();
					m_Car.BoostTime = m_Car.IsBoosting ? m_Car.BoostTime + m_Time : 0.0f;
					if (!m_Car.IsBoosting)
						return;
					if (!m_Car.HasEndlessBoost)
						m_Car.Boost = std::max(m_Car.Boost - BoostPerSecond * m_Time, 0.0f);
					m_Acceleration +=
						m_Forward * (m_Car.IsOnGround ? m_Car.Tuning.BoostForce : m_Car.Tuning.AirBoostForce);
				}

				Entity m_Entity;
				CarComponent& m_Car;
				RigidBodyComponent& m_Body;
				const TransformComponent& m_Transform;
				float m_Time;
				glm::mat3 m_Axes;
				glm::vec3 m_Right;
				glm::vec3 m_Up;
				glm::vec3 m_Forward;
				glm::mat3 m_InverseInertia;

				float m_ForwardSpeed = 0.0f;
				bool m_IsJumpPressed = false;
				int m_WheelCount = 0;
				glm::vec3 m_GroundNormal = { 0.0f, 1.0f, 0.0f };
				glm::vec3 m_BodyNormal = { 0.0f, 1.0f, 0.0f };

				glm::vec3 m_Push = { 0.0f, 0.0f, 0.0f }; // In kg * m/s
				glm::vec3 m_Turn = { 0.0f, 0.0f, 0.0f };
				glm::vec3 m_Acceleration = { 0.0f, 0.0f, 0.0f };
				glm::vec3 m_TurnAcceleration = { 0.0f, 0.0f, 0.0f };
		};

	}

	void CarTuning::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("EngineForce", EngineForce, { .Min = 0.0f, .Step = 0.1f });
		fields.Visit("BrakeForce", BrakeForce, { .Min = 0.0f, .Step = 0.1f });
		fields.Visit("BoostForce", BoostForce, { .Min = 0.0f, .Step = 0.1f });
		fields.Visit("AirBoostForce", AirBoostForce, { .Min = 0.0f, .Step = 0.1f });
		fields.Visit("JumpForce", JumpForce, { .Min = 0.0f, .Step = 0.1f });
		fields.Visit("JumpSpeed", JumpSpeed, { .Min = 0.0f, .Step = 0.05f });
		fields.Visit("DodgeSpeed", DodgeSpeed, { .Min = 0.0f, .Step = 0.05f });
		fields.Visit("MaxSpeed", MaxSpeed, { .Min = 0.0f, .Step = 0.1f });
		fields.Visit("Grip", Grip, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("DriftGrip", DriftGrip, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("Steering", Steering, { .Min = 0.0f, .Step = 0.01f });
	}

	void CarComponent::VisitFields(FieldVisitor& fields)
	{
		fields.Visit("Boost", Boost, { .Min = 0.0f, .Max = MaxBoost, .Step = 1.0f });
		fields.Visit("HasEndlessBoost", HasEndlessBoost);
		Tuning.VisitFields(fields);
	}

	bool CarComponent::CanDodge() const
	{
		return !IsOnGround && !HasDodged && !HasDoubleJumped && TimeSinceJump < SecondJumpLimit;
	}

	void CarComponent::Reset(Entity entity, const glm::vec2& position, const glm::vec3& direction, float boost)
	{
		CarComponent fresh;
		fresh.Side = Side;
		fresh.HasEndlessBoost = HasEndlessBoost;
		fresh.Tuning = Tuning;
		fresh.Boost = boost;
		fresh.JumpCount = JumpCount;
		fresh.DodgeCount = DodgeCount;
		fresh.WasJumpHeld = true; // A held button does not jump at once.
		*this = fresh;

		TransformComponent& transform = entity.GetTransform();
		transform.Position = { position.x, RestHeight, position.y };
		transform.LookAlong(glm::normalize(glm::vec3(direction.x, 0.0f, direction.z)));
		RigidBodyComponent& body = entity.Get<RigidBodyComponent>();
		body.Velocity = glm::vec3(0.0f);
		body.AngularVelocity = glm::vec3(0.0f);
	}

	void CarComponent::Step(Entity entity, float time)
	{
		if (IsFrozen || IsDemolished)
		{
			RigidBodyComponent& body = entity.Get<RigidBodyComponent>();
			body.AngularVelocity = glm::vec3(0.0f);
			body.Velocity = glm::vec3(0.0f);
			body.GravityFactor = 0.0f;
			IsBoosting = false;
			WasJumpHeld = Controls.Jump;
			return;
		}
		entity.Get<RigidBodyComponent>().GravityFactor = 1.0f;
		CarStep(entity, *this, time).Run();
	}

	Entity CreateCar(Scene& scene, std::string name, Team side)
	{
		Entity entity = scene.CreateEntity(std::move(name));
		entity.Add<RigidBodyComponent>(
			{ .Mass = CarComponent::Mass, .AngularDamping = 0.0f, .IsFast = true, .IsCentered = true });
		entity.Add<ColliderComponent>(
			{ .Center = CarComponent::BoxCenter, .Size = CarComponent::BoxSize, .Group = CarGroup });
		entity.Add<CarComponent>({ .Side = side });
		return entity;
	}

	void SetUpPhysics(Scene& scene)
	{
		scene.Settings.Gravity = { 0.0f, -Field::Gravity, 0.0f };
		PhysicsWorld& physics = scene.GetPhysics();
		physics.SetSurface(BallGroup, FieldGroup, 0.35f, 0.6f);
		physics.SetSurface(BallGroup, CarGroup, 2.0f, 0.0f);
		physics.SetSurface(CarGroup, FieldGroup, 0.3f, 0.3f);
		physics.SetSurface(CarGroup, CarGroup, 0.09f, 0.1f);
	}

}

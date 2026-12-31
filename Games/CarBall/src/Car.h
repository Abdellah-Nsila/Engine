// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Field.h"

#include <Engine.h>

#include <array>

namespace CarBall
{

	// The groups of the colliders
	inline constexpr int FieldGroup = 0;
	inline constexpr int CarGroup = 1;
	inline constexpr int BallGroup = 2;

	// What a player or a bot wants. Everything goes from -1 to 1.
	struct CarControls
	{
			float Throttle = 0.0f;
			float Steer = 0.0f; // 1 is right.
			float Pitch = 0.0f; // 1 lifts the nose.
			float Yaw = 0.0f; // 1 is right.
			float Roll = 0.0f; // 1 is clockwise, seen from behind.
			bool Jump = false;
			bool Boost = false;
			bool Drift = false;
	};

	// How a car drives. The normal values are measured, see docs/CARBALL.md.
	struct CarTuning
	{
			float EngineForce = 16.0f; // All of these are accelerations in m/s²
			float BrakeForce = 35.0f;
			float BoostForce = 9.92f;
			float AirBoostForce = 10.58f;
			float JumpForce = 14.6f;
			float JumpSpeed = 2.92f;
			float DodgeSpeed = 5.0f;
			float MaxSpeed = 23.0f;
			float Grip = 1.0f;
			float DriftGrip = 0.1f;
			float Steering = 1.0f;

			void VisitFields(Engine::FieldVisitor& fields);
			bool operator==(const CarTuning&) const = default;
	};

	// A car that drives like in the original: rays instead of wheels, springs, and as much grip as
	// the measured curves say. It is on an entity with a rigid body.
	struct CarComponent
	{
			static constexpr float Mass = 180.0f;
			// The box of the car, and its middle seen from the center of mass
			static constexpr glm::vec3 BoxSize = { 0.867f, 0.387f, 1.205f };
			static constexpr glm::vec3 BoxCenter = { 0.0f, 0.208f, -0.139f };
			static constexpr float RestHeight = 0.17f; // Of the center of mass
			static constexpr float MaxBoost = 100.0f;
			static constexpr float StartBoost = 33.3f;
			static constexpr float SupersonicSpeed = 22.0f;

			struct Wheel
			{
					bool HasContact = false;
					float Length = 0.27f; // Of the spring
					float Turn = 0.0f; // Of the steering, in radians
					float Roll = 0.0f; // How far it has rolled, in radians
					float Slip = 0.0f; // How fast it moves sideways, in m/s
					glm::vec3 Position = { 0.0f, 0.0f, 0.0f }; // Where it touches the ground
					glm::vec3 Normal = { 0.0f, 1.0f, 0.0f };
			};

			Team Side = Team::Blue;
			float Boost = StartBoost;
			bool HasEndlessBoost = false;
			CarTuning Tuning = {};

			CarControls Controls = {}; // Written before every step
			std::array<Wheel, 4> Wheels = {}; // Front left, front right, back left, back right

			bool IsOnGround = false; // With at least three wheels
			bool TouchesGround = false; // With its body
			bool IsJumping = false;
			bool HasJumped = false;
			bool HasDoubleJumped = false;
			bool IsDodging = false;
			bool HasDodged = false;
			bool IsBoosting = false;
			bool IsSupersonic = false;
			bool IsTurningOver = false;
			bool IsDemolished = false;
			bool IsFrozen = false; // During the countdown

			float JumpTime = 0.0f;
			float TimeSinceJump = 0.0f;
			float DodgeTime = 0.0f;
			float DriftAmount = 0.0f;
			float BoostTime = 0.0f;
			float SlowTime = 0.0f; // Since it was supersonic the last time
			float TurnOverTime = 0.0f;
			float TurnOverSide = 1.0f;
			glm::vec2 DodgeTurn = { 0.0f, 0.0f }; // Pitch and roll
			bool WasJumpHeld = false;

			// Counted up, so effects can see that something has happened.
			int JumpCount = 0;
			int DodgeCount = 0;

			// Added after the next step: bumps
			glm::vec3 AddedVelocity = { 0.0f, 0.0f, 0.0f };

			// Puts it down at a place on the ground, without any motion.
			void Reset(Engine::Entity entity, const glm::vec2& position, const glm::vec3& direction, float boost);
			// Calculates everything for the next step, and changes the velocity of the body.
			void Step(Engine::Entity entity, float time);
			[[nodiscard]] bool CanDodge() const;

			void VisitFields(Engine::FieldVisitor& fields);
	};

	// Creates the body, without any model.
	Engine::Entity CreateCar(Engine::Scene& scene, std::string name, Team side);
	// How much things rub and bounce
	void SetUpPhysics(Engine::Scene& scene);

}

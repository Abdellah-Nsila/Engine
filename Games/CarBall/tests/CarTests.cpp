// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Ball.h"
#include "Car.h"

#include <doctest/doctest.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <array>
#include <cmath>
#include <functional>

using namespace CarBall;
using namespace Engine;

namespace
{

	constexpr float Step = 1.0f / 120.0f;

	// A car on an endless flat ground, 120 steps per second
	class Track
	{
		public:
			Track()
			{
				SetUpPhysics(Scene);
				Engine::Entity ground = Scene.CreateEntity("Ground");
				ground.GetTransform().Position.y = -1.0f;
				ground.Add<ColliderComponent>({ .Size = { 2000.0f, 2.0f, 2000.0f }, .Group = FieldGroup });
				Vehicle = CreateCar(Scene, "Car", Team::Blue);
				GetCar().Reset(Vehicle, { 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, 100.0f);
			}

			CarComponent& GetCar() { return Vehicle.Get<CarComponent>(); }
			RigidBodyComponent& GetBody() { return Vehicle.Get<RigidBodyComponent>(); }
			glm::vec3 GetPosition() { return Vehicle.GetTransform().Position; }
			float GetForwardSpeed() { return glm::dot(GetBody().Velocity, Vehicle.GetTransform().GetForward()); }

			void Run(float seconds, const std::function<void(float)>& control = {})
			{
				const int count = static_cast<int>(std::lround(seconds / Step));
				for (int i = 0; i < count; i++)
				{
					if (control)
						control(static_cast<float>(i) * Step);
					GetCar().Step(Vehicle, Step);
					Scene.FixedUpdate(Step);
				}
			}

			// Until it is that fast. Returns the time.
			float GetTimeToSpeed(float speed)
			{
				for (int i = 0; i < 1000; i++)
				{
					if (GetForwardSpeed() >= speed)
						return static_cast<float>(i) * Step;
					Run(Step);
				}
				return 1000.0f;
			}

			Engine::Scene Scene;
			Engine::Entity Vehicle;
	};

}

TEST_CASE("Car: it stands still on its wheels")
{
	Track track;
	track.Run(2.0f);
	CHECK(track.GetCar().IsOnGround);
	CHECK(track.GetPosition().y == doctest::Approx(CarComponent::RestHeight).epsilon(0.05));
	CHECK(glm::length(track.GetBody().Velocity) < 0.02f);
	CHECK(glm::length(glm::vec2(track.GetPosition().x, track.GetPosition().z)) < 0.05f);
	CHECK(track.Vehicle.GetTransform().GetUp().y > 0.999f);
}

TEST_CASE("Car: speeds up as measured in the original")
{
	Track track;
	track.Run(0.5f);
	track.GetCar().Controls.Throttle = 1.0f;
	CHECK(track.GetTimeToSpeed(10.0f) == doctest::Approx(1.0).epsilon(0.1));
	track.Run(3.0f);
	CHECK(track.GetForwardSpeed() == doctest::Approx(14.1).epsilon(0.01));

	Track fast;
	fast.Run(0.5f);
	fast.GetCar().Controls = { .Throttle = 1.0f, .Boost = true };
	const float half = fast.GetTimeToSpeed(14.1f);
	CHECK(half == doctest::Approx(0.8).epsilon(0.12));
	CHECK(half + fast.GetTimeToSpeed(22.9f) == doctest::Approx(1.7).epsilon(0.12));
	CHECK(fast.GetCar().IsSupersonic);
	fast.GetCar().Controls = { .Throttle = -1.0f };
	fast.Run(0.7f);
	CHECK(fast.GetForwardSpeed() < 1.0f); // The brake is strong.
	CHECK_FALSE(fast.GetCar().IsSupersonic);
}

TEST_CASE("Car: 100 boost last for 3 seconds")
{
	Track track;
	track.GetCar().Controls = { .Throttle = 1.0f, .Boost = true };
	track.Run(2.9f);
	CHECK(track.GetCar().IsBoosting);
	track.Run(0.2f);
	CHECK_FALSE(track.GetCar().IsBoosting);
	CHECK(track.GetCar().Boost == 0.0f);
}

TEST_CASE("Car: turns in circles as measured in the original")
{
	const std::array<glm::vec2, 5> measured = {
		{ { 5.0f, 2.51f }, { 10.0f, 4.25f }, { 14.0f, 6.37f }, { 18.0f, 9.26f }, { 23.0f, 11.36f } }
	};
	for (const glm::vec2& entry : measured)
	{
		Track track;
		track.Run(0.3f);
		track.GetBody().Velocity = { 0.0f, 0.0f, -entry.x };
		track.GetCar().HasEndlessBoost = true;
		const auto keepSpeed = [&](float)
		{
			CarControls& controls = track.GetCar().Controls;
			controls.Steer = 1.0f;
			const float speed = track.GetForwardSpeed();
			controls.Throttle = speed < entry.x ? 1.0f : 0.02f;
			controls.Boost = speed < entry.x && entry.x > 13.9f;
		};
		track.Run(1.5f, keepSpeed);
		float turned = 0.0f;
		float way = 0.0f;
		track.Run(
			2.0f,
			[&](float time)
			{
				keepSpeed(time);
				turned -= track.GetBody().AngularVelocity.y * Step;
				way += glm::length(track.GetBody().Velocity) * Step;
			});
		INFO("Speed ", entry.x, ", radius ", way / turned);
		CHECK(turned > 1.0f); // To the right
		CHECK(way / turned == doctest::Approx(entry.y).epsilon(0.12));
	}
}

TEST_CASE("Car: jumps as high as measured in the original")
{
	const auto getHeight = [](float holdTime, bool jumpsTwice)
	{
		Track track;
		track.Run(0.5f);
		float highest = 0.0f;
		track.Run(
			3.5f,
			[&](float time)
			{
				CarControls& controls = track.GetCar().Controls;
				controls.Jump = time < holdTime;
				if (jumpsTwice && time >= holdTime + Step * 1.5f && time < holdTime + 0.1f)
					controls.Jump = true;
				highest = std::max(highest, track.GetPosition().y);
			});
		CHECK(track.GetCar().IsOnGround);
		return highest;
	};
	CHECK(getHeight(0.01f, false) == doctest::Approx(0.94).epsilon(0.08));
	CHECK(getHeight(0.2f, false) == doctest::Approx(2.42).epsilon(0.06));
	CHECK(getHeight(0.2f, true) == doctest::Approx(5.02).epsilon(0.06));
}

TEST_CASE("Car: dodges forwards, and the stick against it stops the turn")
{
	const auto dodge = [](float laterPitch, float& turned)
	{
		Track track;
		track.Run(0.5f);
		turned = 0.0f;
		float fastest = 0.0f;
		track.Run(
			1.0f,
			[&](float time)
			{
				CarControls& controls = track.GetCar().Controls;
				controls.Jump = time < 0.1f || (time > 0.15f && time < 0.2f);
				controls.Pitch = time < 0.2f ? -1.0f : laterPitch;
				turned -= glm::dot(track.GetBody().AngularVelocity, track.Vehicle.GetTransform().GetRight()) * Step;
				fastest = std::max(fastest, -track.GetBody().Velocity.z);
			});
		CHECK(track.GetCar().DodgeCount == 1);
		return fastest;
	};
	float turned = 0.0f;
	CHECK(dodge(0.0f, turned) == doctest::Approx(5.0).epsilon(0.1));
	CHECK(turned > 3.5f); // More than half of a flip
	(void)dodge(1.0f, turned);
	CHECK(turned < 2.4f);
}

TEST_CASE("Car: dodges to the side that the stick points to")
{
	Track track;
	track.Run(0.5f);
	track.Run(
		0.3f,
		[&](float time)
		{
			CarControls& controls = track.GetCar().Controls;
			controls.Jump = time < 0.1f || (time > 0.15f && time < 0.2f);
			controls.Yaw = 1.0f;
		});
	CHECK(track.GetBody().Velocity.x == doctest::Approx(5.0).epsilon(0.1));
	CHECK(glm::dot(track.GetBody().AngularVelocity, track.Vehicle.GetTransform().GetForward()) > 4.0f);
}

TEST_CASE("Car: turns in the air around all three axes")
{
	const auto turn = [](const CarControls& controls)
	{
		Track track;
		track.Vehicle.GetTransform().Position.y = 100.0f;
		track.GetCar().Controls = controls;
		track.Run(0.4f);
		const TransformComponent& transform = track.Vehicle.GetTransform();
		const glm::vec3& speed = track.GetBody().AngularVelocity;
		CHECK_FALSE(track.GetCar().IsOnGround);
		return glm::vec3(
			glm::dot(speed, transform.GetRight()), -glm::dot(speed, transform.GetUp()),
			glm::dot(speed, transform.GetForward()));
	};
	const glm::vec3 pitch = turn({ .Pitch = 1.0f });
	CHECK(pitch.x > 4.5f);
	CHECK(std::abs(pitch.y) + std::abs(pitch.z) < 0.1f);
	CHECK(turn({ .Yaw = 1.0f }).y > 3.3f);
	CHECK(turn({ .Roll = 1.0f }).z > 5.0f);
	CHECK(glm::length(turn({})) < 0.01f);
}

TEST_CASE("Car: slides with the handbrake")
{
	const auto getSlip = [](bool drifts)
	{
		Track track;
		track.Run(0.3f);
		track.GetBody().Velocity = { 0.0f, 0.0f, -14.0f };
		track.GetCar().Controls = { .Throttle = 1.0f, .Steer = 1.0f, .Drift = drifts };
		track.Run(0.8f);
		return std::abs(glm::dot(track.GetBody().Velocity, track.Vehicle.GetTransform().GetRight()));
	};
	CHECK(getSlip(false) < 2.0f);
	CHECK(getSlip(true) > 5.0f);
}

TEST_CASE("Car: a jump on the roof turns it around")
{
	Track track;
	track.Vehicle.GetTransform().Rotation = glm::angleAxis(glm::pi<float>() - 0.05f, glm::vec3(0.0f, 0.0f, 1.0f));
	track.Vehicle.GetTransform().Position.y = 0.6f;
	track.Run(1.0f);
	CHECK(track.GetCar().TouchesGround);
	CHECK(track.Vehicle.GetTransform().GetUp().y < -0.9f);
	track.Run(2.0f, [&](float time) { track.GetCar().Controls = { .Throttle = 1.0f, .Jump = time < 0.1f }; });
	CHECK(track.GetCar().IsOnGround);
	CHECK(track.Vehicle.GetTransform().GetUp().y > 0.95f);
}

TEST_CASE("Ball: bounces, and the prediction agrees with the physics")
{
	Track track;
	track.Vehicle.Destroy();
	Entity ball = CreateBall(track.Scene);
	// Below 6 meters from the walls nothing happens, because this world has none.
	const BallState start = { .Position = { 0.0f, 8.0f, 0.0f }, .Velocity = { 4.0f, 1.0f, -7.0f } };
	ball.Get<BallComponent>().Reset(ball, start.Position, start.Velocity);
	std::array<BallState, 90> prediction;
	Predict(start, prediction);

	float highestAfterBounce = 0.0f;
	bool hasBounced = false;
	for (size_t i = 0; i < prediction.size(); i++)
	{
		for (int k = 0; k < 4; k++)
		{
			ball.Get<BallComponent>().Step(ball);
			track.Scene.FixedUpdate(Step);
		}
		const glm::vec3 position = ball.GetTransform().Position;
		INFO("After ", static_cast<float>(i + 1) * PredictionStep, " s");
		CHECK(glm::distance(position, prediction[i].Position) < 0.5f);
		if (position.y < 1.2f)
			hasBounced = true;
		if (hasBounced)
			highestAfterBounce = std::max(highestAfterBounce, position.y);
	}
	// 60% of the speed is 36% of the height.
	CHECK(highestAfterBounce == doctest::Approx(0.9275 + 0.36 * 7.15).epsilon(0.08));
}

TEST_CASE("Ball: a car hits it harder than physics alone")
{
	const glm::vec3 forward(0.0f, 0.0f, -1.0f);
	const glm::vec3 slow = GetExtraHit({ 0.0f, 0.5f, -1.5f }, { 0.0f, 0.0f, -5.0f }, forward);
	CHECK(glm::length(slow) == doctest::Approx(5.0 * 0.65));
	CHECK(slow.z < 0.0f);
	CHECK(slow.y > 0.0f);
	CHECK(
		glm::length(GetExtraHit({ 0.0f, 0.5f, -1.5f }, { 0.0f, 0.0f, -23.0f }, forward)) ==
		doctest::Approx(23.0 * 0.55));
	CHECK(GetExtraHit({ 0.0f, 0.5f, -1.5f }, glm::vec3(0.0f), forward) == glm::vec3(0.0f));
}

TEST_CASE("Field: the distance to the walls")
{
	using Field::GetSurface;
	const auto check = [](const glm::vec3& position, float distance, const glm::vec3& normal)
	{
		INFO(position.x, " ", position.y, " ", position.z);
		const Field::Surface surface = GetSurface(position);
		CHECK(surface.Distance == doctest::Approx(distance).epsilon(0.001));
		CHECK(glm::distance(surface.Normal, normal) < 0.001f);
	};
	const float half = std::sqrt(0.5f);
	check({ 0.0f, 1.0f, 0.0f }, 1.0f, { 0.0f, 1.0f, 0.0f });
	check({ 0.0f, 19.44f, 0.0f }, 1.0f, { 0.0f, -1.0f, 0.0f });
	check({ 39.96f, 10.0f, 0.0f }, 1.0f, { -1.0f, 0.0f, 0.0f });
	check({ -39.96f, 10.0f, 5.0f }, 1.0f, { 1.0f, 0.0f, 0.0f });
	check({ 15.0f, 10.0f, 50.2f }, 1.0f, { 0.0f, 0.0f, -1.0f });
	check({ 0.0f, 10.0f, -50.2f }, 1.0f, { 0.0f, 0.0f, 1.0f }); // Above the goal
	check({ 35.2f - half, 10.0f, 45.44f - half }, 1.0f, { -half, 0.0f, -half }); // At a cut corner
	check({ 45.0f, 10.0f, 0.0f }, -4.04f, { -1.0f, 0.0f, 0.0f }); // Outside
	// The curve between the floor and a wall
	check({ 40.96f - 2.56f, 2.56f, 0.0f }, 2.56f, { 0.0f, 1.0f, 0.0f });
	check({ 40.96f - 1.56f, 1.56f, 0.0f }, 2.56f - std::sqrt(2.0f), { -half, half, 0.0f });
	// In the goal
	check({ 0.0f, 1.0f, 55.0f }, 1.0f, { 0.0f, 1.0f, 0.0f });
	check({ 8.43f, 3.0f, -55.0f }, 0.5f, { -1.0f, 0.0f, 0.0f });
	check({ 0.0f, 3.0f, -59.5f }, 0.5f, { 0.0f, 0.0f, 1.0f });
	CHECK(GetSurface(Field::KeepInside({ 60.0f, -5.0f, 60.0f }, 1.0f)).Distance > 0.99f);
}

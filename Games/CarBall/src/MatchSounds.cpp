// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "MatchSounds.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cmath>

using namespace Engine;

namespace CarBall
{

	static constexpr std::array<std::string_view, 24> Names = {
		"Engine.wav",	"Boost.wav",	 "Drift.wav",	   "Jump.wav",	   "Dodge.wav",	   "Supersonic.wav",
		"HitSoft.wav",	"HitMedium.wav", "HitHard.wav",	   "Bounce.wav",   "Bump.wav",	   "Demolition.wav",
		"Goal.ogg",		"Countdown.wav", "Start.wav",	   "PadSmall.wav", "PadLarge.wav", "Points.wav",
		"Finished.wav", "MenuMove.wav",	 "MenuChoose.wav", "Cheer.ogg",	   "Crowd.ogg",	   "Music.ogg",
	};

	static AssetHandle GetSound(std::string_view name)
	{
		return AssetManager::GetHandle(std::format("carball/sounds/{}", name));
	}

	void MatchSounds::Preload()
	{
		for (const std::string_view name : Names)
			(void)AssetManager::Get<Sound>(GetSound(name));
	}

	MatchSounds::MatchSounds(Scene& scene, const Match& match) : m_Scene(scene), m_Match(match)
	{
		for (const Player& player : match.GetPlayers())
		{
			const auto add = [&](std::string_view name, float range)
			{
				Entity source = m_Scene.CreateEntity(std::string(name), player.Car);
				source.Add<SoundSourceComponent>({ .Sound = GetSound(name), .Volume = 0.0f, .Range = range });
				return source;
			};
			const CarComponent& car = player.Car.Get<CarComponent>();
			m_Cars.push_back(
				{ .Motor = add("Engine.wav", 4.0f),
				  .Boost = add("Boost.wav", 6.0f),
				  .Drift = add("Drift.wav", 5.0f),
				  .JumpCount = car.JumpCount,
				  .DodgeCount = car.DodgeCount });
		}
		m_Crowd = Audio::Play(GetSound("Crowd.ogg"), { .Volume = 0.25f, .IsLooping = true, .FadeIn = 1.0f });
	}

	MatchSounds::~MatchSounds()
	{
		m_Crowd.Stop(0.3f);
	}

	void MatchSounds::Update(float time)
	{
		// A ball near a goal is exciting.
		const float danger =
			m_Match.HasBall() ? glm::smoothstep(20.0f, 50.0f, std::abs(m_Match.GetBallFocus().z)) : 0.0f;
		m_Excitement = std::max(m_Excitement - time * 0.25f, 0.0f);
		m_Crowd.SetVolume(0.22f + 0.25f * danger + 0.4f * m_Excitement);

		for (size_t i = 0; i < m_Cars.size(); i++)
		{
			CarSounds& sounds = m_Cars[i];
			const Entity entity = m_Match.GetPlayers()[i].Car;
			const CarComponent& car = entity.Get<CarComponent>();
			const glm::vec3 position = entity.GetTransform().Position;
			const float speed = glm::length(entity.Get<RigidBodyComponent>().Velocity);
			const float part = std::min(time * 12.0f, 1.0f);
			const auto approach = [&](Entity source, float volume)
			{
				SoundSourceComponent& sound = source.Get<SoundSourceComponent>();
				sound.Volume = glm::mix(sound.Volume, car.IsDemolished ? 0.0f : volume, part);
				sound.IsPlaying = sound.Volume > 0.004f;
			};

			SoundSourceComponent& motor = sounds.Motor.Get<SoundSourceComponent>();
			const float work = std::abs(car.Controls.Throttle);
			motor.Pitch = glm::mix(motor.Pitch, 0.65f + 0.055f * speed + 0.18f * work, part);
			approach(sounds.Motor, 0.20f + 0.16f * work);
			approach(sounds.Boost, car.IsBoosting ? 0.75f : 0.0f);
			float slip = 0.0f;
			for (const CarComponent::Wheel& wheel : car.Wheels)
				slip = std::max(slip, wheel.HasContact ? std::abs(wheel.Slip) : 0.0f);
			approach(sounds.Drift, speed > 4.0f ? glm::smoothstep(3.0f, 10.0f, slip) * 0.35f : 0.0f);

			if (car.DodgeCount != sounds.DodgeCount)
				Audio::Play(GetSound("Dodge.wav"), { .Volume = 0.6f, .Position = position, .Range = 6.0f });
			else if (car.JumpCount != sounds.JumpCount)
				Audio::Play(GetSound("Jump.wav"), { .Volume = 0.5f, .Position = position, .Range = 5.0f });
			if (car.IsSupersonic && !sounds.WasSupersonic)
				Audio::Play(GetSound("Supersonic.wav"), { .Volume = 0.45f, .Position = position, .Range = 6.0f });
			sounds.JumpCount = car.JumpCount;
			sounds.DodgeCount = car.DodgeCount;
			sounds.WasSupersonic = car.IsSupersonic;
		}
	}

	void MatchSounds::Handle(const MatchEvent& event)
	{
		using Kind = MatchEvent::Kind;
		const auto play = [&](std::string_view name, float volume, float range, float pitch = 1.0f)
		{
			Audio::Play(
				GetSound(name), { .Volume = volume, .Pitch = pitch, .Position = event.Position, .Range = range });
		};
		const auto announce = [](std::string_view name, float volume, float pitch = 1.0f)
		{ Audio::Play(GetSound(name), { .Volume = volume, .Pitch = pitch }); };
		const bool isHuman = event.Player >= 0 && m_Match.GetPlayers()[static_cast<size_t>(event.Player)].Human >= 0;
		switch (event.Type)
		{
			case Kind::Countdown: announce("Countdown.wav", 0.6f); break;
			case Kind::Start: announce("Start.wav", 0.6f); break;
			case Kind::Hit:
			{
				const std::string_view name = event.Strength < 7.0f	   ? "HitSoft.wav"
											  : event.Strength < 18.0f ? "HitMedium.wav"
																	   : "HitHard.wav";
				play(name, std::clamp(0.35f + event.Strength * 0.03f, 0.35f, 1.0f), 9.0f);
				break;
			}
			case Kind::Bounce: play("Bounce.wav", std::clamp(event.Strength * 0.05f, 0.1f, 0.9f), 8.0f); break;
			case Kind::Goal:
				announce("Goal.ogg", 1.0f);
				announce("Cheer.ogg", 0.8f);
				m_Excitement = 1.0f;
				break;
			case Kind::SmallPad: play("PadSmall.wav", isHuman ? 0.5f : 0.2f, 3.0f); break;
			case Kind::LargePad: play("PadLarge.wav", isHuman ? 0.7f : 0.3f, 4.0f); break;
			case Kind::Bump: play("Bump.wav", std::clamp(event.Strength * 0.05f, 0.2f, 0.9f), 6.0f); break;
			case Kind::Demolition: play("Demolition.wav", 1.0f, 12.0f); break;
			case Kind::Shot:
			case Kind::Save:
				if (isHuman)
					announce("Points.wav", 0.5f);
				m_Excitement = std::max(m_Excitement, 0.6f);
				break;
			case Kind::Overtime: announce("Finished.wav", 0.7f, 0.8f); break;
			case Kind::Finished:
				announce("Finished.wav", 0.9f);
				announce("Cheer.ogg", 0.9f, 0.95f);
				m_Excitement = 1.0f;
				break;
			case Kind::Return: break;
		}
	}

}

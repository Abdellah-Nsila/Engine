// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "WorldSounds.h"

#include <cmath>

using namespace Engine;

namespace Wickling
{

	static constexpr std::array<std::string_view, 39> Names = {
		"Strike1.wav",	 "Strike2.wav",		"Strike3.wav",	 "Hit1.wav",	   "Hit2.wav",	"Kill.wav",
		"Clang.wav",	 "Jump.wav",		"Land.wav",		 "Step1.wav",	   "Step2.wav", "Step3.wav",
		"Dash.wav",		 "Hurt.wav",		"Heal.wav",		 "Charge.wav",	   "Cast.wav",	"FlareBurst.wav",
		"Spit.wav",		 "Splat1.wav",		"Splat2.wav",	 "Wind.wav",	   "Rest.wav",	"Death.wav",
		"QueenRoar.wav", "QueenAttack.wav", "QueenLand.wav", "QueenDeath.wav", "Gate.wav",	"Beacon.wav",
		"Area.wav",		 "Slide.wav",		"MenuMove.wav",	 "MenuChoose.wav", "Title.ogg", "Caves.ogg",
		"Deep.ogg",		 "Queen.ogg",		"Ambience.ogg",
	};

	static AssetHandle GetSound(std::string_view name)
	{
		return AssetManager::GetHandle(std::format("wickling/sounds/{}", name));
	}

	void WorldSounds::Preload()
	{
		for (const std::string_view name : Names)
			(void)AssetManager::Get<Sound>(GetSound(name));
	}

	void WorldSounds::PlayMenu(std::string_view name)
	{
		Audio::Play(GetSound(name), { .Volume = 0.6f, .Group = SoundGroup::Menu });
	}

	WorldSounds::~WorldSounds()
	{
		m_Music.Stop(0.8f);
		m_Ambience.Stop(0.8f);
		m_Charge.Stop(0.1f);
		m_Slide.Stop(0.1f);
	}

	void WorldSounds::PlayMusic(std::string_view name)
	{
		if (name == m_MusicName)
			return;
		m_MusicName = name;
		m_Music.Stop(1.5f);
		m_Music = {};
		if (!name.empty())
			m_Music = Audio::Play(
				GetSound(name), { .Volume = 0.55f, .IsLooping = true, .FadeIn = 2.0f, .Group = SoundGroup::Music });
	}

	void WorldSounds::PlayOneOf(std::string_view name, int count, const glm::vec2& position, float volume)
	{
		const std::string file = std::format("{}{}.wav", name, m_Random.Range(1, count));
		Audio::Play(
			GetSound(file), { .Volume = volume,
							  .Pitch = m_Random.Range(0.93f, 1.07f),
							  .Position = glm::vec3(position, 0.0f),
							  .Range = 9.0f });
	}

	void WorldSounds::Update(const World& world, float time)
	{
		if (!m_Ambience.IsPlaying())
			m_Ambience = Audio::Play(GetSound("Ambience.ogg"), { .Volume = 0.35f, .IsLooping = true, .FadeIn = 2.0f });

		const std::string& room = world.GetRoom().GetName();
		const Entity queen = world.GetQueen();
		using Mood = CreatureComponent::Mood;
		const Mood mood = queen ? queen.Get<CreatureComponent>().State : Mood::Calm;
		if (room == "title" || world.GetState() == World::State::Finished)
			PlayMusic("Title.ogg");
		else if (room == "throne") // It is quiet before she wakes up, and after.
			PlayMusic(mood == Mood::Calm || mood == Mood::Dying || world.GetHero().IsDead() ? "" : "Queen.ogg");
		else
			PlayMusic(room == "windhall" || room == "bridge" ? "Deep.ogg" : "Caves.ogg");

		const HeroComponent& hero = world.GetHero();
		const auto loop = [&](PlayingSound& sound, std::string_view name, bool isWanted, float volume)
		{
			if (isWanted && !sound.IsPlaying())
				sound = Audio::Play(GetSound(name), { .Volume = volume, .IsLooping = true, .FadeIn = 0.05f });
			else if (!isWanted && sound.IsPlaying())
			{
				sound.Stop(0.12f);
				sound = {};
			}
		};
		loop(m_Charge, "Charge.wav", hero.HealProgress > 0.05f, 0.5f);
		loop(m_Slide, "Slide.wav", hero.IsSliding, 0.25f);

		if (hero.IsOnGround && std::abs(hero.Velocity.x) > 1.0f && hero.DashLeft <= 0.0f)
			m_StepWay += std::abs(hero.Velocity.x) * time;
		else
			m_StepWay = 1.2f; // The first step is soon.
		if (m_StepWay > 1.9f)
		{
			m_StepWay = 0.0f;
			PlayOneOf("Step", 3, world.GetHeroPosition(), 0.3f);
		}
	}

	void WorldSounds::Handle(const WorldEvent& event, const World& world)
	{
		using Kind = WorldEvent::Kind;
		const auto play = [&](std::string_view name, float volume, float pitch = 1.0f)
		{
			Audio::Play(
				GetSound(name), { .Volume = volume,
								  .Pitch = pitch * m_Random.Range(0.96f, 1.04f),
								  .Position = glm::vec3(event.Position, 0.0f),
								  .Range = 9.0f });
		};
		const auto announce = [](std::string_view name, float volume)
		{ Audio::Play(GetSound(name), { .Volume = volume }); };
		switch (event.Type)
		{
			case Kind::RoomEntered:
				if (event.Strength > 0.0f && world.GetRoom().GetName() != "title")
					announce("Area.wav", 0.45f);
				break;
			case Kind::Jump: play("Jump.wav", 0.4f); break;
			case Kind::WallJump: play("Jump.wav", 0.45f, 1.15f); break;
			case Kind::Land:
				if (event.Strength > 5.0f)
					play("Land.wav", std::min(event.Strength * 0.035f, 0.7f));
				break;
			case Kind::Dash: play("Dash.wav", 0.6f); break;
			case Kind::Strike: PlayOneOf("Strike", 3, event.Position, 0.5f); break;
			case Kind::Hit: PlayOneOf("Hit", 2, event.Position, 0.8f); break;
			case Kind::Clang: play("Clang.wav", 0.35f); break;
			case Kind::Kill: play("Kill.wav", 0.8f); break;
			case Kind::Hurt: play("Hurt.wav", 0.95f); break;
			case Kind::Heal: play("Heal.wav", 0.7f); break;
			case Kind::Cast: play("Cast.wav", 0.8f); break;
			case Kind::FlareBurst: play("FlareBurst.wav", 0.6f); break;
			case Kind::Spit: play("Spit.wav", 0.5f); break;
			case Kind::GlobBurst: PlayOneOf("Splat", 2, event.Position, 0.45f); break;
			case Kind::WindFound: announce("Wind.wav", 0.9f); break;
			case Kind::Rest: announce("Rest.wav", 0.8f); break;
			case Kind::Death: announce("Death.wav", 0.9f); break;
			case Kind::QueenWakes: announce("QueenRoar.wav", 1.0f); break;
			case Kind::QueenAttacks: play("QueenAttack.wav", 0.8f); break;
			case Kind::QueenLands: play("QueenLand.wav", 0.9f); break;
			case Kind::QueenDies: announce("QueenDeath.wav", 1.0f); break;
			case Kind::GatesMove: play("Gate.wav", 0.7f); break;
			case Kind::BeaconLit: announce("Beacon.wav", 1.0f); break;
			case Kind::Thorns: break;
		}
	}

}

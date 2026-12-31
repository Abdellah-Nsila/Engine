// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Assets/AssetManager.h"
#include "Engine/Audio/Audio.h"
#include "Engine/Audio/Sound.h"
#include "Engine/Audio/SoundSourceComponent.h"
#include "Engine/Core/Timer.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneSerializer.h"
#include "TestFiles.h"
#include "TestGraphics.h"
#include "TestSounds.h"

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <thread>

using namespace Engine;
using namespace Tests;

namespace
{

	constexpr float Frame = 1.0f / 60.0f;

	// A tone crosses zero twice per period.
	float GetFrequency()
	{
		int crossings = 0;
		const std::span<const float> samples = Audio::GetSamples();
		for (size_t i = 2; i + 1 < samples.size(); i += 2)
			crossings += (samples[i] >= 0.0f) != (samples[i - 2] >= 0.0f) ? 1 : 0;
		const float seconds = static_cast<float>(samples.size()) / 2.0f / Sound::SamplesPerSecond;
		return static_cast<float>(crossings) / 2.0f / seconds;
	}

	class AudioFixture : public Tests::GraphicsFixture
	{
		public:
			AudioFixture()
			{
				Audio::Init(Audio::Output::Memory);
				Long = AssetManager::Add("test/Long", Sound::Create(CreateTone(10.0f)));
				Short = AssetManager::Add("test/Short", Sound::Create(CreateTone(0.1f)));
			}
			~AudioFixture() { Audio::Shutdown(); }

			// Updates for some time and returns what the last frame sounds like.
			static Loudness Run(float seconds)
			{
				for (float time = 0.0f; time < seconds; time += Frame)
					Audio::Update(Frame);
				return Listen();
			}

			AssetHandle Long;
			AssetHandle Short;
	};

}

TEST_CASE_FIXTURE(AudioFixture, "Audio: a sound plays until its end")
{
	CHECK(Run(0.1f).GetSum() == 0.0f);
	const PlayingSound sound = Audio::Play(Short);
	CHECK(sound.IsPlaying());
	CHECK(Audio::GetPlayingCount() == 1);

	const Loudness loudness = Run(0.05f);
	CHECK(loudness.Left == doctest::Approx(0.5f / std::sqrt(2.0f)).epsilon(0.03));
	CHECK(loudness.Right == doctest::Approx(loudness.Left));
	CHECK(GetFrequency() == doctest::Approx(400.0f).epsilon(0.1));
	CHECK(sound.IsPlaying());

	CHECK(Run(0.1f).GetSum() == 0.0f);
	CHECK_FALSE(sound.IsPlaying());
	CHECK(Audio::GetPlayingCount() == 0);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: volume, pitch and repeating")
{
	const float normal = 0.5f / std::sqrt(2.0f);
	PlayingSound sound = Audio::Play(Short, { .Volume = 0.5f, .Pitch = 2.0f, .IsLooping = true });
	// It repeats many times, without a gap.
	for (int i = 0; i < 60; i++)
	{
		const Loudness loudness = Run(Frame);
		if (i > 0)
			CHECK(loudness.Left == doctest::Approx(normal * 0.5f).epsilon(0.05));
	}
	CHECK(GetFrequency() == doctest::Approx(800.0f).epsilon(0.1));

	sound.SetVolume(1.0f);
	sound.SetPitch(1.0f);
	CHECK(Run(0.1f).Left == doctest::Approx(normal).epsilon(0.05));
	CHECK(GetFrequency() == doctest::Approx(400.0f).epsilon(0.1));

	Audio::SetVolume(0.5f);
	Audio::SetVolume(SoundGroup::Effects, 0.5f);
	Audio::SetVolume(SoundGroup::Music, 0.0f);
	CHECK(Run(0.1f).Left == doctest::Approx(normal * 0.25f).epsilon(0.05));
	CHECK(Audio::GetVolume() == 0.5f);
	CHECK(Audio::GetVolume(SoundGroup::Effects) == 0.5f);

	// It can change its group while it plays.
	sound.SetOptions({ .IsLooping = true, .Group = SoundGroup::Music });
	CHECK(Run(0.1f).GetSum() == 0.0f);
	sound.SetOptions({ .IsLooping = true, .Group = SoundGroup::Menu });
	CHECK(Run(0.1f).Left == doctest::Approx(normal * 0.5f).epsilon(0.05));

	sound.Stop();
	CHECK_FALSE(sound.IsPlaying());
	CHECK(Run(0.1f).GetSum() == 0.0f);
	CHECK(Audio::GetPlayingCount() == 0);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: the place of a sound decides where and how loud it is")
{
	PlayingSound sound = Audio::Play(Long, { .Position = glm::vec3(2.0f, 0.0f, 0.0f), .Range = 5.0f });
	Loudness loudness = Run(0.1f);
	CHECK(loudness.Right > loudness.Left * 2.0f);
	sound.SetPosition({ -2.0f, 0.0f, 0.0f });
	loudness = Run(0.1f);
	CHECK(loudness.Left > loudness.Right * 2.0f);

	// Within its range the distance does not matter. After that, twice as far is half as loud.
	sound.SetPosition({ 0.0f, 0.0f, -1.0f });
	const float close = Run(0.1f).GetSum();
	sound.SetPosition({ 0.0f, 0.0f, -5.0f });
	CHECK(Run(0.1f).GetSum() == doctest::Approx(close).epsilon(0.05));
	sound.SetPosition({ 0.0f, 0.0f, -10.0f });
	CHECK(Run(0.1f).GetSum() == doctest::Approx(close * 0.5f).epsilon(0.05));
	sound.SetPosition({ 0.0f, 0.0f, -20.0f });
	CHECK(Run(0.1f).GetSum() == doctest::Approx(close * 0.25f).epsilon(0.05));

	// The listener turns to the left, so what was in front of it is now on the right.
	sound.SetPosition({ 0.0f, 0.0f, -4.0f });
	Audio::SetListeners({ { Listener{ .Forward = { -1.0f, 0.0f, 0.0f } } } });
	loudness = Run(0.1f);
	CHECK(loudness.Right > loudness.Left * 2.0f);

	// With two listeners, the closest one hears it.
	const std::array listeners = { Listener{ .Position = { 0.0f, 0.0f, 500.0f } },
								   Listener{ .Position = { 0.0f, 0.0f, -3.0f } } };
	Audio::SetListeners(listeners);
	CHECK(Run(0.1f).GetSum() == doctest::Approx(close).epsilon(0.1));
	Audio::SetListeners({ listeners.data(), 1 });
	CHECK(Run(0.1f).GetSum() < close * 0.05f);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: groups can pause")
{
	const PlayingSound effect = Audio::Play(Short);
	const PlayingSound music = Audio::Play(Long, { .Group = SoundGroup::Music });
	Run(0.05f);
	Audio::SetPaused(SoundGroup::Effects, true);
	Audio::SetPaused(SoundGroup::Music, true);
	CHECK(Audio::IsPaused(SoundGroup::Effects));
	CHECK_FALSE(Audio::IsPaused(SoundGroup::Menu));
	CHECK(Run(1.0f).GetSum() == 0.0f);
	CHECK(effect.IsPlaying());

	// The menu of a paused game still makes sounds.
	const PlayingSound click = Audio::Play(Short, { .Group = SoundGroup::Menu });
	CHECK(Run(0.05f).GetSum() > 0.1f);
	Run(0.2f);
	CHECK_FALSE(click.IsPlaying());

	// They go on from the same place.
	Audio::SetPaused(SoundGroup::Effects, false);
	CHECK(Run(Frame).GetSum() > 0.1f);
	CHECK(effect.IsPlaying());
	Run(0.1f);
	CHECK_FALSE(effect.IsPlaying());
	CHECK(music.IsPlaying());
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: sounds can fade in and out")
{
	const float normal = 0.5f / std::sqrt(2.0f);
	PlayingSound sound = Audio::Play(Long, { .FadeIn = 1.0f });
	float last = 0.0f;
	for (int i = 0; i < 9; i++)
	{
		const float loudness = Run(0.1f).Left;
		CHECK(loudness > last);
		last = loudness;
	}
	CHECK(last < normal);
	CHECK(Run(0.3f).Left == doctest::Approx(normal).epsilon(0.05));

	sound.Stop(1.0f);
	CHECK_FALSE(sound.IsPlaying());
	const float half = Run(0.5f).Left;
	CHECK(half > normal * 0.3f);
	CHECK(half < normal * 0.7f);
	CHECK(Audio::GetPlayingCount() == 1);
	CHECK(Run(0.7f).GetSum() == 0.0f);
	CHECK(Audio::GetPlayingCount() == 0);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: many loud sounds do not go beyond the limit")
{
	const AssetHandle loud = AssetManager::Add("test/Loud", Sound::Create(CreateTone(1.0f, 300.0f, 1.0f)));
	for (int i = 0; i < 20; i++)
		Audio::Play(loud);
	Run(0.1f);
	float largest = 0.0f;
	for (const float sample : Audio::GetSamples())
		largest = std::max(largest, std::abs(sample));
	CHECK(largest > 0.9f);
	CHECK(largest <= 1.0f);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: a new sound replaces the oldest one that does not repeat")
{
	const PlayingSound music = Audio::Play(Long, { .IsLooping = true });
	const PlayingSound first = Audio::Play(Long);
	const PlayingSound second = Audio::Play(Long);
	while (Audio::GetPlayingCount() < 64)
		Audio::Play(Long);
	CHECK(first.IsPlaying());
	const PlayingSound last = Audio::Play(Long);
	CHECK(Audio::GetPlayingCount() == 64);
	CHECK(last.IsPlaying());
	CHECK(music.IsPlaying());
	CHECK_FALSE(first.IsPlaying());
	CHECK(second.IsPlaying());

	Audio::StopAll();
	CHECK_FALSE(music.IsPlaying());
	Run(0.1f);
	CHECK(Audio::GetPlayingCount() == 0);

	// If all of them repeat, there is no place.
	for (int i = 0; i < 64; i++)
		Audio::Play(Long, { .IsLooping = true });
	CHECK_FALSE(Audio::Play(Long).IsPlaying());
	CHECK(Audio::GetPlayingCount() == 64);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: files load in the background")
{
	const TemporaryFolder folder("sounds");
	SaveWave(folder / "Tone.wav", CreateTone(0.3f));
	const std::string name = (folder / "Tone.wav").string();

	// It is loading, but the sound can already be controlled.
	PlayingSound sound = Audio::Play(name, { .Volume = 0.0f });
	PlayingSound stopped = Audio::Play(name);
	CHECK(sound.IsPlaying());
	sound.SetVolume(1.0f);
	stopped.Stop();
	CHECK(Audio::GetPlayingCount() == 1);
	AssetManager::WaitForAll();
	CHECK(Run(0.1f).Left == doctest::Approx(0.5f / std::sqrt(2.0f)).epsilon(0.05));
	CHECK(AssetManager::Get<Sound>(AssetManager::GetHandle(name))->GetSeconds() == doctest::Approx(0.3f));

	// Files that are missing or broken are silent.
	std::ofstream(folder / "Broken.wav") << "This is no sound.";
	for (const char* file : { "Missing.wav", "Broken.wav" })
	{
		const PlayingSound silent = Audio::Play((folder / file).string());
		AssetManager::WaitForAll();
		Audio::Update(Frame);
		CHECK_FALSE(silent.IsPlaying());
	}
	CHECK_FALSE(Audio::Play(AssetHandle()).IsPlaying());
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: a file that changes is heard at once")
{
	const TemporaryFolder folder("sounds");
	const std::filesystem::path path = folder / "Tone.wav";
	SaveWave(path, CreateTone(1.0f, 400.0f));
	const PlayingSound sound = Audio::Play(path.string(), { .IsLooping = true });
	AssetManager::WaitForAll();
	Run(0.1f);
	CHECK(GetFrequency() == doctest::Approx(400.0f).epsilon(0.1));

	SaveWave(path, CreateTone(1.0f, 1200.0f));
	std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(5));
	const Timer timer;
	while (GetFrequency() < 1000.0f && timer.GetSeconds() < 10.0f)
	{
		AssetManager::Update();
		Audio::Update(Frame);
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	CHECK(GetFrequency() == doctest::Approx(1200.0f).epsilon(0.1));
	CHECK(sound.IsPlaying());
}

TEST_CASE_FIXTURE(AudioFixture, "Audio: long sounds stay compressed and play the same")
{
	const TemporaryFolder folder("sounds");
	SaveWave(folder / "Music.wav", CreateTone(20.0f));
	const AssetHandle handle = AssetManager::GetHandle((folder / "Music.wav").string());
	const Ref<Sound> music = AssetManager::Load<Sound>(handle);
	REQUIRE(music);
	CHECK(music->GetSeconds() == doctest::Approx(20.0f));
	CHECK(music->GetSamples().empty());
	CHECK_FALSE(music->GetFile().empty());

	const PlayingSound sound = Audio::Play(handle, { .IsLooping = true });
	const PlayingSound second = Audio::Play(handle); // Each one has its own position.
	CHECK(Run(0.1f).Left == doctest::Approx(1.0f / std::sqrt(2.0f)).epsilon(0.1));
	for (int i = 0; i < 25; i++)
		Audio::Update(1.0f);
	CHECK(sound.IsPlaying());
	CHECK_FALSE(second.IsPlaying());
	CHECK(Run(Frame).Left == doctest::Approx(0.5f / std::sqrt(2.0f)).epsilon(0.05));
}

TEST_CASE("Audio: nothing happens without Init")
{
	PlayingSound sound = Audio::Play("test/Short");
	CHECK_FALSE(sound.IsPlaying());
	sound.SetVolume(0.5f);
	sound.Stop();
	Audio::Update(Frame);
	Audio::StopAll();
	Audio::SetVolume(0.5f);
	Audio::SetPaused(SoundGroup::Music, true);
	CHECK(Audio::GetPlayingCount() == 0);
	CHECK(Audio::GetSamples().empty());
	Audio::Shutdown();
}

// This is the only test that uses the sound card, if there is one. It is silent.
TEST_CASE_FIXTURE(Tests::GraphicsFixture, "Audio: works with a sound card")
{
	Audio::Init(Audio::Output::SoundCard);
	Audio::SetVolume(0.0f);
	const AssetHandle tone = AssetManager::Add("test/Tone", Sound::Create(CreateTone(0.1f)));
	const PlayingSound sound = Audio::Play(tone);
	const Timer timer;
	while (sound.IsPlaying() && timer.GetSeconds() < 5.0f)
	{
		Audio::Update(0.01f);
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	CHECK_FALSE(sound.IsPlaying());
	Audio::Play(tone, { .IsLooping = true });
	Audio::Update(0.01f);
	Audio::Suspend();
	Audio::Update(0.01f);
	Audio::Shutdown(); // While it plays
}

// ---- Sounds in scenes --------------------------------------------------------------------------

namespace
{

	class SoundSceneFixture : public AudioFixture
	{
		public:
			SoundSceneFixture()
			{
				Camera = World.CreateEntity("Camera");
				Camera.Add<CameraComponent>();
				Source = World.CreateEntity("Motor");
				Source.Add<SoundSourceComponent>({ .Sound = Long });
				Source.GetTransform().Position = { 0.0f, 0.0f, -5.0f };
			}

			Loudness RunScene(float seconds = 0.1f)
			{
				for (float time = 0.0f; time < seconds; time += Frame)
				{
					World.Update(Frame);
					Audio::Update(Frame);
				}
				return Listen();
			}

			Scene World;
			Entity Camera;
			Entity Source;
	};

}

TEST_CASE_FIXTURE(SoundSceneFixture, "SoundSource: follows its entity and its values")
{
	const float front = RunScene().GetSum();
	CHECK(front > 0.1f);
	Source.GetTransform().Position = { 5.0f, 0.0f, 0.0f };
	Loudness loudness = RunScene();
	CHECK(loudness.Right > loudness.Left * 2.0f);

	// The camera turns to it.
	Camera.GetTransform().LookAt({ 5.0f, 0.0f, 0.0f });
	loudness = RunScene();
	CHECK(loudness.Left == doctest::Approx(loudness.Right).epsilon(0.05));

	SoundSourceComponent& source = Source.Get<SoundSourceComponent>();
	source.Volume = 0.5f;
	source.Pitch = 2.0f;
	CHECK(RunScene().GetSum() == doctest::Approx(front * 0.5f).epsilon(0.05));
	CHECK(GetFrequency() == doctest::Approx(800.0f).epsilon(0.1));

	// The parent moves it too.
	source.Volume = 1.0f;
	Entity car = World.CreateEntity("Car");
	Source.SetParent(car);
	car.GetTransform().Position.x = 15.0f; // 20 meters away, and the range is 10.
	CHECK(RunScene().GetSum() == doctest::Approx(front * 0.5f).epsilon(0.05));
	source.IsEverywhere = true;
	CHECK(RunScene().GetSum() > front * 0.9f);
	CHECK(Audio::GetPlayingCount() == 1);
}

TEST_CASE_FIXTURE(SoundSceneFixture, "SoundSource: starts, stops and ends")
{
	SoundSourceComponent& source = Source.Get<SoundSourceComponent>();
	RunScene();
	source.IsPlaying = false;
	CHECK(RunScene().GetSum() == 0.0f);
	CHECK(Audio::GetPlayingCount() == 0);
	source.IsPlaying = true;
	CHECK(RunScene().GetSum() > 0.1f);

	// Another sound
	const AssetHandle high = AssetManager::Add("test/High", Sound::Create(CreateTone(1.0f, 1200.0f)));
	source.Sound = high;
	RunScene();
	CHECK(GetFrequency() == doctest::Approx(1200.0f).epsilon(0.1));
	CHECK(Audio::GetPlayingCount() == 1);
	source.Sound = {};
	CHECK(RunScene().GetSum() == 0.0f);

	// Once
	source.Sound = Short;
	source.IsLooping = false;
	CHECK(RunScene(0.05f).GetSum() > 0.1f);
	CHECK(source.IsPlaying);
	CHECK(RunScene(0.2f).GetSum() == 0.0f);
	CHECK_FALSE(source.IsPlaying);
	source.IsPlaying = true; // And again
	CHECK(RunScene(0.05f).GetSum() > 0.1f);

	// It ends with the component, the entity or the scene.
	source.Sound = Long;
	source.IsLooping = true;
	RunScene();
	Source.Remove<SoundSourceComponent>();
	CHECK(RunScene().GetSum() == 0.0f);
	Source.Add<SoundSourceComponent>({ .Sound = Long });
	CHECK(RunScene().GetSum() > 0.1f);
	Source.Destroy();
	CHECK(RunScene().GetSum() == 0.0f);
	{
		Scene other;
		other.CreateEntity("Music").Add<SoundSourceComponent>({ .Sound = Long, .IsEverywhere = true });
		other.Update(Frame);
		CHECK(Audio::GetPlayingCount() == 1);
	}
	CHECK(Run(0.1f).GetSum() == 0.0f);
	CHECK(Audio::GetPlayingCount() == 0);
}

TEST_CASE_FIXTURE(SoundSceneFixture, "SoundSource: what is far away is silent and needs no place")
{
	SoundSourceComponent& source = Source.Get<SoundSourceComponent>();
	source.Range = 2.0f;
	Source.GetTransform().Position.z = -1.0f;
	const float close = RunScene().GetSum();
	float last = close;
	// Until it cannot be heard any more, it never gets quieter suddenly.
	for (float distance = 1.0f; distance < 25.0f; distance += 0.25f)
	{
		Source.GetTransform().Position.z = -distance;
		const float loudness = RunScene(Frame * 3.0f).GetSum();
		CHECK(loudness <= last * 1.02f);
		CHECK(loudness > last - close * 0.15f);
		last = loudness;
	}
	CHECK(last == 0.0f);
	CHECK(Audio::GetPlayingCount() == 0);
	CHECK(source.IsPlaying);

	Source.GetTransform().Position.z = -1.0f;
	CHECK(RunScene().GetSum() == doctest::Approx(close).epsilon(0.05));

	// A level full of torches
	for (int i = 0; i < 300; i++)
	{
		Entity torch = World.CreateEntity("Torch");
		torch.Add<SoundSourceComponent>({ .Sound = Long, .Range = 1.0f });
		torch.GetTransform().Position.x = 3.0f * static_cast<float>(i);
	}
	RunScene();
	CHECK(Audio::GetPlayingCount() < 10);
}

TEST_CASE_FIXTURE(SoundSceneFixture, "SoundSource: works in flat scenes")
{
	Camera.Get<CameraComponent>().View = CameraComponent::ViewType::Flat;
	Camera.Get<CameraComponent>().Height = 10.0f;
	Camera.GetTransform().Position.z = 3.0f;
	Source.GetTransform().Position = { 0.0f, 0.0f, 0.0f };
	const Loudness middle = RunScene();
	CHECK(middle.Left == doctest::Approx(middle.Right).epsilon(0.05));
	Source.GetTransform().Position.z = -500.0f; // Only decides what is in front.
	CHECK(RunScene().GetSum() == doctest::Approx(middle.GetSum()).epsilon(0.05));
	Source.GetTransform().Position.x = -6.0f;
	const Loudness left = RunScene();
	CHECK(left.Left > left.Right * 1.5f);
	CHECK(left.Right > 0.01f); // It is still in the picture, so it is not only on one side.
}

TEST_CASE_FIXTURE(SoundSceneFixture, "SoundSource: a copy of the scene has its own sound, and files keep the values")
{
	SoundSourceComponent& source = Source.Get<SoundSourceComponent>();
	source.Volume = 0.25f;
	source.Pitch = 1.5f;
	source.IsLooping = false;
	source.Range = 3.0f;
	source.Group = SoundGroup::Music;
	RunScene();
	CHECK(Audio::GetPlayingCount() == 1);
	{
		const Scope<Scene> copy = World.Copy();
		copy->Update(Frame);
		CHECK(Audio::GetPlayingCount() == 2);
	}
	RunScene();
	CHECK(Audio::GetPlayingCount() == 1);
	CHECK(source.Current.Get().IsPlaying());

	const Scope<Scene> loaded = SceneSerializer::FromText(SceneSerializer::ToText(World), "test");
	REQUIRE(loaded);
	const SoundSourceComponent& read = loaded->FindEntity(Source.GetId()).Get<SoundSourceComponent>();
	CHECK(read.Sound == Long);
	CHECK(read.Volume == 0.25f);
	CHECK(read.Pitch == 1.5f);
	CHECK_FALSE(read.IsLooping);
	CHECK(read.Range == 3.0f);
	CHECK(read.Group == SoundGroup::Music);
}

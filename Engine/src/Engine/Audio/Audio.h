// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Core/Timestep.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include <glm/vec3.hpp>

namespace Engine
{

	// Every group has its own volume, for the settings of a game, and can pause alone.
	enum class SoundGroup : uint8_t
	{
		Effects, // Everything in the world
		Music,
		Menu // Clicks, which a paused game still needs
	};

	struct SoundOptions
	{
			float Volume = 1.0f;
			float Pitch = 1.0f; // 2 is an octave higher and twice as fast.
			bool IsLooping = false;
			// Where the sound comes from. Without a place, it is equally loud everywhere, like music.
			std::optional<glm::vec3> Position = {};
			float Range = 10.0f; // Full volume up to this distance. At twice the distance, half is left.
			float FadeIn = 0.0f; // Seconds until the sound has its volume
			SoundGroup Group = SoundGroup::Effects;
	};

	// Controls a sound that Audio::Play has started. This is only a number, and copies control the
	// same sound. When the sound is over, the functions do nothing.
	class PlayingSound
	{
		public:
			PlayingSound() = default;

			// Also true during a pause, and while the file is still loading
			[[nodiscard]] bool IsPlaying() const;
			// Gets quieter for some seconds and ends. Without this time, there can be a click.
			void Stop(float fadeOut = 0.01f);

			void SetVolume(float volume);
			void SetPitch(float pitch);
			void SetPosition(const glm::vec3& position);
			// Changes everything except for FadeIn.
			void SetOptions(const SoundOptions& options);

			bool operator==(const PlayingSound&) const = default;

		private:
			friend class Audio;
			explicit PlayingSound(uint64_t number) : m_Number(number) {}

			uint64_t m_Number = 0;
	};

	// Somebody who hears the sounds that have a place
	struct Listener
	{
			glm::vec3 Position = { 0.0f, 0.0f, 0.0f };
			glm::vec3 Forward = { 0.0f, 0.0f, -1.0f };
			glm::vec3 Up = { 0.0f, 1.0f, 0.0f };
	};

	// Plays sounds:
	//
	//   Audio::Play("mygame/Jump.wav");
	//   Audio::Play("mygame/Explosion.wav", { .Volume = 0.8f, .Position = place });
	//
	//   PlayingSound music = Audio::Play("mygame/Music.ogg", { .IsLooping = true, .Group = SoundGroup::Music });
	//   music.Stop(2.0f);
	//
	// Sounds that belong to an entity, such as a motor, are easier with a SoundSourceComponent. Only
	// the main thread may use this class.
	class Audio
	{
		public:
			// A sound begins as soon as its file is loaded. Load it early with AssetManager::Get<Sound>
			// if it must not be late. At most 64 sounds play at the same time. One more replaces the
			// oldest one that does not repeat.
			static PlayingSound Play(AssetHandle sound, const SoundOptions& options = {});
			static PlayingSound Play(std::string_view name, const SoundOptions& options = {});
			static void StopAll(float fadeOut = 0.01f);
			[[nodiscard]] static int GetPlayingCount();

			// 0 is silent, 1 is normal. The first one is for everything together.
			static void SetVolume(float volume);
			static void SetVolume(SoundGroup group, float volume);
			[[nodiscard]] static float GetVolume();
			[[nodiscard]] static float GetVolume(SoundGroup group);

			// The sounds of the group stay where they are and go on later.
			static void SetPaused(SoundGroup group, bool isPaused);
			[[nodiscard]] static bool IsPaused(SoundGroup group);

			// Scenes do this with the place of their camera. There can be up to 4, for a split screen,
			// and the closest one hears a sound.
			static void SetListeners(std::span<const Listener> listeners);

			enum class Output : uint8_t
			{
				SoundCard,
				Memory // Silent. For automated runs and tests, which read GetSamples.
			};

			// The application calls these. A computer without a sound card uses Memory.
			static void Init(Output output);
			static void Shutdown();
			static void Update(Timestep timestep);
			// Everything is silent until the next update.
			static void Suspend();
			// Stops all sounds and forgets the volumes and pauses. The editor needs this between games.
			static void Reset();

			// What somebody would have heard during the last update: left, right, left, and so on.
			// Empty with a sound card.
			[[nodiscard]] static std::span<const float> GetSamples();
	};

	// A sound that ends together with its owner. A copy of the owner has no sound yet.
	class OwnedSound
	{
		public:
			OwnedSound() = default;
			OwnedSound(PlayingSound sound, AssetHandle asset) : m_Sound(sound), m_Asset(asset) {}
			~OwnedSound() { m_Sound.Stop(); }

			OwnedSound(const OwnedSound& /*other*/) {}
			OwnedSound& operator=(const OwnedSound& /*other*/) { return *this; }
			OwnedSound(OwnedSound&& other) noexcept
				: m_Sound(std::exchange(other.m_Sound, {})), m_Asset(std::exchange(other.m_Asset, {}))
			{
			}
			OwnedSound& operator=(OwnedSound&& other) noexcept
			{
				std::swap(m_Sound, other.m_Sound);
				std::swap(m_Asset, other.m_Asset);
				return *this;
			}

			[[nodiscard]] PlayingSound& Get() { return m_Sound; }
			[[nodiscard]] const PlayingSound& Get() const { return m_Sound; }
			[[nodiscard]] AssetHandle GetAsset() const { return m_Asset; }

			// It is not a part of the values of a component.
			bool operator==(const OwnedSound& /*other*/) const { return true; }

		private:
			PlayingSound m_Sound;
			AssetHandle m_Asset;
	};

}

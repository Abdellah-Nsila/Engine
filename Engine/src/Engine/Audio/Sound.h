// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace Engine
{

	// Something to hear, from a .wav, .ogg, .mp3 or .flac file. AssetManager loads it, and Audio or a
	// SoundSourceComponent plays it.
	//
	// Short sounds are ready to play in memory. Long ones, such as music, stay compressed and are
	// decoded while they play, because they would need 10 megabytes per minute.
	class Sound
	{
		public:
			static constexpr uint32_t SamplesPerSecond = 48000;

			// Any thread may call this. Returns null, with the reason in the log, if the file is
			// missing or damaged.
			[[nodiscard]] static Ref<Sound> Read(const std::filesystem::path& path);
			// From numbers between -1 and 1, 48000 per second. With two channels, left and right take
			// turns. AssetManager::Add gives the sound a name, so it can be played.
			[[nodiscard]] static Ref<Sound> Create(std::span<const float> samples, uint32_t channels = 1);

			[[nodiscard]] float GetSeconds() const { return m_Seconds; }
			[[nodiscard]] uint32_t GetChannels() const { return m_Channels; }

			// For Audio: one of these two is empty.
			[[nodiscard]] std::span<const int16_t> GetSamples() const { return m_Samples; }
			[[nodiscard]] std::span<const std::byte> GetFile() const { return m_File; }

		private:
			std::vector<int16_t> m_Samples;
			std::vector<std::byte> m_File;
			float m_Seconds = 0.0f;
			uint32_t m_Channels = 1;
	};

}

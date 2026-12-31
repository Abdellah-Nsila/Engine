// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Audio/Audio.h"
#include "Engine/Audio/Sound.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <span>
#include <vector>

namespace Tests
{

	inline std::vector<float> CreateTone(float seconds, float frequency = 400.0f, float volume = 0.5f)
	{
		std::vector<float> samples(static_cast<size_t>(seconds * Engine::Sound::SamplesPerSecond));
		for (size_t i = 0; i < samples.size(); i++)
		{
			const float time = static_cast<float>(i) / Engine::Sound::SamplesPerSecond;
			samples[i] = volume * std::sin(2.0f * std::numbers::pi_v<float> * frequency * time);
		}
		return samples;
	}

	// A .wav file with one channel
	inline void SaveWave(const std::filesystem::path& path, std::span<const float> samples)
	{
		std::ofstream file(path, std::ios::binary);
		const auto write = [&](auto value) { file.write(reinterpret_cast<const char*>(&value), sizeof(value)); };
		const auto size = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
		file << "RIFF";
		write(uint32_t(36 + size));
		file << "WAVEfmt ";
		write(uint32_t(16));
		write(uint16_t(1));
		write(uint16_t(1));
		write(uint32_t(Engine::Sound::SamplesPerSecond));
		write(uint32_t(Engine::Sound::SamplesPerSecond * sizeof(int16_t)));
		write(uint16_t(sizeof(int16_t)));
		write(uint16_t(16));
		file << "data";
		write(size);
		for (const float sample : samples)
			write(static_cast<int16_t>(std::lround(sample * 32767.0f)));
	}

	// How loud it was during the last update. For a tone, this is 0.7 times its highest value.
	struct Loudness
	{
			float Left = 0.0f;
			float Right = 0.0f;

			[[nodiscard]] float GetSum() const { return Left + Right; }
	};

	inline Loudness Listen()
	{
		Loudness sum;
		const std::span<const float> samples = Engine::Audio::GetSamples();
		for (size_t i = 0; i + 1 < samples.size(); i += 2)
		{
			sum.Left += samples[i] * samples[i];
			sum.Right += samples[i + 1] * samples[i + 1];
		}
		const float count = std::max(static_cast<float>(samples.size()) / 2.0f, 1.0f);
		return { std::sqrt(sum.Left / count), std::sqrt(sum.Right / count) };
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Audio/Sound.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"

#include <miniaudio.h>

namespace Engine
{

	static constexpr float LongestInMemory = 15.0f; // Seconds
	static constexpr uint32_t MaxChannels = 2;

	Ref<Sound> Sound::Read(const std::filesystem::path& path)
	{
		std::optional<std::vector<std::byte>> file = FileSystem::ReadBinary(path);
		if (!file)
			return nullptr;

		ma_decoder decoder;
		ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 0, SamplesPerSecond);
		ma_result result = ma_decoder_init_memory(file->data(), file->size(), &config, &decoder);
		if (result == MA_SUCCESS && decoder.outputChannels > MaxChannels)
		{
			// Files for cinemas have more loudspeakers than we use.
			ma_decoder_uninit(&decoder);
			config.channels = MaxChannels;
			result = ma_decoder_init_memory(file->data(), file->size(), &config, &decoder);
		}
		if (result != MA_SUCCESS)
		{
			ENGINE_CORE_ERROR(
				"'{}' is not a sound that the engine can read. It reads .wav, .ogg, .mp3 and .flac files.",
				path.string());
			return nullptr;
		}

		const Ref<Sound> sound = CreateRef<Sound>();
		sound->m_Channels = decoder.outputChannels;
		// Not every file says how long it is, so count what comes out.
		constexpr size_t framesPerStep = 16384;
		constexpr size_t longestInMemory = static_cast<size_t>(LongestInMemory * SamplesPerSecond);
		size_t frameCount = 0;
		bool isLong = false;
		std::vector<int16_t> samples;
		std::vector<int16_t> step(framesPerStep * sound->m_Channels);
		while (true)
		{
			ma_uint64 readCount = 0;
			ma_decoder_read_pcm_frames(&decoder, step.data(), framesPerStep, &readCount);
			if (readCount == 0)
				break;
			frameCount += readCount;
			isLong = isLong || frameCount > longestInMemory;
			if (!isLong)
				samples.insert(
					samples.end(), step.begin(),
					step.begin() + static_cast<std::ptrdiff_t>(readCount * sound->m_Channels));

			// Decoding hours of music only to know its length would take too long.
			ma_uint64 length = 0;
			if (isLong && ma_decoder_get_length_in_pcm_frames(&decoder, &length) == MA_SUCCESS && length > frameCount)
			{
				frameCount = length;
				break;
			}
		}
		ma_decoder_uninit(&decoder);
		if (frameCount == 0)
		{
			ENGINE_CORE_ERROR("The sound '{}' is empty.", path.string());
			return nullptr;
		}

		sound->m_Seconds = static_cast<float>(frameCount) / static_cast<float>(SamplesPerSecond);
		if (isLong)
			sound->m_File = std::move(*file);
		else
		{
			samples.shrink_to_fit();
			sound->m_Samples = std::move(samples);
		}
		return sound;
	}

	Ref<Sound> Sound::Create(std::span<const float> samples, uint32_t channels)
	{
		ENGINE_CORE_ASSERT(channels == 1 || channels == 2, "A sound has one or two channels.");
		ENGINE_CORE_ASSERT(!samples.empty() && samples.size() % channels == 0, "The last sample is incomplete.");
		const Ref<Sound> sound = CreateRef<Sound>();
		sound->m_Channels = channels;
		sound->m_Seconds = static_cast<float>(samples.size() / channels) / static_cast<float>(SamplesPerSecond);
		sound->m_Samples.reserve(samples.size());
		for (const float sample : samples)
			sound->m_Samples.push_back(static_cast<int16_t>(std::lround(std::clamp(sample, -1.0f, 1.0f) * 32767.0f)));
		return sound;
	}

}

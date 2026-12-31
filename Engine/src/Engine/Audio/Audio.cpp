// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Audio/Audio.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Audio/Sound.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"

#include <miniaudio.h>

namespace Engine
{

	namespace
	{

		constexpr uint32_t ChannelCount = 2;
		constexpr uint32_t MaxSounds = 64;
		constexpr uint32_t MaxListeners = MA_ENGINE_MAX_LISTENERS;
		constexpr size_t GroupCount = 3;
		// The sound card asks for this much at a time and has three of them, so a sound is at most 30
		// milliseconds late. The default of miniaudio can be more than twice as slow.
		constexpr uint32_t SamplesPerStep = 480;
		constexpr uint32_t SmoothSamples = 240; // A change of the volume takes this long, or it clicks.
		constexpr float SecondsUntilSleep = 1.0f;

		// One sound that is playing
		struct Voice
		{
				uint64_t Number = 0; // 0 is a free place.
				AssetHandle Asset;
				SoundOptions Options;
				Ref<Sound> Source; // Null until the file is loaded
				bool IsEnding = false; // It fades out, and nobody controls it any more.

				ma_audio_buffer_ref Samples;
				ma_decoder Decoder; // For sounds that are still compressed
				ma_sound Node;
		};

		struct AudioData
		{
				ma_engine Mixer;
				std::array<ma_sound_group, GroupCount> Groups;
				std::array<bool, GroupCount> ArePaused = {};
				std::array<Voice, MaxSounds> Voices;
				uint64_t PlayCount = 0;
				bool HasWarned = false; // That there is no free place

				ma_context Context;
				ma_device Device;
				bool HasDevice = false;
				float SilentTime = 0.0f;

				std::vector<float> Output; // Without a device
				float WaitingSamples = 0.0f; // The part of a sample that did not fit into the last update
		};

		Scope<AudioData> s_Data;

		// Many loud sounds together are louder than a sound card can be. It cuts off the rest, which
		// crackles, so make the loudest parts round instead.
		void SoftenPeaks(std::span<float> samples)
		{
			constexpr float start = 0.8f;
			for (float& sample : samples)
			{
				const float size = std::abs(sample);
				if (size > start)
					sample = std::copysign(start + (1.0f - start) * std::tanh((size - start) / (1.0f - start)), sample);
			}
		}

		void Mix(AudioData& data, std::span<float> output)
		{
			ma_uint64 readCount = 0;
			ma_engine_read_pcm_frames(&data.Mixer, output.data(), output.size() / ChannelCount, &readCount);
			SoftenPeaks(output.first(static_cast<size_t>(readCount) * ChannelCount));
		}

		// Runs on the thread of the sound card.
		void OnDeviceNeedsSamples(ma_device* device, void* output, const void* /*input*/, ma_uint32 frameCount)
		{
			Mix(*static_cast<AudioData*>(device->pUserData),
				{ static_cast<float*>(output), size_t(frameCount) * ChannelCount });
		}

		bool OpenDevice(AudioData& data)
		{
			ma_context_config contextConfig = ma_context_config_init();
			// The name in the sound settings of the desktop
			contextConfig.pulse.pApplicationName = "Engine";
			contextConfig.jack.pClientName = "Engine";
			if (ma_context_init(nullptr, 0, &contextConfig, &data.Context) != MA_SUCCESS)
				return false;

			ma_device_config config = ma_device_config_init(ma_device_type_playback);
			config.playback.format = ma_format_f32;
			config.playback.channels = ChannelCount;
			config.sampleRate = Sound::SamplesPerSecond;
			config.periodSizeInFrames = SamplesPerStep;
			config.periods = 3;
			config.dataCallback = OnDeviceNeedsSamples;
			config.pUserData = &data;
			if (ma_device_init(&data.Context, &config, &data.Device) != MA_SUCCESS)
			{
				ma_context_uninit(&data.Context);
				return false;
			}
			return true;
		}

		void CloseDevice(AudioData& data)
		{
			ma_device_uninit(&data.Device);
			ma_context_uninit(&data.Context);
			data.HasDevice = false;
		}

		// ---- Voices ----------------------------------------------------------------------------

		// The number of a voice also says in which place it is.
		Voice* FindVoice(uint64_t number)
		{
			if (!s_Data || number == 0)
				return nullptr;
			Voice& voice = s_Data->Voices[number % MaxSounds];
			return voice.Number == number && !voice.IsEnding ? &voice : nullptr;
		}

		void End(Voice& voice)
		{
			if (!voice.Source)
				return;
			ma_sound_uninit(&voice.Node);
			if (voice.Source->GetFile().empty())
				ma_audio_buffer_ref_uninit(&voice.Samples);
			else
				ma_decoder_uninit(&voice.Decoder);
			voice.Source = nullptr;
		}

		void Free(Voice& voice)
		{
			End(voice);
			voice.Number = 0;
		}

		void ApplyOptions(Voice& voice)
		{
			const SoundOptions& options = voice.Options;
			ma_sound* node = &voice.Node;
			ma_sound_set_volume(node, std::max(options.Volume, 0.0f));
			ma_sound_set_pitch(node, std::max(options.Pitch, 0.01f));
			ma_sound_set_looping(node, options.IsLooping);
			ma_sound_set_spatialization_enabled(node, options.Position.has_value());
			if (options.Position)
			{
				const glm::vec3& position = *options.Position;
				ma_sound_set_position(node, position.x, position.y, position.z);
				ma_sound_set_min_distance(node, std::max(options.Range, 0.01f));
			}
		}

		bool Start(Voice& voice, const Ref<Sound>& source)
		{
			AudioData& data = *s_Data;
			ma_data_source* samples = &voice.Samples;
			ma_result result = MA_SUCCESS;
			if (source->GetFile().empty())
			{
				const std::span<const int16_t> numbers = source->GetSamples();
				result = ma_audio_buffer_ref_init(
					ma_format_s16, source->GetChannels(), numbers.data(), numbers.size() / source->GetChannels(),
					&voice.Samples);
				voice.Samples.sampleRate = Sound::SamplesPerSecond;
			}
			else
			{
				const ma_decoder_config config =
					ma_decoder_config_init(ma_format_f32, source->GetChannels(), Sound::SamplesPerSecond);
				const std::span<const std::byte> file = source->GetFile();
				result = ma_decoder_init_memory(file.data(), file.size(), &config, &voice.Decoder);
				samples = &voice.Decoder;
			}
			if (result != MA_SUCCESS)
				return false;

			ma_sound_config config = ma_sound_config_init_2(&data.Mixer);
			config.pDataSource = samples;
			config.pInitialAttachment = &data.Groups[static_cast<size_t>(voice.Options.Group)];
			config.volumeSmoothTimeInPCMFrames = SmoothSamples;
			if (ma_sound_init_ex(&data.Mixer, &config, &voice.Node) != MA_SUCCESS)
			{
				if (samples == &voice.Decoder)
					ma_decoder_uninit(&voice.Decoder);
				return false;
			}
			// The closest listener hears it. In miniaudio 0.11.26, sounds belong to the first listener, and
			// ma_sound_set_pinned_listener_index does not accept this value.
			voice.Node.engineNode.pinnedListenerIndex = MA_LISTENER_INDEX_CLOSEST;
			voice.Source = source;
			ApplyOptions(voice);
			if (voice.Options.FadeIn > 0.0f)
				ma_sound_set_fade_in_milliseconds(
					&voice.Node, 0.0f, 1.0f, static_cast<ma_uint64>(voice.Options.FadeIn * 1000.0f));
			ma_sound_start(&voice.Node);
			return true;
		}

		// Starts a voice as soon as its file is there, and again if the file changes. Removes it if
		// there is no such file.
		void StartOrFree(Voice& voice)
		{
			const Ref<Sound> source = AssetManager::Get<Sound>(voice.Asset);
			if (source && source == voice.Source)
				return;
			if (!source && AssetManager::GetState(voice.Asset) == AssetState::Loading)
				return;
			End(voice);
			if (!source || !Start(voice, source))
				Free(voice);
		}

		void StopVoice(Voice& voice, float fadeOut)
		{
			// Nobody hears the end of these.
			if (!voice.Source || Audio::IsPaused(voice.Options.Group))
				return Free(voice);
			voice.IsEnding = true;
			ma_sound_stop_with_fade_in_milliseconds(
				&voice.Node, static_cast<ma_uint64>(std::max(fadeOut, 0.0f) * 1000.0f));
		}

		// Null if every place has a sound that repeats.
		Voice* FindPlace()
		{
			Voice* oldest = nullptr;
			for (Voice& voice : s_Data->Voices)
			{
				if (voice.Number == 0)
					return &voice;
				if (voice.Options.IsLooping && !voice.IsEnding)
					continue;
				if (!oldest || voice.Number < oldest->Number)
					oldest = &voice;
			}
			if (oldest)
				Free(*oldest);
			return oldest;
		}

	}

	// ---- PlayingSound --------------------------------------------------------------------------

	bool PlayingSound::IsPlaying() const
	{
		return FindVoice(m_Number) != nullptr;
	}

	void PlayingSound::Stop(float fadeOut)
	{
		if (Voice* voice = FindVoice(m_Number))
			StopVoice(*voice, fadeOut);
		m_Number = 0;
	}

	void PlayingSound::SetVolume(float volume)
	{
		if (Voice* voice = FindVoice(m_Number))
		{
			voice->Options.Volume = volume;
			if (voice->Source)
				ApplyOptions(*voice);
		}
	}

	void PlayingSound::SetPitch(float pitch)
	{
		if (Voice* voice = FindVoice(m_Number))
		{
			voice->Options.Pitch = pitch;
			if (voice->Source)
				ApplyOptions(*voice);
		}
	}

	void PlayingSound::SetPosition(const glm::vec3& position)
	{
		if (Voice* voice = FindVoice(m_Number))
		{
			voice->Options.Position = position;
			if (voice->Source)
				ApplyOptions(*voice);
		}
	}

	void PlayingSound::SetOptions(const SoundOptions& options)
	{
		Voice* voice = FindVoice(m_Number);
		if (!voice)
			return;
		const SoundGroup oldGroup = std::exchange(voice->Options, options).Group;
		if (!voice->Source)
			return;
		if (options.Group != oldGroup)
			ma_node_attach_output_bus(&voice->Node, 0, &s_Data->Groups[static_cast<size_t>(options.Group)], 0);
		ApplyOptions(*voice);
	}

	// ---- Audio ---------------------------------------------------------------------------------

	void Audio::Init(Output output)
	{
		ENGINE_CORE_ASSERT(!s_Data, "Audio is already running.");
		s_Data = CreateScope<AudioData>();
		AudioData& data = *s_Data;

		// The mixer does not know the device. That way it does the same with and without one.
		ma_engine_config config = ma_engine_config_init();
		config.noDevice = MA_TRUE;
		config.channels = ChannelCount;
		config.sampleRate = Sound::SamplesPerSecond;
		config.listenerCount = MaxListeners;
		bool isReady = ma_engine_init(&config, &data.Mixer) == MA_SUCCESS;
		ENGINE_CORE_ASSERT(isReady, "Could not create the mixer for sounds.");
		for (ma_sound_group& group : data.Groups)
			isReady = isReady && ma_sound_group_init(&data.Mixer, 0, nullptr, &group) == MA_SUCCESS;
		ENGINE_CORE_ASSERT(isReady, "Could not create the groups of sounds.");
		SetListeners({ { Listener() } });

		if (output == Output::SoundCard)
		{
			data.HasDevice = OpenDevice(data);
			if (data.HasDevice)
				ENGINE_CORE_INFO("Sound card: {}", data.Device.playback.name);
			else
				ENGINE_CORE_WARN("There is no sound card that works, so everything is silent.");
		}
	}

	void Audio::Shutdown()
	{
		if (!s_Data)
			return;
		if (s_Data->HasDevice)
			CloseDevice(*s_Data);
		for (Voice& voice : s_Data->Voices)
			Free(voice);
		for (ma_sound_group& group : s_Data->Groups)
			ma_sound_group_uninit(&group);
		ma_engine_uninit(&s_Data->Mixer);
		s_Data.reset();
	}

	void Audio::Update(Timestep timestep)
	{
		ENGINE_PROFILE_FUNCTION();
		if (!s_Data)
			return;
		AudioData& data = *s_Data;
		for (Voice& voice : data.Voices)
		{
			if (voice.Number != 0 && !voice.IsEnding)
				StartOrFree(voice);
		}

		if (!data.HasDevice)
		{
			data.WaitingSamples += timestep * static_cast<float>(Sound::SamplesPerSecond);
			const float frameCount = std::floor(data.WaitingSamples);
			data.WaitingSamples -= frameCount;
			data.Output.assign(static_cast<size_t>(frameCount) * ChannelCount, 0.0f);
			if (!data.Output.empty())
				Mix(data, data.Output);
		}

		for (Voice& voice : data.Voices)
		{
			if (voice.Source && (!ma_sound_is_playing(&voice.Node) || ma_sound_at_end(&voice.Node)))
				Free(voice);
		}

		if (data.HasDevice)
		{
			// A sound card that plays silence costs power all the time.
			const bool isSilent = GetPlayingCount() == 0;
			data.SilentTime = isSilent ? data.SilentTime + timestep : 0.0f;
			const bool isAwake = ma_device_is_started(&data.Device);
			if (isAwake && data.SilentTime > SecondsUntilSleep)
				ma_device_stop(&data.Device);
			else if (!isAwake && !isSilent && ma_device_start(&data.Device) != MA_SUCCESS)
			{
				ENGINE_CORE_WARN("The sound card does not work any more, so everything is silent.");
				CloseDevice(data);
			}
		}
	}

	void Audio::Suspend()
	{
		if (s_Data && s_Data->HasDevice && ma_device_is_started(&s_Data->Device))
			ma_device_stop(&s_Data->Device);
	}

	std::span<const float> Audio::GetSamples()
	{
		return s_Data ? std::span<const float>(s_Data->Output) : std::span<const float>();
	}

	PlayingSound Audio::Play(AssetHandle sound, const SoundOptions& options)
	{
		if (!s_Data || !sound.IsValid())
			return {};
		Voice* voice = FindPlace();
		if (!voice)
		{
			if (!std::exchange(s_Data->HasWarned, true))
				ENGINE_CORE_WARN(
					"{} sounds repeat already, so '{}' cannot play.", MaxSounds, AssetManager::GetName(sound));
			return {};
		}
		s_Data->PlayCount++;
		voice->Number = s_Data->PlayCount * MaxSounds + static_cast<uint64_t>(voice - s_Data->Voices.data());
		voice->Asset = sound;
		voice->Options = options;
		voice->IsEnding = false;
		StartOrFree(*voice);
		return PlayingSound(voice->Number);
	}

	PlayingSound Audio::Play(std::string_view name, const SoundOptions& options)
	{
		return Play(AssetManager::GetHandle(name), options);
	}

	void Audio::StopAll(float fadeOut)
	{
		if (!s_Data)
			return;
		for (Voice& voice : s_Data->Voices)
		{
			if (voice.Number != 0 && !voice.IsEnding)
				StopVoice(voice, fadeOut);
		}
	}

	void Audio::Reset()
	{
		if (!s_Data)
			return;
		StopAll();
		SetVolume(1.0f);
		for (size_t i = 0; i < GroupCount; i++)
		{
			SetVolume(static_cast<SoundGroup>(i), 1.0f);
			SetPaused(static_cast<SoundGroup>(i), false);
		}
		SetListeners({ { Listener() } });
	}

	int Audio::GetPlayingCount()
	{
		return s_Data ? static_cast<int>(
							std::ranges::count_if(s_Data->Voices, [](const Voice& voice) { return voice.Number != 0; }))
					  : 0;
	}

	void Audio::SetVolume(float volume)
	{
		if (s_Data)
			ma_engine_set_volume(&s_Data->Mixer, std::max(volume, 0.0f));
	}

	void Audio::SetVolume(SoundGroup group, float volume)
	{
		if (s_Data)
			ma_sound_group_set_volume(&s_Data->Groups[static_cast<size_t>(group)], std::max(volume, 0.0f));
	}

	float Audio::GetVolume()
	{
		return s_Data ? ma_engine_get_volume(&s_Data->Mixer) : 0.0f;
	}

	float Audio::GetVolume(SoundGroup group)
	{
		return s_Data ? ma_sound_group_get_volume(&s_Data->Groups[static_cast<size_t>(group)]) : 0.0f;
	}

	void Audio::SetPaused(SoundGroup group, bool isPaused)
	{
		if (!s_Data || IsPaused(group) == isPaused)
			return;
		s_Data->ArePaused[static_cast<size_t>(group)] = isPaused;
		ma_sound_group* node = &s_Data->Groups[static_cast<size_t>(group)];
		if (isPaused)
			ma_sound_group_stop(node);
		else
			ma_sound_group_start(node);
	}

	bool Audio::IsPaused(SoundGroup group)
	{
		return s_Data && s_Data->ArePaused[static_cast<size_t>(group)];
	}

	void Audio::SetListeners(std::span<const Listener> listeners)
	{
		if (!s_Data || listeners.empty())
			return;
		for (uint32_t i = 0; i < MaxListeners; i++)
		{
			ma_engine* mixer = &s_Data->Mixer;
			ma_engine_listener_set_enabled(mixer, i, i < listeners.size());
			if (i >= listeners.size())
				continue;
			const Listener& listener = listeners[i];
			ma_engine_listener_set_position(mixer, i, listener.Position.x, listener.Position.y, listener.Position.z);
			ma_engine_listener_set_direction(mixer, i, listener.Forward.x, listener.Forward.y, listener.Forward.z);
			ma_engine_listener_set_world_up(mixer, i, listener.Up.x, listener.Up.y, listener.Up.z);
		}
	}

}

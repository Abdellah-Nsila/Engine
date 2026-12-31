// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Audio/SoundSourceComponent.h"
#include "Engine/Assets/AssetHandle.h"
#include "Engine/Debug/Profile.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/FieldVisitor.h"
#include "Engine/Scene/Scene.h"

namespace Engine
{

	using namespace std::string_view_literals;

	// Something that repeats gets silent on its way to this many times its range. After that it needs no
	// place in Audio. So a level can have hundreds of torches, although only 64 sounds play at a time.
	static constexpr float LongestWay = 10.0f;

	void SoundSourceComponent::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array groups = { "Effects"sv, "Music"sv, "Menu"sv };
		fields.Visit("Sound", Sound, AssetType::Sound);
		fields.Visit("Volume", Volume, { .Min = 0.0f, .Step = 0.01f });
		fields.Visit("Pitch", Pitch, { .Min = 0.01f, .Step = 0.01f });
		fields.Visit("IsPlaying", IsPlaying);
		fields.Visit("IsLooping", IsLooping);
		fields.Visit("IsEverywhere", IsEverywhere);
		fields.When(!IsEverywhere).Visit("Range", Range, { .Min = 0.1f });
		fields.Visit("Group", Group, groups);
	}

	static Listener GetListener(Entity camera, bool isFlat)
	{
		TransformComponent place;
		place.SetMatrix(camera.GetSmoothTransform());
		if (!isFlat)
			return { .Position = place.Position, .Forward = place.GetForward(), .Up = place.GetUp() };
		// In front of the picture, like the person who plays. What is at the side comes from there.
		const float distance = camera.Get<CameraComponent>().Height * 0.5f;
		return { .Position = { place.Position.x, place.Position.y, distance } };
	}

	void UpdateSounds(Scene& scene)
	{
		ENGINE_PROFILE_FUNCTION();
		std::optional<Listener> listener;
		bool isFlat = false;
		if (const Entity camera = scene.FindActiveCamera())
		{
			isFlat = camera.Get<CameraComponent>().View == CameraComponent::ViewType::Flat;
			listener = GetListener(camera, isFlat);
			Audio::SetListeners({ &*listener, 1 });
		}

		scene.Each<SoundSourceComponent>(
			[&](Entity entity, SoundSourceComponent& source)
			{
				SoundOptions options = { .Volume = source.Volume,
										 .Pitch = source.Pitch,
										 .IsLooping = source.IsLooping,
										 .Range = source.Range,
										 .Group = source.Group };
				if (!source.IsEverywhere)
				{
					glm::vec3 position = entity.GetSmoothTransform()[3];
					if (isFlat)
						position.z = 0.0f; // It only decides what is in front.
					options.Position = position;
				}

				PlayingSound& sound = source.Current.Get();
				const bool isWanted = source.IsPlaying && source.Sound.IsValid();
				if (!isWanted || source.Current.GetAsset() != source.Sound)
					source.Current = {};
				if (!isWanted)
					return;

				if (source.IsLooping && options.Position && listener)
				{
					const float end = std::max(source.Range, 0.01f) * LongestWay;
					const float distance = glm::distance(*options.Position, listener->Position);
					options.Volume *= std::clamp(2.0f - 2.0f * distance / end, 0.0f, 1.0f);
					if (distance > end)
					{
						source.Current = {};
						return;
					}
				}

				if (sound.IsPlaying())
					sound.SetOptions(options);
				else if (!source.IsLooping && source.Current.GetAsset().IsValid())
				{
					source.IsPlaying = false; // It is over.
					source.Current = {};
				}
				else
					source.Current = OwnedSound(Audio::Play(source.Sound, options), source.Sound);
			});
	}

}

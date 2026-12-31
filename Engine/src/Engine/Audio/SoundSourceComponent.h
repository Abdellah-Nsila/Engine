// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Audio/Audio.h"

namespace Engine
{

	class FieldVisitor;
	class Scene;

	// An entity that makes a sound all the time, such as a motor or a waterfall:
	//
	//   car.Add<SoundSourceComponent>({ .Sound = AssetManager::GetHandle("mygame/Motor.wav") });
	//   car.Get<SoundSourceComponent>().Pitch = 0.8f + speed * 0.04f;
	//
	// For something short, such as a jump, Audio::Play is easier.
	struct SoundSourceComponent
	{
			AssetHandle Sound = {};
			float Volume = 1.0f;
			float Pitch = 1.0f; // 2 is an octave higher and twice as fast.
			bool IsPlaying = true; // Becomes false at the end of a sound that does not repeat.
			bool IsLooping = true;
			bool IsEverywhere = false; // Equally loud at every place, like music
			float Range = 10.0f; // Full volume up to this distance. At twice the distance, half is left.
			SoundGroup Group = SoundGroup::Effects;

			OwnedSound Current = {}; // The scene takes care of it.

			void VisitFields(FieldVisitor& fields);
	};

	// Starts, changes and stops the sounds of all sources, and puts the listener where the active
	// camera is. Scene::Update calls this at its end.
	void UpdateSounds(Scene& scene);

}

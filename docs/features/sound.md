# Sound

Effects, music and noises that come from a place in the world. [miniaudio](https://miniaud.io) plays them, and a game
only uses `Audio` and one component. The files can be `.wav`, `.ogg`, `.mp3` or `.flac`.

## Short sounds

```cpp
Audio::Play("mygame/Jump.wav");
Audio::Play("mygame/Explosion.wav", { .Volume = 0.8f, .Pitch = 1.2f, .Position = place });
```

With a `Position`, the sound comes from there: left or right, and quieter with the distance. `Range` is how far away it
still has its full volume. At twice the range, half is left.

## Things that make noise

```cpp
Entity car = scene.CreateEntity("Car");
car.Add<SoundSourceComponent>({ .Sound = AssetManager::GetHandle("mygame/Motor.wav"), .Range = 5.0f });
car.Get<SoundSourceComponent>().Pitch = 0.8f + speed * 0.04f;
```

The sound follows its entity and ends together with it. The active camera of the scene hears it. Set `IsPlaying` to turn
it on and off. A sound that repeats gets silent at 10 times its range and costs nothing after that, so a level can have
hundreds of them.

## Music and menus

```cpp
PlayingSound music = Audio::Play("mygame/Music.ogg", { .IsLooping = true, .FadeIn = 1.0f, .Group = SoundGroup::Music });
Audio::SetVolume(SoundGroup::Music, 0.5f); // For the settings of the game
Audio::SetPaused(SoundGroup::Effects, true); // A paused game is silent, but its menu still clicks.
music.Stop(2.0f); // Gets quieter for two seconds
```

There are three groups: `Effects`, `Music` and `Menu`.

## Good to know

- At most 64 sounds play at the same time. One more replaces the oldest one that does not repeat.
- The first use of a file loads it in the background, so the first sound can be late. Call `AssetManager::Get<Sound>`
  early for sounds that must not wait.
- Sounds shorter than 15 seconds stay in memory: 100 KB per second and channel. Longer ones are decoded while they play.
- When you save a sound file again, it changes at once in the running game.
- Runs with `--headless` or `--frames` are silent. Tests read what they would sound like with `Audio::GetSamples()`.
- The scripts in `tools/sounds/` calculate the sounds of our programs, so they need no recordings.

Try it: `./scripts/run.sh sandbox -- --demo sounds`

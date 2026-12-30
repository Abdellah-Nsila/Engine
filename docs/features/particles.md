# Particles

Fire, smoke, sparks, dust, snow: many small pictures that fly around. One component makes them.

```cpp
Entity fire = scene.CreateEntity("Fire");
fire.Add<ParticleEmitterComponent>({ .Rate = 90.0f,
									 .Lifetime = 0.9f,
									 .Speed = 1.6f,
									 .StartSize = 0.9f,
									 .StartColor = Color::Hex(0xFF9A3C, 0.5f),
									 .EndColor = Color::Hex(0xE02A08, 0.0f),
									 .Brightness = 2.5f,
									 .IsAdditive = true });
```

They start at the entity and fly along its up axis, so turn the entity to aim. `Spread` is the largest angle away from that
direction. The scale of the entity makes everything larger. Every value is explained in `ParticleEmitterComponent.h`.

The fastest way to find good values is the editor: add "Particles", and change them while they fly.

## On and off

```cpp
flame.Get<ParticleEmitterComponent>().IsEmitting = isBoosting;
wheel.Get<ParticleEmitterComponent>().Emit(12); // A few more at this moment
```

What is in the air stays there when an emitter stops or drives away. With `IsAttached`, it moves with the entity instead.

## Something that happens once

Make a prefab with a `Burst`, a `Rate` of 0 and `IsRemovedAtEnd`. It disappears by itself after the last particle:

```cpp
scene.Instantiate(m_Explosion).GetTransform().Position = place;
```

An effect may have several emitters below one entity, such as a flash, sparks and smoke. It ends with the last of them.

## Recipes

| Effect | Values |
|---|---|
| Fire | `IsAdditive`, bright, gets smaller, short `Lifetime` |
| Smoke | Gets larger, `Gravity` a little below 0, `EndColor` without alpha, `FadeIn` 0.2 |
| Sparks | Small and very bright, `Gravity`, `Stretch` 0.03 |
| Snow, dust | Large `Radius`, low `Speed`, `Spread` of 180 degrees |
| Leaves, stones | An `Image` and `Spin` |

## Good to know

- They work in 2D and 3D. In a 2D scene, they stay in the plane, and `Layer` decides what they cover.
- They have no light and no shadow, and they fly through walls. Give them the color that they should have.
- The number in the air is `Rate` times `Lifetime`, with at most 20,000 for one emitter.
- Large ones that lie on top of each other cost the most, because every pixel is drawn many times.
- Two runs look the same, because the random numbers depend on the id of the entity.

Try it: `./scripts/run.sh sandbox -- --demo particles`

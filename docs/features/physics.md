# Physics

Things that fall, bounce, roll and push each other. [Jolt](https://github.com/jrouwe/JoltPhysics) does it in 3D and
[Box2D](https://github.com/erincatto/box2d) in 2D, but a game only uses components.

## Example

```cpp
Entity ground = scene.CreateEntity("Ground");
ground.Add<ColliderComponent>({ .Size = { 50.0f, 1.0f, 50.0f } });

Entity ball = scene.CreateEntity("Ball");
ball.Add<MeshComponent>({ .Mesh = BasicShapes::Sphere });
ball.Add<ColliderComponent>({ .Shape = ColliderComponent::ShapeType::Sphere, .Bounciness = 0.7f });
ball.Add<RigidBodyComponent>({ .Mass = 5.0f });
ball.GetTransform().Position = { 0.0f, 10.0f, 0.0f };
ball.Get<RigidBodyComponent>().Velocity = { 3.0f, 0.0f, 0.0f };
```

The layer calls `scene.FixedUpdate(step)` in its `OnFixedUpdate`, and that moves everything. Between two steps the
picture shows a place in between, so motion is smooth at every frame rate.

## Parts

| Component | What it does |
|---|---|
| `ColliderComponent` | A shape: box, sphere, capsule, cylinder, the hull of a mesh, or a whole mesh |
| `RigidBodyComponent` | Makes an entity move. Its shape is made of all colliders on it and below it |
| `Collider2DComponent`, `RigidBody2DComponent` | The same for flat games: box, circle, capsule |

- A collider **without a body** never moves. Use it for walls and floors.
- A **kinematic** body moves only as the game says and pushes others. Use it for lifts and doors.
- To push something, change `Velocity` or call `scene.GetPhysics().AddImpulse(...)`.
- To put something somewhere else, change its transform.
- `IsFast` stops small, fast things from flying through walls.

## Who touched me?

Components hear about it if they have these functions:

```cpp
struct Coin
{
		void OnContactBegin(Entity entity, const Contact& contact)
		{
			if (contact.Other.Has<Player>())
				entity.Destroy();
		}
};
```

`OnContactEnd` is the opposite. A `Contact` also has the place, the direction and the speed. A collider with
`IsTrigger` only notices others and does not stop them: goals, coins, doors that open.

## Groups

Every collider is in one of 16 groups. All groups collide until you change that:

```cpp
scene.GetPhysics().SetCollision(1, 2, false); // Group 1 goes through group 2.
scene.GetPhysics().SetSurface(0, 3, 0.0f, 0.6f); // No friction between 0 and 3, but a good bounce
```

## Searching

```cpp
if (const std::optional<CastHit> hit = scene.GetPhysics().CastRay({ position, direction }, 20.0f, { .Ignored = car }))
	ENGINE_INFO("{} is {} m away", hit->Other.GetName(), hit->Distance);
```

2D also has `CastBox`, which is good for "am I standing on something?", and `FindInBox` for the hit of a sword.

## Tools

The [editor](../EDITOR.md) shows colliders as lines. Objects from [Blender](../BLENDER.md) with names such as
`COL_box_wall` become colliders by themselves.

## Speed

One step in `release` on an Intel i5-1135G7. A game with 120 steps per second runs two of them per frame at 60 FPS.

| Scene | Time per step |
|---|---|
| 10 boxes | 0.01 ms |
| 100 falling boxes | 0.09 ms |
| 1000 falling boxes | 0.4 ms, at most 1.9 ms |
| A wall of 1000 bricks that all touch | 2.5 to 4 ms |
| 10,000 walls that do not move | 1.6 ms |

The Sandbox demos `bricks` and `bricks-1000` show it.

## Limits

- The whole-mesh shape is only for things that do not fall. A falling one uses its hull.
- All colliders of one 3D body rub and bounce like the first one.
- 16,384 bodies per world.
- There are no joints, ropes or ready-made cars and characters. Rays and velocities are enough for arcade games.

# Scenes

A scene is a world made of entities. An entity is a name and a place. Components give it everything else.

## Example

```cpp
struct Spin
{
		float Speed = 1.0f; // Radians per second

		void OnUpdate(Entity entity, Timestep timestep)
		{
			glm::quat& rotation = entity.GetTransform().Rotation;
			rotation = rotation * glm::angleAxis(Speed * timestep, glm::vec3(0.0f, 1.0f, 0.0f));
		}

		void VisitFields(FieldVisitor& fields) { fields.Visit("Speed", Speed); }
};

class GameLayer : public Layer
{
	public:
		void OnAttach() override
		{
			ComponentRegistry::Register<Spin>("Spin");

			Entity camera = m_Scene.CreateEntity("Camera");
			camera.Add<CameraComponent>();
			camera.GetTransform().Position = { 0.0f, 2.0f, 5.0f };
			camera.GetTransform().LookAt({ 0.0f, 0.0f, 0.0f });

			Entity sun = m_Scene.CreateEntity("Sun");
			sun.Add<SunLightComponent>();
			sun.GetTransform().LookAlong({ -0.5f, -1.0f, -0.3f });

			Entity box = m_Scene.CreateEntity("Box");
			box.Add<MeshComponent>({ .Mesh = BasicShapes::Box });
			box.Add<Spin>({ .Speed = 2.0f });
		}

		void OnFixedUpdate(Timestep step) override { m_Scene.FixedUpdate(step); }

		void OnUpdate(Timestep timestep) override
		{
			m_Scene.Update(timestep);
			m_Renderer.Render(m_Scene);
		}

	private:
		Scene m_Scene;
		SceneRenderer m_Renderer;
};
```

## Your own components

A component is a plain struct. The scene calls these functions if they exist:

| Function | When |
|---|---|
| `OnStart(Entity)` | Before the first update |
| `OnFixedUpdate(Entity, Timestep)` | At a fixed rate. For physics and movement |
| `OnUpdate(Entity, Timestep)` | Once per frame |
| `OnDestroy(Entity)` | When the component goes away, if it was started |
| `OnContactBegin(Entity, const Contact&)`, `OnContactEnd` | When something touches it. See [physics](physics.md) |
| `VisitFields(FieldVisitor&)` | Lists the values, for scene files and for the editor |

Register your components when the program starts, or scene files cannot contain them. If a value has no meaning at
the moment, `fields.When(IsOn).Visit("Power", Power)` hides it in the editor.

## Things to know

- **Children** move with their parent: `scene.CreateEntity("Wheel", car)` or `wheel.SetParent(car)`.
- **References**: keep the `UUID` of another entity in a component, not the `Entity`. `scene.FindEntity(id)` finds it.
- **Prefabs** are scenes too. `scene.Instantiate(prefab)` puts a copy into a scene.
- **Destroying** is always allowed. During an update, things disappear when the update ends.
- **2D**: a camera with `View = CameraComponent::ViewType::Flat` shows sprites and text, sorted by `Layer`.
- **Files**: `SceneSerializer::Save(scene, path)` and `SceneSerializer::Load(path)`. They are YAML, so you can
  read and compare them. Mistakes in a file cost one value and not the whole scene.

The Sandbox demo `windmills` shows a complete scene.

## Speed

10,000 boxes that all turn need 4.4 ms of the processor per frame, with updating and drawing, and 7.7 ms of the
graphics card. This is the Sandbox demo `entities` in `release` at 1920x1080 on an Intel i5-1135G7 with Iris Xe.

## Limits

- One sun per scene.
- The order of updates within one type of component can be any.

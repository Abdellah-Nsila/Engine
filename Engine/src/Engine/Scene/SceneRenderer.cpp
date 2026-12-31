// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/SceneRenderer.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/Math.h"
#include "Engine/Debug/Profile.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/ImageEffects.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/Renderer2D.h"
#include "Engine/Renderer/Renderer3D.h"
#include "Engine/Scene/Components.h"
#include "Engine/Scene/ParticleEmitterComponent.h"
#include "Engine/Scene/Scene.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace Engine
{

	static glm::vec3 GetForward(const WorldTransformComponent& world)
	{
		return -glm::vec3(world.Matrix[2]);
	}

	// The part of the image that a sprite shows.
	static Sprite GetPicture(const SpriteComponent& sprite, const Ref<Texture>& image)
	{
		const int columns = std::max(sprite.Columns, 1);
		const int rows = std::max(sprite.Rows, 1);
		const int picture = std::clamp(sprite.Picture, 0, columns * rows - 1);
		const glm::vec2 size = 1.0f / glm::vec2(columns, rows);
		Sprite part(image, sprite.IsPixelArt ? Filter::Nearest : Filter::Linear);
		part.TopLeft = glm::vec2(picture % columns, picture / columns) * size;
		part.BottomRight = part.TopLeft + size;
		return part;
	}

	SceneRenderer::SceneRenderer() = default;
	SceneRenderer::~SceneRenderer() = default;

	const Renderer3DStatistics& SceneRenderer::GetStatistics() const
	{
		static const Renderer3DStatistics s_Empty;
		return m_Renderer3D ? m_Renderer3D->GetStatistics() : s_Empty;
	}

	bool SceneRenderer::Render(Scene& scene, const Framebuffer* target)
	{
		const Entity entity = scene.FindActiveCamera();
		if (!entity)
			return false;
		const CameraComponent& component = entity.Get<CameraComponent>();
		glm::vec3 position;
		glm::quat rotation;
		glm::vec3 scale;
		DecomposeTransform(entity.GetWorldTransform(), position, rotation, scale);

		if (component.View == CameraComponent::ViewType::Flat)
		{
			const glm::vec3 right = rotation * glm::vec3(1.0f, 0.0f, 0.0f);
			Camera2D camera;
			camera.Position = position;
			camera.Height = component.Height;
			camera.Rotation = std::atan2(right.y, right.x);
			Render(scene, camera, component.BackgroundColor, target);
			return true;
		}
		Camera camera;
		camera.Position = position;
		camera.Rotation = rotation;
		camera.FieldOfView = component.FieldOfView;
		camera.NearPlane = component.NearPlane;
		Render(scene, camera, target);
		return true;
	}

	void SceneRenderer::Render(Scene& scene, const Camera& camera, const Framebuffer* target)
	{
		ENGINE_PROFILE_FUNCTION();
		if (!m_Renderer3D)
			m_Renderer3D = CreateScope<Renderer3D>();
		Renderer3D& renderer = *m_Renderer3D;
		renderer.Settings = Settings;
		scene.UpdateWorldTransforms();

		View3D view;
		view.Target = target;
		view.Sky = scene.Settings.Sky;
		view.Environment = AssetManager::Get<Environment>(scene.Settings.SkyPhoto);
		view.SkyBrightness = scene.Settings.SkyBrightness;
		view.Exposure = scene.Settings.Exposure;
		view.Bloom = scene.Settings.Bloom;
		view.ToneMapping = scene.Settings.ToneMapping;
		view.Sun.Intensity = 0.0f;
		scene.Each<SunLightComponent, WorldTransformComponent>(
			[&](const SunLightComponent& light, const WorldTransformComponent& world)
			{
				if (light.Intensity > view.Sun.Intensity) // The brightest one
					view.Sun = { .Direction = GetForward(world), .Color = light.Color, .Intensity = light.Intensity };
			});

		renderer.Begin(camera, view);
		scene.Each<MeshComponent, WorldTransformComponent>(
			[&](const MeshComponent& component, const WorldTransformComponent& world)
			{
				const Ref<Mesh> mesh = AssetManager::Get<Mesh>(component.Mesh);
				if (!mesh)
					return;
				m_Materials.clear();
				for (const AssetHandle material : component.Materials)
					m_Materials.push_back(AssetManager::Get<Material>(material));
				renderer.DrawMesh(
					mesh, world.Matrix,
					{ .Materials = m_Materials, .Color = component.Color, .CastsShadow = component.CastsShadow });
			});
		scene.Each<PointLightComponent, WorldTransformComponent>(
			[&](const PointLightComponent& light, const WorldTransformComponent& world)
			{
				renderer.AddLight(
					PointLight{ .Position = world.Matrix[3],
								.Color = light.Color,
								.Intensity = light.Intensity,
								.Range = light.Range });
			});
		scene.Each<SpotLightComponent, WorldTransformComponent>(
			[&](const SpotLightComponent& light, const WorldTransformComponent& world)
			{
				renderer.AddLight(
					SpotLight{ .Position = world.Matrix[3],
							   .Direction = GetForward(world),
							   .Color = light.Color,
							   .Intensity = light.Intensity,
							   .Range = light.Range,
							   .InnerAngle = light.InnerAngle,
							   .OuterAngle = light.OuterAngle });
			});

		// Far ones first, because near ones cover them.
		const glm::vec3 forward = camera.GetForward();
		CollectFlatItems(
			scene, [&](const glm::vec3& position) { return -glm::dot(position - camera.Position, forward); });
		DrawFlatItems(renderer, &camera);
		renderer.DrawLines(Lines);
		if (DrawMore)
			DrawMore(renderer);
		renderer.End();
		Lines.Clear();
		m_Materials.clear();
	}

	void SceneRenderer::Render(
		Scene& scene, const Camera2D& camera, const glm::vec4& backgroundColor, const Framebuffer* target)
	{
		ENGINE_PROFILE_FUNCTION();
		Device& device = Device::Get();
		if (!m_Renderer2D)
		{
			m_Renderer2D = CreateScope<Renderer2D>();
			m_Effects = CreateScope<ImageEffects>();
		}
		scene.UpdateWorldTransforms();

		glm::uvec2 size = target ? glm::uvec2(target->GetWidth(), target->GetHeight()) : device.GetWindowSize();
		size = glm::max(size, 1u);
		if (!m_FlatTarget || m_FlatTarget->GetWidth() != size.x || m_FlatTarget->GetHeight() != size.y)
		{
			// Colors can be brighter than white here, and those glow.
			const Ref<Texture> image = device.CreateTexture(
				{ .Format = TextureFormat::R11G11B10F, .Width = size.x, .Height = size.y, .Name = "Flat scene" });
			m_FlatTarget = device.CreateFramebuffer({ .Colors = { { image } }, .Name = "Flat scene" });
		}

		CollectFlatItems(scene, [](const glm::vec3& position) { return position.z; });
		// Leave out what is outside of the image. The view is a circle here, so its rotation does
		// not matter.
		const glm::vec2 aspect = { float(size.x) / float(size.y), 1.0f };
		const float viewRadius = glm::length(aspect) * camera.Height * 0.5f;
		std::erase_if(
			m_FlatItems,
			[&](const FlatItem& item)
			{
				if (!item.Sprite)
					return false;
				const glm::mat4& matrix = *item.Transform;
				const Ref<Texture> picture = AssetManager::Get<Texture>(item.Sprite->Image);
				const float width = picture ? GetPicture(*item.Sprite, picture).GetAspectRatio() : 1.0f;
				const float radius =
					(glm::length(glm::vec2(matrix[0])) * width + glm::length(glm::vec2(matrix[1]))) * 0.5f;
				return glm::distance(glm::vec2(matrix[3]), camera.Position) > viewRadius + radius;
			});

		m_Renderer2D->Begin(
			camera, { .Target = m_FlatTarget.get(), .ClearColor = backgroundColor, .Name = "Flat scene" });
		DrawFlatItems(*m_Renderer2D, nullptr);
		m_Renderer2D->End();
		// Sprites have the colors that somebody painted, so there is no tone mapping.
		m_Effects->Draw(
			device.GetCommandList(), m_FlatTarget->GetColor(), target,
			{
				.Exposure = scene.Settings.Exposure,
				.Bloom = Settings.HasBloom ? scene.Settings.Bloom : 0.0f,
				.ToneMapping = ToneMapping::None,
				.HasSmoothEdges = false,
			});
		Lines.Clear();
	}

	template <typename Function>
	void SceneRenderer::CollectFlatItems(Scene& scene, const Function& getDepth)
	{
		m_FlatItems.clear();
		const auto add = [&](const WorldTransformComponent& world, int layer, const SpriteComponent* sprite,
							 const TextComponent* text, const ParticleEmitterComponent* emitter)
		{
			m_FlatItems.push_back(
				{ layer, getDepth(glm::vec3(world.Matrix[3])), static_cast<uint32_t>(m_FlatItems.size()), &world.Matrix,
				  sprite, text, emitter });
		};
		scene.Each<SpriteComponent, WorldTransformComponent>(
			[&](const SpriteComponent& sprite, const WorldTransformComponent& world)
			{ add(world, sprite.Layer, &sprite, nullptr, nullptr); });
		scene.Each<TextComponent, WorldTransformComponent>(
			[&](const TextComponent& text, const WorldTransformComponent& world)
			{ add(world, text.Layer, nullptr, &text, nullptr); });
		scene.Each<ParticleEmitterComponent, WorldTransformComponent>(
			[&](const ParticleEmitterComponent& emitter, const WorldTransformComponent& world)
			{
				if (!emitter.Cloud.Particles.empty())
					add(world, emitter.Layer, nullptr, nullptr, &emitter);
			});
		std::ranges::sort(
			m_FlatItems, [](const FlatItem& a, const FlatItem& b)
			{ return std::tie(a.Layer, a.Depth, a.Order) < std::tie(b.Layer, b.Depth, b.Order); });
	}

	template <typename Renderer>
	void SceneRenderer::DrawParticles(
		Renderer& renderer, const ParticleEmitterComponent& emitter, const glm::mat4& transform, const Camera* camera)
	{
		Sprite picture(Engine::Renderer::GetSoftDot());
		if (emitter.Image.IsValid())
			picture.Image = AssetManager::Get<Texture>(emitter.Image);
		if (!picture.Image)
			return;
		const float aspectRatio = picture.GetAspectRatio();
		const glm::quat rotation = camera ? camera->Rotation : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
		const glm::vec3 right = rotation * glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 up = rotation * glm::vec3(0.0f, 1.0f, 0.0f);
		const glm::vec3 backward = rotation * glm::vec3(0.0f, 0.0f, 1.0f);
		const float scale = emitter.IsAttached ? glm::length(glm::vec3(transform[1])) : 1.0f;

		m_Particles.clear();
		for (const Particle& particle : emitter.Cloud.Particles)
		{
			SpriteInstance instance;
			instance.Center = particle.Position;
			glm::vec3 velocity = particle.Velocity;
			if (emitter.IsAttached)
			{
				instance.Center = transform * glm::vec4(instance.Center, 1.0f);
				velocity = glm::mat3(transform) * velocity;
			}
			if (!camera)
				instance.Center.z = 0.0f;

			instance.Color = glm::mix(emitter.StartColor, emitter.EndColor, particle.Age);
			instance.Color *= glm::vec4(glm::vec3(emitter.Brightness), 1.0f);
			if (particle.Age < emitter.FadeIn)
				instance.Color.a *= particle.Age / emitter.FadeIn;

			const float halfSize =
				glm::mix(emitter.StartSize, emitter.EndSize, particle.Age) * particle.Size * scale * 0.5f;
			const float cosine = std::cos(particle.Angle);
			const float sine = std::sin(particle.Angle);
			instance.AxisX = (right * cosine + up * sine) * halfSize * aspectRatio;
			instance.AxisY = (up * cosine - right * sine) * halfSize;
			if (emitter.Stretch > 0.0f)
			{
				// The picture lies along the way that the particle flies.
				const glm::vec3 toCamera = camera ? camera->Position - instance.Center : backward;
				const glm::vec3 side = glm::cross(toCamera, velocity);
				const float speed = glm::length(velocity);
				if (const float length = glm::length(side); length > 1.0e-6f)
				{
					instance.AxisX = velocity * (halfSize * aspectRatio / speed + emitter.Stretch * 0.5f);
					instance.AxisY = side * (halfSize / length);
				}
			}
			m_Particles.push_back(instance);
		}
		// Near ones cover those behind them. Light adds up in any order.
		if (camera && !emitter.IsAdditive)
			std::ranges::sort(
				m_Particles, {}, [&](const SpriteInstance& instance) { return glm::dot(instance.Center, backward); });
		renderer.DrawSprites(m_Particles, picture, { .IsAdditive = emitter.IsAdditive }, emitter.Layer);
	}

	template <typename Renderer>
	void SceneRenderer::DrawFlatItems(Renderer& renderer, const Camera* camera)
	{
		for (const FlatItem& item : m_FlatItems)
		{
			glm::mat4 transform = *item.Transform;
			if (item.Emitter)
			{
				DrawParticles(renderer, *item.Emitter, transform, camera);
				continue;
			}
			if (!camera) // The depth is only for the order. Nothing is too near or too far.
				transform = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, 1.0f, 0.0f)) * transform;
			if (item.Text)
			{
				const TextComponent& text = *item.Text;
				const Ref<Font> font =
					text.Font.IsValid() ? AssetManager::Get<Font>(text.Font) : Engine::Renderer::GetDefaultFont();
				if (font)
					renderer.DrawText(
						*font, text.Text, transform,
						{ .Color = text.Color,
						  .Size = text.Size,
						  .Alignment = static_cast<TextAlignment>(text.Align),
						  .Layer = text.Layer });
				continue;
			}
			const SpriteComponent& sprite = *item.Sprite;
			if (!sprite.Image.IsValid())
			{
				renderer.DrawRectangle(
					transform, { .Color = sprite.Color, .CornerRadius = sprite.CornerRadius }, sprite.Layer);
				continue;
			}
			const Ref<Texture> image = AssetManager::Get<Texture>(sprite.Image);
			if (!image)
				continue;
			const Sprite part = GetPicture(sprite, image);
			// The height is 1, and the width follows from the picture.
			transform = glm::scale(transform, glm::vec3(part.GetAspectRatio(), 1.0f, 1.0f));
			renderer.DrawSprite(
				transform, part, { .Color = sprite.Color, .FlipX = sprite.IsFlipped, .IsAdditive = sprite.IsAdditive },
				sprite.Layer);
		}
		m_FlatItems.clear();
	}

}

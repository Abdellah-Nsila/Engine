// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

// Everything a game needs. An application also includes "Engine/Core/EntryPoint.h" in
// exactly one .cpp file.

#include "Engine/Core/Application.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/Base.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Input.h"
#include "Engine/Core/Layer.h"
#include "Engine/Core/Log.h"
#include "Engine/Core/Random.h"
#include "Engine/Core/Timer.h"
#include "Engine/Core/Timestep.h"
#include "Engine/Core/UUID.h"
#include "Engine/Core/Window.h"

#include "Engine/Core/Events/ApplicationEvent.h"
#include "Engine/Core/Events/GamepadEvent.h"
#include "Engine/Core/Events/KeyEvent.h"
#include "Engine/Core/Events/MouseEvent.h"

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/BasicShapes.h"
#include "Engine/Assets/MaterialFile.h"

#include "Engine/Audio/Audio.h"
#include "Engine/Audio/Sound.h"
#include "Engine/Audio/SoundSourceComponent.h"

#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/Physics/PhysicsWorld.h"

#include "Engine/RHI/Device.h"

#include "Engine/Renderer/Bounds.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/Camera2D.h"
#include "Engine/Renderer/Color.h"
#include "Engine/Renderer/DebugLines.h"
#include "Engine/Renderer/Environment.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/Image.h"
#include "Engine/Renderer/Light.h"
#include "Engine/Renderer/Material.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Renderer/MeshShapes.h"
#include "Engine/Renderer/Projection.h"
#include "Engine/Renderer/RenderSettings.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/Renderer2D.h"
#include "Engine/Renderer/Renderer3D.h"
#include "Engine/Renderer/Sprite.h"

#include "Engine/Scene/Components.h"
#include "Engine/Scene/FieldFile.h"
#include "Engine/Scene/ParticleEmitterComponent.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneRenderer.h"
#include "Engine/Scene/SceneSerializer.h"

#include "Engine/UI/UiCanvas.h"
#include "Engine/UI/UiMenu.h"

#include "Engine/Debug/Profile.h"

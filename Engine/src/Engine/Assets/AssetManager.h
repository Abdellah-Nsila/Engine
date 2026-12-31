// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Core/Base.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Engine
{

	struct MaterialFile;

	enum class AssetState : uint8_t
	{
		Waiting, // Nobody has used it yet.
		Loading,
		Ready,
		Failed // The log has the reason.
	};

	// Loads images, models and everything else from the asset folder, each file only once:
	//
	//   const AssetHandle car = AssetManager::GetHandle("mygame/Car.glb");
	//   if (const Ref<Scene> model = AssetManager::Get<Scene>(car))
	//       scene.Instantiate(*model);
	//
	// The name of an asset is its path in the asset folder. The parts of a model follow after the
	// file: "mygame/Car.glb/meshes/Wheel" or "mygame/Car.glb/materials/Paint". Names that start
	// with "engine/" belong to the engine, see BasicShapes.h.
	//
	// Other threads read the files, so the game does not stop. When a file changes, it is loaded
	// again. Only the main thread may use this class.
	class AssetManager
	{
		public:
			// The application calls these.
			static void Init();
			static void Shutdown();
			static void Update();

			// The same name always gives the same handle. This does not load anything.
			static AssetHandle GetHandle(std::string_view name);
			// Empty if the program has never used this handle by its name.
			[[nodiscard]] static const std::string& GetName(AssetHandle handle);
			[[nodiscard]] static AssetType GetType(std::string_view name);
			[[nodiscard]] static std::filesystem::path GetPath(AssetHandle handle);

			// T is Mesh, Material, Texture, Font, Environment, Scene or Sound. The first call starts to
			// load the asset, and until that is done the result is null. If it is missing or damaged, the
			// result is something pink. That is easy to see and does not stop the game.
			template <typename T>
			[[nodiscard]] static Ref<T> Get(AssetHandle handle);
			// The same, but waits until the asset is there.
			template <typename T>
			[[nodiscard]] static Ref<T> Load(AssetHandle handle);
			template <typename T>
			[[nodiscard]] static Ref<T> Load(std::string_view name)
			{
				return Load<T>(GetHandle(name));
			}

			// For objects that the program creates itself, so scenes can use them too.
			template <typename T>
			static AssetHandle Add(std::string_view name, Ref<T> object);

			[[nodiscard]] static AssetState GetState(AssetHandle handle);
			// Another number means that the asset has changed: it is ready, its file was loaded again, or
			// a material got one of its images. 0 means that it was never there.
			[[nodiscard]] static uint32_t GetVersion(AssetHandle handle);
			// True while any file is loading, for example for a loading screen.
			[[nodiscard]] static bool IsLoading();
			static void WaitForAll();

			// The names of all assets of one type, sorted: files, parts of models that are loaded, and
			// those of the engine. This searches the whole asset folder.
			[[nodiscard]] static std::vector<std::string> FindAll(AssetType type);

			// Images are colors. This is the handle of the same image for normals and other data.
			[[nodiscard]] static AssetHandle GetDataImage(AssetHandle image);

			// For tools that edit .material files. The first one is null if it is no such file. The
			// second one changes the material everywhere, but not the file.
			[[nodiscard]] static const MaterialFile* GetMaterialFile(AssetHandle handle);
			static void SetMaterialFile(AssetHandle handle, const MaterialFile& file);
	};

}

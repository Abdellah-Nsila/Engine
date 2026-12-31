// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/MaterialFile.h"
#include "Engine/Assets/ModelFile.h"
#include "Engine/Audio/Sound.h"
#include "Engine/Core/Assert.h"
#include "Engine/Core/FileSystem.h"
#include "Engine/Core/Log.h"
#include "Engine/Core/Timer.h"
#include "Engine/Core/WorkerPool.h"
#include "Engine/Debug/Profile.h"
#include "Engine/Physics/PhysicsComponents.h"
#include "Engine/RHI/Device.h"
#include "Engine/Renderer/Color.h"
#include "Engine/Renderer/Environment.h"
#include "Engine/Renderer/Font.h"
#include "Engine/Renderer/MeshShapes.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Scene/FieldFile.h"
#include "Engine/Scene/Scene.h"
#include "Engine/Scene/SceneSerializer.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <variant>

namespace Engine
{

	namespace
	{

		using AssetObject = std::variant<
			std::monostate, Ref<Mesh>, Ref<Material>, Ref<Texture>, Ref<Font>, Ref<Environment>, Ref<Scene>,
			Ref<Sound>>;

		// Work for the main thread. Small steps do not make a frame late.
		using Step = std::function<void()>;

		struct Asset
		{
				AssetState State = AssetState::Waiting;
				AssetObject Object;
				uint32_t Version = 0; // Counts the objects.
				bool HasWrongType = false; // Reported already

				// For assets that are files
				std::filesystem::file_time_type FileTime = {};
				std::filesystem::file_time_type NewFileTime = {};
		};

		struct AssetData
		{
				std::unordered_map<AssetHandle, Asset> Assets;
				std::unordered_map<AssetHandle, MaterialFile> MaterialFiles;

				std::deque<Step> Steps;
				int FileCount = 0; // Files that are loading
				Timer LastFileCheck;

				// Shared with the other threads
				std::mutex Mutex;
				std::condition_variable HasFinishedFile;
				std::vector<std::vector<Step>> FinishedFiles;

				Ref<Mesh> MissingMesh;
				Ref<Material> MissingMaterial;
				Ref<Texture> MissingTexture;

				Scope<WorkerPool> Workers; // The last member, so the threads end first.
		};

		Scope<AssetData> s_Data;

		constexpr std::string_view DataSuffix = "?data";
		constexpr std::string_view MeshFolder = "/meshes/";
		constexpr std::string_view MaterialFolder = "/materials/";

		// Names stay known without a running manager, so tools and tests can read scene files.
		std::unordered_map<AssetHandle, std::string>& GetNames()
		{
			static std::unordered_map<AssetHandle, std::string> s_Names;
			return s_Names;
		}

		struct BasicShape
		{
				std::string_view Name;
				MeshData (*Create)();
		};

		constexpr std::array BasicShapeList = {
			BasicShape{ "engine/Box", [] { return CreateBox(); } },
			BasicShape{ "engine/Sphere", [] { return CreateSphere(); } },
			BasicShape{ "engine/Plane", [] { return CreatePlane(); } },
			BasicShape{ "engine/Cylinder", [] { return CreateCylinder(); } },
			BasicShape{ "engine/Cone", [] { return CreateCone(); } },
			BasicShape{ "engine/Capsule", [] { return CreateCapsule(); } },
		};

		// "Car.glb" for "Car.glb/meshes/Wheel". Empty if the name is no part of a model.
		std::string_view GetModelOf(std::string_view name)
		{
			for (const std::string_view folder : { MeshFolder, MaterialFolder })
			{
				const size_t end = name.find(folder);
				if (end == std::string_view::npos)
					continue;
				const std::string_view model = name.substr(0, end);
				if (model.ends_with(".glb") || model.ends_with(".gltf"))
					return model;
			}
			return {};
		}

		std::string_view RemoveDataSuffix(std::string_view name)
		{
			return name.ends_with(DataSuffix) ? name.substr(0, name.size() - DataSuffix.size()) : name;
		}

		Asset& FindAsset(AssetHandle handle)
		{
			ENGINE_CORE_ASSERT(s_Data, "The asset manager is not running.");
			return s_Data->Assets[handle];
		}

		void Fail(AssetHandle handle)
		{
			Asset& asset = FindAsset(handle);
			// A file that was fine before keeps its old content.
			if (asset.State != AssetState::Ready)
				asset.State = AssetState::Failed;
		}

		void SetObject(AssetHandle handle, AssetObject object)
		{
			Asset& asset = FindAsset(handle);
			asset.Object = std::move(object);
			asset.Version++;
			asset.State = AssetState::Ready;
			asset.HasWrongType = false;
		}

		// Runs a function on another thread. It returns the steps that the main thread does then.
		void ReadInBackground(std::function<std::vector<Step>()> read)
		{
			AssetData& data = *s_Data;
			if (!data.Workers)
				data.Workers = CreateScope<WorkerPool>(std::clamp(std::thread::hardware_concurrency() / 2, 1u, 3u));
			data.FileCount++;
			data.Workers->Run(
				[&data, read = std::move(read)]
				{
					std::vector<Step> steps = read();
					steps.push_back([&data] { data.FileCount--; });
					{
						const std::scoped_lock lock(data.Mutex);
						data.FinishedFiles.push_back(std::move(steps));
					}
					data.HasFinishedFile.notify_one();
				});
		}

		// Returns false if there is nothing to do.
		bool RunNextStep(bool waitsForFiles)
		{
			AssetData& data = *s_Data;
			if (data.Steps.empty())
			{
				std::unique_lock lock(data.Mutex);
				if (waitsForFiles && data.FileCount > 0)
					data.HasFinishedFile.wait(lock, [&] { return !data.FinishedFiles.empty(); });
				for (std::vector<Step>& steps : std::exchange(data.FinishedFiles, {}))
					std::ranges::move(steps, std::back_inserter(data.Steps));
			}
			if (data.Steps.empty())
				return false;
			const Step step = std::move(data.Steps.front());
			data.Steps.pop_front();
			step();
			return true;
		}

		// Null if the graphics card cannot store an image of this size.
		Ref<Texture> CreateTexture(const Image& image, bool isColor, const std::string& name)
		{
			const uint32_t largest = Device::Get().GetInfo().MaxTextureSize;
			if (std::max(image.GetWidth(), image.GetHeight()) > largest)
			{
				ENGINE_CORE_ERROR("The image '{}' is larger than {} pixels.", name, largest);
				return nullptr;
			}
			return Device::Get().CreateTexture(image, isColor, name);
		}

		// ---- Materials -------------------------------------------------------------------------

		void ApplyMaterialFile(AssetHandle handle, const MaterialFile& file)
		{
			Asset& asset = FindAsset(handle);
			// The same object, so everything that uses it changes too.
			const Ref<Material>* existing = std::get_if<Ref<Material>>(&asset.Object);
			const Ref<Material> material = existing ? *existing : CreateRef<Material>();
			*material = file.Values;
			material->BaseColorImage = AssetManager::Get<Texture>(file.BaseColorImage);
			material->EmissiveImage = AssetManager::Get<Texture>(file.EmissiveImage);
			material->SurfaceImage = AssetManager::Get<Texture>(AssetManager::GetDataImage(file.SurfaceImage));
			material->NormalImage = AssetManager::Get<Texture>(AssetManager::GetDataImage(file.NormalImage));
			SetObject(handle, material);
		}

		// Materials do not wait for their images. They get them here.
		void UpdateMaterialsWith(AssetHandle image)
		{
			for (const auto& [handle, file] : s_Data->MaterialFiles)
			{
				if (file.BaseColorImage == image || file.EmissiveImage == image ||
					AssetManager::GetDataImage(file.SurfaceImage) == image ||
					AssetManager::GetDataImage(file.NormalImage) == image)
					ApplyMaterialFile(handle, file);
			}
		}

		void LoadMaterial(AssetHandle handle, const std::filesystem::path& path)
		{
			MaterialFile file;
			file.Values.Name = path.stem().string();
			if (!LoadFields(path, file))
				return Fail(handle);
			s_Data->MaterialFiles[handle] = file;
			ApplyMaterialFile(handle, file);
		}

		// ---- Models ----------------------------------------------------------------------------

		// Creates everything of a model that is on the graphics card. The names start with the
		// name of the model.
		class ModelBuilder
		{
			public:
				ModelBuilder(AssetHandle handle, ModelFile file)
					: m_Handle(handle), m_Name(AssetManager::GetName(handle)), m_File(std::move(file))
				{
				}

				static std::vector<Step> GetSteps(const Ref<ModelBuilder>& builder)
				{
					std::vector<Step> steps;
					for (ModelFile::Picture& picture : builder->m_File.Pictures)
						steps.push_back([builder, &picture] { builder->CreatePicture(picture); });
					for (ModelFile::Shape& shape : builder->m_File.Shapes)
						steps.push_back([builder, &shape] { builder->CreateMesh(shape); });
					steps.push_back([builder] { builder->Finish(); });
					return steps;
				}

			private:
				void CreatePicture(ModelFile::Picture& picture)
				{
					const std::string name = std::format("{}/{}", m_Name, picture.Name);
					const Ref<Texture> texture = CreateTexture(picture.Pixels, picture.IsColor, name);
					m_Textures.push_back(texture ? texture : s_Data->MissingTexture);
					picture.Pixels = {};
				}

				void CreateMesh(ModelFile::Shape& shape)
				{
					m_Meshes.push_back(shape.Data.Indices.empty() ? nullptr : CreateRef<Mesh>(shape.Data, shape.Name));
					shape.Data = {};
				}

				Ref<Texture> GetTexture(int number) const
				{
					return number == ModelFile::None ? nullptr : m_Textures[static_cast<size_t>(number)];
				}

				AssetHandle GetPart(std::string_view folder, const std::string& name) const
				{
					return AssetManager::GetHandle(std::format("{}{}{}", m_Name, folder, name));
				}

				// All parts change at once, so nobody sees a model that is half finished.
				void Finish()
				{
					std::vector<Ref<Material>> materials;
					for (const ModelFile::Surface& surface : m_File.Surfaces)
					{
						const Ref<Material> material = CreateRef<Material>(surface.Values);
						material->BaseColorImage = GetTexture(surface.BaseColorImage);
						material->SurfaceImage = GetTexture(surface.SurfaceImage);
						material->NormalImage = GetTexture(surface.NormalImage);
						material->EmissiveImage = GetTexture(surface.EmissiveImage);
						SetObject(GetPart(MaterialFolder, material->Name), material);
						materials.push_back(material);
					}
					for (size_t i = 0; i < m_Meshes.size(); i++)
					{
						if (!m_Meshes[i])
							continue;
						for (const int surface : m_File.Shapes[i].Surfaces)
							m_Meshes[i]->Materials.push_back(
								surface == ModelFile::None ? nullptr : materials[static_cast<size_t>(surface)]);
						SetObject(GetPart(MeshFolder, m_File.Shapes[i].Name), m_Meshes[i]);
					}
					SetObject(m_Handle, CreateScene());

					// Somebody may use a part that this file does not have.
					for (auto& [handle, asset] : s_Data->Assets)
					{
						if (asset.State != AssetState::Loading || GetModelOf(AssetManager::GetName(handle)) != m_Name)
							continue;
						ENGINE_CORE_ERROR("There is no '{}'.", AssetManager::GetName(handle));
						asset.State = AssetState::Failed;
					}
				}

				Ref<Scene> CreateScene() const
				{
					const Ref<Scene> scene = CreateRef<Scene>(std::filesystem::path(m_Name).stem().string());
					std::vector<Entity> entities;
					for (const ModelFile::Object& object : m_File.Objects)
					{
						const Entity parent =
							object.Parent == ModelFile::None ? Entity() : entities[static_cast<size_t>(object.Parent)];
						Entity entity = scene->CreateEntity(object.Name, parent);
						entity.GetTransform() = object.Transform;
						if (object.Shape != ModelFile::None)
							AddShape(entity, static_cast<size_t>(object.Shape));
						if (object.Camera)
							entity.Add<CameraComponent>(*object.Camera);
						if (object.SunLight)
							entity.Add<SunLightComponent>(*object.SunLight);
						if (object.PointLight)
							entity.Add<PointLightComponent>(*object.PointLight);
						if (object.SpotLight)
							entity.Add<SpotLightComponent>(*object.SpotLight);
						if (!object.Properties.empty())
							SceneSerializer::ReadProperties(object.Properties, entity);
						entities.push_back(entity);
					}
					return scene;
				}

				// A mesh that people see, or only a shape for physics
				void AddShape(Entity entity, size_t number) const
				{
					using ShapeType = ColliderComponent::ShapeType;
					const AssetHandle mesh = GetPart(MeshFolder, m_File.Shapes[number].Name);
					const std::string& name = entity.GetName();
					if (name.starts_with("COL_box_"))
					{
						const Bounds bounds = m_Meshes[number] ? m_Meshes[number]->GetBounds() : Bounds();
						if (!bounds.IsEmpty())
							entity.Add<ColliderComponent>({ .Center = bounds.GetCenter(), .Size = bounds.GetSize() });
						return;
					}
					const bool isHull = name.starts_with("COL_hull_");
					if (isHull || name.starts_with("COL_mesh_"))
					{
						entity.Add<ColliderComponent>(
							{ .Shape = isHull ? ShapeType::Hull : ShapeType::Mesh, .Mesh = mesh });
						return;
					}
					if (name.starts_with("COL_"))
						ENGINE_CORE_WARN(
							"'{}' in '{}' is visible. The names of shapes for physics start with COL_box_, COL_hull_ "
							"or "
							"COL_mesh_.",
							name, m_Name);
					entity.Add<MeshComponent>({ .Mesh = mesh });
				}

				AssetHandle m_Handle;
				std::string m_Name;
				ModelFile m_File;
				std::vector<Ref<Texture>> m_Textures;
				std::vector<Ref<Mesh>> m_Meshes;
		};

		// ---- Starting to load ------------------------------------------------------------------

		// Reads a file on another thread, then creates the object on the main thread.
		template <typename Data>
		void LoadInTwoSteps(
			AssetHandle handle, const std::filesystem::path& path,
			std::optional<Data> (*read)(const std::filesystem::path& path),
			std::function<AssetObject(Data& data)> create)
		{
			ReadInBackground(
				[=]() -> std::vector<Step>
				{
					const Ref<std::optional<Data>> data = CreateRef<std::optional<Data>>(read(path));
					return { [=]
							 {
								 AssetObject object = *data ? create(**data) : AssetObject();
								 if (std::holds_alternative<std::monostate>(object))
									 Fail(handle);
								 else
									 SetObject(handle, std::move(object));
								 UpdateMaterialsWith(handle); // They become pink if it failed.
							 } };
				});
		}

		void LoadModel(AssetHandle handle, const std::filesystem::path& path)
		{
			ReadInBackground(
				[=]() -> std::vector<Step>
				{
					std::optional<ModelFile> file = ModelFile::Read(path);
					const Ref<std::optional<ModelFile>> result = CreateRef<std::optional<ModelFile>>(std::move(file));
					return { [=]
							 {
								 if (!*result)
								 {
									 Fail(handle);
									 for (auto& [part, asset] : s_Data->Assets)
									 {
										 if (asset.State == AssetState::Loading &&
											 GetModelOf(AssetManager::GetName(part)) == AssetManager::GetName(handle))
											 asset.State = AssetState::Failed;
									 }
									 return;
								 }
								 const Ref<ModelBuilder> builder = CreateRef<ModelBuilder>(handle, std::move(**result));
								 std::vector<Step> steps = ModelBuilder::GetSteps(builder);
								 // These come before the step that counts the file as finished.
								 s_Data->Steps.insert(
									 s_Data->Steps.begin(), std::make_move_iterator(steps.begin()),
									 std::make_move_iterator(steps.end()));
							 } };
				});
		}

		void LoadFile(AssetHandle handle, Asset& asset, const std::string& name)
		{
			const std::filesystem::path path = AssetManager::GetPath(handle);
			std::error_code error;
			asset.FileTime = std::filesystem::last_write_time(path, error);
			asset.NewFileTime = asset.FileTime;
			if (error)
			{
				ENGINE_CORE_ERROR("The asset '{}' is missing.", name);
				return Fail(handle);
			}

			const bool isColor = !name.ends_with(DataSuffix);
			switch (AssetManager::GetType(name))
			{
				case AssetType::Texture:
					LoadInTwoSteps<Image>(
						handle, path, [](const std::filesystem::path& file) { return Image::Load(file, 4); },
						[name, isColor](Image& image) -> AssetObject
						{
							const Ref<Texture> texture = CreateTexture(image, isColor, name);
							return texture ? AssetObject(texture) : AssetObject();
						});
					break;
				case AssetType::Environment:
					LoadInTwoSteps<SkyPhoto>(
						handle, path, SkyPhoto::Read,
						[](SkyPhoto& photo) -> AssetObject
						{
							const Ref<Environment> environment = Environment::Create(photo);
							return environment ? AssetObject(environment) : AssetObject();
						});
					break;
				case AssetType::Font:
					LoadInTwoSteps<Ref<Font>>(
						handle, path,
						[](const std::filesystem::path& file) -> std::optional<Ref<Font>>
						{
							Ref<Font> font = Font::Read(file);
							return font ? std::optional(font) : std::nullopt;
						},
						[](Ref<Font>& font) -> AssetObject
						{
							font->CreateImage();
							return font;
						});
					break;
				case AssetType::Sound:
					LoadInTwoSteps<Ref<Sound>>(
						handle, path,
						[](const std::filesystem::path& file) -> std::optional<Ref<Sound>>
						{
							Ref<Sound> sound = Sound::Read(file);
							return sound ? std::optional(sound) : std::nullopt;
						},
						[](Ref<Sound>& sound) -> AssetObject { return sound; });
					break;
				case AssetType::Material: LoadMaterial(handle, path); break;
				case AssetType::Scene:
					if (name.ends_with(SceneSerializer::FileExtension))
					{
						// Components can contain anything, so other threads must not create them.
						Scope<Scene> scene = SceneSerializer::Load(path);
						if (!scene)
							return Fail(handle);
						SetObject(handle, Ref<Scene>(std::move(scene)));
					}
					else
						LoadModel(handle, path);
					break;
				default: ENGINE_CORE_ERROR("'{}' has an unknown file type.", name); return Fail(handle);
			}
		}

		void StartLoading(AssetHandle handle, Asset& asset)
		{
			asset.State = AssetState::Loading;
			const std::string& name = AssetManager::GetName(handle);
			if (name.empty())
			{
				ENGINE_CORE_ERROR("There is no asset with the number {}.", handle.Id.GetValue());
				return Fail(handle);
			}
			for (const BasicShape& shape : BasicShapeList)
			{
				if (shape.Name == name)
					return SetObject(
						handle, CreateRef<Mesh>(shape.Create(), std::string(name.substr(name.find('/') + 1))));
			}
			if (const std::string_view model = GetModelOf(name); !model.empty())
			{
				// The file brings all of its parts. If it is there, it does not have this one.
				const AssetHandle modelHandle = AssetManager::GetHandle(model);
				Asset& modelAsset = FindAsset(modelHandle);
				if (modelAsset.State == AssetState::Waiting)
					StartLoading(modelHandle, modelAsset);
				if (modelAsset.State == AssetState::Loading)
					return;
				ENGINE_CORE_ERROR("There is no '{}'.", name);
				return Fail(handle);
			}
			LoadFile(handle, asset, name);
		}

#ifndef ENGINE_DIST
		// Loads files again that somebody has saved with another program.
		void CheckFiles()
		{
			// Loading a file can add more assets, so collect the files first.
			std::vector<AssetHandle> changed;
			for (auto& [handle, asset] : s_Data->Assets)
			{
				if (asset.State != AssetState::Ready && asset.State != AssetState::Failed)
					continue;
				if (AssetManager::GetName(handle).empty() || !GetModelOf(AssetManager::GetName(handle)).empty())
					continue;
				std::error_code error;
				const auto time = std::filesystem::last_write_time(AssetManager::GetPath(handle), error);
				if (error || time == asset.FileTime)
					continue;
				// Somebody may still be writing it. Wait until the time stays the same.
				if (std::exchange(asset.NewFileTime, time) == time)
					changed.push_back(handle);
			}
			for (const AssetHandle handle : changed)
			{
				ENGINE_CORE_INFO("Loading '{}' again.", AssetManager::GetName(handle));
				LoadFile(handle, FindAsset(handle), AssetManager::GetName(handle));
			}
		}
#endif

		void CreateReplacements()
		{
			Image image(8, 8, 4);
			for (uint32_t y = 0; y < image.GetHeight(); y++)
			{
				for (uint32_t x = 0; x < image.GetWidth(); x++)
				{
					const bool isPink = (x + y) % 2 == 0;
					std::ranges::copy(
						std::array<uint8_t, 4>{ isPink ? uint8_t(255) : uint8_t(20), 0,
												isPink ? uint8_t(220) : uint8_t(20), 255 },
						image.GetPixel(x, y).begin());
				}
			}
			s_Data->MissingTexture = Device::Get().CreateTexture(image, true, "Missing image");
			s_Data->MissingMaterial = CreateRef<Material>(
				Material{ .Name = "Missing material", .BaseColor = Color::Hex(0xFF00DC), .IsUnlit = true });
			s_Data->MissingMesh = CreateRef<Mesh>(CreateBox(), "Missing mesh");
			s_Data->MissingMesh->Materials = { s_Data->MissingMaterial };
		}

		template <typename T>
		Ref<T> GetReplacement()
		{
			if constexpr (std::same_as<T, Mesh>)
				return s_Data->MissingMesh;
			else if constexpr (std::same_as<T, Material>)
				return s_Data->MissingMaterial;
			else if constexpr (std::same_as<T, Texture>)
				return s_Data->MissingTexture;
			else if constexpr (std::same_as<T, Font>)
				return Renderer::GetDefaultFont();
			else
				return nullptr;
		}

	}

	void AssetManager::Init()
	{
		ENGINE_CORE_ASSERT(!s_Data, "The asset manager is already running.");
		s_Data = CreateScope<AssetData>();
		for (const BasicShape& shape : BasicShapeList)
			GetHandle(shape.Name);
		CreateReplacements();
	}

	void AssetManager::Shutdown()
	{
		s_Data.reset();
	}

	void AssetManager::Update()
	{
		ENGINE_PROFILE_FUNCTION();
		constexpr float milliseconds = 3.0f;
		const Timer timer;
		while (RunNextStep(false) && timer.GetMilliseconds() < milliseconds)
		{
		}
#ifndef ENGINE_DIST
		if (s_Data->LastFileCheck.GetSeconds() > 0.5f)
		{
			CheckFiles();
			s_Data->LastFileCheck.Reset();
		}
#endif
	}

	AssetHandle AssetManager::GetHandle(std::string_view name)
	{
		if (name.empty())
			return {};
		std::string cleanName(name);
		std::ranges::replace(cleanName, '\\', '/');
		cleanName = std::filesystem::path(cleanName).lexically_normal().generic_string();
		const AssetHandle handle = AssetHandle::FromName(cleanName);
		GetNames().try_emplace(handle, std::move(cleanName));
		return handle;
	}

	const std::string& AssetManager::GetName(AssetHandle handle)
	{
		static const std::string s_Empty;
		const auto found = GetNames().find(handle);
		return found == GetNames().end() ? s_Empty : found->second;
	}

	AssetType AssetManager::GetType(std::string_view name)
	{
		name = RemoveDataSuffix(name);
		if (!GetModelOf(name).empty())
			return name.find(MeshFolder) != std::string_view::npos ? AssetType::Mesh : AssetType::Material;
		if (std::ranges::find(BasicShapeList, name, &BasicShape::Name) != BasicShapeList.end())
			return AssetType::Mesh;

		std::string extension = std::filesystem::path(name).extension().string();
		std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return std::tolower(c); });
		struct FileType
		{
				std::string_view Extension;
				AssetType Type;
		};
		static constexpr std::array types = {
			FileType{ ".png", AssetType::Texture },	 FileType{ ".jpg", AssetType::Texture },
			FileType{ ".jpeg", AssetType::Texture }, FileType{ ".tga", AssetType::Texture },
			FileType{ ".bmp", AssetType::Texture },	 FileType{ ".hdr", AssetType::Environment },
			FileType{ ".ttf", AssetType::Font },	 FileType{ ".otf", AssetType::Font },
			FileType{ ".glb", AssetType::Scene },	 FileType{ ".gltf", AssetType::Scene },
			FileType{ ".scene", AssetType::Scene },	 FileType{ MaterialFile::Extension, AssetType::Material },
			FileType{ ".wav", AssetType::Sound },	 FileType{ ".ogg", AssetType::Sound },
			FileType{ ".mp3", AssetType::Sound },	 FileType{ ".flac", AssetType::Sound },
		};
		const auto found = std::ranges::find(types, extension, &FileType::Extension);
		return found == types.end() ? AssetType::None : found->Type;
	}

	std::filesystem::path AssetManager::GetPath(AssetHandle handle)
	{
		return FileSystem::GetAssetPath(RemoveDataSuffix(GetName(handle)));
	}

	template <typename T>
	Ref<T> AssetManager::Get(AssetHandle handle)
	{
		if (!handle.IsValid())
			return nullptr;
		Asset& asset = FindAsset(handle);
		if (asset.State == AssetState::Waiting)
			StartLoading(handle, asset);
		if (asset.State == AssetState::Loading)
			return nullptr;
		if (const Ref<T>* object = std::get_if<Ref<T>>(&asset.Object))
			return *object;
		if (asset.State == AssetState::Ready && !std::exchange(asset.HasWrongType, true))
			ENGINE_CORE_ERROR("The asset '{}' has the wrong type for this use.", GetName(handle));
		return GetReplacement<T>();
	}

	template <typename T>
	Ref<T> AssetManager::Load(AssetHandle handle)
	{
		Ref<T> object = Get<T>(handle);
		while (!object && GetState(handle) == AssetState::Loading && RunNextStep(true))
			object = Get<T>(handle);
		return object;
	}

	template <typename T>
	AssetHandle AssetManager::Add(std::string_view name, Ref<T> object)
	{
		ENGINE_CORE_ASSERT(object);
		const AssetHandle handle = GetHandle(name);
		SetObject(handle, std::move(object));
		return handle;
	}

	AssetState AssetManager::GetState(AssetHandle handle)
	{
		const auto found = s_Data->Assets.find(handle);
		return found == s_Data->Assets.end() ? AssetState::Waiting : found->second.State;
	}

	uint32_t AssetManager::GetVersion(AssetHandle handle)
	{
		const auto found = s_Data->Assets.find(handle);
		return found == s_Data->Assets.end() ? 0 : found->second.Version;
	}

	bool AssetManager::IsLoading()
	{
		return s_Data->FileCount > 0;
	}

	void AssetManager::WaitForAll()
	{
		while (IsLoading())
			RunNextStep(true);
	}

	std::vector<std::string> AssetManager::FindAll(AssetType type)
	{
		std::vector<std::string> names;
		for (const auto& [handle, name] : GetNames())
		{
			// Files appear below, if they still exist.
			const bool isMadeByProgram = GetType(name) == AssetType::None && s_Data->Assets.contains(handle);
			const bool isPart = !GetModelOf(name).empty() && GetState(handle) == AssetState::Ready;
			const bool isShape = std::ranges::find(BasicShapeList, name, &BasicShape::Name) != BasicShapeList.end();
			if ((isPart || isShape) && GetType(name) == type)
				names.push_back(name);
			else if (isMadeByProgram)
			{
				const AssetObject& object = s_Data->Assets.at(handle).Object;
				if (object.index() == static_cast<size_t>(type))
					names.push_back(name);
			}
		}
		const std::filesystem::path& folder = FileSystem::GetAssetDirectory();
		std::error_code error;
		for (auto item = std::filesystem::recursive_directory_iterator(folder, error);
			 item != std::filesystem::recursive_directory_iterator(); item.increment(error))
		{
			if (error)
				break;
			if (GetType(item->path().filename().string()) == type && item->is_regular_file(error))
				names.push_back(item->path().lexically_relative(folder).generic_string());
		}
		std::ranges::sort(names);
		return names;
	}

	AssetHandle AssetManager::GetDataImage(AssetHandle image)
	{
		const std::string& name = GetName(image);
		return name.empty() || name.ends_with(DataSuffix) ? image : GetHandle(name + std::string(DataSuffix));
	}

	const MaterialFile* AssetManager::GetMaterialFile(AssetHandle handle)
	{
		(void)Get<Material>(handle);
		const auto found = s_Data->MaterialFiles.find(handle);
		return found == s_Data->MaterialFiles.end() ? nullptr : &found->second;
	}

	void AssetManager::SetMaterialFile(AssetHandle handle, const MaterialFile& file)
	{
		s_Data->MaterialFiles[handle] = file;
		ApplyMaterialFile(handle, file);
	}

	// The types that assets can have. The order must match AssetType, see FindAll.
	static_assert(std::variant_size_v<AssetObject> == static_cast<size_t>(AssetType::Sound) + 1);
	static_assert(std::same_as<std::variant_alternative_t<1, AssetObject>, Ref<Mesh>>);

#define ENGINE_ASSET_TYPE(T)                            \
	template Ref<T> AssetManager::Get<T>(AssetHandle);  \
	template Ref<T> AssetManager::Load<T>(AssetHandle); \
	template AssetHandle AssetManager::Add<T>(std::string_view, Ref<T>);

	ENGINE_ASSET_TYPE(Mesh)
	ENGINE_ASSET_TYPE(Material)
	ENGINE_ASSET_TYPE(Texture)
	ENGINE_ASSET_TYPE(Font)
	ENGINE_ASSET_TYPE(Environment)
	ENGINE_ASSET_TYPE(Scene)
	ENGINE_ASSET_TYPE(Sound)

#undef ENGINE_ASSET_TYPE

}

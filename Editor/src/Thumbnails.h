// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>
#include <Engine/Core/WorkerPool.h>

#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace Editor
{

	// Small pictures of images, materials and models. They appear one after the other, so a
	// folder with many files opens at once.
	class Thumbnails
	{
		public:
			static constexpr uint32_t Size = 128;

			Thumbnails();
			~Thumbnails();

			// Null while the picture is not ready, and for files that have none. When the asset
			// changes, the old picture stays until the new one is ready. The time is the one when the
			// file was written.
			[[nodiscard]] Engine::Ref<Engine::Texture> Get(const std::string& assetName, int64_t fileTime);
			// Creates pictures. Call it once per frame, while a frame is being drawn.
			void Update();
			[[nodiscard]] bool IsBusy() const { return !m_Waiting.empty() || m_LoadingCount > 0; }

		private:
			struct Item
			{
					Engine::Ref<Engine::Texture> Picture;
					int64_t Version = 0; // Of what the picture shows, or will show soon
			};

			struct LoadedImage
			{
					std::string Name;
					Engine::Image Pixels; // Empty if the file is damaged
			};

			void Refresh(const std::string& assetName);
			void LoadImage(const std::string& assetName);
			// False if the asset is still loading.
			bool DrawAsset(const std::string& assetName);

			std::unordered_map<std::string, Item> m_Items;
			std::deque<std::string> m_Waiting; // Materials and models to draw

			Engine::SceneRenderer m_Renderer;

			std::mutex m_Mutex;
			std::vector<LoadedImage> m_Loaded; // Other threads write to this.
			int m_LoadingCount = 0;
			Engine::WorkerPool m_Worker; // The last member, so it stops first.
	};

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Base.h"
#include "Engine/Core/Layer.h"

#include <vector>

namespace Engine
{

	// The layers of an application, from bottom to top. Updates go up and events come
	// down. Overlays always stay above normal layers, whenever they are added.
	class LayerStack
	{
		public:
			LayerStack() = default;
			~LayerStack();

			LayerStack(const LayerStack&) = delete;
			LayerStack& operator=(const LayerStack&) = delete;

			// The stack owns the layer and calls OnAttach.
			Layer& PushLayer(Scope<Layer> layer);
			Layer& PushOverlay(Scope<Layer> overlay);

			// Calls OnDetach and destroys the layer. Returns false if it is not in the stack.
			bool Pop(const Layer& layer);

			// Removes everything from top to bottom.
			void Clear();

			[[nodiscard]] size_t GetSize() const { return m_Layers.size(); }

			[[nodiscard]] auto begin() const { return m_Layers.begin(); }
			[[nodiscard]] auto end() const { return m_Layers.end(); }
			[[nodiscard]] auto rbegin() const { return m_Layers.rbegin(); }
			[[nodiscard]] auto rend() const { return m_Layers.rend(); }

		private:
			std::vector<Scope<Layer>> m_Layers;
			// An index, because an iterator becomes invalid when the vector grows.
			size_t m_LayerCount = 0;
	};

}

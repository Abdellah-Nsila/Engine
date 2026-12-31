// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Timestep.h"

#include <string>

namespace Engine
{

	class Event;

	// One part of an application, such as the game world or its menu. Override only the
	// functions you need.
	class Layer
	{
		public:
			explicit Layer(std::string name = "Layer");
			virtual ~Layer() = default;

			Layer(const Layer&) = delete;
			Layer& operator=(const Layer&) = delete;

			// Called once when the layer is added and once when it is removed. The window
			// and the graphics device exist in both. OnDetach also runs at shutdown.
			virtual void OnAttach() {}
			virtual void OnDetach() {}

			// Runs a fixed number of times per second, whatever the frame rate is.
			// Put physics and gameplay forces here.
			virtual void OnFixedUpdate(Timestep /*step*/) {}

			// Runs once per frame. Put camera movement and drawing here.
			virtual void OnUpdate(Timestep /*timestep*/) {}

			// Debug windows made with Dear ImGui go here.
			virtual void OnImGuiRender() {}

			virtual void OnEvent(Event& /*event*/) {}

			[[nodiscard]] const std::string& GetName() const { return m_DebugName; }

		private:
			std::string m_DebugName;
	};

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/LayerStack.h"

namespace Engine
{

	LayerStack::~LayerStack()
	{
		Clear();
	}

	Layer& LayerStack::PushLayer(Scope<Layer> layer)
	{
		Layer& result = *layer;
		m_Layers.insert(m_Layers.begin() + static_cast<std::ptrdiff_t>(m_LayerCount), std::move(layer));
		m_LayerCount++;
		result.OnAttach();
		return result;
	}

	Layer& LayerStack::PushOverlay(Scope<Layer> overlay)
	{
		Layer& result = *overlay;
		m_Layers.push_back(std::move(overlay));
		result.OnAttach();
		return result;
	}

	bool LayerStack::Pop(const Layer& layer)
	{
		auto it = std::ranges::find_if(m_Layers, [&](const Scope<Layer>& item) { return item.get() == &layer; });
		if (it == m_Layers.end())
			return false;

		// Take the layer out first, so OnDetach sees a stack without it.
		Scope<Layer> removed = std::move(*it);
		if (it - m_Layers.begin() < static_cast<std::ptrdiff_t>(m_LayerCount))
			m_LayerCount--;
		m_Layers.erase(it);

		removed->OnDetach();
		return true;
	}

	void LayerStack::Clear()
	{
		while (!m_Layers.empty())
			Pop(*m_Layers.back());
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/ImGui/ImGuiItems.h"

// This file is a part of the ImGui target, because ImGui calls the functions at the end.
#ifdef IMGUI_ENABLE_TEST_ENGINE

	#include <imgui_internal.h>

	#include <algorithm>
	#include <unordered_map>

namespace Engine
{

	static std::vector<ImGuiItem> s_Items;
	static std::unordered_map<ImGuiID, size_t> s_ItemsById;

	void ImGuiItems::SetRecording(bool isOn)
	{
		ImGui::GetCurrentContext()->TestEngineHookItems = isOn;
		Clear();
	}

	void ImGuiItems::Clear()
	{
		s_Items.clear();
		s_ItemsById.clear();
	}

	const std::vector<ImGuiItem>& ImGuiItems::Get()
	{
		return s_Items;
	}

}

void ImGuiTestEngineHook_ItemAdd(
	ImGuiContext* context, ImGuiID id, const ImRect& rectangle, const ImGuiLastItemData* /*data*/)
{
	const ImGuiWindow* window = context->CurrentWindow;
	if (id == 0 || !window)
		return;
	ImRect visible = rectangle;
	visible.ClipWith(window->ClipRect);
	Engine::s_ItemsById[id] = Engine::s_Items.size();
	Engine::s_Items.push_back({ window->Name, "", { visible.Min.x, visible.Min.y }, { visible.Max.x, visible.Max.y } });
}

void ImGuiTestEngineHook_ItemInfo(
	ImGuiContext* /*context*/, ImGuiID id, const char* label, ImGuiItemStatusFlags /*flags*/)
{
	const auto found = Engine::s_ItemsById.find(id);
	if (found != Engine::s_ItemsById.end() && label)
		Engine::s_Items[found->second].Label = label;
}

void ImGuiTestEngineHook_Log(ImGuiContext* /*context*/, const char* /*format*/, ...) {}

const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext* /*context*/, ImGuiID /*id*/)
{
	return nullptr;
}

#endif

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <imgui.h>

#include <string>
#include <string_view>

// Small parts that all panels share.
namespace Editor::Widgets
{

	// A square button without a frame. The name is its tooltip, and tests find it by the name.
	bool IconButton(const char* icon, const char* name, bool isActive = false, const char* shortcut = nullptr);
	// A button in the accent color, for the one thing that most people want to do.
	bool MainButton(const char* label, const ImVec2& size = { 0.0f, 0.0f });

	// Fills the width that is left, minus the space at the right.
	bool SearchField(const char* name, std::string& text, float spaceAtRight = 0.0f);
	// Finds text anywhere, and does not care about capital letters. Every word must appear.
	[[nodiscard]] bool MatchesSearch(std::string_view text, std::string_view search);

	// A list of names with values. In a narrow panel, the names are above the values.
	bool BeginFields(const char* name);
	// Call it before the widget with the value.
	void FieldName(std::string_view name, const char* tooltip = nullptr);
	void EndFields();

	// A short text in the middle of an empty panel that says what to do.
	void EmptyHint(const char* icon, const char* text);
	// Text that ends with "..." if there is not enough space. The tooltip then has all of it.
	void ShortText(std::string_view text, float width);
	// The same at any position, without a widget.
	void DrawShortText(ImDrawList& list, const ImVec2& position, float right, std::string_view text);
	void TextDim(const char* text);

	// A window in the middle that has to be answered. ImGui::OpenPopup with the same name shows it.
	//
	//   if (Widgets::BeginDialog("Delete?"))
	//   {
	//       ImGui::Text("Really?");
	//       if (Widgets::EndDialog("Delete") == Widgets::DialogResult::Yes) ...
	//   }
	enum class DialogResult : uint8_t
	{
		None, // Still open
		Yes,
		No, // Only if this button has a name
		Cancel
	};
	bool BeginDialog(const char* name);
	// Text input for a dialog. It has the focus from the start, so people can type at once.
	void NameField(const char* label, std::string& text);
	// The buttons. Enter means yes, and Escape means cancel.
	DialogResult EndDialog(const char* yes, bool canPressYes = true, const char* no = nullptr, bool canCancel = true);

	// "FieldOfView" becomes "Field of view", and "IsActive" becomes "Active".
	[[nodiscard]] std::string ToReadable(std::string_view name);
	// The part of the name of an asset that people look at: "mygame/Car.glb/meshes/Wheel" is "Wheel".
	[[nodiscard]] std::string GetShortName(std::string_view assetName);

	// ImGui::BeginCombo, but tests can find it too. End it with ImGui::EndCombo.
	bool BeginChoice(const char* label, const std::string& text);

	// False for names that would cause trouble, such as "../a" or "a/b".
	[[nodiscard]] bool IsGoodFileName(std::string_view name);

	[[nodiscard]] const char* GetIcon(Engine::AssetType type);
	[[nodiscard]] const char* GetComponentIcon(std::string_view name);
	// The icon of its most important component
	[[nodiscard]] const char* GetIcon(Engine::Entity entity);

	// Dragging things from one panel to another. An asset is its handle, and entities are the
	// ones that are selected.
	void DragAsset(const std::string& name);
	// The asset that was dropped on the last widget, or an empty handle. Other types of assets
	// are refused, except if the type is None. The preview is true while the mouse is still down.
	Engine::AssetHandle AcceptAsset(Engine::AssetType type, bool* isPreview = nullptr);
	void DragEntities(std::string_view name);
	bool AcceptEntities();

}

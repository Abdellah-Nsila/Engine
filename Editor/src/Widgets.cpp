// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Widgets.h"
#include "Icons.h"
#include "Theme.h"

#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <utility>

using namespace Engine;

namespace Editor::Widgets
{

	namespace
	{

		constexpr const char* AssetPayload = "Asset";
		constexpr const char* EntityPayload = "Entities";

		// True while the names of the fields are above their values
		bool s_IsStacked = false;

		char ToLower(char letter)
		{
			return static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
		}

		bool IsUpper(char letter)
		{
			return std::isupper(static_cast<unsigned char>(letter)) != 0;
		}

		bool IsDigit(char letter)
		{
			return letter >= '0' && letter <= '9';
		}

	}

	bool IconButton(const char* icon, const char* name, bool isActive, const char* shortcut)
	{
		const ThemeColors& colors = Theme::GetColors();
		const float size = ImGui::GetFrameHeight();
		ImGui::PushStyleColor(ImGuiCol_Button, isActive ? colors.Selection : ImVec4());
		ImGui::PushStyleColor(ImGuiCol_Text, isActive ? colors.ActiveIcon : colors.Text);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, ImGui::GetStyle().FramePadding.y));
		const bool isPressed = ImGui::Button((std::string(icon) + "###" + name).c_str(), { size, size });
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("%s%s%s%s", name, shortcut ? " (" : "", shortcut ? shortcut : "", shortcut ? ")" : "");
		return isPressed;
	}

	bool MainButton(const char* label, const ImVec2& size)
	{
		const ThemeColors& colors = Theme::GetColors();
		const auto fade = [&](float alpha) { return ImVec4(colors.Accent.x, colors.Accent.y, colors.Accent.z, alpha); };
		ImGui::PushStyleColor(ImGuiCol_Button, colors.Accent);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, fade(0.85f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, fade(0.7f));
		ImGui::PushStyleColor(ImGuiCol_Text, colors.AccentText);
		const bool isPressed = ImGui::Button(label, size);
		ImGui::PopStyleColor(4);
		return isPressed;
	}

	bool SearchField(const char* name, std::string& text, float spaceAtRight)
	{
		ImGui::PushID(name);
		const float height = ImGui::GetFrameHeight();
		const float width = std::max(ImGui::GetContentRegionAvail().x - spaceAtRight, height * 2.0f);
		const ImVec2 start = ImGui::GetCursorScreenPos();
		const ImVec2 padding = ImGui::GetStyle().FramePadding;

		// The icon is inside of the field, in front of the text.
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(height, padding.y));
		ImGui::SetNextItemWidth(width);
		ImGui::SetNextItemAllowOverlap();
		bool hasChanged = ImGui::InputTextWithHint("###Search", name, &text);
		if (ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Escape))
			text.clear();
		ImGui::PopStyleVar();
		ImGui::GetWindowDrawList()->AddText(
			{ start.x + padding.x * 0.7f, start.y + padding.y }, ImGui::GetColorU32(ImGuiCol_TextDisabled),
			Icon::Search);
		if (!text.empty())
		{
			ImGui::SameLine(0.0f, 0.0f);
			ImGui::SetCursorScreenPos({ start.x + width - height, start.y });
			if (IconButton(Icon::Close, "Clear the search"))
			{
				text.clear();
				hasChanged = true;
			}
		}
		ImGui::PopID();
		return hasChanged;
	}

	bool MatchesSearch(std::string_view text, std::string_view search)
	{
		while (!search.empty())
		{
			const size_t end = std::min(search.find(' '), search.size());
			const std::string_view word = search.substr(0, end);
			search.remove_prefix(std::min(end + 1, search.size()));
			const auto isSame = [](char a, char b) { return ToLower(a) == ToLower(b); };
			if (!word.empty() && std::ranges::search(text, word, isSame).empty())
				return false;
		}
		return true;
	}

	bool BeginFields(const char* name)
	{
		s_IsStacked = ImGui::GetContentRegionAvail().x < Theme::Scaled(210.0f);
		if (s_IsStacked)
		{
			ImGui::PushID(name);
			return true;
		}
		if (!ImGui::BeginTable(name, 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings))
			return false;
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_None, 0.36f);
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_None, 0.64f);
		return true;
	}

	void FieldName(std::string_view name, const char* tooltip)
	{
		if (!s_IsStacked)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
		}
		ShortText(name, ImGui::GetContentRegionAvail().x);
		if (tooltip)
			ImGui::SetItemTooltip("%s", tooltip);
		if (!s_IsStacked)
			ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-FLT_MIN);
	}

	void EndFields()
	{
		if (s_IsStacked)
			ImGui::PopID();
		else
			ImGui::EndTable();
	}

	void EmptyHint(const char* icon, const char* text)
	{
		const ImVec2 space = ImGui::GetContentRegionAvail();
		const float width = std::min(space.x, Theme::Scaled(260.0f));
		const ImVec2 textSize = ImGui::CalcTextSize(text, nullptr, false, width);
		const ImVec2 start = ImGui::GetCursorPos();
		const float iconSize = Theme::Scaled(FontSize::Icon);
		const float height = iconSize * 1.4f + textSize.y;
		const float top = start.y + std::max((space.y - height) * 0.4f, 0.0f);

		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::PushFont(nullptr, FontSize::Icon);
		ImGui::SetCursorPos({ start.x + (space.x - ImGui::CalcTextSize(icon).x) * 0.5f, top });
		ImGui::TextUnformatted(icon);
		ImGui::PopFont();
		ImGui::SetCursorPos({ start.x + (space.x - textSize.x) * 0.5f, top + iconSize * 1.4f });
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
		ImGui::TextUnformatted(text);
		ImGui::PopTextWrapPos();
		ImGui::PopStyleColor();
	}

	void DrawShortText(ImDrawList& list, const ImVec2& position, float right, std::string_view text)
	{
		const char* end = text.data() + text.size();
		const ImVec2 size = ImGui::CalcTextSize(text.data(), end, false);
		ImGui::RenderTextEllipsis(&list, position, { right, position.y + size.y }, right, text.data(), end, &size);
	}

	void ShortText(std::string_view text, float width)
	{
		const char* end = text.data() + text.size();
		const ImVec2 size = ImGui::CalcTextSize(text.data(), end, false);
		if (size.x <= width)
		{
			ImGui::TextUnformatted(text.data(), end);
			return;
		}
		// Text inside of a table cell or next to other widgets is already moved down.
		const float offset = ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset;
		const ImVec2 start = ImGui::GetCursorScreenPos();
		DrawShortText(
			*ImGui::GetWindowDrawList(), { start.x, start.y + offset }, start.x + std::max(width, 1.0f), text);
		ImGui::Dummy({ std::max(width, 1.0f), size.y + offset });
		ImGui::SetItemTooltip("%.*s", static_cast<int>(text.size()), text.data());
	}

	void TextDim(const char* text)
	{
		ImGui::TextColored(Theme::GetColors().TextDim, "%s", text);
	}

	bool BeginChoice(const char* label, const std::string& text)
	{
		const bool isOpen = ImGui::BeginCombo(label, text.c_str());
		ImGuiContext& g = *ImGui::GetCurrentContext();
		if (!isOpen)
			IMGUI_TEST_ENGINE_ITEM_INFO(g.LastItemData.ID, label, g.LastItemData.StatusFlags);
		return isOpen;
	}

	bool BeginDialog(const char* name)
	{
		const ImGuiViewport& viewport = *ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport.GetCenter(), ImGuiCond_Always, { 0.5f, 0.5f });
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Theme::Scaled(16.0f), Theme::Scaled(14.0f)));
		const bool isOpen = ImGui::BeginPopupModal(
			name, nullptr,
			ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
		ImGui::PopStyleVar();
		return isOpen;
	}

	void NameField(const char* label, std::string& text)
	{
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(Theme::Scaled(300.0f));
		ImGui::InputText(label, &text, ImGuiInputTextFlags_AutoSelectAll);
		// Enter normally ends the dialog. If the name does not work, people want to type another one.
		if (ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Enter, false))
			ImGui::SetKeyboardFocusHere(-1);
	}

	DialogResult EndDialog(const char* yes, bool canPressYes, const char* no, bool canCancel)
	{
		DialogResult result = DialogResult::None;
		ImGui::Spacing();
		ImGui::Spacing();
		// The buttons are at the right side, and the main one is the last.
		const float width = Theme::Scaled(96.0f);
		const float spacing = ImGui::GetStyle().ItemSpacing.x;
		const float count = 1.0f + (no ? 1.0f : 0.0f) + (canCancel ? 1.0f : 0.0f);
		const float space = ImGui::GetContentRegionAvail().x - width * count - spacing * (count - 1.0f);
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(space, 0.0f));
		if (canCancel)
		{
			if (ImGui::Button("Cancel", { width, 0.0f }) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
				result = DialogResult::Cancel;
			ImGui::SameLine();
		}
		if (no)
		{
			if (ImGui::Button(no, { width, 0.0f }))
				result = DialogResult::No;
			ImGui::SameLine();
		}
		ImGui::BeginDisabled(!canPressYes);
		const bool isEntered = canPressYes && !ImGui::IsWindowAppearing() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
		if (MainButton(yes, { width, 0.0f }) || isEntered)
			result = DialogResult::Yes;
		ImGui::EndDisabled();
		if (result != DialogResult::None)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return result;
	}

	std::string ToReadable(std::string_view name)
	{
		if (name.size() > 2 && name.starts_with("Is") && IsUpper(name[2]))
			name.remove_prefix(2);
		std::string result;
		for (size_t i = 0; i < name.size(); i++)
		{
			// "UVScale" has two words. The last capital letter in a row belongs to the next word.
			const bool isBeforeSmall = i + 1 < name.size() && !IsUpper(name[i + 1]);
			const bool isWord = i > 0 && IsUpper(name[i]) && (!IsUpper(name[i - 1]) || isBeforeSmall);
			// "Collider2D" has the words "Collider" and "2D".
			const bool isAfterDigit = i > 0 && IsDigit(name[i - 1]);
			const bool isNewWord = !isAfterDigit && (isWord || (i > 0 && IsDigit(name[i])));
			const bool isAbbreviation = i + 1 < name.size() && IsUpper(name[i]) && IsUpper(name[i + 1]);
			if (isNewWord)
				result += ' ';
			result += isNewWord && !isAbbreviation ? ToLower(name[i]) : name[i];
		}
		return result;
	}

	std::string GetShortName(std::string_view assetName)
	{
		return std::string(assetName.substr(assetName.rfind('/') + 1));
	}

	bool IsGoodFileName(std::string_view name)
	{
		constexpr std::string_view others = " _-.()";
		const auto isGood = [&](char letter)
		{
			const auto code = static_cast<unsigned char>(letter);
			return std::isalnum(code) || code > 127 || others.find(letter) != std::string_view::npos;
		};
		return !name.empty() && name.front() != '.' && name.front() != ' ' && name.back() != ' ' &&
			   std::ranges::all_of(name, isGood);
	}

	const char* GetIcon(AssetType type)
	{
		switch (type)
		{
			case AssetType::Mesh: return Icon::Box;
			case AssetType::Material: return Icon::Material;
			case AssetType::Texture: return Icon::Image;
			case AssetType::Font: return Icon::Font;
			case AssetType::Environment: return Icon::Sky;
			case AssetType::Scene: return Icon::Scene;
			case AssetType::Sound: return Icon::Audio;
			case AssetType::None: break;
		}
		return Icon::File;
	}

	const char* GetComponentIcon(std::string_view name)
	{
		static constexpr std::array<std::pair<std::string_view, const char*>, 14> icons = { {
			{ "Transform", Icon::Move },
			{ "Camera", Icon::Camera },
			{ "Mesh", Icon::Box },
			{ "SunLight", Icon::Sun },
			{ "PointLight", Icon::PointLight },
			{ "SpotLight", Icon::SpotLight },
			{ "Sprite", Icon::Image },
			{ "Text", Icon::Text },
			{ "RigidBody", Icon::Physics },
			{ "Collider", Icon::Physics },
			{ "RigidBody2D", Icon::Physics },
			{ "Collider2D", Icon::Physics },
			{ "SoundSource", Icon::Audio },
			{ "ParticleEmitter", Icon::Particles },
		} };
		const auto found = std::ranges::find(icons, name, [](const auto& icon) { return icon.first; });
		return found == icons.end() ? Icon::Component : found->second;
	}

	const char* GetIcon(Entity entity)
	{
		if (entity.Has<CameraComponent>())
			return Icon::Camera;
		if (entity.Has<SunLightComponent>())
			return Icon::Sun;
		if (entity.Has<PointLightComponent>())
			return Icon::PointLight;
		if (entity.Has<SpotLightComponent>())
			return Icon::SpotLight;
		if (entity.Has<MeshComponent>())
			return Icon::Box;
		if (entity.Has<TextComponent>())
			return Icon::Text;
		if (entity.Has<SpriteComponent>())
			return Icon::Image;
		if (entity.Has<ParticleEmitterComponent>())
			return Icon::Particles;
		if (entity.Has<SoundSourceComponent>())
			return Icon::Audio;
		if (entity.Has<ColliderComponent>() || entity.Has<Collider2DComponent>())
			return Icon::Physics;
		return entity.GetChildren().IsEmpty() ? Icon::Component : Icon::Folder;
	}

	void DragAsset(const std::string& name)
	{
		if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
			return;
		const AssetHandle handle = AssetManager::GetHandle(name);
		ImGui::SetDragDropPayload(AssetPayload, &handle, sizeof(handle));
		ImGui::Text("%s %s", GetIcon(AssetManager::GetType(name)), GetShortName(name).c_str());
		ImGui::EndDragDropSource();
	}

	AssetHandle AcceptAsset(AssetType type, bool* isPreview)
	{
		AssetHandle result;
		if (!ImGui::BeginDragDropTarget())
			return result;
		// Look at it first. Only assets that fit may light up the target.
		const ImGuiPayload* payload = ImGui::GetDragDropPayload();
		if (payload && payload->IsDataType(AssetPayload))
		{
			AssetHandle handle;
			std::memcpy(&handle, payload->Data, sizeof(handle));
			const bool fits = type == AssetType::None || AssetManager::GetType(AssetManager::GetName(handle)) == type;
			const ImGuiDragDropFlags flags = isPreview ? ImGuiDragDropFlags_AcceptBeforeDelivery : 0;
			if (fits && ImGui::AcceptDragDropPayload(AssetPayload, flags))
			{
				result = handle;
				if (isPreview)
					*isPreview = !payload->IsDelivery();
			}
		}
		ImGui::EndDragDropTarget();
		return result;
	}

	void DragEntities(std::string_view name)
	{
		if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
			return;
		ImGui::SetDragDropPayload(EntityPayload, nullptr, 0);
		ImGui::TextUnformatted(name.data(), name.data() + name.size());
		ImGui::EndDragDropSource();
	}

	bool AcceptEntities()
	{
		if (!ImGui::BeginDragDropTarget())
			return false;
		const bool isDropped = ImGui::AcceptDragDropPayload(EntityPayload) != nullptr;
		ImGui::EndDragDropTarget();
		return isDropped;
	}

}

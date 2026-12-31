// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "FieldEditor.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <glm/glm.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

using namespace Engine;

namespace Editor
{

	namespace
	{

		constexpr glm::vec3 AxisX = { 1.0f, 0.0f, 0.0f };
		constexpr glm::vec3 AxisY = { 0.0f, 1.0f, 0.0f };
		constexpr glm::vec3 AxisZ = { 0.0f, 0.0f, 1.0f };

		// First around Y, then X, then Z, so the first two angles are where something looks.
		glm::quat ToRotation(const glm::vec3& degrees)
		{
			const glm::vec3 angles = glm::radians(degrees);
			return glm::angleAxis(angles.y, AxisY) * glm::angleAxis(angles.x, AxisX) * glm::angleAxis(angles.z, AxisZ);
		}

		glm::vec3 ToDegrees(const glm::quat& rotation)
		{
			glm::vec3 angles;
			glm::extractEulerAngleYXZ(glm::mat4_cast(rotation), angles.y, angles.x, angles.z);
			return glm::degrees(angles) + 0.0f; // Adding zero turns -0 into 0.
		}

		// As many digits as the number needs: 2, 0.5, 0.125. Small numbers get more of them.
		const char* GetNumberFormat(float value)
		{
			static constexpr std::array formats = { "%.0f", "%.1f", "%.2f", "%.3f", "%.4f", "%.5f" };
			const float size = std::abs(value);
			const size_t most = size > 0.0f && size < 0.01f ? 5 : 3;
			float scale = 1.0f;
			for (size_t digits = 0; digits < most; digits++, scale *= 10.0f)
			{
				if (std::abs(size * scale - std::round(size * scale)) < scale * std::max(0.00005f, size * 1.0e-6f))
					return formats[digits];
			}
			return formats[most];
		}

		std::string GetDegreeFormat(float value)
		{
			return std::string(GetNumberFormat(value)) + "°";
		}

	}

	std::string FieldEditor::TakeChange()
	{
		return std::exchange(m_Change, {});
	}

	const char* FieldEditor::BeginField(std::string_view name)
	{
		// Values in a list have no name, only a number.
		if (m_ListIndex >= 0)
			m_Name = std::to_string(++m_ListIndex);
		else
			m_Name = Widgets::ToReadable(name);
		Widgets::FieldName(m_Name);
		m_Label = "##" + (m_ListIndex >= 0 ? m_ListName + " " + m_Name : m_Name);
		return m_Label.c_str();
	}

	void FieldEditor::EndField(bool hasChanged)
	{
		if (hasChanged)
			m_Change = m_ListIndex >= 0 ? m_ListName : m_Name;
	}

	// ---- Simple values ------------------------------------------------------------------------

	void FieldEditor::OnBool(std::string_view name, bool& value)
	{
		const char* label = BeginField(name);
		EndField(ImGui::Checkbox(label, &value));
	}

	void FieldEditor::OnInt(std::string_view name, int& value, const FieldOptions& options)
	{
		constexpr float limit = 2.0e9f;
		const int min = static_cast<int>(std::clamp(options.Min, -limit, limit));
		const int max = static_cast<int>(std::clamp(options.Max, -limit, limit));
		const char* label = BeginField(name);
		EndField(ImGui::DragInt(label, &value, 0.1f, min, max, "%d", ImGuiSliderFlags_AlwaysClamp));
	}

	void FieldEditor::OnText(std::string_view name, std::string& value)
	{
		const char* label = BeginField(name);
		// Enter ends the input, and Ctrl+Enter starts a new line.
		const auto lines = static_cast<float>(std::min<std::ptrdiff_t>(std::ranges::count(value, '\n') + 1, 8));
		const float height = lines * ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.y * 2.0f;
		EndField(
			ImGui::InputTextMultiline(
				label, &value, { -FLT_MIN, height },
				ImGuiInputTextFlags_CtrlEnterForNewLine | ImGuiInputTextFlags_NoHorizontalScroll));
	}

	void FieldEditor::OnChoice(std::string_view name, int& value, std::span<const std::string_view> names)
	{
		const char* label = BeginField(name);
		const auto getName = [&](size_t index)
		{ return index < names.size() ? Widgets::ToReadable(names[index]) : std::string("?"); };
		bool hasChanged = false;
		if (Widgets::BeginChoice(label, getName(static_cast<size_t>(value))))
		{
			for (size_t i = 0; i < names.size(); i++)
			{
				const bool isSelected = static_cast<size_t>(value) == i;
				if (ImGui::Selectable(getName(i).c_str(), isSelected) && !isSelected)
				{
					value = static_cast<int>(i);
					hasChanged = true;
				}
				if (isSelected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		EndField(hasChanged);
	}

	// ---- Numbers and colors -------------------------------------------------------------------

	void FieldEditor::OnFloats(std::string_view name, std::span<float> values, const FieldOptions& options)
	{
		const char* label = BeginField(name);
		EndField(options.IsColor ? DrawColor(label, values, options.IsBright) : DrawNumbers(label, values, options));
	}

	bool FieldEditor::DrawNumbers(const char* label, std::span<float> values, const FieldOptions& options)
	{
		static constexpr std::array<ImU32, 4> colors = { IM_COL32(226, 86, 76, 255), IM_COL32(106, 178, 74, 255),
														 IM_COL32(72, 134, 226, 255), IM_COL32(160, 160, 160, 255) };
		bool hasChanged = false;
		const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
		const auto count = static_cast<float>(values.size());
		const float width = std::max((ImGui::GetContentRegionAvail().x - spacing * (count - 1.0f)) / count, 1.0f);
		// A narrow field has no space for the usual border around the number.
		const float padding = std::min(ImGui::GetStyle().FramePadding.x, width * 0.08f);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(padding, ImGui::GetStyle().FramePadding.y));
		ImGui::BeginGroup();
		ImGui::PushID(label);
		for (size_t i = 0; i < values.size(); i++)
		{
			float value = options.IsAngle ? glm::degrees(values[i]) : values[i];
			const float min = options.IsAngle ? std::max(glm::degrees(options.Min), -1.0e6f) : options.Min;
			const float max = options.IsAngle ? std::min(glm::degrees(options.Max), 1.0e6f) : options.Max;
			const float step = options.IsAngle ? 0.5f : options.Step;
			const std::string format = options.IsAngle ? GetDegreeFormat(value) : GetNumberFormat(value);
			if (i > 0)
				ImGui::SameLine(0.0f, spacing);
			ImGui::SetNextItemWidth(width);
			if (values.size() > 1)
				ImGui::SetNextItemColorMarker(colors[i]);
			static constexpr std::array names = { " X", " Y", " Z", " W" };
			const std::string id = values.size() == 1 ? label : std::string(label) + names[i];
			if (ImGui::DragFloat(
					id.c_str(), &value, step, min, max, format.c_str(),
					ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoRoundToFormat))
			{
				values[i] = options.IsAngle ? glm::radians(value) : value;
				hasChanged = true;
			}
		}
		ImGui::PopID();
		ImGui::EndGroup();
		ImGui::PopStyleVar();
		return hasChanged;
	}

	bool FieldEditor::DrawColor(const char* label, std::span<float> values, bool isBright)
	{
		// Colors are linear inside of the engine, but people know the values of the screen.
		glm::vec4 color = { values[0], values[1], values[2], values.size() > 3 ? values[3] : 1.0f };
		float strength = 1.0f;
		if (isBright)
		{
			strength = std::max({ color.x, color.y, color.z, 1.0f });
			color = { glm::vec3(color) / strength, color.w };
		}
		glm::vec4 shown = { Color::LinearToSrgb(glm::vec3(color)), color.w };
		const ImGuiColorEditFlags flags =
			ImGuiColorEditFlags_AlphaPreviewHalf | ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_PickerHueWheel;
		const float strengthWidth = Theme::Scaled(64.0f);
		if (isBright)
			ImGui::SetNextItemWidth(
				ImGui::GetContentRegionAvail().x - strengthWidth - ImGui::GetStyle().ItemInnerSpacing.x);
		bool hasChanged = values.size() > 3 ? ImGui::ColorEdit4(label, &shown.x, flags)
											: ImGui::ColorEdit3(label, &shown.x, flags | ImGuiColorEditFlags_NoAlpha);
		if (hasChanged)
			color = { Color::SrgbToLinear(glm::vec3(shown)), shown.w };
		if (isBright)
		{
			ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
			ImGui::SetNextItemWidth(strengthWidth);
			const std::string format = std::string("× ") + GetNumberFormat(strength);
			hasChanged |= ImGui::DragFloat(
				(std::string(label) + " strength").c_str(), &strength, 0.05f, 1.0f, 1000.0f, format.c_str(),
				ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoRoundToFormat);
			ImGui::SetItemTooltip("How bright it is");
		}
		if (!hasChanged)
			return false;
		for (size_t i = 0; i < 3; i++)
			values[i] = color[static_cast<int>(i)] * strength;
		if (values.size() > 3)
			values[3] = color.w;
		return true;
	}

	void FieldEditor::OnRotation(std::string_view name, glm::quat& value)
	{
		const char* label = BeginField(name);
		Angles& angles = m_Angles[ImGui::GetID(label)];
		if (angles.Rotation != value)
			angles = { value, ToDegrees(value) };
		// The angles are already in degrees, so they are shown like normal numbers.
		const bool hasChanged = DrawNumbers(label, { &angles.Degrees.x, 3 }, { .Step = 0.5f });
		if (hasChanged)
		{
			value = ToRotation(angles.Degrees);
			angles.Rotation = value;
		}
		EndField(hasChanged);
	}

	// ---- Things to choose ---------------------------------------------------------------------

	std::optional<uint64_t> FieldEditor::DrawPicker(
		const char* label, const char* icon, const std::string& text, bool isEmpty,
		const std::function<void(std::vector<Choice>&)>& findChoices)
	{
		std::optional<uint64_t> result;
		ImGui::PushID(label);
		const float clearWidth = isEmpty ? 0.0f : ImGui::GetFrameHeight();
		const ImVec2 size = { std::max(ImGui::GetContentRegionAvail().x - clearWidth, 1.0f), ImGui::GetFrameHeight() };
		const ImVec2 start = ImGui::GetCursorScreenPos();
		const bool isPressed = ImGui::Button(label, size);
		if (!isEmpty && ImGui::CalcTextSize(text.c_str()).x + ImGui::GetFrameHeight() * 1.4f > size.x)
			ImGui::SetItemTooltip("%s", text.c_str());

		// The text is at the left side and ends with dots if it is too long.
		const float padding = ImGui::GetStyle().FramePadding.y;
		const std::string line = std::string(icon) + "  " + text;
		const ImVec2 textSize = ImGui::CalcTextSize(line.c_str());
		const ImVec2 min = { start.x + padding * 1.5f, start.y + padding };
		const ImVec2 max = { start.x + size.x - padding, min.y + textSize.y };
		ImGui::PushStyleColor(ImGuiCol_Text, isEmpty ? Theme::GetColors().TextDim : Theme::GetColors().Text);
		ImGui::RenderTextEllipsis(
			ImGui::GetWindowDrawList(), min, max, max.x, line.c_str(), line.c_str() + line.size(), &textSize);
		ImGui::PopStyleColor();

		if (isPressed)
		{
			m_Search.clear();
			m_Choices.clear();
			findChoices(m_Choices);
			ImGui::OpenPopup("Picker");
		}
		ImGui::SetNextWindowPos({ start.x, start.y + size.y + Theme::Scaled(2.0f) }, ImGuiCond_Appearing);
		ImGui::SetNextWindowSize({ std::max(size.x, Theme::Scaled(260.0f)), Theme::Scaled(300.0f) });
		if (ImGui::BeginPopup("Picker", ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove))
		{
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			Widgets::SearchField("Search", m_Search);
			ImGui::BeginChild("Choices");
			int shown = 0;
			for (const Choice& choice : m_Choices)
			{
				if (!Widgets::MatchesSearch(choice.Name, m_Search))
					continue;
				const std::string item = std::format("{}  {}##{}", choice.Icon, choice.Name, choice.Id);
				// Enter takes the first one.
				const bool isTaken = shown == 0 && ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !m_Search.empty();
				if (ImGui::Selectable(item.c_str()) || isTaken)
				{
					result = choice.Id;
					ImGui::CloseCurrentPopup();
				}
				shown++;
			}
			if (shown == 0)
				Widgets::TextDim("Nothing found");
			ImGui::EndChild();
			ImGui::EndPopup();
		}
		if (!isEmpty)
		{
			ImGui::SetCursorScreenPos({ start.x + size.x, start.y });
			if (Widgets::IconButton(Icon::Close, "Clear"))
				result = 0;
		}
		ImGui::PopID();
		return result;
	}

	void FieldEditor::OnEntity(std::string_view name, UUID& entity)
	{
		if (!m_Scene)
			return;
		const char* label = BeginField(name);
		const Entity current = entity.IsValid() ? m_Scene->FindEntity(entity) : Entity();
		const char* icon = current ? Widgets::GetIcon(current) : Icon::Component;
		const std::string text = current ? current.GetName() : entity.IsValid() ? "Missing" : "None";
		const std::optional<uint64_t> choice = DrawPicker(
			label, icon, text, !entity.IsValid(),
			[&](std::vector<Choice>& choices)
			{
				m_Scene->Each<TransformComponent>(
					[&](Entity other, TransformComponent&)
					{ choices.push_back({ other.GetName(), Widgets::GetIcon(other), other.GetId().GetValue() }); });
				std::ranges::sort(choices, {}, &Choice::Name);
			});
		if (choice)
			entity = UUID(*choice);
		EndField(choice.has_value());
	}

	void FieldEditor::OnAsset(std::string_view name, AssetHandle& value, AssetType type)
	{
		const char* label = BeginField(name);
		const std::string& assetName = AssetManager::GetName(value);
		const std::string text = !value.IsValid() ? "None" : assetName.empty() ? "Missing" : assetName;
		ImGui::BeginGroup();
		const std::optional<uint64_t> choice = DrawPicker(
			label, Widgets::GetIcon(type), value.IsValid() ? Widgets::GetShortName(text) : text, !value.IsValid(),
			[&](std::vector<Choice>& choices)
			{
				for (const std::string& asset : AssetManager::FindAll(type))
					choices.push_back({ asset, Widgets::GetIcon(type), AssetManager::GetHandle(asset).Id.GetValue() });
			});
		ImGui::EndGroup();
		const AssetHandle dropped = Widgets::AcceptAsset(type);
		if (choice)
			value = AssetHandle(UUID(*choice));
		if (dropped.IsValid())
			value = dropped;
		EndField(choice.has_value() || dropped.IsValid());
	}

	// ---- Lists --------------------------------------------------------------------------------

	size_t FieldEditor::OnListBegin(std::string_view name, size_t count)
	{
		const char* label = BeginField(name);
		ImGui::PushID(label);
		ImGui::AlignTextToFramePadding();
		Widgets::TextDim(count == 1 ? "1 item" : std::format("{} items", count).c_str());
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		const size_t oldCount = count;
		if (Widgets::IconButton(Icon::Add, "Add an item"))
			count++;
		ImGui::SameLine(0.0f, 0.0f);
		ImGui::BeginDisabled(count == 0);
		if (Widgets::IconButton(Icon::Remove, "Remove the last item") && count > 0)
			count--;
		ImGui::EndDisabled();
		EndField(count != oldCount);
		m_ListName = m_Name;
		m_ListIndex = 0;
		return count;
	}

	void FieldEditor::OnListEnd()
	{
		ImGui::PopID();
		m_ListIndex = -1;
		m_ListName.clear();
	}

}

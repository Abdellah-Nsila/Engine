// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <Engine.h>

#include <imgui.h>

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Editor
{

	// Shows the values of a component as widgets, and changes them. Every component describes its
	// values itself, so those of a game appear without any code for the editor.
	//
	//   Widgets::BeginFields("Fields");
	//   component.VisitFields(fields);
	//   Widgets::EndFields();
	//   if (!fields.TakeChange().empty()) ...
	class FieldEditor final : public Engine::FieldVisitor
	{
		public:
			FieldEditor() : FieldVisitor(UnusedValues::Hidden) {}

			// Entities are chosen from this scene. Null hides fields that refer to entities.
			void SetScene(Engine::Scene* scene) { m_Scene = scene; }
			// The readable name of a value that has changed since the last call, or an empty text.
			[[nodiscard]] std::string TakeChange();
			// Angles are remembered while they are visible. Call it when something else is shown.
			void ForgetAngles() { m_Angles.clear(); }

		private:
			void OnBool(std::string_view name, bool& value) override;
			void OnInt(std::string_view name, int& value, const Engine::FieldOptions& options) override;
			void OnFloats(std::string_view name, std::span<float> values, const Engine::FieldOptions& options) override;
			void OnRotation(std::string_view name, glm::quat& value) override;
			void OnText(std::string_view name, std::string& value) override;
			void OnChoice(std::string_view name, int& value, std::span<const std::string_view> names) override;
			void OnEntity(std::string_view name, Engine::UUID& entity) override;
			void OnAsset(std::string_view name, Engine::AssetHandle& value, Engine::AssetType type) override;
			size_t OnListBegin(std::string_view name, size_t count) override;
			void OnListEnd() override;

			// Draws the name and returns the label for the widget.
			const char* BeginField(std::string_view name);
			void EndField(bool hasChanged);
			bool DrawColor(const char* label, std::span<float> values, bool isBright);
			bool DrawNumbers(const char* label, std::span<float> values, const Engine::FieldOptions& options);

			struct Choice
			{
					std::string Name;
					const char* Icon;
					uint64_t Id;
			};
			// A button that opens a list with a search field. Returns the id of the new choice.
			std::optional<uint64_t> DrawPicker(
				const char* label, const char* icon, const std::string& text, bool isEmpty,
				const std::function<void(std::vector<Choice>&)>& findChoices);

			struct Angles
			{
					glm::quat Rotation;
					glm::vec3 Degrees;
			};

			Engine::Scene* m_Scene = nullptr;
			std::string m_Change;
			std::string m_Name; // Of the current field
			std::string m_Label;
			std::string m_ListName; // While inside of a list
			int m_ListIndex = -1;

			// The same rotation has many angles. This keeps those that the user has typed.
			std::unordered_map<ImGuiID, Angles> m_Angles;
			// Of the picker that is open
			std::string m_Search;
			std::vector<Choice> m_Choices;
	};

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

// Only for .cpp files of the engine, because it includes yaml-cpp.

#include "Engine/Scene/FieldVisitor.h"

#include <vector>

#include <yaml-cpp/yaml.h>

namespace Engine
{

	// Writes fields into the current map of a YAML file.
	class YamlWriter : public FieldVisitor
	{
		public:
			explicit YamlWriter(YAML::Emitter& output) : m_Output(output) {}

		protected:
			void OnBool(std::string_view name, bool& value) override;
			void OnInt(std::string_view name, int& value, const FieldOptions& options) override;
			void OnFloats(std::string_view name, std::span<float> values, const FieldOptions& options) override;
			void OnRotation(std::string_view name, glm::quat& value) override;
			void OnText(std::string_view name, std::string& value) override;
			void OnChoice(std::string_view name, int& value, std::span<const std::string_view> names) override;
			void OnEntity(std::string_view name, UUID& entity) override;
			void OnAsset(std::string_view name, AssetHandle& value, AssetType type) override;
			size_t OnListBegin(std::string_view name, size_t count) override;
			void OnListEnd() override;

		private:
			void WriteName(std::string_view name);

			YAML::Emitter& m_Output;
	};

	// Reads fields from a map of a YAML file. A field that is missing or wrong keeps its value,
	// and the log tells about the wrong ones.
	class YamlReader : public FieldVisitor
	{
		public:
			// The owner is the text for messages, such as "Mesh of 'Ball'".
			YamlReader(const YAML::Node& map, std::string owner) : m_Map(map), m_Owner(std::move(owner)) {}

			// Call this at the end. Warns about names in the file that no field has asked for.
			void ReportUnknown() const;

		protected:
			void OnBool(std::string_view name, bool& value) override;
			void OnInt(std::string_view name, int& value, const FieldOptions& options) override;
			void OnFloats(std::string_view name, std::span<float> values, const FieldOptions& options) override;
			void OnRotation(std::string_view name, glm::quat& value) override;
			void OnText(std::string_view name, std::string& value) override;
			void OnChoice(std::string_view name, int& value, std::span<const std::string_view> names) override;
			void OnEntity(std::string_view name, UUID& entity) override;
			void OnAsset(std::string_view name, AssetHandle& value, AssetType type) override;
			size_t OnListBegin(std::string_view name, size_t count) override;
			void OnListEnd() override;

		private:
			struct List
			{
					YAML::Node Items;
					size_t Next = 0;
			};

			// The value of a field, or the next item of the current list.
			[[nodiscard]] YAML::Node Find(std::string_view name);
			void Report(std::string_view name, const char* expected) const;

			const YAML::Node m_Map;
			std::string m_Owner;
			std::vector<List> m_Lists;
			std::vector<std::string> m_Known;
	};

	// Numbers as text without any loss, always with a point.
	[[nodiscard]] std::string NumberToText(float value);
	// False if the text is no number or not finite.
	[[nodiscard]] bool TextToNumber(std::string_view text, float& value);
	[[nodiscard]] bool TextToNumber(std::string_view text, int& value);
	[[nodiscard]] bool TextToNumber(std::string_view text, uint64_t& value);

}

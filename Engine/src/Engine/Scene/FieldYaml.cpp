// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Scene/FieldYaml.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/Log.h"

#include <charconv>

namespace Engine
{

	template <typename T>
	static bool ParseNumber(std::string_view text, T& value)
	{
		T result = {};
		const char* end = text.data() + text.size();
		const auto [last, error] = std::from_chars(text.data(), end, result);
		if (error != std::errc() || last != end)
			return false;
		value = result;
		return true;
	}

	std::string NumberToText(float value)
	{
		return std::format("{}", value);
	}

	bool TextToNumber(std::string_view text, float& value)
	{
		float result = 0.0f;
		if (!ParseNumber(text, result) || !std::isfinite(result))
			return false;
		value = result;
		return true;
	}

	bool TextToNumber(std::string_view text, int& value)
	{
		return ParseNumber(text, value);
	}

	bool TextToNumber(std::string_view text, uint64_t& value)
	{
		return ParseNumber(text, value);
	}

	// ---- YamlWriter ----------------------------------------------------------------------------

	void YamlWriter::WriteName(std::string_view name)
	{
		if (!name.empty())
			m_Output << YAML::Key << std::string(name) << YAML::Value;
	}

	void YamlWriter::OnBool(std::string_view name, bool& value)
	{
		WriteName(name);
		m_Output << (value ? "true" : "false");
	}

	void YamlWriter::OnInt(std::string_view name, int& value, const FieldOptions& /*options*/)
	{
		WriteName(name);
		m_Output << value;
	}

	void YamlWriter::OnFloats(std::string_view name, std::span<float> values, const FieldOptions& /*options*/)
	{
		WriteName(name);
		if (values.size() == 1)
		{
			m_Output << NumberToText(values[0]);
			return;
		}
		m_Output << YAML::Flow << YAML::BeginSeq;
		for (const float value : values)
			m_Output << NumberToText(value);
		m_Output << YAML::EndSeq;
	}

	void YamlWriter::OnRotation(std::string_view name, glm::quat& value)
	{
		std::array<float, 4> values = { value.x, value.y, value.z, value.w };
		OnFloats(name, values, {});
	}

	void YamlWriter::OnText(std::string_view name, std::string& value)
	{
		WriteName(name);
		m_Output << YAML::DoubleQuoted << value;
	}

	void YamlWriter::OnChoice(std::string_view name, int& value, std::span<const std::string_view> names)
	{
		WriteName(name);
		m_Output << std::string(names[std::clamp<size_t>(static_cast<size_t>(value), 0, names.size() - 1)]);
	}

	void YamlWriter::OnEntity(std::string_view name, UUID& entity)
	{
		WriteName(name);
		m_Output << entity.GetValue();
	}

	void YamlWriter::OnAsset(std::string_view name, AssetHandle& value, AssetType /*type*/)
	{
		WriteName(name);
		const std::string assetName = AssetManager::GetName(value);
		if (assetName.empty())
			m_Output << value.Id.GetValue();
		else
			m_Output << YAML::DoubleQuoted << assetName;
	}

	size_t YamlWriter::OnListBegin(std::string_view name, size_t count)
	{
		WriteName(name);
		if (count == 0)
			m_Output << YAML::Flow;
		m_Output << YAML::BeginSeq;
		return count;
	}

	void YamlWriter::OnListEnd()
	{
		m_Output << YAML::EndSeq;
	}

	// ---- YamlReader ----------------------------------------------------------------------------

	YAML::Node YamlReader::Find(std::string_view name)
	{
		if (!name.empty())
		{
			m_Known.emplace_back(name);
			const YAML::Node value = m_Map[m_Known.back()];
			return value.IsDefined() ? value : YAML::Node(YAML::NodeType::Undefined);
		}
		List& list = m_Lists.back();
		return list.Next < list.Items.size() ? list.Items[list.Next++] : YAML::Node(YAML::NodeType::Undefined);
	}

	void YamlReader::Report(std::string_view name, const char* expected) const
	{
		const std::string_view field = name.empty() ? std::string_view(m_Known.back()) : name;
		ENGINE_CORE_WARN("{}: '{}' must be {}. The value in the file is ignored.", m_Owner, field, expected);
	}

	void YamlReader::ReportUnknown() const
	{
		if (!m_Map.IsMap())
			return;
		for (const auto& item : m_Map)
		{
			const std::string& name = item.first.Scalar();
			if (std::ranges::find(m_Known, name) == m_Known.end())
				ENGINE_CORE_WARN("{}: there is no value with the name '{}'. It is ignored.", m_Owner, name);
		}
	}

	void YamlReader::OnBool(std::string_view name, bool& value)
	{
		const YAML::Node node = Find(name);
		if (!node.IsDefined())
			return;
		if (node.IsScalar() && (node.Scalar() == "true" || node.Scalar() == "false"))
			value = node.Scalar() == "true";
		else
			Report(name, "true or false");
	}

	void YamlReader::OnInt(std::string_view name, int& value, const FieldOptions& /*options*/)
	{
		const YAML::Node node = Find(name);
		if (node.IsDefined() && !(node.IsScalar() && TextToNumber(node.Scalar(), value)))
			Report(name, "a whole number");
	}

	void YamlReader::OnFloats(std::string_view name, std::span<float> values, const FieldOptions& /*options*/)
	{
		const YAML::Node node = Find(name);
		if (!node.IsDefined())
			return;
		std::array<float, 4> results = {};
		bool isValid = false;
		if (values.size() == 1)
			isValid = node.IsScalar() && TextToNumber(node.Scalar(), results[0]);
		else if (node.IsSequence() && node.size() == values.size())
		{
			isValid = true;
			size_t i = 0;
			for (const YAML::Node& item : node)
				isValid &= item.IsScalar() && TextToNumber(item.Scalar(), results[i++]);
		}
		if (isValid)
			std::copy_n(results.begin(), values.size(), values.begin());
		else
			Report(name, values.size() == 1 ? "a number" : "a list with the right count of numbers");
	}

	void YamlReader::OnRotation(std::string_view name, glm::quat& value)
	{
		std::array<float, 4> values = { value.x, value.y, value.z, value.w };
		OnFloats(name, values, {});
		const glm::quat rotation(values[3], values[0], values[1], values[2]);
		const float length = glm::length(rotation);
		if (length < 1.0e-3f || !std::isfinite(length))
			Report(name, "a rotation");
		else // Saving writes all digits, so correct only what somebody wrote by hand.
			value = std::abs(length - 1.0f) < 1.0e-5f ? rotation : rotation / length;
	}

	void YamlReader::OnText(std::string_view name, std::string& value)
	{
		const YAML::Node node = Find(name);
		if (!node.IsDefined())
			return;
		if (node.IsScalar())
			value = node.Scalar();
		else
			Report(name, "a text");
	}

	void YamlReader::OnChoice(std::string_view name, int& value, std::span<const std::string_view> names)
	{
		const YAML::Node node = Find(name);
		if (!node.IsDefined())
			return;
		const auto found = node.IsScalar() ? std::ranges::find(names, node.Scalar()) : names.end();
		if (found != names.end())
			value = static_cast<int>(found - names.begin());
		else
			Report(name, "one of the known names");
	}

	void YamlReader::OnEntity(std::string_view name, UUID& entity)
	{
		const YAML::Node node = Find(name);
		uint64_t id = 0;
		if (!node.IsDefined())
			return;
		if (node.IsScalar() && TextToNumber(node.Scalar(), id))
			entity = UUID(id);
		else
			Report(name, "the id of an entity");
	}

	void YamlReader::OnAsset(std::string_view name, AssetHandle& value, AssetType /*type*/)
	{
		const YAML::Node node = Find(name);
		uint64_t id = 0;
		if (!node.IsDefined())
			return;
		if (!node.IsScalar())
			Report(name, "the name of an asset");
		else if (TextToNumber(node.Scalar(), id))
			value = AssetHandle(UUID(id));
		else
			value = AssetManager::GetHandle(node.Scalar());
	}

	size_t YamlReader::OnListBegin(std::string_view name, size_t count)
	{
		const YAML::Node node = Find(name);
		if (node.IsDefined() && !node.IsSequence())
			Report(name, "a list");
		if (node.IsDefined() && node.IsSequence())
			count = node.size();
		m_Lists.push_back({ node.IsDefined() && node.IsSequence() ? node : YAML::Node(YAML::NodeType::Sequence) });
		return count;
	}

	void YamlReader::OnListEnd()
	{
		m_Lists.pop_back();
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Assets/AssetHandle.h"
#include "Engine/Core/UUID.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Engine
{

	// How the editor shows a value. Scene files ignore it.
	struct FieldOptions
	{
			float Min = std::numeric_limits<float>::lowest();
			float Max = std::numeric_limits<float>::max();
			float Step = 0.1f; // How fast the value changes while the mouse drags it
			bool IsColor = false; // Linear. The editor shows a color picker.
			bool IsBright = false; // A color that can be brighter than white, such as the one of a lamp
			bool IsAngle = false; // Radians. The editor shows degrees.
	};

	// Goes through the values of a component. Saving, loading and the editor all use the same
	// list of fields, so a component describes itself only once:
	//
	//   struct Motor
	//   {
	//       float Power = 10.0f;
	//       UUID Driver = UUID::Null();
	//
	//       void VisitFields(FieldVisitor& fields)
	//       {
	//           fields.Visit("Power", Power, { .Min = 0.0f });
	//           fields.Visit("Driver", Driver);
	//       }
	//   };
	//
	// The names are used in scene files. If you change one, old files lose that value.
	class FieldVisitor
	{
		public:
			FieldVisitor() = default;
			virtual ~FieldVisitor() = default;

			// The next value has no meaning at the moment if this is false, so the editor does not show
			// it. Files contain it anyway.
			//
			//   fields.When(Shape == ShapeType::Box).Visit("Size", Size);
			FieldVisitor& When(bool isUsed)
			{
				m_IsHidden = m_HidesUnused && !isUsed;
				return *this;
			}

			void Visit(std::string_view name, bool& value)
			{
				if (IsShown())
					OnBool(name, value);
			}
			void Visit(std::string_view name, int& value, const FieldOptions& options = {})
			{
				if (IsShown())
					OnInt(name, value, options);
			}
			void Visit(std::string_view name, float& value, const FieldOptions& options = {})
			{
				if (IsShown())
					OnFloats(name, { &value, 1 }, options);
			}
			void Visit(std::string_view name, glm::vec2& value, const FieldOptions& options = {})
			{
				if (IsShown())
					OnFloats(name, { &value.x, 2 }, options);
			}
			void Visit(std::string_view name, glm::vec3& value, const FieldOptions& options = {})
			{
				if (IsShown())
					OnFloats(name, { &value.x, 3 }, options);
			}
			void Visit(std::string_view name, glm::vec4& value, const FieldOptions& options = {})
			{
				if (IsShown())
					OnFloats(name, { &value.x, 4 }, options);
			}
			void Visit(std::string_view name, glm::quat& value)
			{
				if (IsShown())
					OnRotation(name, value);
			}
			void Visit(std::string_view name, std::string& value)
			{
				if (IsShown())
					OnText(name, value);
			}
			// The id of another entity in the same scene. Scene::FindEntity finds it.
			void Visit(std::string_view name, UUID& entity)
			{
				if (IsShown())
					OnEntity(name, entity);
			}
			// The editor offers only assets of this type.
			void Visit(std::string_view name, AssetHandle& value, AssetType type)
			{
				if (IsShown())
					OnAsset(name, value, type);
			}

			// A choice. The names are in the order of the values, which count up from 0.
			template <typename T>
				requires std::is_enum_v<T>
			void Visit(std::string_view name, T& value, std::span<const std::string_view> names)
			{
				if (!IsShown())
					return;
				int number = static_cast<int>(value);
				OnChoice(name, number, names);
				value = static_cast<T>(number);
			}

			// A list of any of these. The other arguments are the same as for a single value.
			template <typename T, typename... Options>
			void Visit(std::string_view name, std::vector<T>& values, const Options&... options)
			{
				if (!IsShown())
					return;
				values.resize(OnListBegin(name, values.size()));
				for (T& value : values)
					Visit(std::string_view(), value, options...);
				OnListEnd();
			}

		protected:
			enum class UnusedValues : uint8_t
			{
				Shown,
				Hidden
			};
			explicit FieldVisitor(UnusedValues unused) : m_HidesUnused(unused == UnusedValues::Hidden) {}

			// Visitors override what they need. Values in a list have no name.
			virtual void OnBool(std::string_view /*name*/, bool& /*value*/) {}
			virtual void OnInt(std::string_view /*name*/, int& /*value*/, const FieldOptions& /*options*/) {}
			virtual void OnFloats(
				std::string_view /*name*/, std::span<float> /*values*/, const FieldOptions& /*options*/)
			{
			}
			virtual void OnRotation(std::string_view /*name*/, glm::quat& /*value*/) {}
			virtual void OnText(std::string_view /*name*/, std::string& /*value*/) {}
			virtual void OnChoice(
				std::string_view /*name*/, int& /*value*/, std::span<const std::string_view> /*names*/)
			{
			}
			virtual void OnEntity(std::string_view /*name*/, UUID& /*entity*/) {}
			virtual void OnAsset(std::string_view /*name*/, AssetHandle& /*value*/, AssetType /*type*/) {}
			// Returns the new length of the list.
			virtual size_t OnListBegin(std::string_view /*name*/, size_t count) { return count; }
			virtual void OnListEnd() {}

		private:
			[[nodiscard]] bool IsShown() { return !std::exchange(m_IsHidden, false); }

			bool m_HidesUnused = false;
			bool m_IsHidden = false; // The next value
	};

	template <typename T>
	concept HasFields = requires(T& component, FieldVisitor& fields) { component.VisitFields(fields); };

}

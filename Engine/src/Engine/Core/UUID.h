// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace Engine
{

	// A random 64-bit number that identifies an entity or an asset, also after saving
	// and loading. Zero means "none" and is never generated.
	class UUID
	{
		public:
			UUID();
			constexpr explicit UUID(uint64_t value) : m_Value(value) {}

			[[nodiscard]] static constexpr UUID Null() { return UUID(0); }

			[[nodiscard]] constexpr bool IsValid() const { return m_Value != 0; }
			[[nodiscard]] constexpr uint64_t GetValue() const { return m_Value; }

			constexpr auto operator<=>(const UUID&) const = default;

		private:
			uint64_t m_Value;
	};

}

template <>
struct std::hash<Engine::UUID>
{
		std::size_t operator()(const Engine::UUID& uuid) const noexcept
		{
			// The value is already random, so it is a good hash by itself.
			return static_cast<std::size_t>(uuid.GetValue());
		}
};

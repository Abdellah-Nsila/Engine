// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <memory>
#include <utility>

#define ENGINE_BIT(x) (1u << (x))

namespace Engine
{

	// Scope owns an object alone. Ref shares it between several owners.
	// Use Scope unless the object really needs more than one owner.
	template <typename T>
	using Scope = std::unique_ptr<T>;

	template <typename T, typename... Args>
	[[nodiscard]] constexpr Scope<T> CreateScope(Args&&... args)
	{
		return std::make_unique<T>(std::forward<Args>(args)...);
	}

	template <typename T>
	using Ref = std::shared_ptr<T>;

	template <typename T, typename... Args>
	[[nodiscard]] constexpr Ref<T> CreateRef(Args&&... args)
	{
		return std::make_shared<T>(std::forward<Args>(args)...);
	}

}

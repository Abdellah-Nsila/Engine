// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstddef>
#include <string_view>

namespace Engine
{

	// Takes the place of bytes that are not valid UTF-8.
	inline constexpr char32_t ReplacementCharacter = 0xFFFD;

	// Reads the character at the position and moves the position behind it.
	[[nodiscard]] char32_t DecodeUtf8(std::string_view text, size_t& position);

}

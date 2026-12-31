// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Utf8.h"

namespace Engine
{

	char32_t DecodeUtf8(std::string_view text, size_t& position)
	{
		const auto first = static_cast<uint8_t>(text[position++]);
		if (first < 0x80)
			return first;

		// The first byte says how many bytes follow. Each of those has 6 bits of the character.
		int following = 0;
		char32_t smallest = 0; // Longer forms of short characters are not allowed.
		char32_t character = 0;
		if ((first & 0xE0) == 0xC0)
		{
			following = 1;
			smallest = 0x80;
			character = first & 0x1F;
		}
		else if ((first & 0xF0) == 0xE0)
		{
			following = 2;
			smallest = 0x800;
			character = first & 0x0F;
		}
		else if ((first & 0xF8) == 0xF0)
		{
			following = 3;
			smallest = 0x10000;
			character = first & 0x07;
		}
		else
			return ReplacementCharacter;

		for (int i = 0; i < following; i++)
		{
			if (position >= text.size() || (static_cast<uint8_t>(text[position]) & 0xC0) != 0x80)
				return ReplacementCharacter;
			character = character << 6 | (static_cast<uint8_t>(text[position++]) & 0x3F);
		}

		const bool isSurrogate = character >= 0xD800 && character <= 0xDFFF;
		if (character < smallest || character > 0x10FFFF || isSurrogate)
			return ReplacementCharacter;
		return character;
	}

}

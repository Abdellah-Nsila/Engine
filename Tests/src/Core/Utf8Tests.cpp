// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Core/Utf8.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace Engine;

static std::vector<char32_t> Decode(std::string_view text)
{
	std::vector<char32_t> characters;
	for (size_t position = 0; position < text.size();)
		characters.push_back(DecodeUtf8(text, position));
	return characters;
}

TEST_CASE("UTF-8: characters of one to four bytes")
{
	CHECK((Decode("aé€😀") == std::vector<char32_t>{ U'a', U'é', U'€', U'😀' }));
	CHECK(Decode("").empty());
}

TEST_CASE("UTF-8: damaged text gives replacement characters and always ends")
{
	const char32_t bad = ReplacementCharacter;
	// A byte that cannot be first, then a normal letter
	CHECK((Decode("\x80z") == std::vector<char32_t>{ bad, U'z' }));
	CHECK((Decode("\xFFz") == std::vector<char32_t>{ bad, U'z' }));
	// The text ends or continues in the middle of a character.
	CHECK((Decode("\xE2\x82") == std::vector<char32_t>{ bad }));
	CHECK((Decode("\xE2z") == std::vector<char32_t>{ bad, U'z' }));
	// A slash written with two bytes, half of a surrogate pair, and a number above the limit
	CHECK((Decode("\xC0\xAF") == std::vector<char32_t>{ bad }));
	CHECK((Decode("\xED\xA0\x80") == std::vector<char32_t>{ bad }));
	CHECK((Decode("\xF4\x90\x80\x80") == std::vector<char32_t>{ bad }));
}

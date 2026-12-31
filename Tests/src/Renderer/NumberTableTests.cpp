// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Renderer/NumberTable.h"

#include <doctest/doctest.h>

using namespace Engine;

// The table never looks at an object, so any address will do.
static const void* GetAddress(uint32_t index)
{
	return reinterpret_cast<const void*>(uintptr_t(index + 1) * 16);
}

TEST_CASE("NumberTable: every object keeps its number while the table grows")
{
	constexpr uint32_t count = 300;
	// Every start puts other objects at the places where the table grows.
	for (uint32_t start = 0; start < count; start++)
	{
		CAPTURE(start);
		NumberTable table;
		for (uint32_t i = 0; i < count; i++)
			REQUIRE(table.Find(GetAddress((start + i) % count), i) == i);
		for (uint32_t i = 0; i < count; i++)
			REQUIRE(table.Find(GetAddress((start + i) % count), count) == i);
	}
}

TEST_CASE("NumberTable: is empty after Clear")
{
	NumberTable table;
	CHECK(table.Find(GetAddress(5), 0) == 0);
	CHECK(table.Find(GetAddress(6), 1) == 1);
	table.Clear();
	CHECK(table.Find(GetAddress(6), 0) == 0);
	CHECK(table.Find(GetAddress(5), 1) == 1);
}

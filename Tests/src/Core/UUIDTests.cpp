// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/UUID.h"

#include <thread>
#include <unordered_set>
#include <vector>

using namespace Engine;

TEST_CASE("UUID: new ids are valid and different, also between threads")
{
	std::vector<std::vector<UUID>> perThread(4);
	{
		std::vector<std::jthread> threads;
		for (std::vector<UUID>& ids : perThread)
		{
			threads.emplace_back(
				[&ids]
				{
					for (int i = 0; i < 10000; i++)
						ids.emplace_back();
				});
		}
	}

	std::unordered_set<UUID> unique;
	for (const std::vector<UUID>& ids : perThread)
	{
		for (const UUID id : ids)
		{
			REQUIRE(id.IsValid());
			unique.insert(id);
		}
	}
	CHECK(unique.size() == 40000);
}

TEST_CASE("UUID: keeps the value it was made from")
{
	CHECK(UUID(42).GetValue() == 42);
	CHECK(UUID(42) == UUID(42));
	CHECK(UUID(1) < UUID(2));
	CHECK_FALSE(UUID::Null().IsValid());
}

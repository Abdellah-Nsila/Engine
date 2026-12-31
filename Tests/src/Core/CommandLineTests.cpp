// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/CommandLine.h"

#include <array>

using namespace Engine;

TEST_CASE("CommandLine: reads flags, values and numbers")
{
	const std::array arguments = {
		"program", "--headless", "--frames", "60", "--screenshot", "a b.png", "--bad", "12x"
	};
	const CommandLine line(static_cast<int>(arguments.size()), arguments.data());

	CHECK(line.Has("--headless"));
	CHECK_FALSE(line.Has("--missing"));
	CHECK_FALSE(line.Has("program"));
	CHECK(line.GetValue("--screenshot") == "a b.png");
	CHECK(line.GetInt("--frames", 0) == 60);
	CHECK(line.GetInt("--missing", 7) == 7);
	CHECK(line.GetInt("--bad", 5) == 5);
	CHECK(line.GetInt("--headless", 3) == 3);

	// The next word is another flag, so there is no value.
	CHECK_FALSE(line.GetValue("--headless").has_value());
}

TEST_CASE("CommandLine: a missing last value is not an error")
{
	const std::array arguments = { "program", "--screenshot" };
	const CommandLine line(static_cast<int>(arguments.size()), arguments.data());
	CHECK_FALSE(line.GetValue("--screenshot").has_value());
	CHECK_FALSE(CommandLine().Has("--anything"));
}

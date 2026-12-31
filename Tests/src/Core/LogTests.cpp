// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Core/Log.h"

#include <doctest/doctest.h>

#include <string>
#include <thread>
#include <vector>

using namespace Engine;

TEST_CASE("Log: a window can show the newest messages")
{
	std::vector<LogMessage> messages;
	const uint64_t start = Log::CopyMessages(0, messages);
	messages.clear();

	ENGINE_INFO("First {}", 1);
	ENGINE_CORE_WARN("Second");
	uint64_t next = Log::CopyMessages(start, messages);
	CHECK(next == start + 2);
	REQUIRE(messages.size() == 2);
	CHECK(messages[0].Text == "First 1");
	CHECK(messages[0].Level == LogLevel::Info);
	CHECK(messages[0].Source == LogSource::App);
	CHECK(messages[0].Time.size() == 8);
	CHECK(messages[1].Text == "Second");
	CHECK(messages[1].Level == LogLevel::Warn);
	CHECK(messages[1].Source == LogSource::Engine);

	// Only what is new
	messages.clear();
	next = Log::CopyMessages(next, messages);
	CHECK(messages.empty());
	ENGINE_INFO("Third");
	Log::CopyMessages(next, messages);
	REQUIRE(messages.size() == 1);
	CHECK(messages[0].Text == "Third");
}

TEST_CASE("Log: many messages from other threads do not use more and more memory")
{
	std::vector<LogMessage> messages;
	const uint64_t start = Log::CopyMessages(0, messages);
	messages.clear();
	{
		std::vector<std::jthread> threads;
		for (int i = 0; i < 4; i++)
			threads.emplace_back(
				[]
				{
					for (int k = 0; k < 500; k++)
						ENGINE_TRACE("Message {}", k);
				});
	}
	CHECK(Log::CopyMessages(start, messages) == start + 2000);
	CHECK(messages.size() == 1000);
	CHECK(messages.back().Text == "Message 499");
}

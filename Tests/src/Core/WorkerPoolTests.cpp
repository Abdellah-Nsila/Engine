// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Engine/Core/WorkerPool.h"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <latch>
#include <thread>

using namespace Engine;

TEST_CASE("WorkerPool: runs every job")
{
	std::atomic<int> sum = 0;
	std::latch done(100);
	WorkerPool pool(3);
	for (int i = 1; i <= 100; i++)
		pool.Run(
			[&sum, &done, i]
			{
				sum += i;
				done.count_down();
			});
	done.wait();
	CHECK(sum == 5050);
}

TEST_CASE("WorkerPool: jobs run at the same time")
{
	// Each job waits for the other one, so this would hang with only one thread.
	std::latch both(2);
	std::latch done(2);
	WorkerPool pool(2);
	for (int i = 0; i < 2; i++)
		pool.Run(
			[&]
			{
				both.arrive_and_wait();
				done.count_down();
			});
	done.wait();
	CHECK(done.try_wait());
}

TEST_CASE("WorkerPool: forgets waiting jobs at the end")
{
	std::atomic<int> count = 0;
	{
		std::latch started(1);
		WorkerPool pool(1);
		pool.Run(
			[&]
			{
				started.count_down();
				std::this_thread::sleep_for(std::chrono::milliseconds(20));
				count++;
			});
		for (int i = 0; i < 50; i++)
			pool.Run([&] { std::this_thread::sleep_for(std::chrono::seconds(1)); });
		started.wait();
	}
	CHECK(count == 1);
}

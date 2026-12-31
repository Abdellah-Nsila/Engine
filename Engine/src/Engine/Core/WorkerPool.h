// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

namespace Engine
{

	// Runs slow work, such as reading files, on other threads, so the game does not stop.
	class WorkerPool
	{
		public:
			explicit WorkerPool(uint32_t threadCount);
			// Waits for the jobs that have started and forgets the others.
			~WorkerPool() = default;

			WorkerPool(const WorkerPool&) = delete;
			WorkerPool& operator=(const WorkerPool&) = delete;

			// Jobs start in this order, and several run at the same time.
			void Run(std::function<void()> job);

		private:
			void Work(const std::stop_token& stop);

			std::mutex m_Mutex;
			std::condition_variable_any m_HasJob;
			std::deque<std::function<void()>> m_Jobs;
			std::vector<std::jthread> m_Threads; // The last member, so the threads end first.
	};

}

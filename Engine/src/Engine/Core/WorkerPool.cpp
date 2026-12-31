// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/WorkerPool.h"

namespace Engine
{

	WorkerPool::WorkerPool(uint32_t threadCount)
	{
		for (uint32_t i = 0; i < std::max(threadCount, 1u); i++)
			m_Threads.emplace_back([this](const std::stop_token& stop) { Work(stop); });
	}

	void WorkerPool::Run(std::function<void()> job)
	{
		{
			const std::scoped_lock lock(m_Mutex);
			m_Jobs.push_back(std::move(job));
		}
		m_HasJob.notify_one();
	}

	void WorkerPool::Work(const std::stop_token& stop)
	{
		while (true)
		{
			std::function<void()> job;
			{
				std::unique_lock lock(m_Mutex);
				m_HasJob.wait(lock, stop, [this] { return !m_Jobs.empty(); });
				if (stop.stop_requested())
					return;
				job = std::move(m_Jobs.front());
				m_Jobs.pop_front();
			}
			job();
		}
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/Log.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <mutex>

namespace Engine
{

	static std::shared_ptr<spdlog::logger> s_EngineLogger;
	static std::shared_ptr<spdlog::logger> s_AppLogger;

	// The newest messages. Other threads write to the log too.
	struct LogHistory
	{
			static constexpr size_t MaxCount = 1000;

			std::mutex Mutex;
			std::deque<LogMessage> Messages;
			uint64_t NextNumber = 0;
	};

	static LogHistory& GetHistory()
	{
		static LogHistory s_History;
		return s_History;
	}

	static std::string GetTimeOfDay()
	{
		const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
		std::tm local = {};
		localtime_r(&now, &local);
		return std::format("{:02}:{:02}:{:02}", local.tm_hour, local.tm_min, local.tm_sec);
	}

	static spdlog::level::level_enum ToSpdlog(LogLevel level)
	{
		switch (level)
		{
			case LogLevel::Trace: return spdlog::level::trace;
			case LogLevel::Info: return spdlog::level::info;
			case LogLevel::Warn: return spdlog::level::warn;
			case LogLevel::Error: return spdlog::level::err;
			case LogLevel::Fatal: return spdlog::level::critical;
		}
		return spdlog::level::info;
	}

	void Log::Init()
	{
		if (s_EngineLogger)
			return;

		auto sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
		sink->set_pattern("%^[%T] %n %l: %v%$");

		s_EngineLogger = std::make_shared<spdlog::logger>("ENGINE", sink);
		s_AppLogger = std::make_shared<spdlog::logger>("APP", sink);

		// The level check happens in Log::Print, before the message is formatted.
		for (const auto& logger : { s_EngineLogger, s_AppLogger })
		{
			logger->set_level(spdlog::level::trace);
			logger->flush_on(spdlog::level::warn);
		}
	}

	void Log::Shutdown()
	{
		s_EngineLogger.reset();
		s_AppLogger.reset();
		spdlog::shutdown();
	}

	void Log::Write(LogSource source, LogLevel level, std::string_view message)
	{
		const auto& logger = source == LogSource::Engine ? s_EngineLogger : s_AppLogger;
		if (logger)
			logger->log(ToSpdlog(level), spdlog::string_view_t(message.data(), message.size()));

		LogHistory& history = GetHistory();
		const std::scoped_lock lock(history.Mutex);
		history.Messages.push_back({ source, level, GetTimeOfDay(), std::string(message) });
		history.NextNumber++;
		if (history.Messages.size() > LogHistory::MaxCount)
			history.Messages.pop_front();
	}

	uint64_t Log::CopyMessages(uint64_t firstNumber, std::vector<LogMessage>& messages)
	{
		LogHistory& history = GetHistory();
		const std::scoped_lock lock(history.Mutex);
		const uint64_t oldest = history.NextNumber - history.Messages.size();
		for (uint64_t i = std::max(firstNumber, oldest); i < history.NextNumber; i++)
			messages.push_back(history.Messages[i - oldest]);
		return history.NextNumber;
	}

	void Log::Exit(std::string_view message)
	{
		std::fprintf(stderr, "Fatal error: %.*s\n", static_cast<int>(message.size()), message.data());
		std::exit(EXIT_FAILURE);
	}

}

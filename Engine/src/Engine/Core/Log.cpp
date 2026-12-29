#include "enginepch.h"
#include "Engine/Core/Log.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <cstdio>
#include <cstdlib>

namespace Engine
{

	static std::shared_ptr<spdlog::logger> s_EngineLogger;
	static std::shared_ptr<spdlog::logger> s_AppLogger;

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
	}

	void Log::Exit(std::string_view message)
	{
		std::fprintf(stderr, "Fatal error: %.*s\n", static_cast<int>(message.size()), message.data());
		std::exit(EXIT_FAILURE);
	}

}

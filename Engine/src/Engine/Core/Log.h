// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace Engine
{

	enum class LogLevel : uint8_t
	{
		Trace,
		Info,
		Warn,
		Error,
		Fatal
	};

	enum class LogSource : uint8_t
	{
		Engine,
		App
	};

	struct LogMessage
	{
			LogSource Source;
			LogLevel Level;
			std::string Time; // Hours, minutes and seconds
			std::string Text;
	};

	class Log
	{
		public:
			static void Init();
			static void Shutdown();

			// Messages below this level are dropped before they are formatted.
			static void SetLevel(LogLevel level) { s_Level = level; }
			static LogLevel GetLevel() { return s_Level; }

			template <typename... Args>
			static void Print(LogSource source, LogLevel level, std::format_string<Args...> format, Args&&... args)
			{
				if (level >= s_Level)
					Write(source, level, std::format(format, std::forward<Args>(args)...));
			}

			static void Write(LogSource source, LogLevel level, std::string_view message);

			// For a window that shows the newest messages. Appends all messages from the given number
			// on, and returns the number for the next call. Very old ones are gone.
			static uint64_t CopyMessages(uint64_t firstNumber, std::vector<LogMessage>& messages);

			// Prints an error that the user must see and ends the program. Works in every
			// build. Use it only when the program cannot continue, for example without a GPU.
			[[noreturn]] static void Exit(std::string_view message);

			// Never called. It lets a removed log line still count as using its arguments.
			template <typename... Args>
			static int Ignore(Args&&... args);

		private:
			static inline LogLevel s_Level = LogLevel::Trace;
	};

}

// The arguments follow std::format: ENGINE_INFO("Loaded {} in {:.1f} ms", name, time);
#ifndef ENGINE_DIST
	#define ENGINE_LOG(source, level, ...) \
		::Engine::Log::Print(::Engine::LogSource::source, ::Engine::LogLevel::level, __VA_ARGS__)
#else
	#define ENGINE_LOG(source, level, ...) ((void)sizeof(::Engine::Log::Ignore(__VA_ARGS__)))
#endif

// For the engine itself
#define ENGINE_CORE_TRACE(...) ENGINE_LOG(Engine, Trace, __VA_ARGS__)
#define ENGINE_CORE_INFO(...) ENGINE_LOG(Engine, Info, __VA_ARGS__)
#define ENGINE_CORE_WARN(...) ENGINE_LOG(Engine, Warn, __VA_ARGS__)
#define ENGINE_CORE_ERROR(...) ENGINE_LOG(Engine, Error, __VA_ARGS__)
#define ENGINE_CORE_FATAL(...) ENGINE_LOG(Engine, Fatal, __VA_ARGS__)

// For games and tools
#define ENGINE_TRACE(...) ENGINE_LOG(App, Trace, __VA_ARGS__)
#define ENGINE_INFO(...) ENGINE_LOG(App, Info, __VA_ARGS__)
#define ENGINE_WARN(...) ENGINE_LOG(App, Warn, __VA_ARGS__)
#define ENGINE_ERROR(...) ENGINE_LOG(App, Error, __VA_ARGS__)
#define ENGINE_FATAL(...) ENGINE_LOG(App, Fatal, __VA_ARGS__)

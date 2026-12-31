// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/Log.h"

#if defined(_MSC_VER)
	#define ENGINE_DEBUG_BREAK() __debugbreak()
#else
	#include <csignal>
	#define ENGINE_DEBUG_BREAK() raise(SIGTRAP)
#endif

// Asserts catch programmer mistakes and exist only in debug builds. Never put code
// that must run inside one. For bad files or user input, log and return an error.
//
//   ENGINE_ASSERT(index < count);
//   ENGINE_ASSERT(index < count, "Index {} is out of range", index);
#ifdef ENGINE_ENABLE_ASSERTS
	#define ENGINE_ASSERT_IMPL(source, condition, ...)                                                     \
		do                                                                                                 \
		{                                                                                                  \
			if (!(condition)) [[unlikely]]                                                                 \
			{                                                                                              \
				ENGINE_LOG(source, Fatal, "Assertion failed: {} ({}:{})", #condition, __FILE__, __LINE__); \
				__VA_OPT__(ENGINE_LOG(source, Fatal, __VA_ARGS__);)                                        \
				ENGINE_DEBUG_BREAK();                                                                      \
			}                                                                                              \
		} while (false)
#else
	// sizeof does not run the condition, but it counts as using the variables in it.
	#define ENGINE_ASSERT_IMPL(source, condition, ...) ((void)sizeof(!(condition)))
#endif

#define ENGINE_CORE_ASSERT(condition, ...) ENGINE_ASSERT_IMPL(Engine, condition __VA_OPT__(, ) __VA_ARGS__)
#define ENGINE_ASSERT(condition, ...) ENGINE_ASSERT_IMPL(App, condition __VA_OPT__(, ) __VA_ARGS__)

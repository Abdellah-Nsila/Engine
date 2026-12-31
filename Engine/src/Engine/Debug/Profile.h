// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

// Marks code for the Tracy profiler. Without ENGINE_PROFILE the macros disappear.
//
//   void Update()
//   {
//       ENGINE_PROFILE_FUNCTION();
//       { ENGINE_PROFILE_SCOPE("Sort"); ... }
//   }
#ifdef ENGINE_PROFILE
	#include <tracy/Tracy.hpp>

	#define ENGINE_PROFILE_FUNCTION() ZoneScoped
	#define ENGINE_PROFILE_SCOPE(name) ZoneScopedN(name)
	#define ENGINE_PROFILE_FRAME() FrameMark
	#define ENGINE_PROFILE_THREAD(name) ::tracy::SetThreadName(name)
	#define ENGINE_PROFILE_VALUE(name, value) TracyPlot(name, value)
#else
	#define ENGINE_PROFILE_FUNCTION() ((void)0)
	#define ENGINE_PROFILE_SCOPE(name) ((void)0)
	#define ENGINE_PROFILE_FRAME() ((void)0)
	#define ENGINE_PROFILE_THREAD(name) ((void)0)
	#define ENGINE_PROFILE_VALUE(name, value) ((void)0)
#endif

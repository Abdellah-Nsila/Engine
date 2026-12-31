// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <string>
#include <utility>
#include <vector>

namespace Engine
{

	// Components from a scene file that this program does not know, for example because they
	// belong to a game and the file is open in the normal editor. Saving writes them back.
	struct UnknownComponents
	{
			std::vector<std::pair<std::string, std::string>> Items; // The name and the YAML text
	};

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Core/UUID.h"

#include <random>

namespace Engine
{

	static uint64_t GenerateValue()
	{
		// One generator per thread, so that loading threads can create assets without a lock.
		thread_local std::mt19937_64 generator = []
		{
			std::random_device device;
			std::seed_seq seed{ device(), device(), device(), device() };
			return std::mt19937_64(seed);
		}();

		uint64_t value = 0;
		while (value == 0)
			value = generator();
		return value;
	}

	UUID::UUID() : m_Value(GenerateValue()) {}

}

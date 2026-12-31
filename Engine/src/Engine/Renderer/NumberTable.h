// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Engine
{

	// Finds the number of an object by its address, much faster than std::unordered_map. Keeps
	// its memory after Clear, so filling it again for the next image needs no allocation.
	class NumberTable
	{
		public:
			// Returns the number of the object, or gives it the next number.
			uint32_t Find(const void* object, uint32_t nextNumber);
			void Clear();

		private:
			struct Entry
			{
					const void* Object = nullptr;
					uint32_t Number = 0;
			};

			void Grow();

			std::vector<Entry> m_Entries;
			size_t m_Count = 0;
			Entry m_Last;
	};

}

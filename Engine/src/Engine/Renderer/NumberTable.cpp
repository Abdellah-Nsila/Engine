// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Renderer/NumberTable.h"

namespace Engine
{

	uint32_t NumberTable::Find(const void* object, uint32_t nextNumber)
	{
		// Most calls ask for the same object as the one before.
		if (m_Last.Object == object)
			return m_Last.Number;
		if (m_Count * 2 >= m_Entries.size())
			Grow();

		const size_t mask = m_Entries.size() - 1;
		// Addresses are multiples of 16, so the lowest bits say nothing.
		size_t slot = (reinterpret_cast<uintptr_t>(object) >> 4) * 0x9E3779B97F4A7C15ull >> 32 & mask;
		while (m_Entries[slot].Object && m_Entries[slot].Object != object)
			slot = (slot + 1) & mask;
		if (!m_Entries[slot].Object)
		{
			m_Entries[slot] = { object, nextNumber };
			m_Count++;
		}
		m_Last = m_Entries[slot];
		return m_Last.Number;
	}

	void NumberTable::Grow()
	{
		const std::vector<Entry> old = std::move(m_Entries);
		m_Entries.assign(std::max<size_t>(old.size() * 2, 64), {});
		m_Count = 0;
		m_Last = {}; // Or Find would not add this object to the new table.
		for (const Entry& entry : old)
		{
			if (entry.Object)
				(void)Find(entry.Object, entry.Number);
		}
	}

	void NumberTable::Clear()
	{
		std::ranges::fill(m_Entries, Entry());
		m_Count = 0;
		m_Last = {};
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Physics/ContactList.h"

namespace Engine
{

	static uint64_t GetKey(const PhysicsBody& first, const PhysicsBody& second)
	{
		const auto [low, high] = std::minmax(first.Serial, second.Serial);
		return uint64_t(low) << 32 | high;
	}

	// Threads find contacts in any order. Choosing always the same one keeps games repeatable.
	static bool IsStronger(const Contact& a, const Contact& b)
	{
		return std::tie(a.Speed, a.Position.x, a.Position.y, a.Position.z) >
			   std::tie(b.Speed, b.Position.x, b.Position.y, b.Position.z);
	}

	void ContactList::Add(const PhysicsBody& first, const PhysicsBody& second, Contact contact)
	{
		// A trigger that belongs to a body is not there to notice that body.
		if (first.Owner != entt::null && first.Owner == second.Owner)
			return;
		if (second.Serial < first.Serial)
		{
			contact.Normal = -contact.Normal;
			return Add(second, first, contact);
		}
		const uint64_t key = GetKey(first, second);
		Pair& pair = m_Pairs[key];
		if (pair.Count++ == 0)
		{
			pair.First = &first;
			pair.Second = &second;
			pair.FirstNumber = first.Number;
			pair.SecondNumber = second.Number;
			pair.Strongest = contact;
			pair.AreAsleep = false;
			m_Changed.push_back(key);
		}
		else if (IsStronger(contact, pair.Strongest))
			pair.Strongest = contact;
	}

	void ContactList::Remove(const PhysicsBody& first, const PhysicsBody& second, bool areAsleep)
	{
		const uint64_t key = GetKey(first, second);
		const auto found = m_Pairs.find(key);
		// Bodies that got another shape are not in the list any more.
		if (found == m_Pairs.end() || found->second.Count == 0 || --found->second.Count > 0)
			return;
		if (areAsleep)
		{
			found->second.AreAsleep = true;
			m_Asleep.push_back(key);
		}
		else
			m_Changed.push_back(key);
	}

	void ContactList::RemoveBodies(std::span<const uint32_t> serials)
	{
		if (serials.empty())
			return;
		std::vector<uint32_t> sorted(serials.begin(), serials.end());
		std::ranges::sort(sorted);
		for (auto& [key, pair] : m_Pairs)
		{
			if (!std::ranges::binary_search(sorted, uint32_t(key >> 32)) &&
				!std::ranges::binary_search(sorted, uint32_t(key)))
				continue;
			pair.Count = 0;
			pair.AreAsleep = false;
			m_Changed.push_back(key);
		}
	}

	void ContactList::Send(Scene& scene)
	{
		// Something woke up. If it still touched the other one, it would have been added again.
		std::erase_if(
			m_Asleep,
			[this](uint64_t key)
			{
				const auto found = m_Pairs.find(key);
				if (found == m_Pairs.end() || !found->second.AreAsleep)
					return true;
				if (!found->second.First->IsAwake && !found->second.Second->IsAwake)
					return false;
				found->second.AreAsleep = false;
				m_Changed.push_back(key);
				return true;
			});

		std::ranges::sort(m_Changed);
		const auto [first, last] = std::ranges::unique(m_Changed);
		m_Changed.erase(first, last);
		for (const uint64_t key : m_Changed)
		{
			const auto found = m_Pairs.find(key);
			if (found == m_Pairs.end())
				continue;
			const Pair pair = found->second;
			const bool isTouching = pair.Count > 0 || pair.AreAsleep;
			if (isTouching)
				found->second.WasTouching = true;
			else
				m_Pairs.erase(found);
			if (isTouching == pair.WasTouching)
				continue;
			Contact contact = isTouching ? pair.Strongest : Contact{ .IsTrigger = pair.Strongest.IsTrigger };
			scene.SendContact(pair.FirstNumber, pair.SecondNumber, contact, isTouching);
			contact.Normal = -contact.Normal;
			scene.SendContact(pair.SecondNumber, pair.FirstNumber, contact, isTouching);
		}
		m_Changed.clear();
	}

}

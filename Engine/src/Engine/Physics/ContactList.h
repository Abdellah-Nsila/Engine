// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Physics/PhysicsWorld.h"

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include <entt/entity/entity.hpp>

namespace Engine
{

	// Something in a physics world. The libraries keep a pointer to it for every body.
	struct PhysicsBody
	{
			uint32_t Serial = 0; // No other body of the world has or had the same.
			entt::entity Number = entt::null; // Hears about contacts.
			entt::entity Owner = entt::null; // The entity with the rigid body, if there is one
			bool IsTrigger = false;
			// Moved in the last step, or could have. Not for triggers, because Jolt keeps them awake.
			bool IsAwake = false;
	};

	// Everything that touches in one world. The libraries report every triangle and every shape,
	// but games want to know only once that a car touches the ground. So this counts.
	class ContactList
	{
		public:
			// One more part of the two bodies touches. The contact is how the first one sees it.
			void Add(const PhysicsBody& first, const PhysicsBody& second, Contact contact);
			// One part less. When both are asleep, they still touch, but Jolt forgets it.
			void Remove(const PhysicsBody& first, const PhysicsBody& second, bool areAsleep);
			// These bodies are gone or get another shape.
			void RemoveBodies(std::span<const uint32_t> serials);

			// Calls the functions of the components for everything that is new since the last time.
			void Send(Scene& scene);

		private:
			struct Pair
			{
					const PhysicsBody* First = nullptr; // The one with the lower serial number
					const PhysicsBody* Second = nullptr;
					entt::entity FirstNumber = entt::null;
					entt::entity SecondNumber = entt::null;
					Contact Strongest; // How the first one sees it
					int Count = 0;
					bool WasTouching = false;
					bool AreAsleep = false;
			};

			std::unordered_map<uint64_t, Pair> m_Pairs;
			std::vector<uint64_t> m_Changed;
			std::vector<uint64_t> m_Asleep;
	};

}

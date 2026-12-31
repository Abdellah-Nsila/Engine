// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/Core/UUID.h"

#include <compare>
#include <cstdint>
#include <functional>
#include <string_view>

namespace Engine
{

	enum class AssetType : uint8_t
	{
		None,
		Mesh,
		Material,
		Texture,
		Font,
		Environment,
		Scene, // Also models, which are scenes that can be put into another scene
		Sound
	};

	// Refers to a mesh, an image or anything else that is loaded only once and used by many
	// entities. Components store handles, so they can be saved. AssetManager knows the objects.
	struct AssetHandle
	{
			UUID Id = UUID::Null();

			constexpr AssetHandle() = default;
			constexpr explicit AssetHandle(UUID id) : Id(id) {}

			// The same name always gives the same handle.
			[[nodiscard]] static constexpr AssetHandle FromName(std::string_view name);

			// False if it refers to nothing. True does not mean that the asset exists.
			[[nodiscard]] constexpr bool IsValid() const { return Id.IsValid(); }

			constexpr auto operator<=>(const AssetHandle&) const = default;
	};

	constexpr AssetHandle AssetHandle::FromName(std::string_view name)
	{
		// FNV-1a, then the last step of MurmurHash3, which spreads the values evenly.
		uint64_t hash = 0xCBF29CE484222325ull;
		for (const char character : name)
			hash = (hash ^ static_cast<uint8_t>(character)) * 0x100000001B3ull;
		hash = (hash ^ (hash >> 33)) * 0xFF51AFD7ED558CCDull;
		hash = (hash ^ (hash >> 33)) * 0xC4CEB9FE1A85EC53ull;
		hash ^= hash >> 33;
		return AssetHandle(UUID(hash == 0 ? 1 : hash));
	}

}

template <>
struct std::hash<Engine::AssetHandle>
{
		std::size_t operator()(const Engine::AssetHandle& handle) const noexcept
		{
			return std::hash<Engine::UUID>()(handle.Id);
		}
};

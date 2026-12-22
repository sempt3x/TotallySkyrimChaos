#pragma once

#include "Effects/Effect.h"

#include <optional>

namespace Chaos
{
	// Skyrim saves the actual items in a persistent chest. Only the player's selections
	// and the chest reference belong in the co-save. Each triple starts with a FormID.
	struct InventoryState
	{
		static constexpr std::size_t kStride = 3;
		static constexpr std::uint32_t kVersion = 1;
		static constexpr std::uint32_t kWorn = 1;
		static constexpr std::uint32_t kLeft = 2;
		static constexpr std::uint32_t kFavorite = 4;
		static constexpr std::uint32_t kUnbound = 0xFF;

		struct Selection
		{
			std::uint32_t form;
			std::uint32_t variant;
			std::uint32_t flags;

			bool Worn() const { return (flags & (kWorn | kLeft)) != 0; }
			bool Left() const { return (flags & kLeft) != 0; }
			bool Favorite() const { return (flags & kFavorite) != 0; }
			std::uint32_t Hotkey() const { return flags >> 8; }

			// A missing match must skip both favorites and equipment. An engaged null
			// pointer represents a real plain copy without its own extra data yet.
			template <class Lists, class VariantOf, class IsWorn>
			[[nodiscard]] std::optional<typename Lists::value_type> Match(Lists* a_lists, std::int32_t a_count,
				VariantOf a_variantOf, IsWorn a_isWorn) const
			{
				if (a_count <= 0) {
					return std::nullopt;
				}
				if (a_lists) {
					for (auto list : *a_lists) {
						const auto count = list ? list->GetCount() : 0;
						if (count <= 0) {
							continue;
						}
						// Already equipped copies still count towards the inventory total.
						a_count -= count;
						if (!a_isWorn(list) && a_variantOf(list) == variant) {
							return list;
						}
					}
				}
				if (variant == 0 && a_count > 0) {
					return nullptr;
				}
				return std::nullopt;
			}
		};

		std::uint32_t chest{};
		std::vector<Selection> selections;

		void Remember(std::uint32_t a_form, std::uint32_t a_variant, bool a_worn, bool a_left, bool a_favorite, std::uint32_t a_slot)
		{
			if (a_worn || a_left || a_favorite) {
				const auto flags = (a_worn ? kWorn : 0u) | (a_left ? kLeft : 0u) | (a_favorite ? kFavorite : 0u);
				const auto slot = a_favorite && a_slot < 8 ? a_slot : kUnbound;
				selections.push_back({ a_form, a_variant, flags | (slot << 8) });
			}
		}

		bool FitsRecord() const { return (selections.size() + 1) * kStride <= kMaxSaveWords; }

		// On a partial transfer the chest itself is the record of what is still owed.
		template <class Contents, class Move>
		static bool ReturnItems(Contents a_contents, Move a_move)
		{
			for (const auto& [object, count] : a_contents()) {
				if (object && count > 0) {
					a_move(object, count);
				}
			}
			for (const auto& item : a_contents()) {
				if (item.second > 0) {
					return false;
				}
			}
			return true;
		}

		void Write(SaveData& a_out) const
		{
			a_out = { chest, kVersion, static_cast<std::uint32_t>(selections.size()) };
			for (const auto& item : selections) {
				a_out.insert(a_out.end(), { item.form, item.variant, item.flags });
			}
		}

		static InventoryState Read(const SaveData& a_data)
		{
			if (a_data.size() < kStride || a_data.size() > kMaxSaveWords || a_data.size() % kStride ||
				(a_data[0] >> 24) != 0xFF || a_data[1] != kVersion || a_data[2] != a_data.size() / kStride - 1) {
				return {};
			}
			InventoryState result;
			result.chest = a_data[0];
			for (std::size_t i = kStride; i < a_data.size(); i += kStride) {
				if (a_data[i]) {
					result.selections.push_back({ a_data[i], a_data[i + 1], a_data[i + 2] });
				}
			}
			return result;
		}
	};
}

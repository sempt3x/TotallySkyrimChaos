#include "Effects/InventoryState.h"
#include "Game.h"

// Windows GDI maps GetObject to GetObjectA, including the unrelated Skyrim method.
#undef GetObject

namespace Chaos
{
	namespace
	{
		// Skyrim.esm TreasChestSmallEMPTYNoRespawn. Only use a fresh persistent reference.
		constexpr RE::FormID kStorageBase = 0x000F8478;

		RE::TESObjectCONT* StorageBase()
		{
			const auto base = RE::TESForm::LookupByID<RE::TESObjectCONT>(kStorageBase);
			return base && !base->IsDeleted() && !base->numContainerObjects &&
				!base->data.flags.any(RE::CONT_DATA::Flag::kRespawn) ? base : nullptr;
		}

		// A base item can have several separately tempered, named or enchanted copies.
		// ExtraUniqueID can change on transfer, so match the attributes that travel with the item.
		std::uint32_t Variant(RE::ExtraDataList* a_list)
		{
			std::uint32_t key = 0;
			const auto mix = [&](std::uint32_t value) { key = (key ^ value) * 16777619u; };
			if (auto enchant = a_list->GetByType<RE::ExtraEnchantment>(); enchant && enchant->enchantment) {
				mix(enchant->enchantment->GetLocalFormID());
			}
			if (auto health = a_list->GetByType<RE::ExtraHealth>(); health && health->health != 1.0f) {
				mix(PackFloat(health->health));
			}
			if (auto charge = a_list->GetByType<RE::ExtraCharge>()) {
				mix(PackFloat(charge->charge));
			}
			if (auto poison = a_list->GetByType<RE::ExtraPoison>(); poison && poison->poison) {
				mix(poison->poison->GetLocalFormID());
			}
			if (auto text = a_list->GetByType<RE::ExtraTextDisplayData>(); text && text->customNameLength) {
				for (const auto c : std::string_view(text->displayName)) {
					mix(static_cast<unsigned char>(c));
				}
			}
			return key;
		}

		// GetInventory returns copied entries. Reacquire the live entry after every inventory mutation.
		RE::InventoryEntryData* LiveEntry(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_object)
		{
			const auto changes = a_ref->GetInventoryChanges();
			if (changes && changes->entryList) {
				for (const auto entry : *changes->entryList) {
					if (entry && entry->object == a_object) {
						return entry;
					}
				}
			}
			return nullptr;
		}

		void Transfer(RE::TESObjectREFR* a_from, RE::TESObjectREFR* a_to, RE::TESBoundObject* a_object, std::int32_t a_count)
		{
			while (a_count > 0) {
				const auto entry = LiveEntry(a_from, a_object);
				RE::ExtraDataList* extra = nullptr;
				if (entry && entry->extraLists) {
					for (auto list : *entry->extraLists) {
						if (list) {
							extra = list;
							break;
						}
					}
				}
				const auto count = extra ? std::clamp(extra->GetCount(), 1, a_count) : a_count;
				const auto before = entry ? entry->countDelta : 0;
				a_from->RemoveItem(a_object, count, RE::ITEM_REMOVE_REASON::kStoreInContainer, extra, a_to);
				a_count -= count;
				if (a_count > 0) {
					const auto after = LiveEntry(a_from, a_object);
					if (after && after->countDelta >= before) {
						break;  // A blocked stack must not cause repeated removal attempts in this frame.
					}
				}
			}
		}

		const RE::BGSEquipSlot* HandSlot(RE::TESBoundObject* a_object, bool a_left)
		{
			const auto weapon = a_object->As<RE::TESObjectWEAP>();
			const auto defaults = RE::BGSDefaultObjectManager::GetSingleton();
			if (!weapon || !defaults || weapon->GetEquipSlot() != defaults->GetObject(RE::DEFAULT_OBJECT::kEitherHandEquip)) {
				return nullptr;
			}
			return defaults->GetObject<RE::BGSEquipSlot>(a_left ? RE::DEFAULT_OBJECT::kLeftHandEquip : RE::DEFAULT_OBJECT::kRightHandEquip);
		}

		void RestoreSelections(RE::PlayerCharacter* a_player, const InventoryState& a_state)
		{
			const auto equip = RE::ActorEquipManager::GetSingleton();
			const auto changes = a_player->GetInventoryChanges();
			const auto inventory = a_player->GetInventoryCounts();
			for (const auto& item : a_state.selections) {
				const auto object = RE::TESForm::LookupByID<RE::TESBoundObject>(item.form);
				const auto found = inventory.find(object);
				if (!object || found == inventory.end() || found->second <= 0) {
					logger::warn("clear_inventory: skipped selection for {:08X}, item unavailable", item.form);
					continue;
				}
				auto entry = LiveEntry(a_player, object);
				const auto lists = entry ? entry->extraLists : nullptr;
				const auto match = item.Match(lists, found->second, Variant, [](RE::ExtraDataList* list) {
					return list->HasType<RE::ExtraWorn>() || list->HasType<RE::ExtraWornLeft>();
				});
				if (!match) {
					logger::warn("clear_inventory: skipped selection for {:08X}, variant {:08X} unavailable", item.form, item.variant);
					continue;
				}
				auto list = *match;
				// Pin plain copies in mixed stacks so EquipObject cannot choose a different variant.
				if (!list && (item.Favorite() || lists)) {
					if (!entry) {
						if (!changes) {
							continue;
						}
						entry = new RE::InventoryEntryData(object, 0);
						changes->AddEntryData(entry);
					}
					list = new RE::ExtraDataList();
					entry->AddExtraList(list);
				}
				if (item.Favorite() && changes && list) {
					if (!list->HasType<RE::ExtraHotkey>()) {
						changes->SetFavorite(entry, list);
					}
					if (auto key = list->GetByType<RE::ExtraHotkey>()) {
						key->hotkey = item.Hotkey() < 8 ? static_cast<RE::ExtraHotkey::Hotkey>(item.Hotkey()) : RE::ExtraHotkey::Hotkey::kUnbound;
					}
					a_player->AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
				}
				if (item.Worn() && equip) {
					const auto count = object->Is(RE::FormType::Ammo) ? found->second : 1;
					equip->EquipObject(a_player, object, list, count, HandSlot(object, item.Left()), false, false, false, true);
				}
			}
		}

		class ClearInventory final : public Effect
		{
		public:
			ClearInventory() :
				Effect({ "clear_inventory", "Nackter Wahnsinn", "Stripped Bare", Duration::kShort, 0.0f, "inventory", 4 })
			{}

			bool CanStart() override
			{
				const auto player = Game::Player();
				if (_state.chest || !player || !player->GetParentCell() || !player->Is3DLoaded()) {
					return false;
				}
				// Jail confiscation continues after the instant effect leaves the HUD.
				const auto& state = player->GetPlayerRuntimeData();
				return !state.currentPrisonFaction && !state.playerFlags.goToJailQueued && !state.playerFlags.servingJailTime && StorageBase();
			}

			void Start() override
			{
				const auto player = Game::Player();
				RE::TESObjectREFR::InventoryCountMap items;
				InventoryState snapshot;
				for (const auto& [object, data] : player->GetInventory()) {
					const auto& [count, entry] = data;
					if (!object || count <= 0 || !object->GetPlayable() || !entry || entry->IsQuestObject()) {
						continue;
					}
					items.emplace(object, count);
					if (entry->extraLists) {
						for (auto list : *entry->extraLists) {
							if (!list) {
								continue;
							}
							const auto key = list->GetByType<RE::ExtraHotkey>();
							snapshot.Remember(object->GetFormID(), Variant(list), list->HasType<RE::ExtraWorn>(),
								list->HasType<RE::ExtraWornLeft>(), key != nullptr, key ? key->hotkey.underlying() : InventoryState::kUnbound);
						}
					}
				}
				if (items.empty() || !snapshot.FitsRecord() || !CanStart()) {
					throw std::runtime_error("Cannot safely store the inventory");
				}
				const auto chest = player->PlaceObjectAtMe(StorageBase(), true);
				if (!chest || !chest->IsDynamicForm() || !chest->IsPersistent() || !chest->GetInventoryCounts().empty()) {
					Game::RemovePlaced(chest.get());
					throw std::runtime_error("Cannot create empty persistent inventory storage");
				}
				chest->Disable();
				snapshot.chest = chest->GetFormID();
				_state = std::move(snapshot);
				for (const auto& [object, count] : items) {
					Transfer(player, chest.get(), object, count);
				}
				if (chest->GetInventoryCounts() != items) {
					// The controller calls Stop on a failed start. Return anything already moved.
					throw std::runtime_error("Incomplete inventory transfer, returning stored items");
				}
				logger::info("clear_inventory: stored {} stacks in {:08X}", items.size(), _state.chest);
			}

			void Stop() override
			{
				if (!_state.chest || Game::IsWorldUnloading()) {
					_state = {};
					_pending = false;
					return;
				}
				const bool firstAttempt = !_pending;
				_pending = true;
				const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(_state.chest);
				const auto player = Game::Player();
				if (!player || !player->Is3DLoaded() || !player->GetInventoryChanges() || !RE::ActorEquipManager::GetSingleton() ||
					!chest || !chest->IsDynamicForm() || chest->IsDeleted() || !chest->GetBaseObject() ||
					chest->GetBaseObject()->GetFormID() != kStorageBase || !chest->GetInventoryChanges()) {
					if (firstAttempt) {
						logger::warn("clear_inventory: waiting to return items from {:08X}", _state.chest);
					}
					return;
				}
				const auto empty = InventoryState::ReturnItems(
					[chest] { return chest->GetInventoryCounts(); },
					[chest, player](auto object, auto count) { Transfer(chest, player, object, count); });
				if (!empty) {
					if (firstAttempt) {
						logger::warn("clear_inventory: items still in {:08X}, will retry", _state.chest);
					}
					return;
				}
				RestoreSelections(player, _state);
				Game::RemovePlaced(chest);
				logger::info("clear_inventory: returned items from {:08X}, {} saved selections", _state.chest, _state.selections.size());
				_state = {};
				_pending = false;
			}

			bool NeedsCleanup() const override { return _pending; }
			bool HasSaveData() const override { return _state.chest != 0; }
			std::size_t SaveFormStride(const SaveData&) const override { return InventoryState::kStride; }
			void WriteSaveData(SaveData& a_out) const override { _state.Write(a_out); }
			void RestoreAfterLoad(const SaveData& a_data) override
			{
				_state = InventoryState::Read(a_data);
				Stop();
			}

		private:
			InventoryState _state;
			bool _pending{};
		};
	}

	std::unique_ptr<Effect> MakeInventoryEffect() { return std::make_unique<ClearInventory>(); }
}

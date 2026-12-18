#pragma once

#include "src/shared/core/Config.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::server
{
	/// One sellable row in a vendor definition (M35.2).
	struct VendorItemDefinition
	{
		uint32_t itemId = 0;
		uint32_t buyPrice = 0;
		/// -1 = infinite stock (not tracked in runtime map).
		int32_t stock = -1;
	};

	/// Playtest ECO-07 (18/12/2026, décision Q3 b) : objet que le marchand RACHÈTE sans le
	/// vendre (butin lié à son métier : peaux à l'armurier-tanneur, défenses à l'artisan…).
	struct VendorBuybackDefinition
	{
		uint32_t itemId = 0;
		/// Prix payé au joueur par unité (bronze).
		uint32_t sellPrice = 0;
	};

	/// One vendor NPC shop table loaded from `config/vendors.json` (paths.content).
	struct VendorDefinition
	{
		uint32_t vendorId = 0;
		std::string displayName;
		std::string kind;
		std::vector<VendorItemDefinition> items;
		/// Clé facultative « buys » : rachat du butin selon le métier de la boutique.
		std::vector<VendorBuybackDefinition> buys;
	};

	/// Runtime stock for finite-quantity offers: key = (vendorId << 32) | itemId.
	class VendorStockBook final
	{
	public:
		/// Reset all finite stocks from catalog defaults.
		void ResetFromCatalog(const std::vector<VendorDefinition>& vendors);

		/// Remaining stock for finite items; nullopt = infinite.
		std::optional<uint32_t> GetRemaining(uint32_t vendorId, uint32_t itemId) const;

		/// Decrement one finite stack after a buy; returns false if would underflow.
		bool TryConsume(uint32_t vendorId, uint32_t itemId, uint32_t quantity, std::string& outError);

	private:
		std::unordered_map<uint64_t, uint32_t> m_remaining{};
	};

	/// Loads vendor definitions and resolves sell prices (25% buy default).
	class VendorCatalog final
	{
	public:
		VendorCatalog() = default;

		/// Load `config/vendors.json` under paths.content; falls back to one default vendor on failure.
		bool Load(const engine::core::Config& config);

		/// Return vendor by id or nullptr.
		const VendorDefinition* FindVendor(uint32_t vendorId) const;

		/// Find item row for a vendor+item pair.
		const VendorItemDefinition* FindVendorItem(uint32_t vendorId, uint32_t itemId) const;

		/// Prix de rachat d'un objet par ce marchand : ligne « buys » si présente, sinon
		/// ComputeSellPrice de sa ligne de vente ; nullopt si le marchand ne le prend pas.
		std::optional<uint32_t> FindSellBackPrice(uint32_t vendorId, uint32_t itemId) const;

		/// Default sell-back price: floor(25% of buy price); minimum 1 gold when buy_price > 0.
		static uint32_t ComputeSellPrice(uint32_t buyPrice);

		/// All loaded vendors (read-only) for stock book initialization.
		const std::vector<VendorDefinition>& GetVendors() const { return m_vendors; }

	private:
		void ApplyDefaultVendor();

		std::vector<VendorDefinition> m_vendors{};
	};
}

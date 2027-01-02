#pragma once

// CMB-09 / CMB-10 (02/01/2027) — réaction d'un PNJ paisible que l'on frappe.
//
// Décision du propriétaire : le PNJ demande d'abord gentiment d'arrêter, puis il s'enfuit ; s'il
// meurt, les gardes attaquent l'agresseur ; il revient après un délai réglable (30 s pour l'instant).
//
// Module PUR, testé en CI (npc_reaction_tests). Application : ServerAppNpcReactions.cpp.

#include <cstdint>
#include <string_view>

namespace engine::server::npc_reaction
{
	enum class Response : uint8_t
	{
		Warn, ///< il s'arrête, se tourne vers l'agresseur et lui demande d'arrêter
		Flee, ///< il appelle à l'aide et s'enfuit
	};

	/// Coups supportés avant la fuite.
	inline constexpr uint32_t kHitsBeforeFlee = 3u;
	/// Part des points de vie sous laquelle il fuit, même au premier coup.
	inline constexpr float kFleeHealthShare = 0.5f;

	/// \param hits coups reçus, celui-ci compris.
	constexpr Response Respond(uint32_t hits, uint32_t currentHealth, uint32_t maxHealth)
	{
		const bool weak = static_cast<float>(currentHealth) < kFleeHealthShare * static_cast<float>(maxHealth);
		return hits >= kHitsBeforeFlee || weak ? Response::Flee : Response::Warn;
	}

	/// Dégâts d'un coup de garde : ceux de sa fiche, ou une part des points de vie du joueur si
	/// elle est plus forte. Un garde reste ainsi dangereux à tous les niveaux.
	constexpr uint32_t GuardDamage(uint32_t sheetDamage, uint32_t playerMaxHealth, float share)
	{
		const uint32_t scaled = static_cast<uint32_t>(static_cast<float>(playerMaxHealth) * (share > 0.0f ? share : 0.0f) + 0.5f);
		return sheetDamage > scaled ? sheetDamage : scaled;
	}

	/// Répliques. \p seed varie d'un PNJ à l'autre : ils ne parlent pas tous d'une même voix.
	constexpr std::string_view WarnLine(uint32_t hits, uint64_t seed)
	{
		constexpr std::string_view kFirst[3] = {
			"Doucement ! Ne faites pas cela, s'il vous plaît.",
			"Hé ! Faites attention, vous allez blesser quelqu'un.",
			"Allons, rangez cette arme, je ne vous ai rien fait." };
		constexpr std::string_view kSecond[3] = {
			"Je vous en prie, arrêtez !",
			"Cela suffit, maintenant ! Laissez-moi tranquille.",
			"Encore ? Arrêtez, ou j'appelle la garde !" };
		return hits <= 1u ? kFirst[seed % 3u] : kSecond[seed % 3u];
	}

	constexpr std::string_view FleeLine(uint64_t seed)
	{
		constexpr std::string_view kLines[3] = { "À l'aide ! On m'agresse !", "À la garde ! À la garde !", "Au secours !" };
		return kLines[seed % 3u];
	}

	constexpr std::string_view GuardLine(uint64_t seed)
	{
		constexpr std::string_view kLines[3] = {
			"À l'assassin ! Arrêtez-le !", "Vous allez payer pour ce crime !", "Au nom du guet, plus un geste !" };
		return kLines[seed % 3u];
	}
}

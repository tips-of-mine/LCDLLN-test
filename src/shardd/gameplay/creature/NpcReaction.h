#pragma once

// CMB-09 / CMB-10 (02/01/2027) — réaction d'un PNJ paisible que l'on frappe.
//
// Décision du propriétaire : le PNJ demande d'abord gentiment d'arrêter, puis il s'enfuit ; s'il
// meurt, les gardes attaquent l'agresseur ; il revient après un délai réglable (30 s pour l'instant).
// CMB-11 : les gardes accourent dès l'appel à l'aide ; les poules ont un propriétaire, qui râle puis
// fait traiter le joueur de voleur.
//
// Module PUR, testé en CI (npc_reaction_tests). Application : ServerAppNpcReactions.cpp.

#include <cmath>
#include <cstddef>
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

	/// Coups à partir desquels les gardes accourus frappent, même si la victime vit encore.
	inline constexpr uint32_t kHitsBeforeGuardsStrike = 5u;
	constexpr bool GuardsStrike(uint32_t hits) { return hits >= kHitsBeforeGuardsStrike; }

	/// Direction de fuite : (ax, az), unitaire, s'éloigne de l'agresseur ; (gx, gz) mène au garde.
	/// Le résultat, unitaire, va vers le garde sans jamais revenir vers l'agresseur.
	inline void FleeTowards(float& ax, float& az, float gx, float gz)
	{
		const float g = std::sqrt(gx * gx + gz * gz);
		if (g < 3.0f)
			return; // déjà près de lui
		gx /= g; gz /= g;
		const float away = gx * ax + gz * az; // < 0 : le garde est derrière l'agresseur
		if (away < 0.0f) { gx -= away * ax; gz -= away * az; } // on le contourne par le côté
		const float x = 0.5f * ax + gx, z = 0.5f * az + gz;
		const float n = std::sqrt(x * x + z * z);
		if (n > 1e-3f) { ax = x / n; az = z / n; }
	}

	/// CMB-11 — bêtes d'élevage (poules) tuées devant témoin.
	enum class TheftResponse : uint8_t
	{
		Grumble,      ///< première : il râle
		CallGuards,   ///< deuxième (choix du propriétaire) : « Au voleur ! », les gardes accourent et menacent
		GuardsStrike, ///< ensuite : les gardes attaquent
	};

	/// Sans nouveau vol pendant ce délai, les précédents sont oubliés.
	inline constexpr uint32_t kTheftMemorySeconds = 600u;

	constexpr TheftResponse RespondToTheft(uint32_t thefts)
	{
		return thefts <= 1u ? TheftResponse::Grumble : thefts == 2u ? TheftResponse::CallGuards : TheftResponse::GuardsStrike;
	}

	constexpr std::string_view TheftLine(TheftResponse response, uint64_t seed)
	{
		constexpr std::string_view kLines[2][3] = {
			{ "Hé ! C'est ma poule !", "Laissez mes poules tranquilles, ou j'appelle la garde !", "Ma plus belle pondeuse ! Vous n'avez pas honte ?" },
			{ "Au voleur ! À la garde, au voleur !", "Voleur de poules ! Gardes, arrêtez-le !", "Au voleur ! Il décime mon poulailler !" } };
		return kLines[response == TheftResponse::Grumble ? 0u : 1u][seed % 3u];
	}

	constexpr std::string_view GuardTheftLine(bool warning, uint64_t seed)
	{
		constexpr std::string_view kWarn[3] = {
			"Voleur ! Encore une poule et je vous fais goûter de ma lame.", "Halte, voleur ! Laissez ces bêtes tranquilles.",
			"On se plaint d'un voleur de poules. C'est donc vous ?" };
		constexpr std::string_view kStrike[3] = {
			"Voleur ! On vous avait prévenu !", "Arrêtez ce voleur !", "Le guet ne tolère pas les voleurs !" };
		return warning ? kWarn[seed % 3u] : kStrike[seed % 3u];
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

	constexpr std::string_view GuardWarnLine(uint64_t seed)
	{
		constexpr std::string_view kLines[3] = {
			"Halte ! Laissez ces gens en paix !", "Que se passe-t-il ici ? Reculez !", "Encore un coup et vous aurez affaire au guet !" };
		return kLines[seed % 3u];
	}

	constexpr std::string_view GuardLine(uint64_t seed)
	{
		constexpr std::string_view kLines[3] = {
			"À l'assassin ! Arrêtez-le !", "Vous allez payer pour ce crime !", "Au nom du guet, plus un geste !" };
		return kLines[seed % 3u];
	}
}

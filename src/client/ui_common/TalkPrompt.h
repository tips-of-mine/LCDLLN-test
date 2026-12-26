#pragma once

// Playtest TXT-12 (25/12/2026, « E : parler à Armurier ») — invite d'interaction avec l'article
// contracté : « parler à l'armurier », « parler au garde du guet », « parler à la prêtresse ».
// Un nom qui ne commence pas par un métier ou un rôle connu (nom propre) garde « parler à <nom> ».
//
// Module PUR, header-only : testé en CI (window_open_order_tests, avec les autres règles d'interface).
// Accents des chaînes en échappements UTF-8 (inclus par EngineUpdateGameplay.cpp, voir TRV-11).

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace engine::client
{
	/// \param name nom UTF-8 du personnage (catalogue des créatures, `archetypes.json`).
	/// \return invite complète, touche comprise.
	inline std::string TalkPrompt(std::string_view name)
	{
		static constexpr std::array<std::string_view, 6> kElided{
			"Armurier", "Apothicaire", "Aubergiste", "Artisan", "Orc", "Intendant" };
		static constexpr std::array<std::string_view, 7> kFeminine{
			"Villageoise", "Pr\xC3\xAAtresse", "Patrouille", "Sylvaine", "Sentinelle", "Marchande", "Servante" };
		static constexpr std::array<std::string_view, 21> kMasculine{
			"Villageois", "Garde", "Marchand", "Voyageur", "Forgeron", "Ma\xC3\xAEtre", "Fossoyeur",
			"Sylvain", "Troqueur", "Nain", "N\xC3\xA9gociant", "Citoyen", "L\xC3\xA9gionnaire", "Colon", "Milicien",
			"Serviteur", "P\xC3\xA8lerin", "Capitaine", "Doyen", "Palefrenier", "Banquier" };
		const std::string_view first = name.substr(0, name.find(' '));
		const auto in = [first](const auto& list) { return std::find(list.begin(), list.end(), first) != list.end(); };
		const char* article = in(kElided) ? "\xC3\xA0 l'" : in(kFeminine) ? "\xC3\xA0 la " : in(kMasculine) ? "au " : nullptr;
		if (article == nullptr)
			return "E : parler \xC3\xA0 " + std::string(name);
		std::string lower(name);
		if (lower[0] >= 'A' && lower[0] <= 'Z') // initiales des listes : toutes en ASCII
			lower[0] = static_cast<char>(lower[0] - 'A' + 'a');
		return std::string("E : parler ") + article + lower;
	}
}

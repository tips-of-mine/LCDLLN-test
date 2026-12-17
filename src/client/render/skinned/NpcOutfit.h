#pragma once

// Playtest 17/12/2026 — habit des PNJ humains selon leur rôle.
//
// Tous les PNJ (villageois, gardes, marchands, doyen…) portaient l'habit vert du
// joueur. Le client choisit désormais une variante d'habit (texture recolorée par
// tools/asset_pipeline/characters/npc_outfits.py) d'après le nom et le rôle du PNJ.
// Fonctions pures : aucune dépendance Vulkan, testées par npc_outfit_tests.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace engine::render::skinned
{
	/// Famille d'habit d'un PNJ. `Default` = habit du joueur (aucune variante).
	enum class NpcOutfitKind : uint8_t
	{
		Default = 0,
		Guard,    ///< rouge sombre : gardes, capitaines, miliciens, soldats
		Merchant, ///< bleu : marchands, aubergistes, apothicaires
		Artisan,  ///< cuir brun : forgerons, armuriers, artisans
		Clergy,   ///< blanc cassé : prêtres, prêtresses, chamanes
		Noble,    ///< pourpre : doyens, chefs, seigneurs
		Commoner, ///< lin beige : villageois, habitants, colons, paysans
		Count
	};

	/// Nombre de familles avec variante (hors Default).
	inline constexpr std::size_t kNpcOutfitVariantCount = static_cast<std::size_t>(NpcOutfitKind::Count) - 1u;

	/// Famille d'habit d'après le nom et le rôle affichés du PNJ (« Garde du guet »,
	/// « Marchand », « Villageoise », « Doyen d'Orhendal »…). Insensible à la casse et
	/// aux accents français courants. Le rôle est examiné avant le nom (« Marn » /
	/// « Doyen d'Orhendal » → Noble). Aucun mot-clé reconnu → Default.
	/// \param name nom affiché (UTF-8), peut être vide.
	/// \param role sous-titre affiché (UTF-8), peut être vide.
	NpcOutfitKind NpcOutfitForRole(std::string_view name, std::string_view role);

	/// Chemin (relatif à paths.content) de la texture BaseColor de la variante, ou
	/// chaîne vide pour Default / Count.
	std::string NpcOutfitBaseColorPath(NpcOutfitKind kind);

	/// Texte minuscule ASCII : lettres accentuées françaises (é, è, ê, à, â, î, ï, ô,
	/// û, ù, ç, majuscules comprises) ramenées à leur lettre de base ; les autres
	/// octets non ASCII sont conservés. Exposé pour les tests.
	std::string FoldFrenchLower(std::string_view text);
}

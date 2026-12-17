#pragma once
// CharacterWindowLogic — règles d'affichage pures de la fenêtre Personnage (17/12/2026).
//
// Aucune dépendance ImGui ni réseau : testable sous Linux (character_window_logic_tests).
// Les renderers ne font que dessiner ce que ces fonctions décident.

#include "src/client/exploits/ExploitsUi.h"
#include "src/client/gameplay/ClassSkillCatalog.h"
#include "src/client/gameplay/SpellKitCatalog.h"
#include "src/client/skills/ClassSkillTreeUi.h"
#include "src/shared/items/ItemDefinition.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::client
{
	// --- Techniques -----------------------------------------------------------

	/// Kit effectif du joueur : techniques de départ de son profil PUIS techniques de classe
	/// apprises (arbitrage du 17/12/2026 : apprendre une technique ne retire plus celles de
	/// départ). L'ordre garde les touches 1 à 3 inchangées après le premier choix.
	/// \param classSkills catalogue de la classe (nullptr accepté).
	/// \param profileKit  kit du profil (nullptr accepté).
	std::vector<SpellDisplay> BuildEffectiveSpellKit(const std::string& classId,
		const std::vector<std::string>& knownSkillIds,
		const std::vector<ClassSkillDisplay>* classSkills,
		const std::vector<SpellDisplay>* profileKit);

	/// Nom affiché d'une classe (« pretre_lune_noire » → « Prêtre de la Lune Noire »). Une classe
	/// absente de la table est affichée avec son identifiant mis en forme (majuscule, espaces).
	std::string ClassDisplayName(std::string_view classId);

	// --- Arbre ------------------------------------------------------------------

	/// Nombre de niveaux où un choix de technique est ouvert et pas encore fait.
	uint32_t CountPendingSkillChoices(const ClassSkillTreeState& tree);
	/// Plus petit niveau où un choix est ouvert, 0 si aucun.
	uint32_t FirstPendingSkillLevel(const ClassSkillTreeState& tree);
	/// Nombre de niveaux affichés par page de l'arbre.
	inline constexpr uint32_t kSkillTreeLevelsPerPage = 12u;
	/// Page (0 = niveaux 1 à 12) contenant \p level.
	uint32_t SkillTreePageOf(uint32_t level);

	// --- Sac --------------------------------------------------------------------

	/// Filtre du sac (étiquettes au-dessus de la grille).
	enum class BagFilter : uint8_t { All, Weapons, Armor, Jewels, Consumables, Misc, Count };
	const char* BagFilterLabel(BagFilter f);
	/// Vrai si un objet de type \p type passe le filtre.
	bool MatchesBagFilter(BagFilter f, engine::items::ItemType type);

	/// Une ligne de comparaison entre un objet du sac et l'objet porté.
	struct StatDelta
	{
		std::string label;
		float value = 0.0f; ///< gain (> 0) ou perte (< 0) si on équipe l'objet.
		int decimals = 0;
	};
	/// Écarts non nuls (\p candidate moins \p worn), dans l'ordre d'affichage des attributs.
	std::vector<StatDelta> CompareBonus(const engine::items::StatBonus& candidate, const engine::items::StatBonus& worn);
	/// « +6 », « -1 », « +0,3 » (virgule décimale).
	std::string FormatDelta(const StatDelta& d);

	// --- Exploits ---------------------------------------------------------------

	/// Famille d'exploits (bloc de médaillons).
	struct ExploitFamily
	{
		std::string title;
		std::string subtitle;
		std::vector<const ExploitEntryView*> entries; ///< ordre du serveur ; non possédés.
		uint32_t unlocked = 0;
	};
	/// Range les exploits par famille d'après leur code ; famille vide = absente. Un code
	/// inconnu va dans « Hauts faits » : un nouvel exploit s'affiche sans modifier le client.
	std::vector<ExploitFamily> GroupExploits(const std::vector<ExploitEntryView>& entries);
	/// Libellé court d'un médaillon débloqué : nombre final du code (« bug_reports_010 » → « 10 »),
	/// "" si le code ne finit pas par un nombre.
	std::string ExploitMedalLabel(std::string_view code);
}

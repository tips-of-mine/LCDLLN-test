#pragma once

#include "src/shared/core/Config.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::client
{
	/// Combat SP3 — métadonnées d'affichage d'un sort (barre d'action / cast bar).
	/// Le client ne lit QUE l'affichage : la résolution des effets reste serveur.
	struct SpellDisplay
	{
		std::string spellId;
		std::string name;
		/// Slot de la barre d'action [1,4].
		uint32_t slot = 1;
		uint32_t castTimeMs = 0;
		uint32_t cooldownMs = 0;
		uint32_t resourceCostPercent = 0;
		/// Portée en mètres (0 = mêlée : portée d'attaque du personnage, 4 m par défaut côté serveur).
		/// Sert seulement à prévenir le joueur côté client ; le serveur reste l'autorité.
		float rangeMeters = 0.0f;
		/// true si le sort exige une cible ennemie (targetType SingleEnemy).
		bool needsEnemyTarget = false;
		/// Groupes SP1 — true si le sort vise un allié (targetType SingleAlly) :
		/// la barre d'action envoie alors l'allié sélectionné au cadre de groupe.
		bool targetsAlly = false;
		/// Playtest HUD-13 (18/12/2026) : true si le sort frappe une zone (targetType « Area… ») ;
		/// sert à choisir l'icône de repli d'une technique de départ (branche « aoe »).
		bool areaEffect = false;
		/// Chemin RELATIF (depuis paths.content) de l'icône, ou "" si aucune.
		/// Rempli pour les compétences de classe ("icons/skills/<classId>/<fichier>") ;
		/// vide pour les kits profil (pas d'icône). Repli texte si vide ou introuvable.
		std::string iconPath;
	};

	/// Combat SP3 — catalogue client des kits de sorts (même
	/// `game/data/gameplay/spells/*.json` que le serveur). Politique TOLÉRANTE :
	/// fichier absent/invalide = catalogue vide + LOG_WARN, la barre d'action est
	/// simplement masquée (le serveur reste l'autorité de toute façon).
	class SpellKitCatalog final
	{
	public:
		/// Charge tous les `gameplay/spells/*.json` depuis `paths.content`.
		/// Retourne false (catalogue vide) si rien n'est lisible — non bloquant.
		bool Init(const engine::core::Config& config);

		/// Retourne le kit d'un profil (sorts triés par slot), ou nullptr.
		const std::vector<SpellDisplay>* FindKit(std::string_view profile) const;

		/// Retourne le nom d'affichage d'un sort (tous kits confondus), ou
		/// l'identifiant brut si inconnu (catalogue désynchronisé).
		std::string ResolveSpellName(std::string_view spellId) const;

		/// Nombre de profils chargés (0 si le catalogue n'a pas pu être lu).
		size_t KitCount() const { return m_kits.size(); }

		/// Variante testable sans I/O : parse le JSON d'UN kit.
		bool LoadKitFromText(std::string_view jsonText, std::string& outError);

	private:
		std::unordered_map<std::string, std::vector<SpellDisplay>> m_kits;
	};
}

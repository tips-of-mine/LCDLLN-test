#pragma once

#include "src/shared/core/Config.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::client
{
	/// Combat SP1 — apparence client d'un archétype de créature, résolue depuis le
	/// même `game/data/creatures/archetypes.json` que le serveur. Le client ne
	/// consomme que name/level/model (les stats de combat restent l'autorité du
	/// serveur, jamais relues ici).
	struct CreatureAppearance
	{
		std::string name;
		uint32_t level = 1;
		/// Clé d'un set de mesh de race existant ("orcs", "humains", …) réutilisé
		/// pour le rendu du mob en attendant des assets créatures dédiés.
		std::string meshKey;
		float scale = 1.0f;
		/// 10/12/2026 — objet mobile (clé `model.prop`, ex. "chariot") : si non vide, l'entité
		/// est dessinée avec game/data/models/props/entities/<id>/<id>.glb au lieu d'un
		/// maillage de race (cf. EntityPropCatalog.h). `model.mesh` reste le repli d'un
		/// client plus ancien. Identifiant validé par IsValidEntityPropId.
		std::string propModel;
		/// Monde vivant — genre du mesh de race ("male" défaut, "female" si la
		/// variante Female_ est chargée ; sinon repli male par GetRaceMesh).
		std::string gender = "male";
		/// PNJ d'ambiance (behavior.kind = ambient) : plaque neutre (sans PV ni
		/// niveau), non ciblable en combat, parlable si dialogue/talkTarget.
		bool ambient = false;
		/// Playtest ORH-23 (20/12/2026) — `behavior.attackable` (défaut : !ambient). Faux pour les
		/// poules : jamais ciblées au Tab (le serveur refuse l'attaque).
		bool attackable = true;
		/// FIX.10 — créature de catégorie « animal » (archetypes.json : "category":
		/// "animal") : plaque masquée sauf sélection, visible sans sélection pour les
		/// classes qui sentent les animaux (chasseur). Faux pour les autres mobs.
		bool animal = false;
		/// Sous-titre affiché sous le nom (ex. « Garde de la cité »).
		std::string role;
		/// Arbre de dialogue `game/data/dialogues/<id>.json` ouvert avec E.
		std::string dialogueId;
		/// Cible Talk envoyée au shard (ex. "vendor:1" : ouvre la boutique).
		std::string talkTarget;
		/// Seconde carte (Les Enfers) — races que ce PNJ attaque à vue
		/// (behavior.hostileToRaces, ex. gardes de la Légion contre les humains) :
		/// pour un personnage de ces races, plaque d'ennemi et ciblage au Tab.
		std::vector<std::string> hostileToRaces;

		/// Vrai si ce PNJ est hostile à la race \p raceId (identifiant exact).
		bool IsHostileToRace(std::string_view raceId) const
		{
			if (raceId.empty())
				return false;
			for (const std::string& race : hostileToRaces)
				if (race == raceId)
					return true;
			return false;
		}
		/// Lore v1.0.149 (Lune) — factions épargnées (behavior.hostileExceptFactions) : non vide =
		/// hostile à tout personnage dont la faction de jeu n'est pas listée (garde lunaire).
		std::vector<std::string> hostileExceptFactions;

		/// v1.0.149 — vrai si ce PNJ est hostile à un personnage de race \p raceId et de faction
		/// \p factionId : race hostile, ou faction hors de hostileExceptFactions (même règle que
		/// CreatureArchetype::IsHostileTo côté shard).
		bool IsHostileTo(std::string_view raceId, std::string_view factionId) const
		{
			if (IsHostileToRace(raceId))
				return true;
			if (hostileExceptFactions.empty())
				return false;
			for (const std::string& faction : hostileExceptFactions)
				if (faction == factionId)
					return false;
			return true;
		}
	};

	/// Combat SP1 — catalogue client des archétypes de créatures (lecture seule,
	/// chargé une fois au boot). Politique TOLÉRANTE, contrairement au serveur :
	/// fichier absent/invalide = catalogue vide + LOG_WARN ; les mobs sont alors
	/// rendus avec le fallback (mesh humains, nom générique "Creature <id>").
	class CreatureCatalog final
	{
	public:
		/// Charge `creatures/archetypes.json` depuis `paths.content`. Retourne
		/// false (catalogue laissé vide) si le fichier est absent ou invalide —
		/// non bloquant côté client. Main thread uniquement (pas de verrou).
		bool Init(const engine::core::Config& config);

		/// Retourne l'apparence de l'archétype, ou nullptr s'il est inconnu.
		const CreatureAppearance* Find(uint32_t archetypeId) const;

		/// Nombre d'archétypes chargés (0 si le catalogue n'a pas pu être lu).
		size_t Count() const { return m_appearances.size(); }

		/// Variante testable sans I/O : parse et valide un texte JSON en mémoire.
		/// Remplace le contenu courant en cas de succès ; vide + outError sinon.
		bool LoadFromText(std::string_view jsonText, std::string& outError);

	private:
		std::unordered_map<uint32_t, CreatureAppearance> m_appearances;
	};
}

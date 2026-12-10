#pragma once
// Objets mobiles du monde (10/12/2026) — chariot d'escorte, reliquaire d'opération.
//
// Un archétype de créature peut déclarer "model": { "prop": "<id>" } (creatures/
// archetypes.json) : le client ne le dessine alors pas avec un maillage de race, mais avec
// l'objet game/data/models/props/entities/<id>/<id>.glb, qu'il déplace et tourne comme
// une créature (même chemin de rendu que le bateau des lignes maritimes). Ces fichiers
// sont FABRIQUÉS par tools/asset_pipeline/entity_props/build_entity_props.py à partir
// d'un décor existant ; le fichier voisin <id>.materials.json donne les textures de
// chaque matériau et la sphère englobante de l'objet.
//
// Module pur (aucun accès au disque ni à Vulkan) : testé par entity_prop_catalog_tests.
// Documentation : docs/world/BOITE_A_OUTILS.md (§ objets mobiles).

#include <string>
#include <string_view>
#include <vector>

namespace engine::client
{
	/// Textures d'un matériau de l'objet (chemins relatifs à `paths.content` ; vide = absente).
	struct EntityPropMaterial
	{
		std::string name;      ///< nom du matériau dans le .glb
		std::string baseColor; ///< couleur (sRGB)
		std::string normal;    ///< relief
		std::string orm;       ///< occlusion, rugosité, métal
	};

	/// Contenu du fichier voisin <id>.materials.json d'un objet mobile.
	struct EntityPropInfo
	{
		std::vector<EntityPropMaterial> materials;
		/// Sphère englobante : centre à \ref boundCenterY au-dessus de l'origine, rayon \ref boundRadius (m).
		float boundCenterY = 1.0f;
		float boundRadius = 2.0f;
	};

	/// Nombre maximal de matériaux lus par objet.
	inline constexpr int kMaxEntityPropMaterials = 16;

	/// Vrai si \p id est un identifiant d'objet mobile valide : 1 à 32 caractères parmi
	/// a-z, 0-9 et « _ ». (L'identifiant devient un nom de dossier : rien d'autre n'est admis.)
	bool IsValidEntityPropId(std::string_view id);

	/// Chemin du .glb de l'objet \p id, relatif à `paths.content`.
	std::string EntityPropGlbPath(std::string_view id);

	/// Chemin du fichier voisin de l'objet \p id, relatif à `paths.content`.
	std::string EntityPropSidecarPath(std::string_view id);

	/// Lit un fichier voisin (schema_version 1). Un matériau sans nom est ignoré ; des
	/// bornes absentes ou invalides gardent les valeurs par défaut.
	/// \return false (\p out inchangé) si le JSON est invalide ou la version inattendue.
	bool ParseEntityPropSidecar(std::string_view json, EntityPropInfo& out, std::string& outError);
}

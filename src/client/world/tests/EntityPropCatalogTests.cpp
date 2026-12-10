// Objets mobiles du monde (10/12/2026) — tests de EntityPropCatalog et contrôle des
// fichiers livrés : chaque archétype "model.prop" de creatures/archetypes.json a son
// objet (un .glb à un os, lu par le vrai chargeur du client), et chaque matériau de
// l'objet a ses textures sur le disque. S'exécute depuis la racine du dépôt (CTest).
#include "src/client/render/skinned/SkinnedMeshLoader.h"
#include "src/client/world/CreatureCatalog.h"
#include "src/client/world/EntityPropCatalog.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

namespace
{
	int g_fail = 0;

	void Check(bool ok, const char* what)
	{
		if (!ok)
		{
			std::printf("ECHEC : %s\n", what);
			++g_fail;
		}
	}

	std::string ReadFile(const std::string& path)
	{
		std::ifstream in(path, std::ios::binary);
		std::ostringstream out;
		out << in.rdbuf();
		return out.str();
	}
}

int main()
{
	using namespace engine::client;

	// --- Identifiants : un nom de dossier, rien d'autre.
	Check(IsValidEntityPropId("chariot") && IsValidEntityPropId("reliquaire_2"), "identifiants valides");
	Check(!IsValidEntityPropId("") && !IsValidEntityPropId("../x") && !IsValidEntityPropId("Chariot")
		&& !IsValidEntityPropId("a/b") && !IsValidEntityPropId("a.b") && !IsValidEntityPropId(std::string(33, 'a')),
		"identifiants refuses (vide, chemin, majuscule, point, trop long)");
	Check(EntityPropGlbPath("chariot") == "models/props/entities/chariot/chariot.glb", "chemin du .glb");
	Check(EntityPropSidecarPath("chariot") == "models/props/entities/chariot/chariot.materials.json", "chemin du fichier voisin");

	// --- Fichier voisin.
	{
		EntityPropInfo info;
		std::string error;
		Check(ParseEntityPropSidecar(R"({ "schema_version": 1, "bounds": { "center_y": 0.7, "radius": 2.4 },
		  "materials": [ { "name": "Bois", "base_color": "meshes/props/bois.png", "normal": "meshes/props/bois_n.png", "orm": "" },
		                 { "name": "", "base_color": "ignore.png" },
		                 { "name": "Fer", "base_color": "meshes/props/fer.png" } ] })", info, error), "fichier voisin lu");
		Check(info.materials.size() == 2 && info.materials[0].name == "Bois" && info.materials[0].normal == "meshes/props/bois_n.png"
			&& info.materials[0].orm.empty() && info.materials[1].name == "Fer", "materiaux lus, materiau sans nom ignore");
		Check(info.boundCenterY == 0.7f && info.boundRadius == 2.4f, "sphere englobante lue");
		EntityPropInfo kept;
		kept.boundRadius = 9.0f;
		Check(!ParseEntityPropSidecar("{ pas du json", kept, error) && kept.boundRadius == 9.0f, "JSON invalide refuse, sortie inchangee");
		Check(!ParseEntityPropSidecar(R"({ "schema_version": 2, "materials": [] })", kept, error), "version inattendue refusee");
		EntityPropInfo defaults;
		Check(ParseEntityPropSidecar(R"({ "schema_version": 1, "bounds": { "center_y": 0.5, "radius": -3 } })", defaults, error)
			&& defaults.boundRadius == 2.0f && defaults.materials.empty(), "rayon invalide : valeur par defaut");
	}

	// --- Clé model.prop du catalogue des créatures.
	{
		CreatureCatalog catalog;
		std::string error;
		Check(catalog.LoadFromText(R"({ "archetypes": [
		  { "id": 1, "name": "Chariot", "level": 1, "model": { "mesh": "humains", "prop": "chariot" } },
		  { "id": 2, "name": "Piege", "level": 1, "model": { "mesh": "humains", "prop": "../secret" } },
		  { "id": 3, "name": "Loup", "level": 1, "model": { "mesh": "humains" } } ] })", error), "catalogue lu");
		Check(catalog.Find(1) && catalog.Find(1)->propModel == "chariot" && catalog.Find(1)->meshKey == "humains", "model.prop lu, model.mesh garde");
		Check(catalog.Find(2) && catalog.Find(2)->propModel.empty(), "model.prop invalide ignore");
		Check(catalog.Find(3) && catalog.Find(3)->propModel.empty(), "sans model.prop : creature ordinaire");
	}

	// --- Fichiers livrés.
	{
		const std::string content = "game/data/";
		CreatureCatalog catalog;
		std::string error;
		const bool loaded = catalog.LoadFromText(ReadFile(content + "creatures/archetypes.json"), error);
		Check(loaded, "creatures/archetypes.json lu par le client");
		std::set<std::string> props;
		for (uint32_t id = 1; loaded && id < 100000u; ++id)
			if (const CreatureAppearance* a = catalog.Find(id); a != nullptr && !a->propModel.empty())
				props.insert(a->propModel);
		Check(props.count("chariot") == 1 && props.count("reliquaire") == 1, "archetypes du chariot et du reliquaire declares");
		for (const std::string& prop : props)
		{
			const std::string label = "objet mobile '" + prop + "'";
			const auto cpu = engine::render::skinned::SkinnedMeshLoader::LoadCpuOnlyForTests(content + EntityPropGlbPath(prop));
			Check(cpu.has_value(), (label + " : .glb lu par le chargeur du client").c_str());
			if (!cpu)
				continue;
			Check(cpu->skeleton.bones.size() == 1 && !cpu->vertices.empty() && !cpu->indices.empty() && !cpu->submeshes.empty(),
				(label + " : un os, de la geometrie, des sous-maillages").c_str());
			bool rigid = true;
			for (const auto& v : cpu->vertices)
				rigid = rigid && v.boneIndices[0] == 0 && v.weights[0] == 1.0f;
			Check(rigid, (label + " : tous les sommets lies a l'os unique").c_str());
			EntityPropInfo info;
			Check(ParseEntityPropSidecar(ReadFile(content + EntityPropSidecarPath(prop)), info, error),
				(label + " : fichier voisin lu").c_str());
			Check(info.boundRadius > 0.2f && info.boundRadius < 20.0f, (label + " : sphere englobante plausible").c_str());
			for (const auto& sub : cpu->submeshes)
			{
				const EntityPropMaterial* found = nullptr;
				for (const EntityPropMaterial& m : info.materials)
					if (m.name == sub.materialName)
						found = &m;
				Check(found != nullptr && !found->baseColor.empty() && std::filesystem::exists(content + found->baseColor),
					(label + " : materiau '" + sub.materialName + "' avec sa texture de couleur").c_str());
				if (found != nullptr && !found->normal.empty())
					Check(std::filesystem::exists(content + found->normal), (label + " : texture de relief presente").c_str());
				if (found != nullptr && !found->orm.empty())
					Check(std::filesystem::exists(content + found->orm), (label + " : texture ORM presente").c_str());
			}
		}
	}

	if (g_fail == 0) std::printf("entity_prop_catalog_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}

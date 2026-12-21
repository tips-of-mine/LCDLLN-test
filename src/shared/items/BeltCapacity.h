#pragma once
// Ceinture : capacité selon la ceinture portée et cases visibles (règles pures, en-tête seul).
//
// Partagé par le shard (ServerApp::BeltCapacity / SendBeltLayout) et par les tests : un
// changement de ceinture (4 -> 6 -> 8 cases) garde le contenu des premières cases, ajoute des
// cases vides, et une ceinture plus petite masque les cases en trop sans les effacer (demande
// de Hubert du 21/12/2026 : test du passage 4 -> 6 -> 8 cases).

#include "src/shared/items/ItemDefinition.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::items
{
	/// Nombre de cases actives de la ceinture \p waistDef portée en slot Waist : son
	/// `belt_slots` borné à [kBeltSlotsDefault, kBeltSlotsMax] ; 0 sans ceinture (nullptr) ou si
	/// l'objet n'est pas une ceinture.
	inline std::uint8_t BeltCapacityOf(const ItemDefinition* waistDef)
	{
		if (waistDef == nullptr || waistDef->beltSlots == 0u)
			return 0u;
		return std::clamp<std::uint8_t>(waistDef->beltSlots, kBeltSlotsDefault, kBeltSlotsMax);
	}

	/// Cases envoyées au client : exactement \p capacity cases, le contenu stocké des premières
	/// cases d'abord, puis des cases vides. Le contenu au-delà de la capacité reste stocké côté
	/// serveur (\p storedLayout inchangé) mais n'est ni envoyé ni activable.
	inline std::vector<std::string> VisibleBeltLayout(const std::vector<std::string>& storedLayout, std::uint8_t capacity)
	{
		std::vector<std::string> visible = storedLayout;
		visible.resize(capacity);
		return visible;
	}
}

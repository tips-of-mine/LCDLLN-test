// ConsumableEffectLibrary — implémentation. Voir le header.

#include "src/shardd/gameplay/items/ConsumableEffectLibrary.h"

namespace engine::server
{
	namespace
	{
		constexpr ConsumableEffectDef kConsumables[] = {
			// 2002 Minor Potion — le grand classique : soin instantané 35 %.
			{ 2002u, 35.0f, "", SpellEffectType::BuffDamagePercent, 0.0f, 0u,
			  "Vous buvez la potion mineure : +35 % de PV." },
			// 2003 Potion de soin moyenne — vendue et fabriquée, elle n'avait aucun effet.
			{ 2003u, 55.0f, "", SpellEffectType::BuffDamagePercent, 0.0f, 0u,
			  "Vous buvez la potion de soin : +55 % de PV." },
			// CMB-11 (02/01/2027) — volaille cuite au feu.
			{ 6009u, 20.0f, "", SpellEffectType::BuffDamagePercent, 0.0f, 0u,
			  "Vous mangez le poulet rôti : +20 % de PV." },
			// Métiers (17/12/2026) — produits de l'alchimie.
			{ 7201u, 0.0f, "", SpellEffectType::BuffDamagePercent, 0.0f, 0u,
			  "Vous buvez la potion de ressource : +35 % de ressource.", 35.0f },
			{ 7202u, 0.0f, "elixir_force", SpellEffectType::BuffDamagePercent, 10.0f, 600000u,
			  "Vous buvez l'élixir de force : +10 % de dégâts pendant 10 minutes." },
		};
	}

	const ConsumableEffectDef* FindConsumableEffect(uint32_t itemId)
	{
		for (const ConsumableEffectDef& def : kConsumables)
		{
			if (def.itemId == itemId) return &def;
		}
		return nullptr;
	}
}

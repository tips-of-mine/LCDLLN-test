#pragma once

// Playtest ORA-57 (23/12/2026, « à 22 h, la salle de l'Oracle est presque noire »).
//
// Plafond d'exposition dans une salle close (zone d'ambiance très sombre : salle de l'Oracle, salle
// des Échos). La nuit, l'exposition est plafonnée bas (exposure.night_max) pour garder la nuit
// noire ; ce plafond s'appliquait aussi dans la salle, qui a pourtant sa propre lumière (cristaux,
// torches) à toute heure. Dans une salle close le plafond est désormais celui de l'intérieur, de jour
// comme de nuit ; et en y entrant de nuit l'œil, habitué au noir, est ébloui un instant puis s'habitue.
//
// Module PUR, testé en CI (aerial_fog_range_tests).

#include <algorithm>
#include <cmath>

namespace engine::render
{
	/// Assombrissement de zone (cœur) à partir duquel une zone est une salle close : le gouffre
	/// (0,75) et les sous-bois (0,65), à ciel ouvert, n'en sont pas. Mêmes bornes que lighting.frag.
	inline constexpr float kInteriorDarknessFrom = 0.78f;
	inline constexpr float kInteriorDarknessTo = 0.88f;
	/// Durée caractéristique (s) et force de l'éblouissement en entrant de nuit.
	inline constexpr float kInteriorGlareDecayS = 2.5f;
	inline constexpr float kInteriorGlareBoost = 0.7f;

	/// Part « salle close » [0, 1] pour un assombrissement \p darkness (lissé) au joueur.
	inline float InteriorFactor(float darkness)
	{
		const float t = std::clamp((darkness - kInteriorDarknessFrom) / (kInteriorDarknessTo - kInteriorDarknessFrom), 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}

	/// État de l'adaptation (un par caméra).
	struct InteriorEyeAdaptation
	{
		bool inside = false;
		float glare = 0.0f; ///< éblouissement restant [0, 1]

		struct Result
		{
			float maxExposure;  ///< plafond d'exposition
			float speedUp;      ///< vitesse de montée de l'exposition (1/s)
		};

		/// À appeler une fois par image.
		/// \param nightK       0 = jour, 1 = nuit ; \param outdoorMax plafond en extérieur (heure comprise) ;
		/// \param interiorMax  plafond en intérieur ; \param speedDark vitesse d'adaptation à l'obscurité.
		Result Update(float dt, float darkness, float nightK, float outdoorMax, float interiorMax, float speedDark)
		{
			const float k = InteriorFactor(darkness);
			if (!inside && k > 0.5f) { inside = true; glare = std::clamp(nightK, 0.0f, 1.0f); }
			else if (inside && k < 0.1f) { inside = false; glare = 0.0f; }
			glare *= std::exp(-std::max(dt, 0.0f) / kInteriorGlareDecayS);
			// Zone sombre à ciel ouvert : comportement d'avant (plafond seulement abaissé).
			const float openMax = outdoorMax + (std::min(outdoorMax, interiorMax) - outdoorMax) * std::clamp(darkness, 0.0f, 1.0f);
			const float roomMax = interiorMax * (1.0f + kInteriorGlareBoost * glare);
			return { openMax + (roomMax - openMax) * k, speedDark + (4.0f - speedDark) * glare };
		}
	};
}

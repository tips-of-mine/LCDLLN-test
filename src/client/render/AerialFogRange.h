#pragma once

// Playtest RND-09 (23/12/2026, « vu de haut, le relief s'arrête et laisse voir une mer tout autour »).
//
// Portée du fondu atmosphérique d'une caméra en altitude. Le brouillard est une couche proche du
// sol : la hauteur de la caméra repousse son début et sa fin d'autant (TRV-13). Mais la fin du fondu
// dépassait alors la distance de dessin du relief : son bord restait net, et l'eau (qui n'a pas de
// brume) apparaissait au-delà. La fin est désormais bornée au bord du relief dessiné, et
// \c highHaze (0 au sol, 1 en vol) dit à l'eau et au bas du ciel de prendre part au même fondu.
// Au sol rien ne change (horizon de la mer net : MER-03, MER-06, MER-07).
//
// Module PUR, testé en CI (aerial_fog_range_tests).

#include <algorithm>
#include <cmath>

namespace engine::render
{
	/// Fondu atmosphérique résolu pour une image.
	struct AerialFogRange
	{
		float startM = 0.0f;   ///< rayon clair (m, distance 3D à la caméra)
		float endM = 0.0f;     ///< fondu total (m)
		float highHaze = 0.0f; ///< part [0, 1] du fondu appliquée à l'eau et au bas du ciel
	};

	/// Hauteurs (m au-dessus du sol) entre lesquelles l'eau et le bas du ciel rejoignent la brume.
	inline constexpr float kHighHazeFromM = 60.0f;
	inline constexpr float kHighHazeToM = 200.0f;

	/// \param startM, endM    portée au sol (déjà bornée par le préréglage graphique).
	/// \param aboveM          hauteur de la caméra au-dessus du terrain (m).
	/// \param terrainDrawM    distance HORIZONTALE de dessin du relief (m ; 0 = illimitée).
	/// \param farM            plan lointain de la caméra (m ; 0 = ignoré).
	inline AerialFogRange ResolveAerialFogRange(float startM, float endM, float aboveM, float terrainDrawM, float farM)
	{
		AerialFogRange r{ startM, endM, 0.0f };
		if (endM <= startM) return r;
		const float above = std::clamp(aboveM, 0.0f, 2000.0f);
		if (above <= 20.0f) return r;
		r.startM += above - 20.0f;
		r.endM += above - 20.0f;
		// Bord du relief vu d'en haut : distance 3D (le sol à l'aplomb reste clair, TRV-13).
		float limit = terrainDrawM > 0.0f ? std::sqrt(terrainDrawM * terrainDrawM + above * above) : r.endM;
		if (farM > 0.0f) limit = std::min(limit, std::max(farM, above * 1.1f));
		if (r.endM > limit)
		{
			r.endM = limit;
			r.startM = std::min(r.startM, above + 0.4f * (limit - above));
		}
		const float t = std::clamp((above - kHighHazeFromM) / (kHighHazeToM - kHighHazeFromM), 0.0f, 1.0f);
		r.highHaze = t * t * (3.0f - 2.0f * t);
		return r;
	}
}

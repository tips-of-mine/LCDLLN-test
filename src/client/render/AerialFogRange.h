#pragma once

// Playtest RND-09 (23/12/2026, « vu de haut, le relief s'arrête et laisse voir une mer tout autour »).
//
// Portée du fondu atmosphérique d'une caméra en altitude. Le brouillard est une couche proche du
// sol : la hauteur de la caméra repousse son début et sa fin d'autant (TRV-13). Mais la fin du fondu
// dépassait alors la distance de dessin du relief : son bord restait net, et l'eau (qui n'a pas de
// brume) apparaissait au-delà. La fin est désormais bornée au bord du relief dessiné, et
// \c highHaze (0 au sol, 1 en vol) dit à l'eau et au bas du ciel de prendre part au même fondu.
// Au bord de la mer rien ne change (horizon net : MER-03, MER-06, MER-07).
//
// Playtest du 25/12/2026 (RND-09 toujours présent au sol à l'Oracle, à Kendrhir et à Feyhin) : la
// hauteur était mesurée au-dessus du terrain SOUS la caméra ; debout sur un plateau, elle valait
// 2 m et le bas du ciel restait couleur de mer derrière le bord du relief. À l'intérieur des
// terres (\p landShare), l'eau et le bas du ciel prennent désormais la brume même au sol.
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
	/// \param landShare       part de terre au bord du relief affiché (LandShareAroundCamera) : 1 à
	///                        l'intérieur des terres, 0 quand la mer est en vue.
	/// \param farM            plan lointain de la caméra (m ; 0 = ignoré).
	inline AerialFogRange ResolveAerialFogRange(float startM, float endM, float aboveM, float terrainDrawM, float farM,
		float landShare = 0.0f)
	{
		const float land = std::clamp(landShare, 0.0f, 1.0f);
		AerialFogRange r{ startM, endM, land };
		if (endM <= startM) { r.highHaze = 0.0f; return r; }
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
		r.highHaze = std::max(land, t * t * (3.0f - 2.0f * t));
		return r;
	}

	/// RND-09 (25/12/2026) — part de terre autour de la caméra : 1 si aucun point sondé n'est sous la
	/// mer, 0 dès qu'un dixième l'est (la mer se voit alors : son horizon doit rester net).
	/// \param groundY    hauteur du sol (m) en (x, z).
	/// \param seaLevelY  niveau de la mer (m).
	/// \param reachM     distance du bord du relief affiché (m) ; sondes à 40, 70 et 100 %.
	template <class GroundFn>
	float LandShareAroundCamera(GroundFn&& groundY, float camX, float camZ, float seaLevelY, float reachM)
	{
		constexpr int kDirections = 24;
		int sea = 0, total = 0;
		for (int d = 0; d < kDirections; ++d)
		{
			const float a = 6.2831853f * static_cast<float>(d) / static_cast<float>(kDirections);
			for (const float k : { 0.4f, 0.7f, 1.0f })
			{
				++total;
				if (groundY(camX + std::cos(a) * reachM * k, camZ + std::sin(a) * reachM * k) < seaLevelY - 0.5f)
					++sea;
			}
		}
		const float t = std::clamp(static_cast<float>(sea) / static_cast<float>(total) / 0.1f, 0.0f, 1.0f);
		return 1.0f - t * t * (3.0f - 2.0f * t);
	}
}

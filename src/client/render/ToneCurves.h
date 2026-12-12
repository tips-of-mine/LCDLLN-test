#pragma once

// Rendu naturel (12/12/2026) — courbes de tonemapping, version CPU de référence.
//
// Copie fidèle, en C++, des fonctions de game/data/shaders/tonemap.frag. Elle sert :
//   - aux tests unitaires (tests/ToneCurvesTests.cpp) : monotonie, absence de NaN,
//     gris moyen de la nouvelle courbe aligné sur l'ancienne ;
//   - au calibrage d'exposition AgxExposureMatch (même luminosité des tons moyens que
//     l'ancienne chaîne ACES Narkowicz + gamma 2,2, pour que l'exposition automatique
//     et les réglages de zone existants restent valables), appelé côté moteur.
// Toute modification de tonemap.frag doit être reportée ici (et inversement).
//
// AgX : transformée d'affichage de Troy Sobotka (Blender 4), dans sa forme « minimale »
// publiée par Benjamin Wrensch (2023) : matrice d'entrée, encodage log2 sur
// [-12,47 ; +4,03] EV, polynôme de contraste, matrice de sortie. Contrairement à l'ACES
// approché, elle désature progressivement les hautes lumières au lieu de décaler les
// teintes (feux et magie ne virent plus au jaune, ciels clairs ne tournent pas au cyan).

#include <algorithm>
#include <cmath>

namespace engine::render::tone
{
	/// Couleur RVB linéaire (ou encodée selon l'étape).
	struct Rgb
	{
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
	};

	/// Luminance Rec.709 d'une couleur linéaire.
	inline float Luma(const Rgb& c)
	{
		return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
	}

	/// Ancienne courbe : ACES filmique approché (Krzysztof Narkowicz, 2015), linéaire -> [0,1].
	inline float AcesNarkowicz(float x)
	{
		const float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
		return std::clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0f, 1.0f);
	}

	/// Ancienne sortie complète d'un canal : ACES puis gamma 2,2.
	inline float LegacyDisplay(float x)
	{
		return std::pow(AcesNarkowicz(x), 1.0f / 2.2f);
	}

	/// Encodage sRGB exact (IEC 61966-2-1) d'une valeur linéaire [0,1].
	inline float SrgbEncode(float x)
	{
		x = std::clamp(x, 0.0f, 1.0f);
		return (x <= 0.0031308f) ? 12.92f * x : 1.055f * std::pow(x, 1.0f / 2.4f) - 0.055f;
	}

	/// Polynôme de contraste par défaut d'AgX (approximation de la courbe de Blender).
	inline float AgxContrast(float x)
	{
		const float x2 = x * x;
		const float x4 = x2 * x2;
		return 15.5f * x4 * x2 - 40.14f * x4 * x + 31.96f * x4 - 6.868f * x2 * x + 0.4298f * x2 + 0.1191f * x - 0.00232f;
	}

	/// « Look » AgX (ASC-CDL simplifié) appliqué dans l'espace encodé.
	/// \param power  Puissance (> 1 : plus de contraste, 1 = neutre).
	/// \param sat    Saturation (1 = neutre).
	inline Rgb AgxLook(Rgb c, float power, float sat)
	{
		c.r = std::pow((std::max)(c.r, 0.0f), power);
		c.g = std::pow((std::max)(c.g, 0.0f), power);
		c.b = std::pow((std::max)(c.b, 0.0f), power);
		// Luminance de l'espace AgX (mêmes poids que Blender pour le look).
		const float l = 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
		return { l + sat * (c.r - l), l + sat * (c.g - l), l + sat * (c.b - l) };
	}

	/// AgX complet : linéaire scène -> valeur affichée sRGB [0,1].
	/// \param power,sat  Look (1, 1 = AgX de base).
	inline Rgb AgxDisplay(Rgb in, float power = 1.0f, float sat = 1.0f)
	{
		// Matrice d'entrée (colonnes comme le mat3 GLSL : out = M * in).
		const float m[9] = { 0.842479062253094f, 0.0423282422610123f, 0.0423756549057051f,
		                     0.0784335999999992f, 0.878468636469772f, 0.0784336f,
		                     0.0792237451477643f, 0.0791661274605434f, 0.879142973793104f };
		Rgb v{ m[0] * in.r + m[3] * in.g + m[6] * in.b,
		       m[1] * in.r + m[4] * in.g + m[7] * in.b,
		       m[2] * in.r + m[5] * in.g + m[8] * in.b };
		const float minEv = -12.47393f, maxEv = 4.026069f;
		auto enc = [&](float x) {
			x = std::clamp(std::log2((std::max)(x, 1e-10f)), minEv, maxEv);
			return AgxContrast((x - minEv) / (maxEv - minEv));
		};
		v = { enc(v.r), enc(v.g), enc(v.b) };
		v = AgxLook(v, power, sat);
		// Matrice de sortie, retour au linéaire (gamma 2,2 de la courbe), puis sRGB exact.
		const float mi[9] = { 1.19687900512017f, -0.0528968517574562f, -0.0529716355144438f,
		                      -0.0980208811401368f, 1.15190312990417f, -0.0980434501171241f,
		                      -0.0990297440797205f, -0.0989611768448433f, 1.15107367264116f };
		Rgb o{ mi[0] * v.r + mi[3] * v.g + mi[6] * v.b,
		       mi[1] * v.r + mi[4] * v.g + mi[7] * v.b,
		       mi[2] * v.r + mi[5] * v.g + mi[8] * v.b };
		auto lin = [](float x) { return std::pow(std::clamp(x, 0.0f, 1.0f), 2.2f); };
		return { SrgbEncode(lin(o.r)), SrgbEncode(lin(o.g)), SrgbEncode(lin(o.b)) };
	}

	/// Multiplicateur d'exposition à appliquer avant AgX (avec le look \p power, \p sat)
	/// pour que le gris moyen 0,18 s'affiche avec la même valeur que l'ancienne chaîne
	/// (ACES Narkowicz puis gamma 2,2). Recherche par dichotomie (60 itérations, coût
	/// négligeable) : à appeler quand le look change, pas à chaque pixel.
	/// \return multiplicateur dans [0,25 ; 8] (≈ 1,54 pour le look par défaut 1,1 / 1,2).
	inline float AgxExposureMatch(float power, float sat)
	{
		const float target = LegacyDisplay(0.18f);
		float lo = 0.25f, hi = 8.0f;
		for (int i = 0; i < 60; ++i)
		{
			const float mid = 0.5f * (lo + hi);
			const float v = AgxDisplay({ 0.18f * mid, 0.18f * mid, 0.18f * mid }, power, sat).g;
			if (v < target) lo = mid; else hi = mid;
		}
		return 0.5f * (lo + hi);
	}
}

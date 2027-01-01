// src/client/render/VisualMood.cpp — ambiance visuelle par biome (12/12/2026). Voir VisualMood.h.
#include "src/client/render/VisualMood.h"

#include <algorithm>
#include <cmath>

namespace engine::render
{
	namespace
	{
		/// Construit une ambiance à partir de valeurs littérales (lisibilité de la table).
		MoodGrade Make(float fr, float fg, float fb, float sat, float contrast,
			float sr, float sg, float sb, float shadowAmount, float vignette, float aerial)
		{
			MoodGrade m;
			m.filter[0] = fr; m.filter[1] = fg; m.filter[2] = fb;
			m.saturation = sat;
			m.contrast = contrast;
			m.shadowTint[0] = sr; m.shadowTint[1] = sg; m.shadowTint[2] = sb;
			m.shadowTintAmount = shadowAmount;
			m.vignette = vignette;
			m.aerialScale = aerial;
			return m;
		}

		float Lerp(float a, float b, float t) { return a + (b - a) * t; }
	}

	MoodGrade MoodGradeFor(MoodKind kind)
	{
		// Table des ambiances. Écarts volontairement modérés : l'étalonnage accompagne la
		// lumière du moteur, il ne la remplace pas. Références : photographies fournies par
		// le propriétaire le 12/12/2026 (grès de Wadi Rum et d'Arches, rivière de montagne
		// et forêt de conifères, cascade turquoise, rais de lumière en sous-bois, grottes
		// marines, Monument Valley).
		//              filtre RVB             sat    contr  teinte des ombres     force vign.  brume
		switch (kind)
		{
		case MoodKind::Forest:   // sous-bois : ombres vert-bleu, air chargé (rais de lumière)
			return Make(0.98f, 1.02f, 0.97f, 1.08f, 1.04f, 0.86f, 1.00f, 0.95f, 0.22f, 0.06f, 1.30f);
		case MoodKind::Desert:   // grès chaud et contrasté, ombres bleutées par le ciel, air sec
			return Make(1.06f, 1.00f, 0.90f, 1.12f, 1.08f, 0.88f, 0.94f, 1.12f, 0.20f, 0.04f, 0.70f);
		case MoodKind::Mountain: // air pur et lumière franche
			return Make(1.00f, 1.00f, 1.01f, 1.03f, 1.05f, 0.92f, 0.96f, 1.06f, 0.12f, 0.04f, 0.80f);
		case MoodKind::Snow:     // froid, légèrement désaturé
			return Make(0.96f, 1.00f, 1.06f, 0.94f, 1.04f, 0.90f, 0.96f, 1.10f, 0.15f, 0.04f, 0.90f);
		case MoodKind::Swamp:    // délavé, vert-jaune, brumeux
			return Make(0.99f, 1.02f, 0.90f, 0.86f, 0.95f, 0.92f, 1.00f, 0.88f, 0.18f, 0.10f, 1.60f);
		case MoodKind::Coast:    // eaux turquoise, lumière claire
			return Make(0.98f, 1.00f, 1.03f, 1.10f, 1.03f, 0.90f, 0.98f, 1.08f, 0.10f, 0.03f, 1.00f);
		case MoodKind::Hell:     // braises : rouge-orangé, contraste fort, bords sombres
			return Make(1.12f, 0.93f, 0.82f, 1.10f, 1.12f, 1.00f, 0.78f, 0.72f, 0.25f, 0.22f, 1.40f);
		case MoodKind::Moon:     // lumière froide et sans couleur
			return Make(0.92f, 0.97f, 1.10f, 0.80f, 1.10f, 0.85f, 0.92f, 1.15f, 0.20f, 0.18f, 1.00f);
		case MoodKind::Interior: // donjons : torches chaudes, bords resserrés
			return Make(1.03f, 1.00f, 0.95f, 0.92f, 1.06f, 0.90f, 0.95f, 1.08f, 0.15f, 0.24f, 1.00f);
		case MoodKind::Plain:    // prairie : à peine plus vivant que le neutre
		default:
			return Make(1.00f, 1.00f, 0.98f, 1.05f, 1.02f, 0.94f, 0.98f, 1.05f, 0.08f, 0.04f, 1.00f);
		}
	}

	MoodGrade LerpMood(const MoodGrade& a, const MoodGrade& b, float t)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		MoodGrade r;
		for (int i = 0; i < 3; ++i)
		{
			r.filter[i] = Lerp(a.filter[i], b.filter[i], t);
			r.shadowTint[i] = Lerp(a.shadowTint[i], b.shadowTint[i], t);
		}
		r.saturation = Lerp(a.saturation, b.saturation, t);
		r.contrast = Lerp(a.contrast, b.contrast, t);
		r.shadowTintAmount = Lerp(a.shadowTintAmount, b.shadowTintAmount, t);
		r.vignette = Lerp(a.vignette, b.vignette, t);
		r.aerialScale = Lerp(a.aerialScale, b.aerialScale, t);
		return r;
	}

	MoodGrade ScaleMood(const MoodGrade& m, float strength)
	{
		strength = std::clamp(strength, 0.0f, 2.0f);
		// Extrapolation linéaire depuis le neutre (strength > 1 accentue).
		const MoodGrade neutral{};
		MoodGrade r;
		for (int i = 0; i < 3; ++i)
		{
			r.filter[i] = Lerp(neutral.filter[i], m.filter[i], strength);
			r.shadowTint[i] = m.shadowTint[i];
		}
		r.saturation = Lerp(1.0f, m.saturation, strength);
		r.contrast = Lerp(1.0f, m.contrast, strength);
		r.shadowTintAmount = std::clamp(m.shadowTintAmount * strength, 0.0f, 1.0f);
		r.vignette = std::clamp(m.vignette * strength, 0.0f, 1.0f);
		r.aerialScale = (std::max)(0.0f, Lerp(1.0f, m.aerialScale, strength));
		return r;
	}

	MoodGrade ApplyRain(const MoodGrade& m, float rain01)
	{
		const float k = std::clamp(rain01, 0.0f, 1.0f);
		MoodGrade r = m;
		r.saturation *= 1.0f - 0.22f * k;
		r.contrast *= 1.0f - 0.08f * k;
		r.filter[0] *= 1.0f - 0.05f * k;
		r.filter[1] *= 1.0f - 0.02f * k;
		r.filter[2] *= 1.0f + 0.03f * k;
		r.aerialScale *= 1.0f + 0.6f * k;
		return r;
	}

	MoodGrade ApplySnow(const MoodGrade& m, float snow01)
	{
		const float k = std::clamp(snow01, 0.0f, 1.0f);
		MoodGrade r = m;
		r.saturation *= 1.0f - 0.18f * k;
		r.filter[0] *= 1.0f - 0.08f * k;
		r.filter[1] *= 1.0f - 0.02f * k;
		r.filter[2] *= 1.0f + 0.07f * k;
		return r;
	}

	MoodGrade ApplyStorm(const MoodGrade& m, float storm01, float day01)
	{
		const float k = std::clamp(storm01, 0.0f, 1.0f) * std::clamp(day01, 0.0f, 1.0f);
		MoodGrade r = m;
		for (float& f : r.filter)
			f *= 1.0f - 0.40f * k;
		r.saturation *= 1.0f - 0.10f * k;
		r.contrast *= 1.0f + 0.06f * k;
		r.vignette += 0.08f * k;
		return r;
	}

	float MoodBlendFactor(float dt, float tauSeconds)
	{
		if (tauSeconds <= 0.0f)
			return 1.0f;
		if (dt <= 0.0f)
			return 0.0f;
		return std::clamp(1.0f - std::exp(-dt / tauSeconds), 0.0f, 1.0f);
	}

	const char* MoodName(MoodKind kind)
	{
		switch (kind)
		{
		case MoodKind::Plain:    return "plaine";
		case MoodKind::Forest:   return "foret";
		case MoodKind::Desert:   return "desert";
		case MoodKind::Mountain: return "montagne";
		case MoodKind::Snow:     return "neige";
		case MoodKind::Swamp:    return "marais";
		case MoodKind::Coast:    return "cote";
		case MoodKind::Hell:     return "enfers";
		case MoodKind::Moon:     return "lune";
		case MoodKind::Interior: return "interieur";
		default:                 return "?";
		}
	}
}

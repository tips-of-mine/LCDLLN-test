// Rendu naturel (12/12/2026) — tests CPU des courbes de tonemapping (ToneCurves.h, copie
// de tonemap.frag) et des ambiances par biome (VisualMood). Pas de Vulkan. Retourne 0 si OK.

#include "src/client/render/ToneCurves.h"
#include "src/client/render/VisualMood.h"

#include <cmath>
#include <cstdio>

namespace
{
	int s_fail = 0;
	void Check(bool cond, const char* msg)
	{
		if (!cond) { ++s_fail; std::fprintf(stderr, "[FAIL] %s\n", msg); }
	}
	bool Finite(float v) { return std::isfinite(v); }

	/// Valeur affichée (canal vert) d'un gris linéaire \p x avec le look par défaut.
	float AgxGrey(float x, float match)
	{
		return engine::render::tone::AgxDisplay({ x * match, x * match, x * match }, 1.1f, 1.2f).g;
	}

	void TestToneCurves()
	{
		using namespace engine::render::tone;
		const float match = AgxExposureMatch(1.1f, 1.2f);
		Check(match > 1.0f && match < 2.5f, "AgX : calibrage d'exposition plausible (look par défaut)");

		// Gris moyen identique à l'ancienne chaîne (luminosité générale conservée).
		const float legacyMid = LegacyDisplay(0.18f);
		Check(std::fabs(AgxGrey(0.18f, match) - legacyMid) < 0.01f, "AgX : gris moyen aligné sur ACES + gamma 2,2");

		// Monotone, borné, sans NaN de 0 à des HDR extrêmes (soleil, lave, reflets).
		float prev = -1.0f;
		bool mono = true, bounded = true, finite = true;
		for (float x = 0.0f; x < 3.0e4f; x = (x < 1e-4f) ? 1e-4f : x * 1.25f)
		{
			const float v = AgxGrey(x, match);
			finite = finite && Finite(v);
			bounded = bounded && v >= 0.0f && v <= 1.0f;
			mono = mono && v >= prev - 1e-4f;
			prev = v;
		}
		Check(finite, "AgX : jamais de NaN");
		Check(bounded, "AgX : sortie dans [0, 1]");
		Check(mono, "AgX : courbe croissante");
		Check(AgxGrey(0.0f, match) < 0.02f, "AgX : le noir reste noir");
		Check(AgxGrey(1000.0f, match) > 0.97f, "AgX : les hautes lumières atteignent le blanc");

		// Hautes lumières colorées : AgX garde la teinte (orange reste orange au lieu de
		// virer au jaune), là où l'ACES approché sature le canal vert.
		const Rgb fire = AgxDisplay({ 8.0f * match, 1.6f * match, 0.25f * match }, 1.1f, 1.2f);
		Check(fire.r >= fire.g && fire.g >= fire.b, "AgX : un feu garde l'ordre rouge > vert > bleu");
		Check(fire.r - fire.b > 0.15f, "AgX : un feu reste coloré (pas un blanc délavé)");

		// Encodage sRGB exact : bornes et continuité au raccord linéaire / puissance.
		Check(std::fabs(SrgbEncode(0.0f)) < 1e-6f && std::fabs(SrgbEncode(1.0f) - 1.0f) < 1e-5f, "sRGB : 0 -> 0 et 1 -> 1");
		Check(std::fabs(SrgbEncode(0.0031308f) - SrgbEncode(0.0031309f)) < 1e-4f, "sRGB : continu au raccord");
	}

	void TestVisualMood()
	{
		using namespace engine::render;
		const MoodGrade neutral{};

		// Toutes les ambiances : valeurs raisonnables (l'étalonnage accompagne, ne remplace pas).
		for (uint8_t k = 0; k < static_cast<uint8_t>(MoodKind::Count); ++k)
		{
			const MoodGrade m = MoodGradeFor(static_cast<MoodKind>(k));
			bool ok = m.saturation > 0.7f && m.saturation < 1.3f && m.contrast > 0.85f && m.contrast < 1.2f
				&& m.vignette >= 0.0f && m.vignette <= 0.3f && m.aerialScale > 0.5f && m.aerialScale < 2.0f
				&& m.shadowTintAmount >= 0.0f && m.shadowTintAmount <= 0.3f;
			for (int i = 0; i < 3; ++i)
				ok = ok && m.filter[i] > 0.8f && m.filter[i] < 1.2f;
			Check(ok, "ambiance : réglages dans des bornes raisonnables");
			Check(MoodName(static_cast<MoodKind>(k))[0] != '?', "ambiance : nom défini");
		}

		// Caractère des milieux : désert chaud et limpide, marais délavé et brumeux,
		// Enfers rouges, Lune froide et désaturée.
		const MoodGrade desert = MoodGradeFor(MoodKind::Desert);
		Check(desert.filter[0] > desert.filter[2] && desert.aerialScale < 1.0f, "désert : chaud et air sec");
		const MoodGrade swamp = MoodGradeFor(MoodKind::Swamp);
		Check(swamp.saturation < 1.0f && swamp.aerialScale > 1.0f, "marais : délavé et brumeux");
		const MoodGrade hell = MoodGradeFor(MoodKind::Hell);
		Check(hell.filter[0] > hell.filter[1] && hell.filter[0] > hell.filter[2], "Enfers : dominante rouge");
		const MoodGrade moon = MoodGradeFor(MoodKind::Moon);
		Check(moon.filter[2] > moon.filter[0] && moon.saturation < 1.0f, "Lune : froide et désaturée");

		// Force 0 = neutre exact ; force 1 = ambiance inchangée.
		const MoodGrade z = ScaleMood(desert, 0.0f);
		Check(z.saturation == 1.0f && z.contrast == 1.0f && z.vignette == 0.0f && z.aerialScale == 1.0f
			&& z.filter[0] == 1.0f && z.filter[2] == 1.0f && z.shadowTintAmount == 0.0f, "force 0 : neutre");
		const MoodGrade one = ScaleMood(desert, 1.0f);
		Check(std::fabs(one.saturation - desert.saturation) < 1e-6f && std::fabs(one.filter[0] - desert.filter[0]) < 1e-6f,
			"force 1 : ambiance inchangée");

		// Fondu : extrémités exactes, milieu entre les deux.
		const MoodGrade a = LerpMood(neutral, hell, 0.0f);
		const MoodGrade b = LerpMood(neutral, hell, 1.0f);
		const MoodGrade mid = LerpMood(neutral, hell, 0.5f);
		Check(a.filter[0] == 1.0f && std::fabs(b.filter[0] - hell.filter[0]) < 1e-6f, "fondu : extrémités");
		Check(mid.filter[0] > 1.0f && mid.filter[0] < hell.filter[0], "fondu : intermédiaire");

		// Pluie : plus délavé, plus froid, plus brumeux ; sans pluie : inchangé.
		const MoodGrade dry = ApplyRain(desert, 0.0f);
		Check(dry.saturation == desert.saturation && dry.aerialScale == desert.aerialScale, "pluie 0 : inchangé");
		const MoodGrade wet = ApplyRain(desert, 1.0f);
		Check(wet.saturation < desert.saturation && wet.aerialScale > desert.aerialScale
			&& wet.filter[2] > desert.filter[2], "pluie : délavé, froid, brumeux");

		// Neige : plus froid. Orage : plus sombre le jour, inchangé la nuit (METEO.2).
		const MoodGrade plain = MoodGradeFor(MoodKind::Plain);
		const MoodGrade snowy = ApplySnow(plain, 1.0f);
		Check(snowy.filter[2] / snowy.filter[0] > 1.1f * plain.filter[2] / plain.filter[0] && snowy.saturation < plain.saturation,
			"neige : lumière froide");
		const MoodGrade storm = ApplyStorm(plain, 1.0f, 1.0f);
		const MoodGrade stormNight = ApplyStorm(plain, 1.0f, 0.0f);
		Check(storm.filter[1] < 0.65f * plain.filter[1] && stormNight.filter[1] == plain.filter[1], "orage : sombre de jour seulement");

		// Facteur de fondu par frame.
		Check(MoodBlendFactor(0.016f, 0.0f) == 1.0f, "fondu : tau nul = bascule immédiate");
		Check(MoodBlendFactor(0.0f, 4.0f) == 0.0f, "fondu : dt nul = immobile");
		const float f = MoodBlendFactor(4.0f, 4.0f);
		Check(f > 0.62f && f < 0.64f, "fondu : 63 % du chemin en une constante de temps");
		float acc = 0.0f;
		for (int i = 0; i < 600; ++i) // 10 s à 60 i/s
			acc += (1.0f - acc) * MoodBlendFactor(1.0f / 60.0f, 4.0f);
		Check(acc > 0.9f && acc < 0.95f, "fondu : ~92 % après 10 s (tau 4 s)");
	}
}

int main()
{
	TestToneCurves();
	TestVisualMood();
	if (s_fail == 0)
		std::printf("natural_rendering_tests OK\n");
	return s_fail == 0 ? 0 : 1;
}

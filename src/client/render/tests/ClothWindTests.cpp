// Playtest ORA-01/02 (12/12/2026) — encodage du vent des étoffes (ClothWind.h).
//
// Vérifie l'aller-retour temps / direction / force tel que le décode
// gbuffer_geometry.vert, la réservation du mot 0 (« lot immobile »), les bornes et la
// modulation par la météo.

#include "src/client/render/ClothWind.h"

#include <cmath>
#include <cstdio>

using namespace engine::render;

namespace
{
	int g_fail = 0;

	/// Enregistre un échec si \p cond est faux.
	void Check(bool cond, const char* msg)
	{
		if (!cond)
		{
			std::printf("FAIL: %s\n", msg);
			++g_fail;
		}
	}

	bool Near(float a, float b, float eps) { return std::fabs(a - b) <= eps; }
}

int main()
{
	// Temps : jamais 0 (réservé), aller-retour exact, négatif / NaN ramené à 0.
	Check(PackClothWindTime(0.0f) != 0u, "temps 0 : mot non nul");
	Check(Near(UnpackClothWindTime(PackClothWindTime(123.25f)), 123.25f, 1e-3f), "aller-retour du temps");
	Check(Near(UnpackClothWindTime(PackClothWindTime(-5.0f)), 0.0f, 1e-6f), "temps negatif -> 0");
	Check(Near(UnpackClothWindTime(PackClothWindTime(std::nanf(""))), 0.0f, 1e-6f), "temps NaN -> 0");
	Check(UnpackClothWindTime(0u) < 0.0f, "mot 0 = lot immobile");

	// Direction et force.
	float dx = 0, dz = 0, s = 0;
	UnpackClothWindVector(PackClothWindVector(0.8f, 0.6f, 1.0f), dx, dz, s);
	Check(Near(dx, 0.8f, 1e-3f) && Near(dz, 0.6f, 1e-3f), "direction (0,8 ; 0,6)");
	Check(Near(s, 1.0f, 1e-3f), "force 1");
	UnpackClothWindVector(PackClothWindVector(0.0f, -2.0f, 2.2f), dx, dz, s);
	Check(Near(dx, 0.0f, 1e-3f) && Near(dz, -1.0f, 1e-3f), "direction normalisee (0 ; -1)");
	Check(Near(s, 2.2f, 1e-3f), "force 2,2");
	UnpackClothWindVector(PackClothWindVector(0.0f, 0.0f, 500.0f), dx, dz, s);
	Check(Near(dx, 1.0f, 1e-3f) && Near(s, kClothWindStrengthMax, 1e-3f), "direction nulle -> +X, force bornee");
	UnpackClothWindVector(PackClothWindVector(1.0f, 0.0f, -3.0f), dx, dz, s);
	Check(Near(s, 0.0f, 1e-6f), "force negative -> 0");

	// METEO.1 : force selon la vitesse du vent, horloge et marque des feuillages.
	Check(Near(ClothWindStrengthForSpeed(1.0f, 4.0f), 1.0f, 1e-6f), "brise de 4 m/s : force de base");
	Check(Near(ClothWindStrengthForSpeed(1.0f, 0.0f), 0.3f, 1e-6f), "calme : presque immobile");
	Check(Near(ClothWindStrengthForSpeed(1.0f, 40.0f), 3.0f, 1e-6f), "tempete : bornee a 3");
	Check(Near(ClothWindStrengthForSpeed(0.0f, 20.0f), 0.0f, 1e-6f), "force de base 0 : etoffes immobiles");
	Check(Near(ClothWindClockRate(1.0f), 1.0f, 1e-6f) && ClothWindClockRate(3.0f) > 1.3f, "horloge plus rapide par vent fort");
	Check((PackFoliageWindTime(PackClothWindTime(12.5f)) & 0x7FFFFFFFu) == PackClothWindTime(12.5f)
		&& (PackClothWindTime(12.5f) & 0x80000000u) == 0u, "marque des feuillages : bit de signe seul");

	if (g_fail == 0) std::printf("cloth_wind_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}

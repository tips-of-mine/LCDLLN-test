// RND-09 et ORA-57 (23/12/2026) — portée de la brume en altitude (AerialFogRange.h) et plafond
// d'exposition dans une salle close (InteriorEyeAdaptation.h).

#include "src/client/render/AerialFogRange.h"
#include "src/client/render/InteriorEyeAdaptation.h"

#include <cmath>
#include <cstdio>

using namespace engine::render;

namespace
{
	int g_fail = 0;
	void Check(bool cond, const char* msg)
	{
		if (!cond) { std::printf("FAIL: %s\n", msg); ++g_fail; }
	}
}

int main()
{
	// Au sol : rien ne change, l'eau et le ciel ne prennent pas la brume.
	{
		const AerialFogRange r = ResolveAerialFogRange(120.0f, 420.0f, 1.8f, 900.0f, 900.0f);
		Check(r.startM == 120.0f && r.endM == 420.0f && r.highHaze == 0.0f, "au sol : inchange");
	}
	// Chaque préréglage et chaque altitude : le bord du relief est entièrement fondu, le sol à
	// l'aplomb reste clair (TRV-13) tant que le plan lointain le montre, début < fin.
	bool edge = true, nadir = true, ordered = true;
	for (const float draw : { 500.0f, 900.0f, 1400.0f, 2200.0f })
		for (float above = 21.0f; above < 2000.0f; above += 7.0f)
		{
			const AerialFogRange r = ResolveAerialFogRange(120.0f, 420.0f, above, draw, draw);
			edge = edge && r.endM <= std::sqrt(draw * draw + above * above) + 0.01f;
			nadir = nadir && r.startM + 0.6f * (r.endM - r.startM) >= above;
			ordered = ordered && r.startM < r.endM;
		}
	Check(edge, "en vol : fondu total au bord du relief");
	Check(nadir, "en vol : sol a l'aplomb hors du fondu total");
	Check(ordered, "debut < fin");
	Check(ResolveAerialFogRange(120.0f, 420.0f, 250.0f, 900.0f, 900.0f).highHaze == 1.0f, "en vol : eau et ciel dans la brume");

	// RND-09 (25/12/2026) : à l'intérieur des terres, brume du bas du ciel même au sol, portée inchangée.
	{
		const AerialFogRange r = ResolveAerialFogRange(120.0f, 420.0f, 1.8f, 900.0f, 900.0f, 1.0f);
		Check(r.startM == 120.0f && r.endM == 420.0f && r.highHaze == 1.0f, "terres : bas du ciel dans la brume au sol");
		Check(ResolveAerialFogRange(120.0f, 120.0f, 1.8f, 900.0f, 900.0f, 1.0f).highHaze == 0.0f, "brume coupee : rien");
		const auto inland = [](float, float) { return 60.0f; };
		const auto coast = [](float x, float) { return x < 0.0f ? 20.0f : 60.0f; };
		Check(LandShareAroundCamera(inland, 0.0f, 0.0f, 40.0f, 900.0f) == 1.0f, "interieur : terre partout");
		Check(LandShareAroundCamera(coast, 0.0f, 0.0f, 40.0f, 900.0f) == 0.0f, "cote : horizon de mer net");
	}

	// Salle de l'Oracle : même plafond final de jour et de nuit ; éblouissement de nuit seulement.
	Check(InteriorFactor(0.92f) == 1.0f && InteriorFactor(0.90f) == 1.0f && InteriorFactor(0.75f) == 0.0f, "salle close : Oracle et Echos, pas le gouffre");
	auto run = [](float night, float outdoorMax, float seconds, float& first) {
		InteriorEyeAdaptation eye;
		InteriorEyeAdaptation::Result r = eye.Update(0.016f, 0.0f, night, outdoorMax, 1.6f, 0.4f);
		Check(std::fabs(r.maxExposure - outdoorMax) < 1e-5f && r.speedUp == 0.4f, "dehors : plafond de l'heure");
		first = eye.Update(0.016f, 0.92f, night, outdoorMax, 1.6f, 0.4f).maxExposure;
		for (float t = 0.0f; t < seconds; t += 0.016f) r = eye.Update(0.016f, 0.92f, night, outdoorMax, 1.6f, 0.4f);
		return r.maxExposure;
	};
	float dayFirst = 0.0f, nightFirst = 0.0f;
	const float day = run(0.0f, 3.0f, 15.0f, dayFirst), night = run(1.0f, 0.8f, 15.0f, nightFirst);
	Check(std::fabs(day - 1.6f) < 0.02f && std::fabs(night - 1.6f) < 0.02f, "salle : meme plafond de jour et de nuit");
	Check(dayFirst < 1.61f && nightFirst > 2.4f, "entree de nuit : eblouissement passager");

	if (g_fail == 0) std::printf("aerial_fog_range_tests: OK\n");
	return g_fail == 0 ? 0 : 1;
}

// METEO.1 — tests de la sonde de lumière des salles closes. Pas d'assert : actif aussi en Release.
#include "src/client/render/InteriorProbe.h"

#include <cstdio>

using namespace engine::render;

namespace
{
	int g_failed = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) ++g_failed;
		std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
	}
	float Lum(const float* c) { return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]; }
	float Mean(const InteriorProbe& p)
	{
		float s = 0.0f;
		for (const auto& a : p.axis) s += Lum(a);
		return s / 6.0f;
	}
}

int main()
{
	const InteriorProbe dark = ComputeInteriorProbe(nullptr, 0, 0, 0, 0, 90.0f);
	Check(dark.axis[2][2] == kRoomGlow[2] && dark.axis[3][0] < dark.axis[2][0], "sans lumiere : lueur d'avant");

	// Torche orange à +X : ce côté est plus clair et plus chaud, le niveau moyen reste proche.
	const InteriorProbeLight torch{ { 30.0f, 2.0f, 0.0f }, { 1.0f, 0.58f, 0.22f }, 2.4f };
	const InteriorProbe lit = ComputeInteriorProbe(&torch, 1, 0, 0, 0, 90.0f);
	Check(Lum(lit.axis[0]) > 1.3f * Lum(lit.axis[1]), "plus clair du cote de la torche");
	Check(lit.axis[0][0] / lit.axis[0][2] > dark.axis[0][0] / dark.axis[0][2] * 1.5f, "plus chaud du cote de la torche");
	Check(Mean(lit) > 0.8f * Mean(dark) && Mean(lit) < 1.35f * Mean(dark), "niveau moyen conserve");

	// Beaucoup de torches fortes : pas de salle surexposée ; valeurs invalides ignorées.
	InteriorProbeLight ring[64];
	for (int i = 0; i < 64; ++i)
		ring[i] = { { 40.0f * std::cos(0.1f * static_cast<float>(i)), 2.0f, 40.0f * std::sin(0.1f * static_cast<float>(i)) }, { 1.0f, 0.6f, 0.2f }, 50.0f };
	ring[0].intensity = -5.0f;
	const InteriorProbe many = ComputeInteriorProbe(ring, 64, 0, 0, 0, 90.0f);
	Check(Mean(many) < 1.35f * Mean(dark), "64 torches : niveau borne");
	const InteriorProbeLight here{ { 0, 0, 0 }, { 1, 1, 1 }, 1.0f };
	Check(std::isfinite(Mean(ComputeInteriorProbe(&here, 1, 0, 0, 0, 0.0f))), "torche sur la sonde : fini");

	std::printf(g_failed == 0 ? "[ALL OK] InteriorProbeTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}

// METEO.2 — tests des empreintes dans la neige. Pas d'assert : actif aussi en Release.
#include "src/client/render/SnowTracks.h"

#include <cmath>
#include <cstdio>
#include <memory>

using engine::render::SnowPrintGpu;
using engine::render::SnowTracks;

namespace
{
	int g_failed = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) ++g_failed;
		std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
	}
}

int main()
{
	const float dt = 1.0f / 60.0f;
	auto cells = std::make_unique<SnowTracks::CellTable>();
	std::vector<SnowPrintGpu> prints;

	// Marche de 7,2 m vers +Z à 2 m/s : une dizaine de pas, gauche puis droite.
	SnowTracks t;
	float z = 0.0f;
	for (; z < 7.3f; z += 2.0f * dt) { t.Walk(1, 0.0f, 5.0f, z, true); t.Tick(dt); }
	Check(t.Count() >= 9 && t.Count() <= 11, "un pas tous les 72 cm");
	t.Build(-32.0f, -32.0f, prints, *cells);
	Check(prints.size() == t.Count() && prints[0].positionStrength[2] > prints.back().positionStrength[2], "la plus recente d'abord");
	Check(prints[0].positionStrength[0] * prints[1].positionStrength[0] < 0.0f, "pied gauche puis pied droit");
	Check(std::fabs(prints[0].axisSize[1] - 1.0f) < 1e-3f && prints[0].positionStrength[3] == 1.0f, "pied dans le sens de la marche, net");
	// La case de l'empreinte la plus récente la cite.
	{
		const int c = static_cast<int>(std::floor(prints[0].positionStrength[0] + 32.0f));
		const int r = static_cast<int>(std::floor(prints[0].positionStrength[2] + 32.0f));
		const size_t at = static_cast<size_t>(r * engine::render::WeatherShelter::kSize + c) * SnowTracks::kPrintsPerCell;
		Check((*cells)[at] == 1u, "case -> empreinte");
	}

	// Effacement : encore là après 14 s, pâlie après 20 s, disparue avant 30 s.
	const auto wait = [&](float s) { for (float a = 0.0f; a < s; a += dt) t.Tick(dt); };
	const size_t before = t.Count();
	wait(11.0f);
	Check(t.Count() == before, "encore la apres 11 s");
	wait(9.0f);
	t.Build(-32.0f, -32.0f, prints, *cells);
	Check(!prints.empty() && prints[0].positionStrength[3] < 0.6f, "palie apres 20 s");
	wait(8.0f);
	Check(t.Count() == 0u, "effacee en moins de 30 s");

	// Sans neige : aucune trace. Téléportation : pas d'empreinte entre les deux points.
	t.Clear();
	for (z = 0.0f; z < 5.0f; z += 2.0f * dt) t.Walk(2, 0.0f, 0.0f, z, false);
	Check(t.Count() == 0u, "pas de trace hors de la neige");
	t.Walk(2, 500.0f, 0.0f, 500.0f, true);
	Check(t.Count() == 0u, "teleportation sans trace");
	t.Walk(2, 501.0f, 0.0f, 500.0f, true);
	Check(t.Count() == 1u, "puis la marche reprend");

	// Changement de repère, hors grille, tampon plein.
	t.Translate(-500.0f, -500.0f);
	t.Build(-32.0f, -32.0f, prints, *cells);
	Check(prints.size() == 1u && std::fabs(prints[0].positionStrength[0] - 1.0f) < 0.2f, "suit l'origine flottante");
	t.Build(1000.0f, 1000.0f, prints, *cells);
	Check(prints.empty(), "hors grille : rien");
	t.Clear();
	for (int i = 0; i < 2000; ++i) t.Walk(3, static_cast<float>(i), 0.0f, 0.0f, true);
	Check(t.Count() == SnowTracks::kMaxPrints, "nombre borne");

	std::printf(g_failed == 0 ? "[ALL OK] SnowTracksTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}

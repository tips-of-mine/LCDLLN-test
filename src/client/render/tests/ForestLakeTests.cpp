// METEO.3 — la brume ne se lève que sur les lacs de forêt entourés d'arbres.
#include "src/client/render/ForestLake.h"

#include <cmath>
#include <cstdio>

using engine::math::Vec3;
using engine::render::IsForestLake;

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
	engine::world::water::LakeInstance lake;
	for (int i = 0; i < 40; ++i)
		lake.polygon.push_back(Vec3{ 30.0f * std::cos(i * 0.157f), 0.0f, 20.0f * std::sin(i * 0.157f) });
	bool outside = true;
	const auto all = [&](float x, float z) { outside = outside && !engine::render::InsideLake(lake.polygon, x, z); return true; };
	const auto none = [](float, float) { return false; };
	const auto half = [](float x, float) { return x > 0.0f; };
	const auto most = [](float x, float) { return x > -18.0f; };
	Check(IsForestLake(lake, all, all) && outside, "foret et arbres tout autour : oui ; sondes hors de l'eau");
	Check(!IsForestLake(lake, none, all), "arbres mais pas de foret : non");
	Check(!IsForestLake(lake, all, none), "foret sans arbre au bord : non");
	Check(!IsForestLake(lake, all, half), "arbres d'un seul cote : non");
	Check(IsForestLake(lake, all, most), "une petite trouee dans les arbres : oui");
	float radii[32];
	engine::render::LakeShoreRadii(lake.polygon, 0.0f, 0.0f, radii);
	Check(std::fabs(radii[0] - 30.0f) < 0.3f && std::fabs(radii[8] - 20.0f) < 0.3f && std::fabs(radii[16] - 30.0f) < 0.3f
		&& std::fabs(radii[24] - 20.0f) < 0.3f, "contour du lac : rive a 30 m en x, 20 m en z");
	std::vector<Vec3> reversed(lake.polygon.rbegin(), lake.polygon.rend());
	lake.polygon = reversed;
	outside = true;
	Check(IsForestLake(lake, all, all) && outside, "sens du polygone indifferent");
	lake.isOcean = true;
	Check(!IsForestLake(lake, all, all), "jamais sur la mer");
	lake.isOcean = false;
	lake.polygon.resize(2);
	Check(!IsForestLake(lake, all, all), "polygone degenere refuse");
	std::printf(g_failed == 0 ? "[ALL OK] ForestLakeTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}

// METEO.1 — tests de l'abri de la pluie. Pas d'assert : actif aussi en Release.
#include "src/client/render/WeatherShelter.h"

#include <cmath>
#include <cstdio>

using engine::math::Mat4;
using engine::math::Vec3;
using engine::render::WeatherShelter;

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
	WeatherShelter s;
	s.Reset(1000.4f, -500.7f, [](float x, float) { return 10.0f + 0.01f * (x - 1000.0f); });
	Check(std::fabs(s.SurfaceAt(1000.0f, -500.0f) - 10.0f) < 0.1f, "sol au centre");
	Check(s.SurfaceAt(2000.0f, -500.0f) == WeatherShelter::kNoGround, "hors grille : inconnu");
	Check(!s.IsSheltered(1000.0f, 11.8f, -500.0f), "dehors : pas abrite");

	// Toit de 6 × 4 m tourné de 90°, base à 4 m, sommet à 7 m.
	const Mat4 model = Mat4::Translate(Vec3{ 1000.0f, 14.0f, -500.0f }) * Mat4::RotateY(1.5707963f);
	s.AddCover(model, Vec3{ -3.0f, 0.0f, -2.0f }, Vec3{ 3.0f, 3.0f, 2.0f });
	Check(std::fabs(s.SurfaceAt(1000.5f, -499.5f) - 15.0f) < 0.05f, "hauteur au tiers bas du toit");
	Check(s.IsSheltered(1000.5f, 11.8f, -499.5f), "sous le toit : abrite");
	Check(s.IsSheltered(1000.5f, 11.8f, -497.6f) && !s.IsSheltered(1002.6f, 11.8f, -500.5f), "l'empreinte suit la rotation");
	Check(!s.IsSheltered(1000.5f, 16.0f, -499.5f), "sur le toit : pas abrite");

	// Pièce plus basse : ne creuse pas la surface. Pièce verticale : sans effet.
	s.AddCover(Mat4::Translate(Vec3{ 1000.0f, 2.0f, -500.0f }), Vec3{ -5.0f, 0.0f, -5.0f }, Vec3{ 5.0f, 0.2f, 5.0f });
	Check(std::fabs(s.SurfaceAt(1000.5f, -499.5f) - 15.0f) < 0.05f, "une piece plus basse ne change rien");
	s.AddCover(Mat4{}, Vec3{}, Vec3{});
	s.AddRoom(1010.0f, -510.0f, 5.0f, 40.0f);
	Check(s.IsSheltered(1010.0f, 11.0f, -510.0f) && !s.IsSheltered(1016.5f, 11.8f, -510.0f), "salle close");

	// METEO.2 : calcul étalé, identique au calcul d'un bloc ; la grille suit l'origine flottante.
	{
		const auto ground = [](float x, float z) { return 0.1f * x - 0.05f * z; };
		WeatherShelter whole, sliced;
		whole.Reset(10.0f, 20.0f, ground);
		sliced.Begin(10.0f, 20.0f);
		Check(sliced.SurfaceAt(10.0f, 20.0f) == WeatherShelter::kNoGround, "grille commencee : vide");
		int row = 0, steps = 0;
		while (row < WeatherShelter::kSize) { row = sliced.FillRows(row, 5, ground); ++steps; }
		Check(steps == 13 && sliced.Heights() == whole.Heights(), "calcul etale = calcul d'un bloc");
		sliced.Translate(-512.0f, 256.0f);
		Check(sliced.SurfaceAt(10.0f - 512.0f, 20.0f + 256.0f) == whole.SurfaceAt(10.0f, 20.0f), "suit le changement de repere");
	}

	Check(WeatherShelter::IsCoverMesh("meshes/props/Roof_RoundTiles_6x8.gltf") && WeatherShelter::IsCoverMesh("meshes/props/Tent_Pilgrim_3.gltf")
		&& WeatherShelter::IsCoverMesh("meshes/props/Oracle_Vault_1.gltf") && WeatherShelter::IsCoverMesh("a/Awning_Striped_1.gltf"), "pieces couvrantes");
	Check(!WeatherShelter::IsCoverMesh("a/Roof_FrontSupports.gltf") && !WeatherShelter::IsCoverMesh("a/Wall_Plaster.gltf")
		&& !WeatherShelter::IsCoverMesh("a/Trapdoor_Floor_1.gltf") && !WeatherShelter::IsCoverMesh("a/Roof_Front_Brick4.gltf"), "pieces ignorees");

	std::printf(g_failed == 0 ? "[ALL OK] WeatherShelterTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}

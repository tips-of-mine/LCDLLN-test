/**
 * Tests unitaires de la correction des métriques verticales des polices UI (FontVMetrics).
 *
 * Argument : dossier des polices (ex. ${CMAKE_SOURCE_DIR}/game/data/fonts).
 * Vérifie, sur les vraies polices du jeu :
 *   - Windlass.ttf est détectée comme débordante (descent hhea positif) et corrigée ;
 *   - après correction, la taille visuelle des capitales est conservée (± 0,5 px) et
 *     l'interligne vaut 1,25 × la hauteur de capitale (± 1 px), sans chevauchement ;
 *   - Morpheus.ttf (accents de repli) n'est pas modifiée ;
 *   - la fusion Morpheus à hauteur de capitale égale produit la même capitale visuelle.
 * Pas de framework : code de retour 0 si tout passe.
 */

#include "src/client/render/FontVMetrics.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

namespace
{
	int s_failCount = 0;

	void Check(bool cond, const char* msg)
	{
		if (!cond)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}

	std::vector<uint8_t> ReadFile(const std::filesystem::path& p)
	{
		std::ifstream in(p, std::ios::binary);
		return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	}

	namespace fv = engine::render::font_vmetrics;

	void TestWindlass(const std::filesystem::path& dir, float requestedPx)
	{
		std::vector<uint8_t> ttf = ReadFile(dir / "Windlass.ttf");
		Check(!ttf.empty(), "Windlass.ttf lisible");
		if (ttf.empty())
		{
			return;
		}
		const std::vector<uint8_t> original = ttf;
		const fv::Analysis before = fv::Analyze(ttf.data(), ttf.size());
		Check(before.valid, "Windlass : analyse valide");
		Check(before.GlyphsOverflowDeclaredBox(), "Windlass : debordement detecte");
		const float capBefore = fv::CapHeightPx(before, requestedPx);
		Check(capBefore > requestedPx, "Windlass : capitale plus haute que la ligne avant correction (bug reproduit)");

		const fv::FixResult fix = fv::FixLineMetrics(ttf, requestedPx);
		Check(fix.patched, "Windlass : correction appliquee");
		Check(fix.pixelHeight == std::round(fix.pixelHeight), "Windlass : taille entiere (ImGui tronque SizePixels)");
		Check(fix.newDescent < 0, "Windlass : descent corrige negatif");

		const fv::Analysis after = fv::Analyze(ttf.data(), ttf.size());
		Check(after.valid, "Windlass : analyse valide apres correction");
		Check(!after.GlyphsOverflowDeclaredBox(), "Windlass : plus de debordement apres correction");
		const float capAfter = fv::CapHeightPx(after, fix.pixelHeight);
		Check(std::fabs(capAfter - capBefore) <= 0.5f, "Windlass : taille visuelle des capitales conservee");
		Check(std::fabs(fix.pixelHeight - fv::kUiLineToCapRatio * capBefore) <= 1.0f, "Windlass : interligne = 1,25 x capitale");

		const fv::FixResult again = fv::FixLineMetrics(ttf, fix.pixelHeight);
		Check(!again.patched, "Windlass : correction idempotente");
		Check(ttf != original, "Windlass : octets modifies (copie memoire)");
	}

	void TestMorpheus(const std::filesystem::path& dir)
	{
		std::vector<uint8_t> ttf = ReadFile(dir / "Morpheus.ttf");
		Check(!ttf.empty(), "Morpheus.ttf lisible");
		if (ttf.empty())
		{
			return;
		}
		const std::vector<uint8_t> original = ttf;
		const fv::FixResult fix = fv::FixLineMetrics(ttf, 12.f);
		Check(!fix.patched, "Morpheus : non modifiee (boite deja correcte)");
		Check(fix.pixelHeight == 12.f, "Morpheus : taille inchangee");
		Check(ttf == original, "Morpheus : octets intacts");

		const fv::Analysis a = fv::Analyze(ttf.data(), ttf.size());
		const float target = 16.7f;
		const float px = fv::PixelHeightForCapHeight(a, target);
		Check(std::fabs(fv::CapHeightPx(a, px) - target) <= 0.01f, "Morpheus : PixelHeightForCapHeight inverse de CapHeightPx");
	}
}

int main(int argc, char** argv)
{
	const std::filesystem::path dir = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("game/data/fonts");
	TestWindlass(dir, 13.f); // police UI ImGui (render.auth_ui.imgui.font_pixel_height)
	TestWindlass(dir, 24.f); // police mot de passe
	TestWindlass(dir, 28.f); // AuthGlyphPass (render.auth_ui.font_pixel_height)
	TestMorpheus(dir);
	if (s_failCount == 0)
	{
		std::cout << "[OK] font_vmetrics_tests" << std::endl;
		return 0;
	}
	std::cerr << s_failCount << " echec(s)" << std::endl;
	return 1;
}

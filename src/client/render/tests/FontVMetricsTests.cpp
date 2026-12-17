/**
 * Tests unitaires de la correction des métriques verticales des polices UI (FontVMetrics).
 *
 * Argument : dossier des polices (ex. ${CMAKE_SOURCE_DIR}/game/data/fonts).
 * Vérifie, sur les vraies polices du jeu :
 *   - une police dont la boîte est trop petite (Cinzel altérée en mémoire, descent hhea
 *     positif comme l'ancienne Windlass) est détectée et corrigée ;
 *   - Cinzel : interligne conservé, accents et jambages dans la boîte, idempotence ;
 *   - après correction, la taille visuelle des capitales est conservée (± 0,5 px) et
 *     l'interligne vaut 1,25 × la hauteur de capitale (± 1 px), sans chevauchement ;
 *   - Morpheus.ttf (accents de repli) n'est pas modifiée ;
 *   - la fusion Morpheus à hauteur de capitale égale produit la même capitale visuelle.
 * Pas de framework : code de retour 0 si tout passe.
 */

#include "src/client/render/FontVMetrics.h"
#include "src/client/render/UiFontPath.h"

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

	/// Écrit une boîte hhea dans une copie de police (grand-boutiste).
	bool SetHhea(std::vector<uint8_t>& t, int ascent, int descent)
	{
		const size_t n = (size_t(t[4]) << 8) | t[5];
		for (size_t i = 0; i < n; ++i)
		{
			const size_t r = 12 + 16 * i;
			if (r + 16 > t.size() || t[r] != 'h' || t[r + 1] != 'h' || t[r + 2] != 'e' || t[r + 3] != 'a')
				continue;
			const size_t o = (size_t(t[r + 8]) << 24) | (size_t(t[r + 9]) << 16) | (size_t(t[r + 10]) << 8) | t[r + 11];
			const auto put = [&](size_t at, int v) { t[at] = uint8_t((v >> 8) & 0xFF); t[at + 1] = uint8_t(v & 0xFF); };
			put(o + 4, ascent);
			put(o + 6, descent);
			return true;
		}
		return false;
	}

	/// Police UI : l'interligne demandé est conservé, la capitale vaut interligne / 1,5.
	void TestCompact(const std::filesystem::path& dir, float linePx)
	{
		std::vector<uint8_t> ttf = ReadFile(dir / "Cinzel-Regular.ttf");
		Check(!ttf.empty(), "Cinzel-Regular.ttf lisible");
		if (ttf.empty())
			return;
		const float capBefore = fv::CapHeightPx(fv::Analyze(ttf.data(), ttf.size()), linePx);
		const fv::FixResult fix = fv::CompactLineMetrics(ttf, linePx);
		Check(fix.patched && fix.pixelHeight == linePx, "Cinzel : interligne conserve");
		const fv::Analysis after = fv::Analyze(ttf.data(), ttf.size());
		Check(after.valid && !after.GlyphsOverflowDeclaredBox(), "Cinzel : lettres dans la boite");
		const float cap = fv::CapHeightPx(after, linePx);
		Check(std::fabs(cap - linePx / fv::kUiCompactLineToCapRatio) <= 0.1f && cap > capBefore, "Cinzel : capitale = interligne / 1,5");
		Check(!fv::FixLineMetrics(ttf, linePx).patched, "Cinzel : aucune seconde correction");
		const std::vector<uint8_t> once = ttf;
		(void)fv::CompactLineMetrics(ttf, linePx);
		Check(ttf == once, "Cinzel : resserrement idempotent");
	}

	void TestOverflow(const std::filesystem::path& dir, float requestedPx)
	{
		std::vector<uint8_t> ttf = ReadFile(dir / "Cinzel-Regular.ttf");
		Check(!ttf.empty() && SetHhea(ttf, 620, 75), "police alteree : boite trop petite");
		if (ttf.empty())
		{
			return;
		}
		const std::vector<uint8_t> original = ttf;
		const fv::Analysis before = fv::Analyze(ttf.data(), ttf.size());
		Check(before.valid, "Boite trop petite : analyse valide");
		Check(before.GlyphsOverflowDeclaredBox(), "Boite trop petite : debordement detecte");
		const float capBefore = fv::CapHeightPx(before, requestedPx);
		Check(capBefore > requestedPx, "Boite trop petite : capitale plus haute que la ligne avant correction (bug reproduit)");

		const fv::FixResult fix = fv::FixLineMetrics(ttf, requestedPx);
		Check(fix.patched, "Boite trop petite : correction appliquee");
		Check(fix.pixelHeight == std::round(fix.pixelHeight), "Boite trop petite : taille entiere (ImGui tronque SizePixels)");
		Check(fix.newDescent < 0, "Boite trop petite : descent corrige negatif");

		const fv::Analysis after = fv::Analyze(ttf.data(), ttf.size());
		Check(after.valid, "Boite trop petite : analyse valide apres correction");
		Check(!after.GlyphsOverflowDeclaredBox(), "Boite trop petite : plus de debordement apres correction");
		const float capAfter = fv::CapHeightPx(after, fix.pixelHeight);
		Check(std::fabs(capAfter - capBefore) <= 0.5f, "Boite trop petite : taille visuelle des capitales conservee");
		Check(std::fabs(fix.pixelHeight - fv::kUiLineToCapRatio * capBefore) <= 1.0f, "Boite trop petite : interligne = 1,25 x capitale");

		const fv::FixResult again = fv::FixLineMetrics(ttf, fix.pixelHeight);
		Check(!again.patched, "Boite trop petite : correction idempotente");
		Check(ttf != original, "Boite trop petite : octets modifies (copie memoire)");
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
	TestOverflow(dir, 13.f);
	TestOverflow(dir, 28.f);
	TestCompact(dir, 21.f); // police UI ImGui (render.auth_ui.imgui.font_pixel_height)
	TestCompact(dir, 24.f); // police mot de passe
	// Ancien config.json conserve par le launcher : police retiree -> police livree, presente.
	Check(engine::render::ResolveUiFontPath("fonts/Windlass.ttf") == engine::render::kDefaultUiFontPath, "police retiree remplacee");
	Check(engine::render::ResolveUiFontPath("fonts/Autre.ttf") == "fonts/Autre.ttf", "police choisie conservee");
	Check(std::filesystem::exists(dir / std::filesystem::path(engine::render::kDefaultUiFontPath).filename()), "police generale livree");
	TestMorpheus(dir);
	if (s_failCount == 0)
	{
		std::cout << "[OK] font_vmetrics_tests" << std::endl;
		return 0;
	}
	std::cerr << s_failCount << " echec(s)" << std::endl;
	return 1;
}

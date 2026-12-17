/// \file FontVMetrics.cpp
/// Implémentation de la correction des métriques verticales (voir FontVMetrics.h).

#include "src/client/render/FontVMetrics.h"

#include "stb_truetype.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>

namespace engine::render::font_vmetrics
{
	namespace
	{
		uint16_t ReadU16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }
		uint32_t ReadU32(const uint8_t* p)
		{
			return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16)
				| (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
		}
		void WriteI16(uint8_t* p, int v)
		{
			const auto u = static_cast<uint16_t>(static_cast<int16_t>(v));
			p[0] = static_cast<uint8_t>(u >> 8);
			p[1] = static_cast<uint8_t>(u & 0xFFu);
		}
		void WriteU16(uint8_t* p, int v)
		{
			const auto u = static_cast<uint16_t>(std::clamp(v, 0, 0xFFFF));
			p[0] = static_cast<uint8_t>(u >> 8);
			p[1] = static_cast<uint8_t>(u & 0xFFu);
		}

		/// Localise une table dans le répertoire de la police commençant à \p fontOffset.
		/// Renvoie false si absente ou si elle sort du buffer ; \p outLen reçoit sa longueur.
		bool FindTable(const uint8_t* data, size_t size, size_t fontOffset, const char tag[4], size_t& outOffset, size_t& outLen)
		{
			if (fontOffset + 12u > size)
			{
				return false;
			}
			const uint16_t numTables = ReadU16(data + fontOffset + 4u);
			for (uint16_t i = 0; i < numTables; ++i)
			{
				const size_t rec = fontOffset + 12u + static_cast<size_t>(i) * 16u;
				if (rec + 16u > size)
				{
					return false;
				}
				if (std::memcmp(data + rec, tag, 4) == 0)
				{
					outOffset = ReadU32(data + rec + 8u);
					outLen = ReadU32(data + rec + 12u);
					return outOffset + outLen <= size;
				}
			}
			return false;
		}

		/// Plages scannées pour mesurer le corps du texte : chiffres et lettres ASCII.
		/// Les symboles et le Latin-1 sont exclus volontairement : les polices décoratives y
		/// placent des glyphes ornementaux (jusqu'à une fois et demie la capitale) qui ne
		/// doivent pas dicter l'interligne.
		constexpr int kScanRanges[][2] = { { '0', '9' }, { 'A', 'Z' }, { 'a', 'z' } };

		/// Réécrit la boîte verticale déclarée (hhea, et OS/2 si présente).
		void WriteLineBox(std::vector<uint8_t>& ttf, size_t fontOffset, size_t hheaOff, const Analysis& a, int newAscent, int newDescent)
		{
			uint8_t* d = ttf.data();
			WriteI16(d + hheaOff + 4u, newAscent);
			WriteI16(d + hheaOff + 6u, newDescent);
			WriteI16(d + hheaOff + 8u, 0);

			// OS/2 aligné (cohérence pour tout lecteur qui privilégierait OS/2 ; stb lit hhea).
			size_t os2Off = 0;
			size_t os2Len = 0;
			if (FindTable(d, ttf.size(), fontOffset, "OS/2", os2Off, os2Len) && os2Len >= 78u)
			{
				WriteI16(d + os2Off + 68u, newAscent);  // sTypoAscender
				WriteI16(d + os2Off + 70u, newDescent); // sTypoDescender
				WriteI16(d + os2Off + 72u, 0);          // sTypoLineGap
				WriteU16(d + os2Off + 74u, std::max(newAscent, a.glyphTop));     // usWinAscent
				WriteU16(d + os2Off + 76u, std::max(-newDescent, -a.glyphBottom)); // usWinDescent
			}
		}
	}

	bool Analysis::GlyphsOverflowDeclaredBox() const
	{
		// Le bas des glyphes n'entre pas dans le critère : les queues ornementales
		// des polices décoratives descendent volontairement sous la ligne et ne sont pas du texte courant.
		return valid && (descent > 0 || capHeight > ascent || glyphTop > ascent);
	}

	Analysis Analyze(const uint8_t* ttf, size_t size)
	{
		Analysis a{};
		if (ttf == nullptr || size < 12u)
		{
			return a;
		}
		const int fontOffset = stbtt_GetFontOffsetForIndex(ttf, 0);
		if (fontOffset < 0)
		{
			return a;
		}
		stbtt_fontinfo info{};
		if (stbtt_InitFont(&info, ttf, fontOffset) == 0)
		{
			return a;
		}
		stbtt_GetFontVMetrics(&info, &a.ascent, &a.descent, &a.lineGap);

		size_t headOff = 0;
		size_t headLen = 0;
		if (FindTable(ttf, size, static_cast<size_t>(fontOffset), "head", headOff, headLen) && headLen >= 20u)
		{
			a.unitsPerEm = ReadU16(ttf + headOff + 18u);
		}

		int top = INT_MIN;
		int bottom = INT_MAX;
		for (const auto& range : kScanRanges)
		{
			for (int cp = range[0]; cp <= range[1]; ++cp)
			{
				if (stbtt_FindGlyphIndex(&info, cp) == 0)
				{
					continue; // absent : ne pas mesurer le glyphe .notdef
				}
				int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
				if (stbtt_GetCodepointBox(&info, cp, &x0, &y0, &x1, &y1) == 0)
				{
					continue; // glyphe vide
				}
				top = std::max(top, y1);
				bottom = std::min(bottom, y0);
			}
		}
		if (top == INT_MIN)
		{
			return a; // aucun glyphe mesurable
		}
		a.glyphTop = top;
		a.glyphBottom = bottom;

		a.capHeight = 0;
		for (const int cp : { int('H'), int('A') })
		{
			int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
			if (stbtt_FindGlyphIndex(&info, cp) != 0 && stbtt_GetCodepointBox(&info, cp, &x0, &y0, &x1, &y1) != 0 && y1 > 0)
			{
				a.capHeight = y1;
				break;
			}
		}
		if (a.capHeight <= 0)
		{
			a.capHeight = top;
		}
		a.valid = a.DeclaredExtent() > 0 && a.capHeight > 0;
		return a;
	}

	float CapHeightPx(const Analysis& a, float pixelHeight)
	{
		if (!a.valid)
		{
			return 0.f;
		}
		return static_cast<float>(a.capHeight) * pixelHeight / static_cast<float>(a.DeclaredExtent());
	}

	float PixelHeightForCapHeight(const Analysis& a, float capPx)
	{
		if (!a.valid)
		{
			return 0.f;
		}
		return capPx * static_cast<float>(a.DeclaredExtent()) / static_cast<float>(a.capHeight);
	}

	FixResult FixLineMetrics(std::vector<uint8_t>& ttf, float requestedPixelHeight, float lineToCapRatio)
	{
		FixResult r{};
		r.pixelHeight = requestedPixelHeight;
		const Analysis a = Analyze(ttf.data(), ttf.size());
		if (!a.valid || requestedPixelHeight <= 0.f || lineToCapRatio <= 0.f || !a.GlyphsOverflowDeclaredBox())
		{
			r.newAscent = a.ascent;
			r.newDescent = a.descent;
			return r;
		}

		const int fontOffset = stbtt_GetFontOffsetForIndex(ttf.data(), 0);
		size_t hheaOff = 0;
		size_t hheaLen = 0;
		if (fontOffset < 0 || !FindTable(ttf.data(), ttf.size(), static_cast<size_t>(fontOffset), "hhea", hheaOff, hheaLen) || hheaLen < 10u)
		{
			return r;
		}

		// Taille visuelle conservée : scale_avant = requested / extent_avant.
		// Interligne visé (pixels) = ratio × capitale visuelle, arrondi à l'entier (ImGui tronque
		// SizePixels). L'étendue déclarée est choisie pour que scale_après == scale_avant.
		const float oldExtent = static_cast<float>(a.DeclaredExtent());
		const float capPx = CapHeightPx(a, requestedPixelHeight);
		const float newPixelHeight = std::max(1.f, std::round(lineToCapRatio * capPx));
		const int newExtent = static_cast<int>(std::lround(newPixelHeight * oldExtent / requestedPixelHeight));

		// Haut de boîte = sommet des lettres et chiffres (aucun écrêtage en haut) ; le reste de
		// l'interligne va sous la ligne de base (jambages, cédilles, queues de Q).
		const int newAscent = std::min(a.glyphTop, newExtent);
		const int newDescent = newAscent - newExtent;

		WriteLineBox(ttf, static_cast<size_t>(fontOffset), hheaOff, a, newAscent, newDescent);

		r.patched = true;
		r.pixelHeight = newPixelHeight;
		r.newAscent = newAscent;
		r.newDescent = newDescent;
		return r;
	}

	FixResult CompactLineMetrics(std::vector<uint8_t>& ttf, float linePixelHeight, float lineToCapRatio)
	{
		FixResult r{};
		r.pixelHeight = std::max(1.f, std::round(linePixelHeight));
		const Analysis a = Analyze(ttf.data(), ttf.size());
		const int fontOffset = ttf.empty() ? -1 : stbtt_GetFontOffsetForIndex(ttf.data(), 0);
		size_t hheaOff = 0;
		size_t hheaLen = 0;
		if (!a.valid || lineToCapRatio <= 0.f || fontOffset < 0
			|| !FindTable(ttf.data(), ttf.size(), static_cast<size_t>(fontOffset), "hhea", hheaOff, hheaLen) || hheaLen < 10u)
			return r;
		const int extent = static_cast<int>(std::lround(lineToCapRatio * static_cast<float>(a.capHeight)));
		// Un quart de capitale sous la ligne de base (jambages, cédilles), le reste au-dessus.
		r.newDescent = -static_cast<int>(std::lround(0.25f * static_cast<float>(a.capHeight)));
		r.newAscent = extent + r.newDescent;
		WriteLineBox(ttf, static_cast<size_t>(fontOffset), hheaOff, a, r.newAscent, r.newDescent);
		r.patched = true;
		return r;
	}
}

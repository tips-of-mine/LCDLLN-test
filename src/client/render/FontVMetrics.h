#pragma once

/// \file FontVMetrics.h
/// Correction des métriques verticales des polices TrueType décoratives de l'UI.
///
/// Problème traité : certaines polices décoratives (l'ancienne police Windlass, retirée le 17/12/2026) déclarent dans
/// leur table `hhea` une boîte verticale (ascent − descent) plus petite que leurs glyphes réels
/// — Windlass déclare même un descent POSITIF (+75). stb_truetype (et donc ImGui, qui l'embarque)
/// dimensionne la police avec `ScaleForPixelHeight(px) = px / (ascent − descent)` et avance d'une
/// ligne de `px` pixels : les glyphes, plus hauts que la boîte, débordent sur la ligne suivante
/// (chevauchement des lignes d'un même texte renvoyé à la ligne).
///
/// La correction est faite EN MÉMOIRE sur une copie des octets de la police (aucun asset modifié) :
/// la boîte déclarée est réécrite pour valoir `lineToCapRatio × hauteur de capitale`, son haut
/// placé au sommet des lettres et chiffres, et la taille en pixels à demander au rasteriseur est recalculée
/// pour que les glyphes gardent exactement la taille visuelle qu'ils avaient avant correction.
/// Seul l'interligne change.
///
/// Les polices dont la boîte déclarée contient déjà leurs glyphes (Morpheus, Arial…) ne sont pas
/// modifiées. Les sommes de contrôle des tables ne sont pas recalculées : ni stb_truetype ni
/// ImGui ne les vérifient, et la copie corrigée ne quitte jamais la mémoire du processus.
///
/// Dépendance : stb_truetype (déclarations seulement ; l'implémentation est compilée une fois
/// dans FontAtlasTtf.cpp pour le client, et dans le test unitaire pour la cible de test).

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::render::font_vmetrics
{
	/// Ratio interligne / hauteur de capitale retenu pour l'UI (décision du propriétaire, 2026-11-30).
	inline constexpr float kUiLineToCapRatio = 1.25f;

	/// Métriques verticales d'une police, en unités de police (font units).
	struct Analysis
	{
		bool valid = false;      ///< false si la police n'a pas pu être lue.
		int unitsPerEm = 0;      ///< head.unitsPerEm.
		int ascent = 0;          ///< hhea.ascender tel que déclaré.
		int descent = 0;         ///< hhea.descender tel que déclaré (normalement négatif).
		int lineGap = 0;         ///< hhea.lineGap tel que déclaré.
		int capHeight = 0;       ///< Haut du glyphe 'H' (à défaut 'A', à défaut haut des glyphes).
		int glyphTop = 0;        ///< Point le plus haut des chiffres et lettres ASCII présents.
		int glyphBottom = 0;     ///< Point le plus bas de ces mêmes glyphes (queues ornementales comprises).

		/// Étendue utilisée par stb_truetype pour ScaleForPixelHeight.
		int DeclaredExtent() const { return ascent - descent; }
		/// Vrai si la boîte déclarée ne contient pas le haut des lettres ou si son descent est
		/// positif (police à corriger). Le bas des glyphes est ignoré (ornements).
		bool GlyphsOverflowDeclaredBox() const;
	};

	/// Lit les métriques de la première police du fichier. \p ttf doit rester valide pendant l'appel.
	Analysis Analyze(const uint8_t* ttf, size_t size);

	/// Hauteur visuelle (pixels) d'une capitale quand la police est rasterisée avec \p pixelHeight
	/// au sens stb/ImGui (ScaleForPixelHeight). 0 si \p a est invalide.
	float CapHeightPx(const Analysis& a, float pixelHeight);

	/// Taille stb/ImGui à demander pour obtenir une capitale de \p capPx pixels.
	/// Sert à fusionner une police de repli (accents) à la même hauteur visuelle que la police
	/// principale. 0 si \p a est invalide.
	float PixelHeightForCapHeight(const Analysis& a, float capPx);

	/// Résultat de FixLineMetrics.
	struct FixResult
	{
		bool patched = false;      ///< true si les octets ont été réécrits.
		float pixelHeight = 0.f;   ///< Taille à passer au rasteriseur (= taille demandée si non corrigé).
		int newAscent = 0;         ///< hhea.ascender après correction (unités de police).
		int newDescent = 0;        ///< hhea.descender après correction (unités, négatif).
	};

	/// Corrige en place (dans \p ttf, copie mémoire) les métriques verticales si les glyphes
	/// dépassent la boîte déclarée.
	///
	/// \param ttf                  Octets de la police (modifiés si correction).
	/// \param requestedPixelHeight Taille configurée (ex. render.auth_ui.imgui.font_pixel_height) :
	///                             définit la taille VISUELLE des glyphes, qui est conservée.
	/// \param lineToCapRatio       Interligne voulu en multiple de la hauteur de capitale.
	/// \return pixelHeight entier (ImGui tronque SizePixels) : l'interligne effectif en pixels.
	FixResult FixLineMetrics(std::vector<uint8_t>& ttf, float requestedPixelHeight, float lineToCapRatio = kUiLineToCapRatio);

	/// Interligne / hauteur de capitale de la police UI (Cinzel, 17/12/2026). 1,5 laisse la place
	/// des accents (É monte à 1,29 fois la capitale) et garde la largeur de texte de
	/// l'ancienne police : aucun gabarit d'écran n'a changé.
	inline constexpr float kUiCompactLineToCapRatio = 1.5f;

	/// Resserre en place la boîte déclarée d'une police qui réserve beaucoup d'espace vertical
	/// (Cinzel déclare 1,93 fois la capitale). Contrairement à FixLineMetrics, c'est
	/// l'INTERLIGNE \p linePixelHeight qui est conservé ; les glyphes grandissent.
	/// \return pixelHeight = linePixelHeight arrondi ; patched = false si la police est illisible.
	FixResult CompactLineMetrics(std::vector<uint8_t>& ttf, float linePixelHeight, float lineToCapRatio = kUiCompactLineToCapRatio);
}

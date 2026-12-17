#pragma once
// LnParchment — composants « parchemin, cuir et or » (17/12/2026, maquettes validées).
//
// Briques communes à la fenêtre Personnage (F1), à l'atelier (F3) et aux leçons de
// métier de la boutique : cadre de fenêtre, grands onglets, titres de section, cartes,
// boutons, jauges, médaillons et pictogrammes. Les couleurs viennent de
// LnTheme::Parchment (déjà utilisées par le dialogue et le journal) ; seules les
// teintes « cuir » et « sceau » sont propres à ce fichier.
//
// Aucune texture requise : tout est dessiné avec ImDrawList. Les polices viennent de
// SharedFontHandles (repli sur la police courante si elles manquent).
//
// À inclure UNIQUEMENT dans un bloc `#if defined(_WIN32)` (dépend d'imgui.h).
// Thread principal, entre ImGui::NewFrame() et ImGui::Render().

#include "imgui.h"

#include <cstdint>
#include <string>

namespace engine::render::parch
{
	// --- Palette complémentaire (cuir, sceau) ---------------------------------
	inline constexpr ImU32 kLeather     = IM_COL32(36, 24, 15, 255);    ///< fond du cadre
	inline constexpr ImU32 kLeatherSoft = IM_COL32(56, 39, 26, 255);    ///< onglet inactif, case vide sombre
	inline constexpr ImU32 kLeatherEdge = IM_COL32(26, 17, 10, 255);    ///< liseré extérieur
	inline constexpr ImU32 kGoldLight   = IM_COL32(227, 194, 122, 255); ///< texte doré sur cuir
	inline constexpr ImU32 kOnLeather   = IM_COL32(233, 217, 180, 255); ///< texte courant sur cuir
	inline constexpr ImU32 kSeal        = IM_COL32(138, 58, 36, 255);   ///< sélection, choix en attente
	inline constexpr ImU32 kSealDark    = IM_COL32(90, 42, 28, 255);    ///< bouton principal
	inline constexpr ImU32 kSealText    = IM_COL32(255, 243, 216, 255); ///< texte sur bouton principal

	// Raccourcis vers LnTheme::Parchment (convertis une fois par appel).
	ImU32 Page();     ///< fond parchemin
	ImU32 Gold();     ///< filets, cadres
	ImU32 Ink();      ///< texte principal
	ImU32 InkSoft();  ///< texte secondaire
	ImU32 Row();      ///< fond de carte
	ImU32 RowActive();///< fond de carte sélectionnée, case vide claire
	ImU32 Good();     ///< gain, réussite

	/// Rôle typographique d'un texte.
	enum class Type { TitleLarge, Title, Body, Small };
	/// Police d'un rôle ; jamais nulle (repli : police courante).
	ImFont* FontOf(Type t);
	/// Empile la police d'un rôle ; à dépiler par ImGui::PopFont().
	void Push(Type t);

	/// Dimensions de \p text (retour à la ligne si \p wrapW > 0) dans la police du rôle.
	ImVec2 Measure(Type t, const char* text, float wrapW = 0.0f);
	/// Écrit \p text en \p pos. \param bold graisse simulée (double passe). \param wrapW 0 = une ligne.
	void Text(ImDrawList* dl, Type t, ImVec2 pos, ImU32 col, const char* text, bool bold = false, float wrapW = 0.0f);
	/// Comme Text, aligné à droite sur \p right.
	void TextRight(ImDrawList* dl, Type t, float right, float y, ImU32 col, const char* text, bool bold = false);
	/// Comme Text, centré sur \p centerX.
	void TextCenter(ImDrawList* dl, Type t, float centerX, float y, ImU32 col, const char* text, bool bold = false);
	/// \p text s'il tient dans \p maxW, sinon coupé (frontière UTF-8) et suivi de points de suspension.
	std::string Fit(Type t, const std::string& text, float maxW);

	/// Empile couleurs et variables ImGui de la fenêtre (widgets natifs : saisie, défilement,
	/// infobulles). À équilibrer avec PopStyle().
	void PushStyle();
	void PopStyle();

	/// Titre de section souligné d'un filet or, avec note facultative à droite.
	/// Avance le curseur ImGui sous le filet. \param width largeur du bloc en pixels.
	void Section(const char* title, const char* note, float width);

	/// Fond de carte arrondi. \param selected cadre « sceau » et fond soutenu.
	void Card(ImDrawList* dl, ImVec2 p0, ImVec2 p1, bool selected, bool hovered);
	/// Case d'objet : pleine (cuir, cadre or) ou vide (parchemin). \param accent 0 = cadre par défaut.
	void Slot(ImDrawList* dl, ImVec2 p0, float size, bool filled, bool highlighted, ImU32 accent = 0);

	/// Bouton de la charte (item ImGui : clavier, survol, désactivation gérés).
	/// \param primary rouge sceau ; sinon parchemin. \return true au clic.
	bool Button(const char* label, ImVec2 size, bool primary, bool enabled = true);
	/// Étiquette arrondie à bascule (filtres du sac, pages de l'arbre). \return true au clic.
	bool Chip(const char* label, bool active, float minW = 0.0f);

	/// Pictogrammes vectoriels des onglets et des métiers.
	enum class Icon { Shield, Anvil, Book, Tree, Medal, Flask, Hide, Lock, Grave, Cross };
	/// Dessine un pictogramme au trait, centré en \p c, inscrit dans un carré \p size.
	void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 c, float size, ImU32 col, float thickness = 1.8f);

	/// Grand onglet. \param active l'onglet courant (parchemin, surélevé).
	/// \param badge pastille (nombre d'éléments en attente) ; 0 = aucune. \return true au clic.
	bool Tab(const char* id, Icon icon, const char* label, bool active, uint32_t badge, ImVec2 pos, ImVec2 size);

	/// Jauge horizontale 0..1.
	void Gauge(ImDrawList* dl, ImVec2 p0, ImVec2 size, float ratio, ImU32 fill, ImU32 back);
	/// Anneau de progression 0..1 (départ en haut, sens horaire).
	void Ring(ImDrawList* dl, ImVec2 c, float radius, float thickness, float ratio, ImU32 fill, ImU32 back);
	/// Médaillon d'exploit : doré avec son libellé court, ou scellé (cadenas).
	void Medal(ImDrawList* dl, ImVec2 c, float radius, const char* label, bool unlocked);
}

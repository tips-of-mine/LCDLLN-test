#pragma once

// Partage de pointeurs ImFont entre ImGuiOverlay (loader) et les renderers
// auth/HUD (consommateurs). Variable statique inline pour eviter les problemes
// de linkage et garantir l'unicite. Type opaque pour ne pas obliger les headers
// non-Windows a inclure imgui.h.
//
// Usage :
//   * ImGuiOverlay.cpp (apres AddFontFromMemoryTTF) :
//       g_largePasswordFont = font_ptr;
//   * AuthImGuiRenderer.cpp (autour InputText password) :
//       if (g_largePasswordFont) ImGui::PushFont(g_largePasswordFont);

namespace engine::render::SharedFontHandles
{
	/// Pointeur vers une fonte chargee a une taille >13 px destinee aux widgets
	/// password (mask '*' lisible). Nul si le loader n'a pas reussi a charger
	/// l'asset, dans ce cas le widget retombe sur la fonte courante.
	///
	/// Type erase a void* car ImFont est defini dans imgui.h qui est include
	/// uniquement sous _WIN32. Le consumer cast en ImFont* avant usage.
	inline void* g_largePasswordFont = nullptr;

	/// Fenêtre Personnage et atelier (17/12/2026) — polices lisibles chargées à part de la
	/// police du jeu (Cinzel pour les titres, EB Garamond pour les textes ; licence OFL).
	/// Mêmes règles que ci-dessus : void* (ImFont*), nul si le fichier manque — les widgets
	/// LnParchment retombent alors sur la police courante.
	inline void* g_parchTitleLarge = nullptr; ///< Titre de fenêtre (Cinzel 28 px).
	inline void* g_parchTitle = nullptr;      ///< Titres de section et onglets (Cinzel 20 px).
	inline void* g_parchBody = nullptr;       ///< Texte courant (EB Garamond 21 px).
	inline void* g_parchSmall = nullptr;      ///< Libellés secondaires (EB Garamond 18 px).

	/// Titre du jeu sur les écrans de connexion (Windlass, 17/12/2026). Chargée à la taille
	/// d'affichage (5 fois la police de l'ancien titre) pour rester nette sans agrandissement.
	/// Nul si le fichier manque : LnWidgets::BigTitle garde alors la police courante.
	inline void* g_gameTitleFont = nullptr;
}

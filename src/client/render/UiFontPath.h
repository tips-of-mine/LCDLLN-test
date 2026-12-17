#pragma once
/// Police générale de l'interface : chemin effectif selon config.json.
///
/// Le launcher conserve le config.json du joueur d'une version à l'autre. Une clé peut donc
/// désigner une police retirée du jeu : le 17/12/2026, un ancien config.json demandait encore
/// fonts/Windlass.ttf et le client s'arrêtait au démarrage. Windlass est revenue le soir même,
/// mais pour le seul titre du jeu (kGameTitleFontPath) : la police générale reste Cinzel.

#include <string_view>

namespace engine::render
{
	/// Police générale livrée avec le jeu (relatif à paths.content).
	inline constexpr std::string_view kDefaultUiFontPath = "fonts/Cinzel-Regular.ttf";

	/// Police du titre du jeu « Les Chroniques de la Lune Noire » (écrans de connexion), choisie
	/// par le propriétaire le 17/12/2026 pour garder l'impact du titre ; réservée à cet usage.
	inline constexpr std::string_view kGameTitleFontPath = "fonts/Windlass.ttf";

	/// Remplace l'ancienne police générale du jeu par la police générale ; tout autre chemin est rendu
	/// tel quel, vide compris.
	inline std::string_view ResolveUiFontPath(std::string_view configured)
	{
		return configured == "fonts/Windlass.ttf" ? kDefaultUiFontPath : configured;
	}
}

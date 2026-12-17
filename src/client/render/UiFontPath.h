#pragma once
/// Police générale de l'interface : chemin effectif selon config.json.
///
/// Le launcher conserve le config.json du joueur d'une version à l'autre. Une clé peut donc
/// désigner une police retirée du jeu : le 17/12/2026, un ancien config.json demandait encore
/// fonts/Windlass.ttf et le client s'arrêtait au démarrage.

#include <string_view>

namespace engine::render
{
	/// Police générale livrée avec le jeu (relatif à paths.content).
	inline constexpr std::string_view kDefaultUiFontPath = "fonts/Cinzel-Regular.ttf";

	/// Remplace une police retirée du jeu par la police générale ; tout autre chemin est rendu
	/// tel quel, vide compris.
	inline std::string_view ResolveUiFontPath(std::string_view configured)
	{
		return configured == "fonts/Windlass.ttf" ? kDefaultUiFontPath : configured;
	}
}

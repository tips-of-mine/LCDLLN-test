#pragma once
// NewsImages — images des actualités du portail dans le launcher (onglet « Actualités »).
//
// Décodage PNG / JPEG par WIC (Windows Imaging Component, API système : aucune
// bibliothèque tierce) en pixels RGBA 8 bits, et cache disque des fichiers
// téléchargés (`launcher_cache/news/` du dossier d'installation) pour ne pas les
// retélécharger à chaque ouverture. Les textures Direct3D sont créées par
// l'interface (Main.cpp), sur le fil principal.

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace lcdlln::launcher::win
{
	/// Image décodée, prête à devenir une texture (RGBA 8 bits, lignes contiguës).
	struct DecodedImage
	{
		uint32_t width = 0;
		uint32_t height = 0;
		std::vector<uint8_t> rgba; ///< width × height × 4 octets.
	};

	/// Image partagée entre le fil de fond et l'interface (jamais modifiée après décodage).
	using ImageHandle = std::shared_ptr<const DecodedImage>;

	/// Plus grand côté conservé après décodage (pixels) : suffit à la vue agrandie.
	inline constexpr uint32_t kNewsImageMaxSide = 1600;
	/// Taille maximale d'un fichier image téléchargé (octets ; le portail limite à 2 Mo).
	inline constexpr uint64_t kNewsImageMaxBytes = 3ull << 20;

	/// Décode un PNG ou un JPEG en RGBA, réduit (filtre Fant) pour que le plus grand
	/// côté ne dépasse pas \p maxSide.
	/// \param bytes   Contenu du fichier.
	/// \param maxSide Plus grand côté en pixels après réduction.
	/// \return nullptr si le format est inconnu, l'image vide ou plus grande que 8192 px de côté.
	/// Contrainte : COM doit être initialisé sur le fil appelant (CoInitializeEx).
	ImageHandle DecodeImageWic(const std::vector<uint8_t>& bytes, uint32_t maxSide);

	/// Récupère et décode les images des actualités (cache disque d'abord, sinon téléchargement).
	/// \param cacheDir Dossier du cache, créé au besoin ; les fichiers `*.img` qui ne
	///                 correspondent à aucune adresse de \p urls sont supprimés.
	/// \param urls     Adresses https:// par actualité (même ordre que les actualités).
	/// \param cancel   Interruption (fermeture du launcher).
	/// \return Une image par adresse, nullptr pour celle qui n'a pu être lue ou décodée.
	/// Effet de bord : écrit et nettoie \p cacheDir. Initialise COM sur le fil appelant.
	std::vector<std::vector<ImageHandle>> LoadNewsImages(const std::filesystem::path& cacheDir,
		const std::vector<std::vector<std::string>>& urls, const std::atomic<bool>& cancel);
}

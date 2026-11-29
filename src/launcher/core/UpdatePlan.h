#pragma once
// UpdatePlan — ce que le launcher doit faire pour amener l'installation locale
// à l'état décrit par un manifeste (LAUNCHER.17).
//
// Logique pure (aucun accès disque ni réseau) : l'état des fichiers locaux est
// fourni par une fonction injectée, ce qui rend la décision testable sur Linux.
//
// Règles :
//  - fichier absent → à télécharger ;
//  - fichier présent dont la taille et la date correspondent à l'état local
//    enregistré → à jour si l'empreinte enregistrée est celle du manifeste,
//    sinon ancienne version → à télécharger ;
//  - fichier présent mais inconnu ou modifié depuis l'enregistrement → à vérifier
//    (le launcher calcule son empreinte, puis tranche) ;
//  - mode « Vérifier et réparer » : tout fichier présent est à vérifier ;
//  - fichier de configuration (drapeau `c`) modifié par le joueur → conservé ;
//  - fichier installé par le launcher et absent du nouveau manifeste → à supprimer.

#include "src/launcher/core/Formats.h"

#include <cstdint>
#include <compare>
#include <functional>
#include <string>
#include <vector>

namespace lcdlln::launcher
{
	/// État d'un fichier local, tel que vu par le système de fichiers.
	struct LocalFileInfo
	{
		bool exists = false;
		uint64_t size = 0;
		int64_t mtime = 0;
	};

	/// Fonction d'interrogation du disque : chemin relatif → état.
	using StatFunction = std::function<LocalFileInfo(const std::string& relativePath)>;

	/// Décision pour une version donnée (indices dans Manifest::entries).
	struct UpdatePlan
	{
		std::vector<size_t> upToDate;       ///< Rien à faire.
		std::vector<size_t> verify;         ///< Empreinte locale à calculer avant de décider.
		std::vector<size_t> download;       ///< À télécharger (absents ou anciennes versions).
		std::vector<size_t> keptConfig;     ///< Configuration modifiée par le joueur : conservée.
		std::vector<std::string> remove;    ///< Fichiers installés devenus inutiles.
		uint64_t downloadCompressedBytes = 0; ///< Volume réseau des téléchargements certains.
		uint64_t downloadRawBytes = 0;        ///< Volume disque des téléchargements certains.
	};

	/// Calcule le plan.
	/// \param manifest   Manifeste visé.
	/// \param state      État local enregistré lors des installations précédentes.
	/// \param stat       Interrogation du disque.
	/// \param fullVerify true pour « Vérifier et réparer » : tout fichier présent est re-haché.
	UpdatePlan ComputeUpdatePlan(const Manifest& manifest, const LocalState& state, const StatFunction& stat, bool fullVerify);

	/// Plage d'octets à demander dans un paquet (requête HTTP Range).
	struct FetchRange
	{
		std::string pack;            ///< Paquet (relatif à Manifest::baseUrl).
		uint64_t begin = 0;          ///< Premier octet.
		uint64_t end = 0;            ///< Octet suivant le dernier (exclusif).
		std::vector<size_t> entries; ///< Entrées du manifeste contenues, par offset croissant.
	};

	/// Regroupe des objets en plages contiguës pour limiter le nombre de requêtes.
	/// \param maxGap   Trou maximal (octets inutiles téléchargés) toléré entre deux objets.
	/// \param maxRange Taille maximale d'une plage (mémoire tampon du launcher).
	/// \note Un objet plus grand que \p maxRange forme une plage à lui seul.
	std::vector<FetchRange> BuildFetchRanges(const Manifest& manifest, const std::vector<size_t>& entries,
		uint64_t maxGap = 1u << 20, uint64_t maxRange = 64u << 20);

	/// Version du jeu `AAAA.MM.U.C` (docs/VERSIONING.md).
	struct GameVersion
	{
		uint32_t year = 0;
		uint32_t month = 0;
		uint32_t major = 0; ///< Compteur des mises à jour importantes du mois.
		uint32_t minor = 0; ///< Compteur des corrections depuis la dernière mise à jour importante.

		/// Ordre chronologique.
		auto operator<=>(const GameVersion&) const = default;
	};

	/// Analyse `AAAA.MM.U.C`. \return false si le texte n'a pas exactement 4 entiers.
	bool ParseGameVersion(std::string_view text, GameVersion& out);

	/// Convertit une signature ECDSA encodée DER (SEQUENCE { INTEGER r, INTEGER s },
	/// format produit par `openssl dgst -sign`) en 64 octets bruts r‖s (format attendu
	/// par l'API CNG de Windows, BCryptVerifySignature).
	/// \return false si l'encodage est invalide ou un entier dépasse 32 octets.
	bool EcdsaDerToRaw(const uint8_t* der, size_t size, uint8_t raw[64]);
}

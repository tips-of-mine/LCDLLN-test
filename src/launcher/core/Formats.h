#pragma once
// Formats — fichiers texte échangés entre la CI de publication et le launcher.
//
// Trois formats volontairement textuels (lisibles, diffables, sans bibliothèque
// JSON livrée au joueur) ; spécification complète dans docs/LAUNCHER.md :
//
//  - Fichier de canal (`channel.txt`, signé ECDSA P-256 par la CI) : `cle=valeur`,
//    une ligne par clé, clés `news=` répétables (5 au plus). C'est le SEUL fichier
//    signé : il porte l'empreinte du manifeste, qui porte celle de chaque fichier.
//    Son format est figé (format=1) pour qu'un très ancien launcher sache toujours
//    se mettre à jour lui-même.
//  - Manifeste (`manifest-<build>.tsv`) : une ligne par fichier installé,
//    colonnes séparées par des tabulations ; une 9e colonne, ajoutée pour les
//    recettes de blocs (drapeau `k`), est ignorée des lecteurs qui ne la connaissent pas.
//  - Recette de blocs (objet d'une entrée `k`, voir BlockRef).
//  - État local (`launcher_state.tsv`, écrit par le launcher) : ce qui a été
//    installé et vérifié (taille, date, empreinte) pour éviter de re-hacher 51 Go
//    à chaque lancement.

#include "src/launcher/core/Codec.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lcdlln::launcher
{
	/// Une entrée du manifeste : un fichier de l'installation et l'objet qui le contient.
	struct ManifestEntry
	{
		std::string path;    ///< Chemin relatif à la racine d'installation, séparateur '/'.
		uint64_t size = 0;   ///< Taille décompressée (octets).
		std::string sha256;  ///< Empreinte du fichier décompressé (hex minuscule).
		std::string pack;    ///< Paquet contenant l'objet, relatif à `base_url` (ex. `store-001/data-1a2b-0.pack`).
		uint64_t offset = 0; ///< Position de l'objet dans le paquet.
		uint64_t csize = 0;  ///< Taille compressée de l'objet.
		Codec codec = Codec::Stored; ///< Codec de l'objet.
		std::string flags;   ///< Drapeaux : `g` = sortie du générateur de monde (CI), `c` = configuration
		                     ///< (les modifications locales du joueur sont conservées), `k` = l'objet
		                     ///< est une recette de blocs (voir BlockRef), pas le fichier lui-même.
		uint64_t blocksCsize = 0; ///< Colonne 9, entrées `k` seulement : somme des tailles compressées
		                          ///< des blocs (majorant du téléchargement, affiché avant la mise à jour).

		/// true si le drapeau \p f est présent.
		bool HasFlag(char f) const { return flags.find(f) != std::string::npos; }

		/// true si l'objet est une recette de blocs (drapeau `k`).
		bool IsBlockRecipe() const { return HasFlag('k'); }

		/// Volume réseau maximal pour installer ce fichier (recette + blocs pour `k`).
		uint64_t DownloadEstimate() const { return IsBlockRecipe() ? csize + blocksCsize : csize; }
	};

	/// Manifeste complet d'une version.
	struct Manifest
	{
		std::string baseUrl;  ///< Préfixe des URL de paquets (se termine par '/').
		std::string version;  ///< Version affichée `AAAA.MM.U.C` (vide pour un manifeste de couche CI).
		uint32_t build = 0;   ///< Numéro interne.
		std::vector<ManifestEntry> entries;
	};

	/// Entrée d'actualité du fichier de canal (`news=version|date|domaine|texte`).
	struct NewsItem
	{
		std::string version;
		std::string date;   ///< AAAA-MM-JJ.
		std::string domain; ///< Domaine du titre de PR (Carte, Combat…).
		std::string text;
	};

	/// Contenu du fichier de canal.
	struct ChannelInfo
	{
		uint32_t format = 0;          ///< Format du fichier (1).
		std::string channel;          ///< `live` ou `test`.
		std::string version;          ///< Version du jeu publiée.
		uint32_t build = 0;
		std::string commit;
		std::string published;        ///< Date ISO de publication.
		std::string manifestUrl;
		std::string manifestSha256;
		uint64_t manifestSize = 0;
		uint32_t launcherBuild = 0;   ///< Version du launcher publiée avec cette version.
		std::string launcherSha256;
		uint64_t launcherSize = 0;
		std::string launcherPackUrl;  ///< URL complète du paquet contenant le launcher.
		uint64_t launcherOffset = 0;
		uint64_t launcherCsize = 0;
		Codec launcherCodec = Codec::Stored;
		std::string statusUrl;        ///< URL du statut serveur (portail) ; vide = pas d'indicateur.
		std::string newsUrl;          ///< URL des actualités du portail (format `#lcdlln-news 1`) ; vide = onglet absent.
		std::vector<NewsItem> news;   ///< 5 dernières entrées du journal au plus.
	};

	/// Actualité du portail (GET /api/news?format=tsv, onglet « Actualités » du launcher).
	struct PortalNews
	{
		std::string date;  ///< AAAA-MM-JJ.
		std::string title;
		std::string link;  ///< Adresse https:// (vide si absente ou refusée).
		std::string text;
		std::vector<std::string> images; ///< Adresses https:// des images (\ref kMaxNewsImages au plus).
	};

	/// Nombre maximal d'actualités du portail retenues.
	inline constexpr size_t kMaxPortalNews = 5;
	/// Nombre maximal d'images par actualité.
	inline constexpr size_t kMaxNewsImages = 4;

	/// Un bloc d'une recette : contenu décompressé (taille, empreinte) et objet qui le contient.
	///
	/// Une entrée `k` du manifeste pointe vers un objet « recette », toujours stocké
	/// sans compression (codec 0, taille = csize) : le texte `#lcdlln-recipe 1` puis
	/// une ligne par bloc, dans l'ordre du fichier :
	/// `taille  sha256  paquet  position  taille_compressée  codec` (tabulations).
	/// Le fichier reconstruit est contrôlé par le SHA-256 de l'entrée du manifeste.
	struct BlockRef
	{
		uint64_t size = 0;   ///< Taille décompressée du bloc.
		std::string sha256;  ///< Empreinte du bloc décompressé (hex minuscule).
		std::string pack;    ///< Paquet, relatif à `base_url` du manifeste.
		uint64_t offset = 0; ///< Position de l'objet dans le paquet.
		uint64_t csize = 0;  ///< Taille compressée de l'objet.
		Codec codec = Codec::Stored;
	};

	/// Nombre maximal de blocs accepté dans une recette (protection contre une recette aberrante).
	inline constexpr size_t kMaxRecipeBlocks = 1u << 20;

	/// Ligne de l'état local.
	struct LocalStateEntry
	{
		uint64_t size = 0;
		int64_t mtime = 0;      ///< Date de modification (unités du système, comparée telle quelle).
		std::string sha256;
		std::string flags;
	};

	/// État local : chemin relatif → dernière installation vérifiée.
	using LocalState = std::map<std::string, LocalStateEntry>;

	/// Analyse un fichier de canal. \return nullopt si le format est inconnu ou une clé obligatoire manque.
	std::optional<ChannelInfo> ParseChannel(std::string_view text);

	/// Sérialise un fichier de canal (utilisé par les tests ; la CI écrit le même format en Python).
	std::string SerializeChannel(const ChannelInfo& info);

	/// Analyse le flux d'actualités du portail : `#lcdlln-news 1` puis une ligne par
	/// actualité `date  titre  lien  texte` (tabulations), suivie d'une ligne
	/// `#image  adresse` par image (format additif : un ancien launcher ignore les lignes `#`).
	/// Lignes mal formées ignorées, images non https refusées, 4 images au plus,
	/// \ref kMaxPortalNews actualités au plus, titres et textes tronqués (UTF-8 préservé),
	/// lien gardé seulement s'il commence par `https://` sans espace ni caractère de contrôle
	/// (le launcher l'ouvre dans le navigateur). \return nullopt sans l'en-tête.
	std::optional<std::vector<PortalNews>> ParseNewsFeed(std::string_view text);

	/// Analyse un manifeste. \return nullopt si l'en-tête ou une ligne est invalide.
	std::optional<Manifest> ParseManifest(std::string_view text);

	/// Sérialise un manifeste (ordre des entrées conservé).
	std::string SerializeManifest(const Manifest& manifest);

	/// Analyse une recette de blocs (format décrit sur BlockRef).
	/// \param expectedSize Taille du fichier reconstruit : la somme des blocs doit y être égale.
	/// \return nullopt si l'en-tête, une ligne, un chemin de paquet ou la somme des tailles est invalide.
	std::optional<std::vector<BlockRef>> ParseRecipe(std::string_view text, uint64_t expectedSize);

	/// Sérialise une recette de blocs (format décrit sur BlockRef).
	std::string SerializeRecipe(const std::vector<BlockRef>& blocks);

	/// Analyse l'état local (lignes invalides ignorées : l'état n'est qu'un cache).
	LocalState ParseLocalState(std::string_view text);

	/// Sérialise l'état local (ordre alphabétique des chemins).
	std::string SerializeLocalState(const LocalState& state);

	/// Vérifie qu'un chemin du manifeste est sûr : relatif, sans `..`, sans lecteur ni
	/// séparateur `\`, sans caractère de contrôle. Protège l'installation d'un manifeste
	/// qui tenterait d'écrire hors du dossier du jeu.
	bool IsSafeRelativePath(std::string_view path);
}

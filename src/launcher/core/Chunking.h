#pragma once
// Chunking — découpage des gros fichiers en blocs pour les correctifs (LAUNCHER A2).
//
// Un fichier modifié n'a souvent changé que localement (une route peinte dans le
// splat d'une cellule, quelques sommets d'un maillage). Plutôt que de retélécharger
// tout le fichier, la publication le découpe en blocs et le manifeste pointe vers
// une « recette » : la liste ordonnée des blocs (empreinte, taille, emplacement).
// Le launcher reconstruit le fichier en reprenant les blocs déjà présents dans
// l'ancienne version locale et ne télécharge que les autres.
//
// Deux découpages, choisis par la CI selon le fichier :
//  - par le contenu (CDC, hachage « gear » à la FastCDC) : une insertion ou une
//    suppression ne décale que les blocs voisins ; utilisé par défaut ;
//  - fixe (blocs de taille constante alignés) : pour les rasters 16 bits
//    (`.r16h`), modifiés en place, dont le codec Delta16 exige un alignement pair.
//
// Le launcher ne connaît pas le découpage employé : il cherche chaque bloc de la
// recette dans l'ancien fichier local à la même position ET parmi les blocs CDC de
// ce fichier, ce qui couvre les deux cas.
//
// Tout est en arithmétique entière déterministe : la CI (Linux) et le launcher
// (Windows) produisent exactement les mêmes blocs.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lcdlln::launcher
{
	/// Taille minimale d'un bloc CDC (octets).
	inline constexpr size_t kCdcMinSize = 256u * 1024u;
	/// Taille visée d'un bloc CDC (octets).
	inline constexpr size_t kCdcAvgSize = 1024u * 1024u;
	/// Taille maximale d'un bloc CDC (octets).
	inline constexpr size_t kCdcMaxSize = 4u * 1024u * 1024u;
	/// Taille d'un bloc fixe (octets, multiple de 8).
	inline constexpr size_t kFixedBlockSize = 1024u * 1024u;

	/// Portion d'un fichier : [offset, offset + size).
	struct ChunkSpan
	{
		size_t offset = 0;
		size_t size = 0;
	};

	/// Longueur du premier bloc CDC d'un tampon de \p size octets. Ne lit que les
	/// min(size, kCdcMaxSize) premiers octets : un appelant qui lit un fichier par
	/// morceaux obtient les mêmes blocs que CdcChunks tant qu'il fournit au moins
	/// kCdcMaxSize octets (ou tout le reste du fichier).
	size_t CdcNextCut(const uint8_t* data, size_t size);

	/// Découpe \p size octets par le contenu (CDC). Les blocs couvrent tout le
	/// tampon, dans l'ordre ; seul le dernier peut être plus petit que kCdcMinSize.
	std::vector<ChunkSpan> CdcChunks(const uint8_t* data, size_t size);

	/// Découpe un raster (en-tête de \p headerSize octets puis \p rows lignes de
	/// \p rowBytes octets) en blocs de lignes entières d'environ \p blockSize octets ;
	/// le premier bloc contient l'en-tête. Chaque bloc reste ainsi une image complète
	/// que le codec Raster peut compresser (Codec.h).
	std::vector<ChunkSpan> RasterRowChunks(size_t headerSize, size_t rowBytes, size_t rows,
		size_t blockSize = kFixedBlockSize);

	/// Découpe \p size octets en blocs fixes de \p blockSize (dernier bloc plus court).
	std::vector<ChunkSpan> FixedChunks(size_t size, size_t blockSize = kFixedBlockSize);
}

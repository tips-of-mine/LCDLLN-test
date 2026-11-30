#pragma once
// Codec — compression des objets du stockage de mise à jour (LAUNCHER.12).
//
// Format propre au projet, sans bibliothèque tierce (décision du propriétaire :
// rien de tiers dans le code livré au joueur). Cinq codecs, identifiés par un
// entier inscrit dans le manifeste (colonne `codec`) :
//
//   0 Stored          octets bruts (objet incompressible ou minuscule) ;
//   1 Lz              dictionnaire glissant (jetons littéraux / copie, entiers
//                     variables) — fichiers binaires structurés (instances, maillages) ;
//   2 Huffman         codage entropique d'ordre 0 par blocs de 256 Kio — masques
//                     et cartes très redondantes ;
//   3 Delta16Huffman  différence entre valeurs 16 bits voisines puis Huffman —
//                     heightmaps (terrain_height.r16h), dont le relief varie peu
//                     d'un échantillon au suivant ;
//   4 Raster          image (largeur × hauteur × canaux, 8 ou 16 bits, en-tête
//                     brut) : prédiction MED (LOCO-I) de chaque échantillon par ses
//                     voisins, résidus codés par plages avec des probabilités
//                     adaptatives par canal et par activité locale — rasters du
//                     terrain (splat, relief, herbe, sol, forêt).
//
// L'outil de publication essaie les codecs adaptés et garde le plus petit
// (PickBestCodec). Le décodeur vérifie toutes les bornes : un objet corrompu ou
// malveillant renvoie false, jamais d'accès hors tampon. L'intégrité finale est
// de toute façon contrôlée par le SHA-256 du fichier décompressé.
//
// Spécification binaire détaillée : docs/LAUNCHER.md §4.4 « Codecs ».

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lcdlln::launcher
{
	/// Identifiant de codec (valeurs figées : elles sont écrites dans les manifestes).
	enum class Codec : uint8_t
	{
		Stored = 0,
		Lz = 1,
		Huffman = 2,
		Delta16Huffman = 3,
		Raster = 4,
	};

	/// Nombre de codecs connus (tout identifiant >= est refusé par le décodeur).
	inline constexpr uint8_t kCodecCount = 5;

	/// Géométrie d'un raster pour le codec Raster : en-tête brut de \p headerSize
	/// octets suivi de \p height lignes de \p width pixels de \p channels échantillons
	/// entrelacés, de \p bytesPerSample octets (1, ou 2 en petit-boutiste).
	struct RasterLayout
	{
		uint64_t headerSize = 0;
		uint64_t width = 0;
		uint64_t height = 0;
		unsigned channels = 1;
		unsigned bytesPerSample = 1;

		/// true si un tampon de \p size octets a exactement cette géométrie.
		bool Matches(size_t size) const;
	};

	/// Compresse un raster (codec Raster). \pre layout.Matches(size).
	std::vector<uint8_t> CompressRaster(const RasterLayout& layout, const uint8_t* data, size_t size);

	/// Compresse \p size octets avec le codec demandé.
	/// \return Données compressées (pour Stored : copie brute).
	std::vector<uint8_t> CompressWith(Codec codec, const uint8_t* data, size_t size);

	/// Décompresse un objet.
	/// \param codec   Codec inscrit dans le manifeste.
	/// \param in      Données compressées.
	/// \param inSize  Taille compressée.
	/// \param out     Tampon de sortie, d'au moins \p rawSize octets.
	/// \param rawSize Taille décompressée attendue (manifeste).
	/// \return false si le codec est inconnu ou les données incohérentes.
	bool Decompress(Codec codec, const uint8_t* in, size_t inSize, uint8_t* out, size_t rawSize);

	/// Choisit le codec donnant le plus petit résultat parmi Stored, Lz, Huffman,
	/// Delta16Huffman (si \p tryDelta16) et Raster (si \p raster correspond à la taille).
	/// \param out Reçoit les données compressées avec le codec retourné.
	Codec PickBestCodec(const uint8_t* data, size_t size, bool tryDelta16, std::vector<uint8_t>& out,
		const RasterLayout* raster = nullptr);

	/// Filtre delta 16 bits en place (petit-boutiste) : v[i] -= v[i-1], de la fin vers le début.
	/// Un octet final impair est laissé tel quel.
	void Delta16Encode(uint8_t* data, size_t size);

	/// Inverse de Delta16Encode (somme cumulée), en place.
	void Delta16Decode(uint8_t* data, size_t size);
}

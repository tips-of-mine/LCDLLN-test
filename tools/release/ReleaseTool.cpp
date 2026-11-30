// lcdlln_release — outil de publication du client (CI uniquement, jamais livré au joueur).
//
// Construit le stockage par empreinte lu par le launcher (docs/LAUNCHER.md) :
// chaque fichier de l'installation devient un « objet » compressé (codec choisi
// automatiquement, src/launcher/core/Codec.h), rangé dans des paquets de 1,9 Gio
// au plus (limite GitHub Releases : 2 Gio par fichier). Un objet déjà publié
// (même SHA-256 dans le manifeste de base) n'est ni recompressé ni republié : une
// mise à jour ne pousse que ce qui a changé.
//
// Correctifs par blocs (A2) : un fichier d'au moins --block-min-size octets est
// découpé en blocs (src/launcher/core/Chunking.h) ; chaque bloc est un objet, et le
// manifeste pointe vers une « recette » (drapeau `k`) qui les énumère. Un bloc déjà
// publié (index --chunks) n'est pas republié ; le launcher, lui, reprend les blocs
// inchangés de l'ancienne version installée et ne télécharge que les autres.
//
// Sous-commandes :
//   pack     construit une couche (binaires, données, monde) et écrit son manifeste ;
//            les paquets sont écrits sous --pack-dir/<--pack-name>-<n>.pack ;
//   verify   relit les objets des paquets locaux et contrôle chaque empreinte ;
//   extract  reconstruit une installation complète depuis un manifeste et des paquets
//            locaux (test de bout en bout du format, sans réseau) ;
//   hash     affiche taille et SHA-256 d'un fichier.
//
// Partage le code de décodage du launcher (src/launcher/core) : ce que la CI écrit
// est relu par exactement le même code que celui du joueur.

#include "src/launcher/core/Chunking.h"
#include "src/launcher/core/Codec.h"
#include "src/launcher/core/Formats.h"
#include "src/launcher/core/Sha256.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace lcdlln::launcher;

namespace
{
	/// Taille maximale d'un paquet (sous la limite de 2 Gio d'un fichier de release).
	constexpr uint64_t kPackLimit = 1900ull * 1024ull * 1024ull;

	/// Arguments de la ligne de commande : `--cle valeur` (clés répétables).
	struct Args
	{
		std::map<std::string, std::vector<std::string>> values;

		/// Valeur unique, ou \p def si absente.
		std::string Get(const std::string& key, const std::string& def = {}) const
		{
			const auto it = values.find(key);
			return it == values.end() || it->second.empty() ? def : it->second.back();
		}

		/// Toutes les valeurs d'une clé répétable.
		std::vector<std::string> All(const std::string& key) const
		{
			const auto it = values.find(key);
			return it == values.end() ? std::vector<std::string>{} : it->second;
		}

		bool Has(const std::string& key) const { return values.count(key) != 0; }
	};

	/// Lit `--cle valeur` ; une clé suivie d'une autre clé (ou en fin) vaut « 1 ».
	Args ParseArgs(int argc, char** argv, int first)
	{
		Args a;
		for (int i = first; i < argc; ++i)
		{
			std::string k = argv[i];
			if (k.rfind("--", 0) != 0)
				continue;
			k = k.substr(2);
			if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0)
				a.values[k].push_back(argv[++i]);
			else
				a.values[k].push_back("1");
		}
		return a;
	}

	/// Lit un fichier entier. \return false si illisible.
	bool ReadFile(const fs::path& p, std::vector<uint8_t>& out)
	{
		std::ifstream in(p, std::ios::binary);
		if (!in)
			return false;
		in.seekg(0, std::ios::end);
		const std::streamoff size = in.tellg();
		if (size < 0)
			return false;
		in.seekg(0, std::ios::beg);
		out.resize(static_cast<size_t>(size));
		if (size > 0 && !in.read(reinterpret_cast<char*>(out.data()), size))
			return false;
		return true;
	}

	/// Lit un fichier texte entier.
	std::optional<std::string> ReadText(const fs::path& p)
	{
		std::vector<uint8_t> b;
		if (!ReadFile(p, b))
			return std::nullopt;
		return std::string(b.begin(), b.end());
	}

	/// Résultat du traitement d'un fichier par un fil de calcul.
	struct WorkResult
	{
		bool ok = false;
		std::string error;
		ManifestEntry entry;            ///< Chemin, taille, empreinte, drapeaux (+ emplacement si réutilisé).
		bool reused = false;            ///< Objet déjà publié (manifeste de base).
		std::vector<uint8_t> compressed; ///< Données à écrire si !reused (fichier simple).
		std::vector<BlockRef> blocks;   ///< Fichier découpé (drapeau `k`) : blocs dans l'ordre.
		std::vector<std::vector<uint8_t>> blockData; ///< Bloc compressé à écrire (vide = déjà publié).
	};

	/// Lit un index de blocs publiés (`#lcdlln-chunks 1`, puis
	/// `sha256  taille  paquet  position  taille_compressée  codec`).
	/// \return false si le fichier est illisible ou invalide.
	bool ReadChunkIndex(const fs::path& p, std::map<std::string, BlockRef>& out)
	{
		const auto text = ReadText(p);
		if (!text || text->rfind("#lcdlln-chunks 1", 0) != 0)
			return false;
		size_t s = 0;
		while (s < text->size())
		{
			size_t e = text->find('\n', s);
			if (e == std::string::npos)
				e = text->size();
			const std::string line = text->substr(s, e - s);
			s = e + 1;
			if (line.empty() || line[0] == '#')
				continue;
			std::vector<std::string> c;
			size_t from = 0;
			while (true)
			{
				const size_t tab = line.find('\t', from);
				c.push_back(line.substr(from, tab == std::string::npos ? std::string::npos : tab - from));
				if (tab == std::string::npos)
					break;
				from = tab + 1;
			}
			// Contrôle de la ligne en la relisant comme une recette d'un seul bloc.
			if (c.size() < 6)
				return false;
			const std::string one = "#lcdlln-recipe 1\n" + c[1] + "\t" + c[0] + "\t" + c[2] + "\t" + c[3] + "\t" + c[4] + "\t" + c[5] + "\n";
			uint64_t size = 0;
			try
			{
				size = std::stoull(c[1]);
			}
			catch (const std::exception&)
			{
				return false;
			}
			const auto block = ParseRecipe(one, size);
			if (!block)
				return false;
			out.emplace(block->front().sha256, block->front());
		}
		return true;
	}

	/// Ligne d'index de blocs (format de ReadChunkIndex).
	std::string ChunkIndexLine(const BlockRef& b)
	{
		return b.sha256 + "\t" + std::to_string(b.size) + "\t" + b.pack + "\t" + std::to_string(b.offset) + "\t"
			+ std::to_string(b.csize) + "\t" + std::to_string(static_cast<unsigned>(b.codec)) + "\n";
	}

	/// Sous-commande `pack` (voir docs/LAUNCHER.md §« Publication »).
	int CmdPack(const Args& a)
	{
		const fs::path root = a.Get("root");
		const std::string prefix = a.Get("prefix");
		const fs::path packDir = a.Get("pack-dir");
		const std::string packName = a.Get("pack-name");
		const std::string out = a.Get("out");
		if (root.empty() || packDir.empty() || packName.empty() || out.empty())
		{
			std::cerr << "pack : --root, --pack-dir, --pack-name et --out sont obligatoires\n";
			return 2;
		}
		const std::set<std::string> excludeNames = [&] {
			const auto v = a.All("exclude-name");
			return std::set<std::string>(v.begin(), v.end());
		}();
		const std::vector<std::string> excludePrefixes = a.All("exclude-prefix");
		const std::set<std::string> configPaths = [&] {
			const auto v = a.All("config-path");
			return std::set<std::string>(v.begin(), v.end());
		}();
		const std::vector<std::string> delta16Ext = a.All("delta16-ext");
		// Rasters du terrain : --raster EXT:entête:largeur:hauteur:canaux:octets (codec Raster).
		std::vector<std::pair<std::string, RasterLayout>> rasters;
		for (const std::string& spec : a.All("raster"))
		{
			std::vector<std::string> f;
			size_t from = 0;
			while (true)
			{
				const size_t c = spec.find(':', from);
				f.push_back(spec.substr(from, c == std::string::npos ? std::string::npos : c - from));
				if (c == std::string::npos)
					break;
				from = c + 1;
			}
			RasterLayout l;
			try
			{
				if (f.size() != 6)
					throw std::invalid_argument(spec);
				l.headerSize = std::stoull(f[1]);
				l.width = std::stoull(f[2]);
				l.height = std::stoull(f[3]);
				l.channels = static_cast<unsigned>(std::stoul(f[4]));
				l.bytesPerSample = static_cast<unsigned>(std::stoul(f[5]));
			}
			catch (const std::exception&)
			{
				std::cerr << "pack : --raster invalide (EXT:entête:largeur:hauteur:canaux:octets) : " << spec << "\n";
				return 2;
			}
			rasters.emplace_back(f[0], l);
		}
		const uint64_t blockMinSize = std::stoull(a.Get("block-min-size", "0")); // 0 = pas de découpage
		const std::string chunksOut = a.Get("chunks-out");
		const std::string extraFlags = a.Get("flags");
		const unsigned threads = std::max(1u, static_cast<unsigned>(std::stoul(a.Get("threads", std::to_string(
			std::max(1u, std::thread::hardware_concurrency()))))));

		// Objets déjà publiés : SHA-256 → emplacement.
		std::map<std::string, ManifestEntry> published;
		for (const std::string& basePath : a.All("base"))
		{
			const auto text = ReadText(basePath);
			if (!text)
			{
				std::cerr << "pack : manifeste de base illisible : " << basePath << "\n";
				return 2;
			}
			const auto base = ParseManifest(*text);
			if (!base)
			{
				std::cerr << "pack : manifeste de base invalide : " << basePath << "\n";
				return 2;
			}
			for (const ManifestEntry& e : base->entries)
				published.emplace(e.sha256, e);
		}

		// Blocs déjà publiés : SHA-256 → emplacement.
		std::map<std::string, BlockRef> publishedBlocks;
		for (const std::string& idx : a.All("chunks"))
		{
			if (!ReadChunkIndex(idx, publishedBlocks))
			{
				std::cerr << "pack : index de blocs illisible ou invalide : " << idx << "\n";
				return 2;
			}
		}

		// Liste des fichiers : --list (un chemin relatif par ligne) ou parcours complet.
		std::vector<std::string> files;
		if (a.Has("list"))
		{
			const auto text = ReadText(a.Get("list"));
			if (!text)
			{
				std::cerr << "pack : liste illisible\n";
				return 2;
			}
			size_t s = 0;
			while (s < text->size())
			{
				size_t e = text->find('\n', s);
				if (e == std::string::npos)
					e = text->size();
				std::string line = text->substr(s, e - s);
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				if (!line.empty())
					files.push_back(line);
				s = e + 1;
			}
		}
		else
		{
			for (const auto& it : fs::recursive_directory_iterator(root))
			{
				if (!it.is_regular_file() || it.is_symlink())
					continue;
				files.push_back(fs::relative(it.path(), root).generic_string());
			}
		}
		files.erase(std::remove_if(files.begin(), files.end(), [&](const std::string& rel) {
			const std::string name = fs::path(rel).filename().string();
			if (excludeNames.count(name))
				return true;
			for (const std::string& p : excludePrefixes)
				if ((prefix + rel).rfind(p, 0) == 0)
					return true;
			return false;
		}), files.end());
		std::sort(files.begin(), files.end());
		files.erase(std::unique(files.begin(), files.end()), files.end());

		fs::create_directories(packDir);
		std::vector<std::optional<WorkResult>> results(files.size());
		std::mutex mutex;
		std::condition_variable cv;
		std::atomic<size_t> nextJob{ 0 };
		size_t written = 0;              // résultats consommés par l'écrivain
		const size_t window = threads * 2 + 8; // résultats en mémoire au plus

		auto worker = [&]() {
			while (true)
			{
				const size_t i = nextJob.fetch_add(1);
				if (i >= files.size())
					return;
				{
					std::unique_lock<std::mutex> lock(mutex);
					cv.wait(lock, [&] { return i < written + window; });
				}
				WorkResult r;
				const std::string rel = files[i];
				std::vector<uint8_t> data;
				if (!ReadFile(root / fs::path(rel), data))
				{
					r.error = "lecture impossible : " + rel;
				}
				else if (data.size() > kPackLimit)
				{
					r.error = "fichier trop grand pour un paquet : " + rel;
				}
				else
				{
					r.ok = true;
					r.entry.path = prefix + rel;
					r.entry.size = data.size();
					r.entry.sha256 = Sha256Hex(data.data(), data.size());
					r.entry.flags = extraFlags;
					if (configPaths.count(r.entry.path))
						r.entry.flags += "c";
					const auto pub = published.find(r.entry.sha256);
					auto endsWith = [&](const std::string& ext) {
						return rel.size() >= ext.size() && rel.compare(rel.size() - ext.size(), ext.size(), ext) == 0;
					};
					bool delta = false;
					for (const std::string& ext : delta16Ext)
						delta |= endsWith(ext);
					// Géométrie raster, retenue seulement si la taille du fichier y correspond
					// exactement (sinon : codecs génériques, sans risque).
					const RasterLayout* raster = nullptr;
					for (const auto& [ext, layout] : rasters)
						if (endsWith(ext) && layout.Matches(data.size()))
							raster = &layout;
					if (pub != published.end())
					{
						r.reused = true;
						r.entry.pack = pub->second.pack;
						r.entry.offset = pub->second.offset;
						r.entry.csize = pub->second.csize;
						r.entry.codec = pub->second.codec;
						if (pub->second.IsBlockRecipe())
						{
							r.entry.flags += "k";
							r.entry.blocksCsize = pub->second.blocksCsize;
						}
					}
					else if (blockMinSize > 0 && data.size() >= blockMinSize && !r.entry.HasFlag('c'))
					{
						// Découpage : lignes entières pour les rasters (chaque bloc reste une image
						// pour le codec Raster), blocs fixes alignés pour les autres fichiers 16 bits
						// (codec Delta16), par le contenu sinon.
						r.entry.flags += "k";
						const size_t rowBytes = raster ? static_cast<size_t>(raster->width * raster->channels * raster->bytesPerSample) : 0;
						const std::vector<ChunkSpan> spans = raster
							? RasterRowChunks(static_cast<size_t>(raster->headerSize), rowBytes, static_cast<size_t>(raster->height))
							: delta ? FixedChunks(data.size()) : CdcChunks(data.data(), data.size());
						r.blocks.resize(spans.size());
						r.blockData.resize(spans.size());
						for (size_t k = 0; k < spans.size(); ++k)
						{
							BlockRef& b = r.blocks[k];
							const uint8_t* src = data.data() + spans[k].offset;
							b.size = spans[k].size;
							b.sha256 = Sha256Hex(src, spans[k].size);
							const auto known = publishedBlocks.find(b.sha256);
							if (known != publishedBlocks.end() && known->second.size == b.size)
								b = known->second;
							else
							{
								RasterLayout part;
								if (raster)
								{
									part = *raster;
									part.headerSize = k == 0 ? raster->headerSize : 0;
									part.height = (spans[k].size - part.headerSize) / rowBytes;
								}
								b.codec = PickBestCodec(src, spans[k].size, delta, r.blockData[k], raster ? &part : nullptr);
							}
						}
					}
					else
					{
						r.entry.codec = PickBestCodec(data.data(), data.size(), delta, r.compressed, raster);
						r.entry.csize = r.compressed.size();
					}
				}
				{
					std::lock_guard<std::mutex> lock(mutex);
					results[i] = std::move(r);
				}
				cv.notify_all();
			}
		};
		std::vector<std::thread> pool;
		for (unsigned t = 0; t < threads; ++t)
			pool.emplace_back(worker);

		Manifest layer;
		std::map<std::string, ManifestEntry> runObjects; // objets écrits pendant ce passage
		unsigned packIndex = 0;
		uint64_t packSize = 0;
		std::ofstream pack;
		uint64_t reusedBytes = 0, newRaw = 0, newCompressed = 0;
		size_t reusedCount = 0, newCount = 0;
		std::string failure;
		auto currentPackName = [&] { return packName + "-" + std::to_string(packIndex) + ".pack"; };
		// Écrit un objet dans le paquet courant (nouveau paquet si la limite est atteinte).
		// \return false si le paquet ne peut être créé (\p failure renseigné).
		auto writeObject = [&](const std::vector<uint8_t>& bytes, std::string& outPack, uint64_t& outOffset) {
			if (!pack.is_open() || packSize + bytes.size() > kPackLimit)
			{
				if (pack.is_open())
				{
					pack.close();
					++packIndex;
				}
				packSize = 0;
				const fs::path packPath = packDir / fs::path(currentPackName());
				fs::create_directories(packPath.parent_path());
				pack.open(packPath, std::ios::binary | std::ios::trunc);
				if (!pack)
				{
					failure = "création du paquet impossible";
					return false;
				}
			}
			outPack = currentPackName();
			outOffset = packSize;
			if (!bytes.empty())
				pack.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
			packSize += bytes.size();
			return true;
		};
		std::map<std::string, BlockRef> runBlocks;   // blocs écrits pendant ce passage
		std::string chunksText = "#lcdlln-chunks 1\n";
		size_t blockNew = 0, blockReused = 0;
		uint64_t blockNewRaw = 0, blockReusedRaw = 0;
		// Recettes en attente : écrites ensemble à la fin (une seule plage à télécharger).
		std::vector<std::pair<size_t, std::vector<BlockRef>>> pendingRecipes; // index dans layer.entries
		std::map<std::string, size_t> recipeBySha; // fichier découpé déjà vu → index de son entrée
		std::vector<std::pair<size_t, size_t>> recipeDuplicates; // (entrée, entrée de référence)
		for (size_t i = 0; i < files.size(); ++i)
		{
			WorkResult r;
			{
				std::unique_lock<std::mutex> lock(mutex);
				cv.wait(lock, [&] { return results[i].has_value(); });
				r = std::move(*results[i]);
				results[i].reset();
				written = i + 1;
			}
			cv.notify_all();
			if (!r.ok)
			{
				failure = r.error;
				continue;
			}
			if (!failure.empty())
				continue;
			if (!r.reused && r.entry.IsBlockRecipe())
			{
				const auto seen = recipeBySha.find(r.entry.sha256);
				if (seen != recipeBySha.end())
				{
					recipeDuplicates.emplace_back(layer.entries.size(), seen->second);
				}
				else
				{
					for (size_t k = 0; k < r.blocks.size() && failure.empty(); ++k)
					{
						BlockRef& b = r.blocks[k];
						if (!b.pack.empty())
						{
							++blockReused;
							blockReusedRaw += b.size;
							continue;
						}
						const auto again = runBlocks.find(b.sha256);
						if (again != runBlocks.end())
						{
							b = again->second;
							++blockReused;
							blockReusedRaw += b.size;
							continue;
						}
						if (!writeObject(r.blockData[k], b.pack, b.offset))
							break;
						b.csize = r.blockData[k].size();
						runBlocks.emplace(b.sha256, b);
						chunksText += ChunkIndexLine(b);
						++blockNew;
						blockNewRaw += b.size;
						newCompressed += b.csize;
					}
					recipeBySha.emplace(r.entry.sha256, layer.entries.size());
					pendingRecipes.emplace_back(layer.entries.size(), std::move(r.blocks));
					++newCount;
					newRaw += r.entry.size;
				}
			}
			else if (!r.reused)
			{
				const auto dup = runObjects.find(r.entry.sha256);
				if (dup != runObjects.end())
				{
					r.entry.pack = dup->second.pack;
					r.entry.offset = dup->second.offset;
					r.entry.csize = dup->second.csize;
					r.entry.codec = dup->second.codec;
				}
				else
				{
					if (!writeObject(r.compressed, r.entry.pack, r.entry.offset))
						continue;
					runObjects.emplace(r.entry.sha256, r.entry);
					++newCount;
					newRaw += r.entry.size;
					newCompressed += r.compressed.size();
				}
			}
			else
			{
				++reusedCount;
				reusedBytes += r.entry.size;
			}
			layer.entries.push_back(std::move(r.entry));
		}
		for (std::thread& t : pool)
			t.join();

		// Recettes des fichiers découpés, contiguës en fin de paquet ; puis leurs doublons.
		for (auto& [index, blocks] : pendingRecipes)
		{
			if (!failure.empty())
				break;
			ManifestEntry& e = layer.entries[index];
			const std::string text = SerializeRecipe(blocks);
			const std::vector<uint8_t> bytes(text.begin(), text.end());
			if (!writeObject(bytes, e.pack, e.offset))
				break;
			e.csize = bytes.size();
			e.codec = Codec::Stored;
			e.blocksCsize = 0;
			for (const BlockRef& b : blocks)
				e.blocksCsize += b.csize;
			newCompressed += e.csize;
		}
		for (const auto& [index, ref] : recipeDuplicates)
		{
			const ManifestEntry& src = layer.entries[ref];
			ManifestEntry& e = layer.entries[index];
			e.pack = src.pack;
			e.offset = src.offset;
			e.csize = src.csize;
			e.codec = src.codec;
			e.blocksCsize = src.blocksCsize;
		}
		if (pack.is_open())
			pack.close();
		if (!failure.empty())
		{
			std::cerr << "pack : " << failure << "\n";
			return 1;
		}
		std::ofstream mo(out, std::ios::binary | std::ios::trunc);
		mo << SerializeManifest(layer);
		if (!mo)
		{
			std::cerr << "pack : écriture du manifeste impossible\n";
			return 1;
		}
		if (!chunksOut.empty())
		{
			std::ofstream co(chunksOut, std::ios::binary | std::ios::trunc);
			co << chunksText;
			if (!co)
			{
				std::cerr << "pack : écriture de l'index de blocs impossible\n";
				return 1;
			}
		}
		std::printf("[pack] %zu fichier(s) : %zu réutilisé(s) (%.2f Go), %zu nouveau(x) %.2f Go -> %.2f Go compressés, %u paquet(s)\n",
			layer.entries.size(), reusedCount, reusedBytes / 1e9, newCount, newRaw / 1e9, newCompressed / 1e9,
			newCount ? packIndex + 1 : 0u);
		if (blockNew + blockReused > 0)
			std::printf("[pack] blocs : %zu nouveau(x) (%.2f Go), %zu déjà publié(s) (%.2f Go)\n", blockNew, blockNewRaw / 1e9,
				blockReused, blockReusedRaw / 1e9);
		return 0;
	}

	/// Lit et décompresse un objet d'un paquet local, puis contrôle son empreinte.
	/// \param what Nom affiché dans les messages d'erreur.
	bool LoadRaw(const fs::path& packRoot, const std::string& packName, uint64_t offset, uint64_t csize, Codec codec,
		uint64_t size, const std::string& sha256, const std::string& what, std::vector<uint8_t>& raw, std::string& error)
	{
		std::ifstream in(packRoot / fs::path(packName), std::ios::binary);
		if (!in)
		{
			error = "paquet absent : " + packName;
			return false;
		}
		std::vector<uint8_t> comp(static_cast<size_t>(csize));
		in.seekg(static_cast<std::streamoff>(offset));
		if (csize > 0 && !in.read(reinterpret_cast<char*>(comp.data()), static_cast<std::streamsize>(csize)))
		{
			error = "objet tronqué : " + what;
			return false;
		}
		raw.assign(static_cast<size_t>(size), 0);
		if (!Decompress(codec, comp.data(), comp.size(), raw.data(), raw.size()))
		{
			error = "décompression impossible : " + what;
			return false;
		}
		if (!sha256.empty() && Sha256Hex(raw.data(), raw.size()) != sha256)
		{
			error = "empreinte incorrecte : " + what;
			return false;
		}
		return true;
	}

	/// Charge le fichier d'une entrée du manifeste depuis des paquets locaux ; une entrée
	/// `k` est reconstruite depuis sa recette et ses blocs.
	/// \param onlyLocal Contrôle seulement les blocs présents localement (couche en cours
	///                  de publication : ses blocs déjà publiés sont ailleurs) ; \p complete
	///                  vaut alors false si le fichier n'a pas pu être reconstruit en entier.
	bool LoadObject(const fs::path& packRoot, const ManifestEntry& e, std::vector<uint8_t>& raw, std::string& error,
		bool onlyLocal = false, bool* complete = nullptr)
	{
		if (complete)
			*complete = true;
		if (!e.IsBlockRecipe())
			return LoadRaw(packRoot, e.pack, e.offset, e.csize, e.codec, e.size, e.sha256, e.path, raw, error);
		std::vector<uint8_t> recipeBytes;
		if (!LoadRaw(packRoot, e.pack, e.offset, e.csize, Codec::Stored, e.csize, {}, e.path + " (recette)", recipeBytes, error))
			return false;
		const auto blocks = ParseRecipe(std::string_view(reinterpret_cast<const char*>(recipeBytes.data()), recipeBytes.size()), e.size);
		if (!blocks)
		{
			error = "recette invalide : " + e.path;
			return false;
		}
		raw.clear();
		raw.reserve(static_cast<size_t>(e.size));
		bool whole = true;
		std::vector<uint8_t> part;
		for (const BlockRef& b : *blocks)
		{
			if (onlyLocal && !fs::exists(packRoot / fs::path(b.pack)))
			{
				whole = false;
				continue;
			}
			if (!LoadRaw(packRoot, b.pack, b.offset, b.csize, b.codec, b.size, b.sha256, e.path + " (bloc)", part, error))
				return false;
			raw.insert(raw.end(), part.begin(), part.end());
		}
		if (whole && Sha256Hex(raw.data(), raw.size()) != e.sha256)
		{
			error = "empreinte incorrecte : " + e.path;
			return false;
		}
		if (complete)
			*complete = whole;
		return true;
	}

	/// Sous-commande `verify` : relit chaque objet présent localement.
	int CmdVerify(const Args& a)
	{
		const auto text = ReadText(a.Get("manifest"));
		const auto m = text ? ParseManifest(*text) : std::nullopt;
		if (!m)
		{
			std::cerr << "verify : manifeste illisible ou invalide\n";
			return 2;
		}
		const fs::path packRoot = a.Get("pack-root");
		const bool onlyLocal = a.Has("only-local");
		size_t checked = 0;
		std::set<std::string> seen;
		for (const ManifestEntry& e : m->entries)
		{
			if (onlyLocal && !fs::exists(packRoot / fs::path(e.pack)))
				continue;
			if (!seen.insert(e.sha256).second)
				continue;
			std::vector<uint8_t> raw;
			std::string err;
			if (!LoadObject(packRoot, e, raw, err, onlyLocal))
			{
				std::cerr << "verify : " << err << "\n";
				return 1;
			}
			++checked;
		}
		std::printf("[verify] %zu objet(s) contrôlé(s)\n", checked);
		return 0;
	}

	/// Sous-commande `extract` : reconstruit l'installation décrite par un manifeste.
	int CmdExtract(const Args& a)
	{
		const auto text = ReadText(a.Get("manifest"));
		const auto m = text ? ParseManifest(*text) : std::nullopt;
		if (!m)
		{
			std::cerr << "extract : manifeste illisible ou invalide\n";
			return 2;
		}
		const fs::path packRoot = a.Get("pack-root");
		const fs::path outDir = a.Get("out");
		for (const ManifestEntry& e : m->entries)
		{
			std::vector<uint8_t> raw;
			std::string err;
			if (!LoadObject(packRoot, e, raw, err))
			{
				std::cerr << "extract : " << err << "\n";
				return 1;
			}
			const fs::path dst = outDir / fs::path(e.path);
			fs::create_directories(dst.parent_path());
			std::ofstream o(dst, std::ios::binary | std::ios::trunc);
			if (!raw.empty())
				o.write(reinterpret_cast<const char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
			if (!o)
			{
				std::cerr << "extract : écriture impossible : " << dst << "\n";
				return 1;
			}
		}
		std::printf("[extract] %zu fichier(s)\n", m->entries.size());
		return 0;
	}

	/// Sous-commande `hash` : « taille sha256 » d'un fichier.
	int CmdHash(const Args& a)
	{
		std::vector<uint8_t> data;
		if (!ReadFile(a.Get("file"), data))
		{
			std::cerr << "hash : fichier illisible\n";
			return 2;
		}
		std::printf("%zu %s\n", data.size(), Sha256Hex(data.data(), data.size()).c_str());
		return 0;
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		std::cerr << "usage : lcdlln_release <pack|verify|extract|hash> [--options]\n"
		             "  pack    --root DIR --pack-dir DIR --pack-name NOM --out COUCHE.tsv [--prefix P] [--base M.tsv]...\n"
		             "          [--list F] [--exclude-name N]... [--exclude-prefix P]... [--config-path P]...\n"
		             "          [--delta16-ext .r16h]... [--flags g] [--threads N]\n"
		             "          [--block-min-size OCTETS] [--chunks INDEX.tsv]... [--chunks-out INDEX.tsv]\n"
		             "          [--raster EXT:entête:largeur:hauteur:canaux:octets]...\n"
		             "  verify  --manifest M.tsv --pack-root DIR [--only-local]\n"
		             "  extract --manifest M.tsv --pack-root DIR --out DIR\n"
		             "  hash    --file F\n";
		return 2;
	}
	const std::string cmd = argv[1];
	const Args a = ParseArgs(argc, argv, 2);
	try
	{
		if (cmd == "pack")
			return CmdPack(a);
		if (cmd == "verify")
			return CmdVerify(a);
		if (cmd == "extract")
			return CmdExtract(a);
		if (cmd == "hash")
			return CmdHash(a);
	}
	catch (const std::exception& ex)
	{
		std::cerr << cmd << " : " << ex.what() << "\n";
		return 1;
	}
	std::cerr << "commande inconnue : " << cmd << "\n";
	return 2;
}

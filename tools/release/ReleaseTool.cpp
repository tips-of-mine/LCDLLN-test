// lcdlln_release — outil de publication du client (CI uniquement, jamais livré au joueur).
//
// Construit le stockage par empreinte lu par le launcher (docs/LAUNCHER.md) :
// chaque fichier de l'installation devient un « objet » compressé (codec choisi
// automatiquement, src/launcher/core/Codec.h), rangé dans des paquets de 1,9 Gio
// au plus (limite GitHub Releases : 2 Gio par fichier). Un objet déjà publié
// (même SHA-256 dans le manifeste de base) n'est ni recompressé ni republié : une
// mise à jour ne pousse que ce qui a changé.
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
#include <string>
#include <thread>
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
		std::vector<uint8_t> compressed; ///< Données à écrire si !reused.
	};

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
					if (pub != published.end())
					{
						r.reused = true;
						r.entry.pack = pub->second.pack;
						r.entry.offset = pub->second.offset;
						r.entry.csize = pub->second.csize;
						r.entry.codec = pub->second.codec;
					}
					else
					{
						bool delta = false;
						for (const std::string& ext : delta16Ext)
							if (rel.size() >= ext.size() && rel.compare(rel.size() - ext.size(), ext.size(), ext) == 0)
								delta = true;
						r.entry.codec = PickBestCodec(data.data(), data.size(), delta, r.compressed);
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
			if (!r.reused)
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
					if (!pack.is_open() || packSize + r.compressed.size() > kPackLimit)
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
							continue;
						}
					}
					r.entry.pack = currentPackName();
					r.entry.offset = packSize;
					if (!r.compressed.empty())
						pack.write(reinterpret_cast<const char*>(r.compressed.data()), static_cast<std::streamsize>(r.compressed.size()));
					packSize += r.compressed.size();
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
		std::printf("[pack] %zu fichier(s) : %zu réutilisé(s) (%.2f Go), %zu nouveau(x) %.2f Go -> %.2f Go compressés, %u paquet(s)\n",
			layer.entries.size(), reusedCount, reusedBytes / 1e9, newCount, newRaw / 1e9, newCompressed / 1e9,
			newCount ? packIndex + 1 : 0u);
		return 0;
	}

	/// Lit un objet d'un paquet local et le décompresse ; vérifie l'empreinte.
	bool LoadObject(const fs::path& packRoot, const ManifestEntry& e, std::vector<uint8_t>& raw, std::string& error)
	{
		std::ifstream in(packRoot / fs::path(e.pack), std::ios::binary);
		if (!in)
		{
			error = "paquet absent : " + e.pack;
			return false;
		}
		std::vector<uint8_t> comp(static_cast<size_t>(e.csize));
		in.seekg(static_cast<std::streamoff>(e.offset));
		if (e.csize > 0 && !in.read(reinterpret_cast<char*>(comp.data()), static_cast<std::streamsize>(e.csize)))
		{
			error = "objet tronqué : " + e.path;
			return false;
		}
		raw.assign(static_cast<size_t>(e.size), 0);
		if (!Decompress(e.codec, comp.data(), comp.size(), raw.data(), raw.size()))
		{
			error = "décompression impossible : " + e.path;
			return false;
		}
		if (Sha256Hex(raw.data(), raw.size()) != e.sha256)
		{
			error = "empreinte incorrecte : " + e.path;
			return false;
		}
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
			if (!LoadObject(packRoot, e, raw, err))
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

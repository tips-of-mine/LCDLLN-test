/**
 * LAUNCHER — tests du cœur portable du launcher (src/launcher/core).
 * Aucun réseau, aucune API Windows : exécutés sous Linux par ctest (build-linux).
 *
 * Couvre : SHA-256 (vecteurs FIPS), codecs (aller-retour sur données variées,
 * tailles limites, données corrompues sans plantage), formats texte (canal,
 * manifeste, état), plan de mise à jour, regroupement des plages, version du jeu,
 * conversion de signature DER → brute, codec Raster (images du terrain),
 * découpage en blocs et recettes (A2),
 * installation par blocs (reprise des blocs inchangés de l'ancienne version).
 */

#include "src/launcher/core/Chunking.h"
#include "src/launcher/core/Codec.h"
#include "src/launcher/core/Formats.h"
#include "src/launcher/core/Installer.h"
#include "src/launcher/core/ServerStatus.h"
#include "src/launcher/core/Sha256.h"
#include "src/launcher/core/UpdatePlan.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace lcdlln::launcher;

namespace
{
	int s_fail = 0;

	/// Enregistre un échec sans interrompre la suite.
	void Check(bool cond, const std::string& msg)
	{
		if (!cond)
		{
			++s_fail;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}

	/// Vérifie l'aller-retour d'un codec sur \p data.
	void RoundTrip(Codec c, const std::vector<uint8_t>& data, const std::string& label)
	{
		const std::vector<uint8_t> comp = CompressWith(c, data.data(), data.size());
		std::vector<uint8_t> back(data.size() + 1, 0xCD);
		const bool ok = Decompress(c, comp.data(), comp.size(), back.data(), data.size());
		Check(ok, label + " : décompression");
		Check(ok && (data.empty() || std::memcmp(back.data(), data.data(), data.size()) == 0), label + " : octets identiques");
		Check(back[data.size()] == 0xCD, label + " : pas d'écriture hors tampon");
	}
}

static void TestSha256()
{
	Check(Sha256Hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "sha256('')");
	Check(Sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256('abc')");
	const char* two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
	Check(Sha256Hex(two, std::strlen(two)) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "sha256(448 bits)");
	std::string million(1000000, 'a');
	Sha256 inc;
	for (size_t i = 0; i < million.size(); i += 777)
		inc.Update(million.data() + i, std::min<size_t>(777, million.size() - i));
	Check(Sha256::ToHex(inc.Final()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "sha256(1M 'a') incrémental");
}

static void TestCodecs()
{
	std::mt19937 rng(1234);
	std::vector<std::vector<uint8_t>> samples;
	samples.push_back({});
	samples.push_back({ 42 });
	samples.push_back(std::vector<uint8_t>(5, 7));
	samples.push_back(std::vector<uint8_t>(300000, 9)); // un seul symbole, plusieurs blocs
	{
		std::vector<uint8_t> r(200000);
		for (auto& b : r)
			b = static_cast<uint8_t>(rng());
		samples.push_back(r); // incompressible
	}
	{
		std::vector<uint8_t> t;
		const std::string phrase = "Les Chroniques de la Lune Noire ; ";
		while (t.size() < 600000)
			t.insert(t.end(), phrase.begin(), phrase.end());
		t.push_back(1);
		samples.push_back(t); // répétitions longues
	}
	{
		// Pseudo-heightmap : relief lisse sur 16 bits (taille impaire pour l'octet final).
		std::vector<uint8_t> h;
		uint16_t v = 30000;
		for (int i = 0; i < 2049 * 64; ++i)
		{
			v = static_cast<uint16_t>(v + static_cast<int>(rng() % 7) - 3);
			h.push_back(static_cast<uint8_t>(v));
			h.push_back(static_cast<uint8_t>(v >> 8));
		}
		h.push_back(0x5A);
		samples.push_back(h);
	}
	{
		// Masque peu varié (quelques valeurs fréquentes).
		std::vector<uint8_t> m(400000);
		for (auto& b : m)
			b = static_cast<uint8_t>((rng() % 100) < 90 ? 0 : (rng() % 4) * 60);
		samples.push_back(m);
	}
	const Codec codecs[] = { Codec::Stored, Codec::Lz, Codec::Huffman, Codec::Delta16Huffman };
	for (size_t s = 0; s < samples.size(); ++s)
		for (Codec c : codecs)
			RoundTrip(c, samples[s], "échantillon " + std::to_string(s) + " codec " + std::to_string(static_cast<int>(c)));

	// Le choix automatique doit compresser la pseudo-heightmap et restituer les octets.
	{
		const auto& h = samples[6];
		std::vector<uint8_t> out;
		const Codec best = PickBestCodec(h.data(), h.size(), true, out);
		Check(out.size() < h.size() / 2, "PickBestCodec : heightmap compressée de plus de moitié");
		std::vector<uint8_t> back(h.size());
		Check(Decompress(best, out.data(), out.size(), back.data(), back.size()) && back == h, "PickBestCodec : aller-retour");
	}

	// Données corrompues : aucun plantage, échec ou octets différents (le SHA-256 tranche).
	for (Codec c : { Codec::Lz, Codec::Huffman, Codec::Delta16Huffman })
	{
		const auto& src = samples[5];
		std::vector<uint8_t> comp = CompressWith(c, src.data(), src.size());
		for (int trial = 0; trial < 200; ++trial)
		{
			std::vector<uint8_t> bad = comp;
			if (bad.empty())
				break;
			bad[rng() % bad.size()] ^= static_cast<uint8_t>(1u << (rng() % 8));
			if (trial % 3 == 0)
				bad.resize(rng() % bad.size());
			std::vector<uint8_t> back(src.size());
			(void)Decompress(c, bad.data(), bad.size(), back.data(), back.size());
		}
	}
	std::vector<uint8_t> dummy(10);
	Check(!Decompress(static_cast<Codec>(9), dummy.data(), dummy.size(), dummy.data(), dummy.size()), "codec inconnu refusé");
	Check(!Decompress(Codec::Stored, dummy.data(), 5, dummy.data(), 10), "Stored : taille incohérente refusée");
}

static void TestRasterCodec()
{
	std::mt19937 rng(5);
	// Splat synthétique : 3 poids de somme 255 + alpha nul, relief doux + bruit.
	RasterLayout splat{ 12, 64, 48, 4, 1 };
	std::vector<uint8_t> s(12 + 64 * 48 * 4);
	for (size_t i = 0; i < 12; ++i)
		s[i] = static_cast<uint8_t>(i * 7);
	for (size_t y = 0; y < 48; ++y)
		for (size_t x = 0; x < 64; ++x)
		{
			uint8_t* p = &s[12 + (y * 64 + x) * 4];
			const unsigned w0 = std::min<unsigned>(255, static_cast<unsigned>(x * 3 + y + (rng() % 3)));
			const unsigned w1 = std::min<unsigned>(255 - w0, static_cast<unsigned>(y * 2));
			p[0] = static_cast<uint8_t>(w0);
			p[1] = static_cast<uint8_t>(w1);
			p[2] = static_cast<uint8_t>(255 - w0 - w1);
			p[3] = 0;
		}
	Check(splat.Matches(s.size()) && !splat.Matches(s.size() + 1), "raster : géométrie contrôlée");
	const std::vector<uint8_t> cs = CompressRaster(splat, s.data(), s.size());
	std::vector<uint8_t> back(s.size());
	Check(Decompress(Codec::Raster, cs.data(), cs.size(), back.data(), back.size()) && back == s, "raster 8 bits, 4 canaux : aller-retour");
	Check(cs.size() * 4 < s.size(), "raster : poids liés bien compressés (" + std::to_string(cs.size()) + " / " + std::to_string(s.size()) + ")");

	// Relief 16 bits (valeurs extrêmes comprises : échappement des grands résidus).
	RasterLayout height{ 12, 33, 17, 1, 2 };
	std::vector<uint8_t> h(12 + 33 * 17 * 2);
	for (size_t i = 0; i < 33 * 17; ++i)
	{
		const uint16_t v = (i % 97 == 0) ? static_cast<uint16_t>(rng()) : static_cast<uint16_t>(20000 + (i % 33) * 40 + (i / 33) * 25);
		h[12 + i * 2] = static_cast<uint8_t>(v);
		h[12 + i * 2 + 1] = static_cast<uint8_t>(v >> 8);
	}
	const std::vector<uint8_t> ch = CompressRaster(height, h.data(), h.size());
	back.assign(h.size(), 0);
	Check(Decompress(Codec::Raster, ch.data(), ch.size(), back.data(), back.size()) && back == h, "raster 16 bits : aller-retour");

	// Bloc de lignes sans en-tête, une seule ligne, une seule colonne.
	RasterLayout row{ 0, 64, 1, 4, 1 };
	const std::vector<uint8_t> cr = CompressRaster(row, s.data() + 12, 256);
	back.assign(256, 0);
	Check(Decompress(Codec::Raster, cr.data(), cr.size(), back.data(), back.size())
		&& std::equal(back.begin(), back.end(), s.begin() + 12), "raster : une ligne");
	RasterLayout col{ 0, 1, 200, 1, 2 };
	const std::vector<uint8_t> cc = CompressRaster(col, h.data() + 12, 400);
	back.assign(400, 0);
	Check(Decompress(Codec::Raster, cc.data(), cc.size(), back.data(), back.size())
		&& std::equal(back.begin(), back.end(), h.begin() + 12), "raster : une colonne");

	// Choix automatique, refus des flux incohérents.
	std::vector<uint8_t> picked;
	Check(PickBestCodec(s.data(), s.size(), false, picked, &splat) == Codec::Raster, "raster retenu par PickBestCodec");
	back.assign(s.size(), 0);
	Check(!Decompress(Codec::Raster, cs.data(), cs.size(), back.data(), back.size() - 1), "raster : taille attendue contrôlée");
	Check(!Decompress(Codec::Raster, cs.data(), cs.size() / 2, back.data(), back.size()), "raster : flux tronqué refusé");
	std::vector<uint8_t> bad = cs;
	bad[2] = 9; // 9 canaux : hors bornes
	Check(!Decompress(Codec::Raster, bad.data(), bad.size(), back.data(), back.size()), "raster : en-tête invalide refusé");
	// Octets altérés dans les résidus : décodage borné, sans accès hors tampon.
	bad = cs;
	for (size_t i = 40; i < bad.size(); i += 13)
		bad[i] ^= 0x5A;
	const bool ok = Decompress(Codec::Raster, bad.data(), bad.size(), back.data(), back.size());
	Check(!ok || back != s, "raster : données altérées détectées ou différentes");
	// Altérations aléatoires (une par essai) : jamais d'accès hors tampon (ASan) ni de plantage.
	for (int t = 0; t < 400; ++t)
	{
		bad = (t % 2) ? cs : ch;
		bad[rng() % bad.size()] ^= static_cast<uint8_t>(1u + rng() % 255);
		back.assign((t % 2) ? s.size() : h.size(), 0);
		(void)Decompress(Codec::Raster, bad.data(), bad.size(), back.data(), back.size());
	}

	// Blocs de lignes entières.
	const std::vector<ChunkSpan> rc = RasterRowChunks(12, 8192, 2048, 1u << 20);
	Check(rc.size() == 16 && rc[0].size == 12 + 128 * 8192 && rc[1].offset == rc[0].size && rc[15].size == 128 * 8192,
		"raster : blocs de lignes entières");
	const std::vector<ChunkSpan> odd = RasterRowChunks(12, 4098, 2049, 1u << 20);
	size_t total = 0;
	for (const ChunkSpan& c : odd)
		total += c.size;
	Check(total == 12 + size_t(4098) * 2049 && (odd.back().size % 4098) == 0, "raster : dernier bloc de lignes partiel");
}

static void TestFormats()
{
	Manifest m;
	m.baseUrl = "https://github.com/o/r/releases/download/";
	m.version = "2026.11.0.3";
	m.build = 42;
	m.entries.push_back({ "lcdlln.exe", 10, std::string(64, 'a'), "store-001/bin-0.pack", 0, 8, Codec::Lz, "" });
	m.entries.push_back({ "game/data/zones/cell_n000_e000/terrain_height.r16h", 100, std::string(64, 'b'),
		"store-001/data-0.pack", 1024, 50, Codec::Delta16Huffman, "g" });
	m.entries.push_back({ "config.json", 5, std::string(64, 'c'), "store-001/bin-0.pack", 8, 5, Codec::Stored, "c" });
	const auto parsed = ParseManifest(SerializeManifest(m));
	Check(parsed.has_value(), "manifeste : aller-retour");
	if (parsed)
	{
		Check(parsed->version == "2026.11.0.3" && parsed->build == 42 && parsed->baseUrl == m.baseUrl, "manifeste : en-tête");
		Check(parsed->entries.size() == 3 && parsed->entries[1].codec == Codec::Delta16Huffman
			&& parsed->entries[1].HasFlag('g') && parsed->entries[2].HasFlag('c'), "manifeste : entrées");
	}
	Check(!ParseManifest("#lcdlln-manifest 1\n../evil\t1\t" + std::string(64, 'a') + "\tp\t0\t1\t0\t\n").has_value(),
		"manifeste : chemin remontant refusé");
	Check(!ParseManifest("#lcdlln-manifest 1\nC:/x\t1\t" + std::string(64, 'a') + "\tp\t0\t1\t0\t\n").has_value(),
		"manifeste : chemin absolu Windows refusé");
	Check(!ParseManifest("x\t1\n").has_value(), "manifeste : en-tête manquant refusé");

	ChannelInfo ch;
	ch.format = 1;
	ch.channel = "test";
	ch.version = "2026.11.0.3";
	ch.build = 42;
	ch.manifestUrl = "https://x/manifest-42.tsv";
	ch.manifestSha256 = std::string(64, 'd');
	ch.manifestSize = 1234;
	ch.launcherBuild = 3;
	ch.launcherSha256 = std::string(64, 'e');
	ch.launcherCodec = Codec::Lz;
	ch.statusUrl = "https://portail/api/server-status";
	ch.newsUrl = "https://portail/api/news?format=tsv";
	ch.news.push_back({ "2026.11.0.3", "2026-11-28", "Carte", "Lhynn | et l'Oracle\tsur deux lignes" });
	const auto pc = ParseChannel(SerializeChannel(ch));
	Check(pc.has_value(), "canal : aller-retour");
	if (pc)
	{
		Check(pc->channel == "test" && pc->build == 42 && pc->launcherBuild == 3 && pc->launcherCodec == Codec::Lz, "canal : champs");
		Check(pc->newsUrl == ch.newsUrl, "canal : adresse des actualités");
		Check(pc->news.size() == 1 && pc->news[0].domain == "Carte" && pc->news[0].text.find('|') == std::string::npos,
			"canal : actualité nettoyée");
	}
	Check(!ParseChannel("#lcdlln-channel 1\nformat=2\nmanifest_url=x\nmanifest_sha256=" + std::string(64, 'a') + "\n").has_value(),
		"canal : format inconnu refusé");

	// Actualités du portail : lignes invalides ignorées, liens non https refusés, 5 au plus.
	std::string feed = "\xEF\xBB\xBF#lcdlln-news 1\r\n"
		"2026-12-01\tPatch \xC3\xA9t\xC3\xA9\thttps://portail/roadmap\tTexte\r\n"
		"2026-12-01\tPiege\tjavascript:alert(1)\tTexte\n"
		"2026-12-01\tEspace\thttps://a b\tTexte\n"
		"ligne sans tabulation\n"
		"2026-12-01\t\t\tTitre vide ignore\n";
	for (int i = 0; i < 6; ++i)
		feed += "2026-11-30\tN" + std::to_string(i) + "\t\tT\n";
	const auto nf = ParseNewsFeed(feed);
	Check(nf.has_value() && nf->size() == kMaxPortalNews, "actualités : 5 au plus");
	if (nf && nf->size() == kMaxPortalNews)
	{
		Check((*nf)[0].title == "Patch \xC3\xA9t\xC3\xA9" && (*nf)[0].link == "https://portail/roadmap", "actualités : champs");
		Check((*nf)[1].link.empty() && (*nf)[2].link.empty(), "actualités : liens dangereux refusés");
		Check((*nf)[3].title == "N0", "actualités : lignes invalides ignorées");
	}
	Check(!ParseNewsFeed("<html>erreur</html>\n#lcdlln-news 1\n").has_value(), "actualités : en-tête en première ligne seulement");
	const auto withImages = ParseNewsFeed("#lcdlln-news 1\n#image\thttps://p/orpheline.png\n"
		"2026-12-01\tA\t\tT\n#image\thttps://p/1.png\n#image\tjavascript:x\n#image\thttps://p/2.jpg\n"
		"#image\thttps://p/3.png\n#image\thttps://p/4.png\n#image\thttps://p/5.png\n2026-12-01\tB\t\tT\n");
	Check(withImages && withImages->size() == 2, "actualités : images sans effet sur le nombre d'actualités");
	if (withImages && withImages->size() == 2)
	{
		Check((*withImages)[0].images.size() == kMaxNewsImages && (*withImages)[0].images[0] == "https://p/1.png"
			&& (*withImages)[0].images[1] == "https://p/2.jpg", "actualités : images (4 au plus, https seulement)");
		Check((*withImages)[1].images.empty(), "actualités : image orpheline ignorée");
	}
	const auto longNews = ParseNewsFeed("#lcdlln-news 1\nd\t" + std::string(600, 'a') + "\t\t" + std::string(4095, 'b') + "\xC3\xA9\n");
	Check(longNews && longNews->size() == 1 && (*longNews)[0].title.size() == 512 && (*longNews)[0].text.size() == 4095,
		"actualités : troncature sans couper un caractère UTF-8");

	LocalState st;
	st["lcdlln.exe"] = { 10, 123456, std::string(64, 'a'), "" };
	st["config.json"] = { 5, 99, std::string(64, 'c'), "c" };
	const LocalState back = ParseLocalState(SerializeLocalState(st));
	Check(back.size() == 2 && back.at("config.json").flags == "c" && back.at("lcdlln.exe").mtime == 123456, "état : aller-retour");

	Check(IsSafeRelativePath("game/data/a.bin"), "chemin sûr");
	Check(!IsSafeRelativePath("game//a") && !IsSafeRelativePath("./a") && !IsSafeRelativePath("a\\b"), "chemins non sûrs");
}

static void TestPlan()
{
	Manifest m;
	m.entries.push_back({ "missing.bin", 10, std::string(64, '1'), "p", 0, 4, Codec::Lz, "" });
	m.entries.push_back({ "same.bin", 10, std::string(64, '2'), "p", 4, 4, Codec::Lz, "" });
	m.entries.push_back({ "old.bin", 10, std::string(64, '3'), "p", 8, 4, Codec::Lz, "" });
	m.entries.push_back({ "touched.bin", 10, std::string(64, '4'), "p", 12, 4, Codec::Lz, "" });
	m.entries.push_back({ "config.json", 10, std::string(64, '5'), "p", 16, 4, Codec::Lz, "c" });
	m.entries.push_back({ "config/server.ini", 10, std::string(64, '6'), "p", 20, 4, Codec::Lz, "c" });
	LocalState st;
	st["same.bin"] = { 10, 1, std::string(64, '2'), "" };
	st["old.bin"] = { 10, 1, std::string(64, '9'), "" };
	st["touched.bin"] = { 10, 1, std::string(64, '4'), "" };
	st["config.json"] = { 10, 1, std::string(64, '0'), "c" };     // non modifié, ancienne version
	st["config/server.ini"] = { 10, 1, std::string(64, '0'), "c" }; // modifié par le joueur
	st["obsolete.bin"] = { 3, 1, std::string(64, '7'), "" };
	std::map<std::string, LocalFileInfo> disk = {
		{ "same.bin", { true, 10, 1 } },
		{ "old.bin", { true, 10, 1 } },
		{ "touched.bin", { true, 10, 2 } },
		{ "config.json", { true, 10, 1 } },
		{ "config/server.ini", { true, 11, 5 } },
	};
	StatFunction stat = [&](const std::string& p) {
		const auto it = disk.find(p);
		return it == disk.end() ? LocalFileInfo{} : it->second;
	};
	const UpdatePlan p = ComputeUpdatePlan(m, st, stat, false);
	Check(p.download == std::vector<size_t>({ 0, 2, 4 }), "plan : téléchargements (absent, ancienne version, config non touchée)");
	Check(p.upToDate == std::vector<size_t>({ 1 }), "plan : à jour");
	Check(p.verify == std::vector<size_t>({ 3 }), "plan : à vérifier (date modifiée)");
	Check(p.keptConfig == std::vector<size_t>({ 5 }), "plan : configuration du joueur conservée");
	Check(p.remove == std::vector<std::string>({ "obsolete.bin" }), "plan : suppression");
	Check(p.downloadCompressedBytes == 12 && p.downloadRawBytes == 30, "plan : volumes");
	const UpdatePlan full = ComputeUpdatePlan(m, st, stat, true);
	Check(full.verify.size() == 3, "plan : réparation re-hache tout fichier présent hors config");

	Manifest r;
	r.entries.push_back({ "a", 1, std::string(64, 'a'), "p1", 0, 100, Codec::Lz, "" });
	r.entries.push_back({ "b", 1, std::string(64, 'a'), "p1", 150, 100, Codec::Lz, "" });
	r.entries.push_back({ "c", 1, std::string(64, 'a'), "p1", 5000, 100, Codec::Lz, "" });
	r.entries.push_back({ "d", 1, std::string(64, 'a'), "p2", 0, 100, Codec::Lz, "" });
	r.entries.push_back({ "e", 1, std::string(64, 'a'), "p1", 0, 100, Codec::Lz, "" }); // même objet que a
	const auto ranges = BuildFetchRanges(r, { 3, 2, 1, 0, 4 }, 1000, 10000);
	Check(ranges.size() == 3, "plages : regroupement (p1 0-250 et a/e, p1 5000, p2)");
	if (ranges.size() == 3)
	{
		Check(ranges[0].pack == "p1" && ranges[0].begin == 0 && ranges[0].end == 250 && ranges[0].entries.size() == 3, "plages : première");
		Check(ranges[1].begin == 5000 && ranges[2].pack == "p2", "plages : suivantes");
	}
	const auto small = BuildFetchRanges(r, { 0, 1 }, 1000, 120);
	Check(small.size() == 2, "plages : taille maximale respectée");
}

static void TestVersionAndSignature()
{
	GameVersion a, b;
	Check(ParseGameVersion("2026.11.0.3", a) && a.year == 2026 && a.month == 11 && a.major == 0 && a.minor == 3, "version : analyse");
	Check(ParseGameVersion("2026.12.0.0", b) && a < b, "version : ordre");
	Check(!ParseGameVersion("2026.13.0.0", b) && !ParseGameVersion("2026.11.0", b) && !ParseGameVersion("2026.11.0.3.1", b)
		&& !ParseGameVersion("2026.11.x.3", b), "version : refus des formats invalides");

	// SEQUENCE { INTEGER (33 octets, zéro de signe) r, INTEGER (31 octets) s }
	std::vector<uint8_t> der = { 0x30, 0x00, 0x02, 0x21, 0x00 };
	for (int i = 0; i < 32; ++i)
		der.push_back(static_cast<uint8_t>(0x80 + i));
	der.push_back(0x02);
	der.push_back(0x1F);
	for (int i = 0; i < 31; ++i)
		der.push_back(static_cast<uint8_t>(i + 1));
	der[1] = static_cast<uint8_t>(der.size() - 2);
	uint8_t raw[64];
	Check(EcdsaDerToRaw(der.data(), der.size(), raw), "signature : DER valide");
	Check(raw[0] == 0x80 && raw[31] == 0x80 + 31 && raw[32] == 0 && raw[33] == 1 && raw[63] == 31, "signature : r et s alignés");
	der.push_back(0);
	Check(!EcdsaDerToRaw(der.data(), der.size(), raw), "signature : octet en trop refusé");
}

namespace
{
	namespace fs = std::filesystem;

	/// Paquet local construit en mémoire puis écrit sur disque (simule une release).
	struct LocalPack
	{
		std::vector<uint8_t> bytes;

		/// Ajoute un fichier au paquet et renvoie son entrée de manifeste.
		ManifestEntry Add(const std::string& path, const std::string& content, const std::string& flags = {})
		{
			ManifestEntry e;
			e.path = path;
			e.size = content.size();
			e.sha256 = Sha256Hex(content.data(), content.size());
			e.pack = "store-001/p-0.pack";
			std::vector<uint8_t> comp;
			e.codec = PickBestCodec(reinterpret_cast<const uint8_t*>(content.data()), content.size(), false, comp);
			e.offset = bytes.size();
			e.csize = comp.size();
			e.flags = flags;
			bytes.insert(bytes.end(), comp.begin(), comp.end());
			return e;
		}

		/// Ajoute un fichier découpé en blocs (comme lcdlln_release --block-min-size) :
		/// blocs inconnus ajoutés au paquet, recette ajoutée à la fin.
		/// \param known Blocs déjà publiés (empreinte → bloc), complété par l'appel.
		ManifestEntry AddChunked(const std::string& path, const std::string& content, bool fixed,
			std::map<std::string, BlockRef>& known)
		{
			const auto* data = reinterpret_cast<const uint8_t*>(content.data());
			const std::vector<ChunkSpan> spans = fixed ? FixedChunks(content.size()) : CdcChunks(data, content.size());
			std::vector<BlockRef> blocks;
			for (const ChunkSpan& sp : spans)
			{
				BlockRef b;
				b.size = sp.size;
				b.sha256 = Sha256Hex(data + sp.offset, sp.size);
				const auto it = known.find(b.sha256);
				if (it != known.end())
				{
					blocks.push_back(it->second);
					continue;
				}
				std::vector<uint8_t> comp;
				b.codec = PickBestCodec(data + sp.offset, sp.size, fixed, comp);
				b.pack = "store-001/p-0.pack";
				b.offset = bytes.size();
				b.csize = comp.size();
				bytes.insert(bytes.end(), comp.begin(), comp.end());
				known.emplace(b.sha256, b);
				blocks.push_back(b);
			}
			ManifestEntry e;
			e.path = path;
			e.size = content.size();
			e.sha256 = Sha256Hex(content.data(), content.size());
			e.pack = "store-001/p-0.pack";
			const std::string recipe = SerializeRecipe(blocks);
			e.offset = bytes.size();
			e.csize = recipe.size();
			e.codec = Codec::Stored;
			e.flags = "gk";
			for (const BlockRef& b : blocks)
				e.blocksCsize += b.csize;
			bytes.insert(bytes.end(), recipe.begin(), recipe.end());
			return e;
		}
	};

	std::string ReadAll(const fs::path& p)
	{
		std::ifstream in(p, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	}

	/// Transport de test : lit la plage demandée dans un fichier local (URL = chemin).
	bool LocalFetch(const std::string& url, uint64_t begin, uint64_t end, std::vector<uint8_t>& out, std::string& error,
		const std::function<void(uint64_t)>& onBytes, const std::atomic<bool>&)
	{
		std::ifstream in(url, std::ios::binary);
		if (!in)
		{
			error = "absent : " + url;
			return false;
		}
		out.assign(static_cast<size_t>(end - begin), 0);
		in.seekg(static_cast<std::streamoff>(begin));
		in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
		onBytes(out.size());
		return static_cast<uint64_t>(in.gcount()) == end - begin;
	}
}

static void TestInstallerEndToEnd()
{
	const fs::path base = fs::temp_directory_path() / "lcdlln_launcher_core_test";
	std::error_code ec;
	fs::remove_all(base, ec);
	const fs::path store = base / "store";
	const fs::path install = base / "install";
	fs::create_directories(store / "store-001");
	fs::create_directories(install);

	// Version 1 : exécutable, donnée, configuration, fichier obsolète plus tard.
	LocalPack p1;
	Manifest m1;
	m1.baseUrl = store.string() + "/";
	m1.entries.push_back(p1.Add("lcdlln.exe", std::string(5000, 'x') + "v1"));
	m1.entries.push_back(p1.Add("game/data/zones/c/terrain_splat.slap", std::string(70000, '\0')));
	m1.entries.push_back(p1.Add("config.json", "{\"server\":\"a\"}", "c"));
	m1.entries.push_back(p1.Add("game/data/old.bin", "obsolete"));
	{
		std::ofstream o(store / "store-001/p-0.pack", std::ios::binary);
		o.write(reinterpret_cast<const char*>(p1.bytes.data()), static_cast<std::streamsize>(p1.bytes.size()));
	}
	RateLimiter limiter;
	std::atomic<bool> cancel{ false };
	{
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m1, false, chk, prog, cancel), "installeur : analyse v1");
		Check(chk.download.size() == 4, "installeur : installation neuve = tout télécharger");
		std::string err;
		Check(inst.Apply(m1, chk, prog, cancel, limiter, 2, err), "installeur : application v1 (" + err + ")");
		Check(ReadAll(install / "lcdlln.exe").substr(5000) == "v1", "installeur : exécutable v1 écrit");
		Check(fs::file_size(install / "game/data/zones/c/terrain_splat.slap") == 70000, "installeur : donnée écrite");
		Check(fs::exists(install / Installer::kStateFileName), "installeur : état enregistré");
	}
	// Le joueur modifie sa configuration.
	{
		std::ofstream o(install / "config.json", std::ios::binary | std::ios::trunc);
		o << "{\"server\":\"perso\"}";
	}
	// Version 2 : exécutable modifié, config modifiée côté serveur, old.bin retiré.
	LocalPack p2 = p1;
	Manifest m2;
	m2.baseUrl = m1.baseUrl;
	m2.entries.push_back(p2.Add("lcdlln.exe", std::string(5000, 'x') + "v2"));
	m2.entries.push_back(m1.entries[1]);
	m2.entries.push_back(p2.Add("config.json", "{\"server\":\"b\"}", "c"));
	{
		std::ofstream o(store / "store-001/p-0.pack", std::ios::binary | std::ios::trunc);
		o.write(reinterpret_cast<const char*>(p2.bytes.data()), static_cast<std::streamsize>(p2.bytes.size()));
	}
	{
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m2, false, chk, prog, cancel), "installeur : analyse v2");
		Check(chk.download.size() == 1 && m2.entries[chk.download[0]].path == "lcdlln.exe", "installeur : seul l'exécutable change");
		Check(chk.remove == std::vector<std::string>({ "game/data/old.bin" }), "installeur : obsolète supprimé");
		std::string err;
		Check(inst.Apply(m2, chk, prog, cancel, limiter, 2, err), "installeur : application v2 (" + err + ")");
		Check(ReadAll(install / "lcdlln.exe").substr(5000) == "v2", "installeur : exécutable v2");
		Check(ReadAll(install / "config.json") == "{\"server\":\"perso\"}", "installeur : configuration du joueur conservée");
		Check(!fs::exists(install / "game/data/old.bin"), "installeur : old.bin supprimé");
	}
	// Corruption d'un fichier local : « Vérifier et réparer » le restaure.
	{
		std::ofstream o(install / "game/data/zones/c/terrain_splat.slap", std::ios::binary | std::ios::trunc);
		o << "corrompu";
	}
	{
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m2, true, chk, prog, cancel), "installeur : analyse réparation");
		Check(chk.download.size() == 1, "installeur : fichier corrompu détecté");
		std::string err;
		Check(inst.Apply(m2, chk, prog, cancel, limiter, 1, err), "installeur : réparation (" + err + ")");
		Check(fs::file_size(install / "game/data/zones/c/terrain_splat.slap") == 70000, "installeur : fichier réparé");
	}
	// Paquet absent : échec propre, installation intacte.
	{
		Manifest m3 = m2;
		m3.entries[0] = p2.Add("lcdlln.exe", std::string(5000, 'x') + "v3");
		m3.entries[0].pack = "store-001/absent.pack";
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m3, false, chk, prog, cancel), "installeur : analyse v3");
		std::string err;
		Check(!inst.Apply(m3, chk, prog, cancel, limiter, 1, err) && !err.empty(), "installeur : échec réseau signalé");
		Check(ReadAll(install / "lcdlln.exe").substr(5000) == "v2", "installeur : installation intacte après échec");
	}
	fs::remove_all(base, ec);
}

/// Contenu pseudo-aléatoire peu compressible (déterministe).
static std::string NoiseBytes(size_t n, uint32_t seed)
{
	std::mt19937 rng(seed);
	std::string out(n, '\0');
	for (char& c : out)
		c = static_cast<char>(rng() & 0xFF);
	return out;
}

static void TestChunking()
{
	const std::string data = NoiseBytes(9u << 20, 7);
	const auto* p = reinterpret_cast<const uint8_t*>(data.data());
	const std::vector<ChunkSpan> a = CdcChunks(p, data.size());
	size_t pos = 0;
	bool bounds = true;
	for (size_t i = 0; i < a.size(); ++i)
	{
		bounds &= a[i].offset == pos && a[i].size <= kCdcMaxSize && (i + 1 == a.size() || a[i].size >= kCdcMinSize);
		pos += a[i].size;
	}
	Check(pos == data.size() && bounds, "blocs CDC : couverture et bornes");
	Check(a.size() >= 3 && a.size() <= 30, "blocs CDC : taille moyenne plausible (" + std::to_string(a.size()) + " blocs)");
	const std::vector<ChunkSpan> again = CdcChunks(p, data.size());
	Check(again.size() == a.size() && std::equal(a.begin(), a.end(), again.begin(), [](const ChunkSpan& x, const ChunkSpan& y) {
		return x.offset == y.offset && x.size == y.size;
	}), "blocs CDC : déterministes");

	// Insertion de 3 octets au milieu : la plupart des blocs restent identiques.
	std::string shifted = data;
	shifted.insert(data.size() / 2, "abc");
	auto hashes = [](const std::string& d) {
		std::map<std::string, int> h;
		for (const ChunkSpan& sp : CdcChunks(reinterpret_cast<const uint8_t*>(d.data()), d.size()))
			++h[Sha256Hex(d.data() + sp.offset, sp.size)];
		return h;
	};
	const auto h1 = hashes(data);
	const auto h2 = hashes(shifted);
	size_t common = 0;
	for (const auto& [k, v] : h2)
		common += h1.count(k);
	Check(common + 2 >= h1.size(), "blocs CDC : une insertion ne change que les blocs voisins (" + std::to_string(common) + "/"
		+ std::to_string(h1.size()) + ")");

	const std::vector<ChunkSpan> f = FixedChunks(2500000, 1u << 20);
	Check(f.size() == 3 && f[2].offset == 2u << 20 && f[2].size == 2500000 - (2u << 20), "blocs fixes : découpage");
	Check(CdcChunks(p, 0).empty() && CdcChunks(p, 100).size() == 1, "blocs CDC : petits tampons");

	// Recette : aller-retour et refus des incohérences.
	std::vector<BlockRef> blocks(2);
	blocks[0] = { 10, std::string(64, 'a'), "store-001/x-0.pack", 0, 8, Codec::Lz };
	blocks[1] = { 5, std::string(64, 'b'), "store-001/x-0.pack", 8, 5, Codec::Stored };
	const std::string text = SerializeRecipe(blocks);
	const auto back = ParseRecipe(text, 15);
	Check(back && back->size() == 2 && (*back)[1].offset == 8 && (*back)[0].codec == Codec::Lz, "recette : aller-retour");
	Check(!ParseRecipe(text, 16), "recette : somme des tailles contrôlée");
	Check(!ParseRecipe("#lcdlln-recipe 1\n10\t" + std::string(64, 'a') + "\t../x.pack\t0\t8\t1\n", 10),
		"recette : chemin de paquet dangereux refusé");
	Check(!ParseRecipe("10\t" + std::string(64, 'a') + "\tp.pack\t0\t8\t1\n", 10), "recette : en-tête obligatoire");

	// Manifeste : 9e colonne des recettes, recette obligatoirement stockée telle quelle.
	Manifest m;
	ManifestEntry e;
	e.path = "game/data/zones/c/terrain_splat.slap";
	e.size = 15;
	e.sha256 = std::string(64, 'c');
	e.pack = "store-001/x-0.pack";
	e.offset = 13;
	e.csize = static_cast<uint64_t>(text.size());
	e.flags = "gk";
	e.blocksCsize = 13;
	m.entries.push_back(e);
	const auto mm = ParseManifest(SerializeManifest(m));
	Check(mm && mm->entries[0].IsBlockRecipe() && mm->entries[0].blocksCsize == 13
		&& mm->entries[0].DownloadEstimate() == e.csize + 13, "manifeste : colonne des blocs");
	e.codec = Codec::Lz;
	m.entries[0] = e;
	Check(!ParseManifest(SerializeManifest(m)), "manifeste : recette compressée refusée");
}

static void TestInstallerBlocks()
{
	const fs::path base = fs::temp_directory_path() / "lcdlln_launcher_blocks_test";
	std::error_code ec;
	fs::remove_all(base, ec);
	const fs::path store = base / "store";
	const fs::path install = base / "install";
	fs::create_directories(store / "store-001");
	fs::create_directories(install);
	auto writePack = [&](const LocalPack& p) {
		std::ofstream o(store / "store-001/p-0.pack", std::ios::binary | std::ios::trunc);
		o.write(reinterpret_cast<const char*>(p.bytes.data()), static_cast<std::streamsize>(p.bytes.size()));
	};

	const std::string meshV1 = NoiseBytes(18u << 20, 11); // découpage par le contenu (plus grand que la fenêtre de lecture)
	std::string heightV1 = NoiseBytes(5u << 20, 12);      // découpage fixe (raster)
	std::map<std::string, BlockRef> known;
	LocalPack p1;
	Manifest m1;
	m1.baseUrl = store.string() + "/";
	m1.entries.push_back(p1.AddChunked("game/data/meshes/a.mesh", meshV1, false, known));
	m1.entries.push_back(p1.AddChunked("game/data/zones/c/terrain_height.r16h", heightV1, true, known));
	writePack(p1);

	RateLimiter limiter;
	std::atomic<bool> cancel{ false };
	{
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m1, false, chk, prog, cancel), "blocs : analyse v1");
		Check(chk.downloadCompressedBytes == m1.entries[0].DownloadEstimate() + m1.entries[1].DownloadEstimate(),
			"blocs : volume annoncé = recettes + blocs");
		std::string err;
		Check(inst.Apply(m1, chk, prog, cancel, limiter, 2, err), "blocs : installation neuve (" + err + ")");
		Check(ReadAll(install / "game/data/meshes/a.mesh") == meshV1, "blocs : fichier CDC reconstruit");
		Check(ReadAll(install / "game/data/zones/c/terrain_height.r16h") == heightV1, "blocs : fichier fixe reconstruit");
	}

	// v2 : insertion au milieu du maillage, retouche en place du raster.
	std::string meshV2 = meshV1;
	meshV2.insert(13u << 20, "nouveau"); // au-delà de la première fenêtre de 8 Mio
	std::string heightV2 = heightV1;
	for (size_t i = 0; i < 1000; ++i)
		heightV2[(2u << 20) + 17 + i] ^= 0x5A;
	LocalPack p2 = p1;
	Manifest m2;
	m2.baseUrl = m1.baseUrl;
	m2.entries.push_back(p2.AddChunked("game/data/meshes/a.mesh", meshV2, false, known));
	m2.entries.push_back(p2.AddChunked("game/data/zones/c/terrain_height.r16h", heightV2, true, known));
	writePack(p2);
	{
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m2, false, chk, prog, cancel), "blocs : analyse v2");
		Check(chk.download.size() == 2, "blocs : deux fichiers modifiés");
		std::string err;
		Check(inst.Apply(m2, chk, prog, cancel, limiter, 2, err), "blocs : mise à jour v2 (" + err + ")");
		Check(ReadAll(install / "game/data/meshes/a.mesh") == meshV2, "blocs : maillage v2 exact");
		Check(ReadAll(install / "game/data/zones/c/terrain_height.r16h") == heightV2, "blocs : raster v2 exact");
		// Données aléatoires : chaque bloc téléchargé pèse ~ sa taille. Le maillage ne doit
		// retélécharger que 1 à 2 blocs (~4 Mio au plus), le raster un seul bloc de 1 Mio.
		const uint64_t total = meshV2.size() + heightV2.size();
		std::cout << "[blocs] v2 : " << prog.networkBytes.load() << " octets téléchargés pour " << total << " octets" << std::endl;
		Check(prog.networkBytes < total / 2, "blocs : seuls les blocs modifiés sont téléchargés ("
			+ std::to_string(prog.networkBytes.load()) + " / " + std::to_string(total) + " octets)");
	}

	// Recette altérée : échec propre, installation intacte.
	{
		LocalPack p3 = p2;
		Manifest m3 = m2;
		std::string meshV3 = meshV2 + "x";
		m3.entries[0] = p3.AddChunked("game/data/meshes/a.mesh", meshV3, false, known);
		p3.bytes[static_cast<size_t>(m3.entries[0].offset) + 20] ^= 0x01; // corrompt la recette
		writePack(p3);
		Installer inst(install, LocalFetch);
		inst.LoadState();
		InstallCheck chk;
		InstallProgress prog;
		Check(inst.Check(m3, false, chk, prog, cancel), "blocs : analyse v3");
		std::string err;
		Check(!inst.Apply(m3, chk, prog, cancel, limiter, 1, err) && !err.empty(), "blocs : recette altérée refusée");
		Check(ReadAll(install / "game/data/meshes/a.mesh") == meshV2, "blocs : installation intacte après échec");
	}
	fs::remove_all(base, ec);
}

// Réponse du portail : statut, plage de maintenance, JSON hostile ou tronqué.
static void TestServerStatus()
{
	Check(ParseIsoUtc("1970-01-01T00:00:00Z") == 0, "iso : époque");
	Check(ParseIsoUtc("2026-12-03T08:30:00Z") == int64_t(1796286600), "iso : date");
	Check(ParseIsoUtc("2026-12-03T08:30:00.123Z") == int64_t(1796286600), "iso : millisecondes");
	Check(!ParseIsoUtc("2026-12-03 08:30:00").has_value() && !ParseIsoUtc("2026-13-03T08:30:00Z").has_value(),
		"iso : formats refusés");

	const auto simple = ParseServerStatus(R"({"status":"online"})");
	Check(simple && simple->state == PortalServerState::Online && !simple->window, "statut : en ligne sans plage");

	const auto full = ParseServerStatus(
		R"( {"status":"maintenance","window":{"start":"2026-12-03T08:00:00Z","end":"2026-12-03T10:00:00.000Z",)"
		R"("active":true,"message":"Mise \u00e0 jour \"majeure\"\nfin"}} )");
	Check(full && full->state == PortalServerState::Maintenance && full->window, "statut : maintenance avec plage");
	if (full && full->window)
	{
		Check(full->window->active && full->window->end - full->window->start == 7200, "plage : dates");
		Check(full->window->message == "Mise \xC3\xA0 jour \"majeure\" fin", "plage : message décodé");
	}
	// Un mot-clé dans le message ne change pas le statut.
	const auto trick = ParseServerStatus(R"({"status":"online","window":{"start":"2026-12-03T08:00:00Z",)"
		R"("end":"2026-12-03T09:00:00Z","active":false,"message":"\"status\":\"offline\""}})");
	Check(trick && trick->state == PortalServerState::Online && trick->window && !trick->window->active,
		"statut : message sans effet");
	Check(!ParseServerStatus("<html>502 Bad Gateway</html>").has_value(), "statut : page d'erreur refusée");
	Check(!ParseServerStatus(R"({"status":"online")").has_value(), "statut : réponse tronquée refusée");
	std::string deep;
	for (int k = 0; k < 50; ++k) deep += "{\"a\":";
	Check(!ParseServerStatus(deep).has_value(), "statut : profondeur bornée");
	const auto badWindow = ParseServerStatus(R"({"status":"online","window":{"start":"2026-12-03T10:00:00Z","end":"2026-12-03T09:00:00Z"}})");
	Check(badWindow && !badWindow->window, "plage incohérente ignorée");
	const auto unknown = ParseServerStatus(R"({"status":"bizarre"})");
	Check(unknown && unknown->state == PortalServerState::Unknown, "statut inconnu");
}

int main()
{
	TestSha256();
	TestCodecs();
	TestRasterCodec();
	TestFormats();
	TestPlan();
	TestVersionAndSignature();
	TestInstallerEndToEnd();
	TestChunking();
	TestInstallerBlocks();
	TestServerStatus();
	if (s_fail != 0)
	{
		std::cerr << s_fail << " échec(s)" << std::endl;
		return 1;
	}
	std::cout << "launcher_core_tests OK" << std::endl;
	return 0;
}

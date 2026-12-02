// Lecture / écriture des fichiers de canal, de manifeste et d'état (voir Formats.h).
#include "src/launcher/core/Formats.h"

#include <charconv>

namespace lcdlln::launcher
{
	namespace
	{
		constexpr std::string_view kManifestMagic = "#lcdlln-manifest 1";
		constexpr std::string_view kStateMagic = "#lcdlln-state 1";
		constexpr std::string_view kChannelMagic = "#lcdlln-channel 1";
		constexpr std::string_view kRecipeMagic = "#lcdlln-recipe 1";
		constexpr std::string_view kNewsMagic = "#lcdlln-news 1";
		constexpr size_t kNewsTitleMax = 512;  ///< Octets (le portail limite à 120 caractères).
		constexpr size_t kNewsTextMax = 4096;  ///< Octets (le portail limite à 1 000 caractères).
		constexpr size_t kNewsLinkMax = 512;

		/// Découpe \p text en lignes (supporte CRLF) et appelle \p fn(ligne).
		template <typename Fn>
		void ForEachLine(std::string_view text, Fn&& fn)
		{
			size_t start = 0;
			while (start < text.size())
			{
				size_t end = text.find('\n', start);
				if (end == std::string_view::npos)
					end = text.size();
				std::string_view line = text.substr(start, end - start);
				if (!line.empty() && line.back() == '\r')
					line.remove_suffix(1);
				fn(line);
				start = end + 1;
			}
		}

		/// Découpe une ligne sur un séparateur.
		std::vector<std::string_view> Split(std::string_view line, char sep)
		{
			std::vector<std::string_view> out;
			size_t start = 0;
			while (true)
			{
				const size_t p = line.find(sep, start);
				if (p == std::string_view::npos)
				{
					out.push_back(line.substr(start));
					return out;
				}
				out.push_back(line.substr(start, p - start));
				start = p + 1;
			}
		}

		template <typename T>
		bool ToInt(std::string_view s, T& out)
		{
			if (s.empty())
				return false;
			const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
			return r.ec == std::errc() && r.ptr == s.data() + s.size();
		}

		bool IsHex64(std::string_view s)
		{
			if (s.size() != 64)
				return false;
			for (char c : s)
				if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
					return false;
			return true;
		}

		/// Tronque \p s à \p maxBytes octets sans couper un caractère UTF-8.
		std::string TruncateUtf8(std::string_view s, size_t maxBytes)
		{
			if (s.size() <= maxBytes)
				return std::string(s);
			size_t n = maxBytes;
			while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80)
				--n;
			return std::string(s.substr(0, n));
		}

		/// Lien d'actualité ouvrable : https://, sans espace ni caractère de contrôle.
		bool IsSafeNewsLink(std::string_view s)
		{
			if (s.size() > kNewsLinkMax || s.size() <= 8 || s.substr(0, 8) != "https://")
				return false;
			for (char c : s)
				if (static_cast<unsigned char>(c) <= 0x20 || c == 0x7F || c == '"')
					return false;
			return true;
		}

		/// Retire tabulations et sauts de ligne d'un texte libre (actualités).
		std::string Sanitize(std::string_view s)
		{
			std::string out(s);
			for (char& c : out)
				if (c == '\n' || c == '\r' || c == '\t' || c == '|')
					c = ' ';
			return out;
		}
	}

	bool IsSafeRelativePath(std::string_view path)
	{
		if (path.empty() || path.front() == '/' || path.find('\\') != std::string_view::npos
			|| path.find(':') != std::string_view::npos)
			return false;
		for (char c : path)
			if (static_cast<unsigned char>(c) < 0x20)
				return false;
		for (std::string_view part : Split(path, '/'))
			if (part.empty() || part == "." || part == "..")
				return false;
		return true;
	}

	std::optional<ChannelInfo> ParseChannel(std::string_view text)
	{
		ChannelInfo info;
		bool magic = false;
		bool bad = false;
		ForEachLine(text, [&](std::string_view line) {
			if (line == kChannelMagic)
			{
				magic = true;
				return;
			}
			if (line.empty() || line.front() == '#')
				return;
			const size_t eq = line.find('=');
			if (eq == std::string_view::npos)
				return;
			const std::string_view key = line.substr(0, eq);
			const std::string_view val = line.substr(eq + 1);
			uint32_t codec = 0;
			if (key == "format") bad |= !ToInt(val, info.format);
			else if (key == "channel") info.channel = val;
			else if (key == "version") info.version = val;
			else if (key == "build") bad |= !ToInt(val, info.build);
			else if (key == "commit") info.commit = val;
			else if (key == "published") info.published = val;
			else if (key == "manifest_url") info.manifestUrl = val;
			else if (key == "manifest_sha256") info.manifestSha256 = val;
			else if (key == "manifest_size") bad |= !ToInt(val, info.manifestSize);
			else if (key == "launcher_build") bad |= !ToInt(val, info.launcherBuild);
			else if (key == "launcher_sha256") info.launcherSha256 = val;
			else if (key == "launcher_size") bad |= !ToInt(val, info.launcherSize);
			else if (key == "launcher_pack_url") info.launcherPackUrl = val;
			else if (key == "launcher_offset") bad |= !ToInt(val, info.launcherOffset);
			else if (key == "launcher_csize") bad |= !ToInt(val, info.launcherCsize);
			else if (key == "launcher_codec")
			{
				bad |= !ToInt(val, codec) || codec >= kCodecCount;
				info.launcherCodec = static_cast<Codec>(codec);
			}
			else if (key == "status_url") info.statusUrl = val;
			else if (key == "news_url") info.newsUrl = val;
			else if (key == "news")
			{
				const auto parts = Split(val, '|');
				if (parts.size() >= 4 && info.news.size() < 5)
					info.news.push_back({ std::string(parts[0]), std::string(parts[1]), std::string(parts[2]), std::string(parts[3]) });
			}
			// Clés inconnues ignorées : un ancien launcher lit un fichier plus récent.
		});
		if (!magic || bad || info.format != 1 || info.manifestUrl.empty() || !IsHex64(info.manifestSha256)
			|| (!info.launcherSha256.empty() && !IsHex64(info.launcherSha256)))
			return std::nullopt;
		return info;
	}

	std::string SerializeChannel(const ChannelInfo& info)
	{
		std::string s;
		auto kv = [&](std::string_view k, const std::string& v) {
			s.append(k).append("=").append(v).append("\n");
		};
		s.append(kChannelMagic).append("\n");
		kv("format", std::to_string(info.format));
		kv("channel", info.channel);
		kv("version", info.version);
		kv("build", std::to_string(info.build));
		kv("commit", info.commit);
		kv("published", info.published);
		kv("manifest_url", info.manifestUrl);
		kv("manifest_sha256", info.manifestSha256);
		kv("manifest_size", std::to_string(info.manifestSize));
		kv("launcher_build", std::to_string(info.launcherBuild));
		kv("launcher_sha256", info.launcherSha256);
		kv("launcher_size", std::to_string(info.launcherSize));
		kv("launcher_pack_url", info.launcherPackUrl);
		kv("launcher_offset", std::to_string(info.launcherOffset));
		kv("launcher_csize", std::to_string(info.launcherCsize));
		kv("launcher_codec", std::to_string(static_cast<unsigned>(info.launcherCodec)));
		kv("status_url", info.statusUrl);
		if (!info.newsUrl.empty())
			kv("news_url", info.newsUrl);
		for (const NewsItem& n : info.news)
			kv("news", Sanitize(n.version) + "|" + Sanitize(n.date) + "|" + Sanitize(n.domain) + "|" + Sanitize(n.text));
		return s;
	}

	std::optional<std::vector<PortalNews>> ParseNewsFeed(std::string_view text)
	{
		bool first = true;
		bool magic = false;
		std::vector<PortalNews> out;
		ForEachLine(text, [&](std::string_view line) {
			if (first)
			{
				// L'en-tête doit être la première ligne (BOM UTF-8 éventuel toléré).
				first = false;
				if (line.size() >= 3 && line.substr(0, 3) == "\xEF\xBB\xBF")
					line.remove_prefix(3);
				magic = line == kNewsMagic;
				return;
			}
			if (!magic || line.empty())
				return;
			// `#image<TAB>adresse` : image de l'actualité qui précède.
			constexpr std::string_view kImagePrefix = "#image\t";
			if (line.size() > kImagePrefix.size() && line.substr(0, kImagePrefix.size()) == kImagePrefix)
			{
				const std::string_view url = line.substr(kImagePrefix.size());
				if (!out.empty() && out.back().images.size() < kMaxNewsImages && IsSafeNewsLink(url))
					out.back().images.emplace_back(url);
				return;
			}
			if (line.front() == '#' || out.size() >= kMaxPortalNews)
				return;
			const auto parts = Split(line, '\t');
			if (parts.size() != 4 || parts[1].empty() || parts[3].empty())
				return;
			PortalNews n;
			n.date = TruncateUtf8(parts[0], 10);
			n.title = TruncateUtf8(parts[1], kNewsTitleMax);
			n.link = IsSafeNewsLink(parts[2]) ? std::string(parts[2]) : std::string();
			n.text = TruncateUtf8(parts[3], kNewsTextMax);
			out.push_back(std::move(n));
		});
		if (!magic)
			return std::nullopt;
		return out;
	}

	std::optional<Manifest> ParseManifest(std::string_view text)
	{
		Manifest m;
		bool magic = false;
		bool bad = false;
		ForEachLine(text, [&](std::string_view line) {
			if (bad || line.empty())
				return;
			if (line.front() == '#')
			{
				if (line == kManifestMagic)
					magic = true;
				else if (line.substr(0, 10) == "#base_url ")
					m.baseUrl = line.substr(10);
				else if (line.substr(0, 9) == "#version ")
					m.version = line.substr(9);
				else if (line.substr(0, 7) == "#build ")
					bad |= !ToInt(line.substr(7), m.build);
				return;
			}
			const auto c = Split(line, '\t');
			if (c.size() < 7)
			{
				bad = true;
				return;
			}
			ManifestEntry e;
			uint32_t codec = 0;
			e.path = c[0];
			e.sha256 = c[2];
			e.pack = c[3];
			bad |= !ToInt(c[1], e.size) || !IsHex64(e.sha256) || !ToInt(c[4], e.offset) || !ToInt(c[5], e.csize)
				|| !ToInt(c[6], codec) || codec >= kCodecCount || !IsSafeRelativePath(e.path);
			e.codec = static_cast<Codec>(codec);
			if (c.size() >= 8)
				e.flags = c[7];
			if (c.size() >= 9 && !c[8].empty())
				bad |= !ToInt(c[8], e.blocksCsize);
			// Recette : objet stocké tel quel (sa taille brute est sa taille compressée).
			if (e.IsBlockRecipe() && e.codec != Codec::Stored)
				bad = true;
			m.entries.push_back(std::move(e));
		});
		if (!magic || bad)
			return std::nullopt;
		return m;
	}

	std::string SerializeManifest(const Manifest& manifest)
	{
		std::string s;
		s.append(kManifestMagic).append("\n");
		if (!manifest.baseUrl.empty())
			s.append("#base_url ").append(manifest.baseUrl).append("\n");
		if (!manifest.version.empty())
			s.append("#version ").append(manifest.version).append("\n");
		if (manifest.build != 0)
			s.append("#build ").append(std::to_string(manifest.build)).append("\n");
		for (const ManifestEntry& e : manifest.entries)
		{
			s.append(e.path).append("\t").append(std::to_string(e.size)).append("\t").append(e.sha256).append("\t")
				.append(e.pack).append("\t").append(std::to_string(e.offset)).append("\t").append(std::to_string(e.csize))
				.append("\t").append(std::to_string(static_cast<unsigned>(e.codec))).append("\t").append(e.flags);
			if (e.IsBlockRecipe())
				s.append("\t").append(std::to_string(e.blocksCsize));
			s.append("\n");
		}
		return s;
	}

	std::optional<std::vector<BlockRef>> ParseRecipe(std::string_view text, uint64_t expectedSize)
	{
		std::vector<BlockRef> blocks;
		bool magic = false;
		bool bad = false;
		uint64_t total = 0;
		ForEachLine(text, [&](std::string_view line) {
			if (bad || line.empty())
				return;
			if (line.front() == '#')
			{
				if (line == kRecipeMagic)
					magic = true;
				return;
			}
			const auto c = Split(line, '\t');
			if (c.size() < 6 || blocks.size() >= kMaxRecipeBlocks)
			{
				bad = true;
				return;
			}
			BlockRef b;
			uint32_t codec = 0;
			b.sha256 = c[1];
			b.pack = c[2];
			bad |= !ToInt(c[0], b.size) || !IsHex64(b.sha256) || !IsSafeRelativePath(b.pack) || !ToInt(c[3], b.offset)
				|| !ToInt(c[4], b.csize) || !ToInt(c[5], codec) || codec >= kCodecCount || b.size == 0;
			b.codec = static_cast<Codec>(codec);
			total += b.size;
			blocks.push_back(std::move(b));
		});
		if (!magic || bad || total != expectedSize)
			return std::nullopt;
		return blocks;
	}

	std::string SerializeRecipe(const std::vector<BlockRef>& blocks)
	{
		std::string s;
		s.append(kRecipeMagic).append("\n");
		for (const BlockRef& b : blocks)
		{
			s.append(std::to_string(b.size)).append("\t").append(b.sha256).append("\t").append(b.pack).append("\t")
				.append(std::to_string(b.offset)).append("\t").append(std::to_string(b.csize)).append("\t")
				.append(std::to_string(static_cast<unsigned>(b.codec))).append("\n");
		}
		return s;
	}

	LocalState ParseLocalState(std::string_view text)
	{
		LocalState state;
		ForEachLine(text, [&](std::string_view line) {
			if (line.empty() || line.front() == '#')
				return;
			const auto c = Split(line, '\t');
			if (c.size() < 4)
				return;
			LocalStateEntry e;
			if (!ToInt(c[1], e.size) || !ToInt(c[2], e.mtime) || !IsHex64(c[3]) || !IsSafeRelativePath(c[0]))
				return;
			e.sha256 = c[3];
			if (c.size() >= 5)
				e.flags = c[4];
			state[std::string(c[0])] = std::move(e);
		});
		return state;
	}

	std::string SerializeLocalState(const LocalState& state)
	{
		std::string s;
		s.append(kStateMagic).append("\n");
		for (const auto& [path, e] : state)
			s.append(path).append("\t").append(std::to_string(e.size)).append("\t").append(std::to_string(e.mtime))
				.append("\t").append(e.sha256).append("\t").append(e.flags).append("\n");
		return s;
	}
}

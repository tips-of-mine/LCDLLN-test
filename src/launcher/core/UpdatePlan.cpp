// Calcul du plan de mise à jour, des plages de téléchargement, analyse de version
// et conversion de signature (voir UpdatePlan.h).
#include "src/launcher/core/UpdatePlan.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <set>

namespace lcdlln::launcher
{
	UpdatePlan ComputeUpdatePlan(const Manifest& manifest, const LocalState& state, const StatFunction& stat, bool fullVerify)
	{
		UpdatePlan plan;
		std::set<std::string> wanted;
		for (size_t i = 0; i < manifest.entries.size(); ++i)
		{
			const ManifestEntry& e = manifest.entries[i];
			wanted.insert(e.path);
			const LocalFileInfo info = stat(e.path);
			const auto it = state.find(e.path);
			const bool known = it != state.end();
			const bool unchangedSinceInstall = known && info.exists && it->second.size == info.size
				&& it->second.mtime == info.mtime;

			auto addDownload = [&]() {
				plan.download.push_back(i);
				plan.downloadCompressedBytes += e.DownloadEstimate();
				plan.downloadRawBytes += e.size;
			};

			if (!info.exists)
			{
				addDownload();
				continue;
			}
			if (e.HasFlag('c'))
			{
				// Configuration : on ne remplace que ce que le launcher a lui-même installé
				// et que le joueur n'a pas touché depuis.
				if (!unchangedSinceInstall)
					plan.keptConfig.push_back(i);
				else if (it->second.sha256 == e.sha256)
					plan.upToDate.push_back(i);
				else
					addDownload();
				continue;
			}
			if (fullVerify || !unchangedSinceInstall)
			{
				plan.verify.push_back(i);
				continue;
			}
			if (it->second.sha256 == e.sha256)
				plan.upToDate.push_back(i);
			else
				addDownload();
		}
		for (const auto& [path, entry] : state)
		{
			if (wanted.count(path) == 0 && entry.flags.find('c') == std::string::npos)
				plan.remove.push_back(path);
		}
		return plan;
	}

	std::vector<FetchRange> BuildFetchRanges(const Manifest& manifest, const std::vector<size_t>& entries, uint64_t maxGap,
		uint64_t maxRange)
	{
		std::vector<size_t> sorted = entries;
		std::sort(sorted.begin(), sorted.end(), [&](size_t a, size_t b) {
			const ManifestEntry& ea = manifest.entries[a];
			const ManifestEntry& eb = manifest.entries[b];
			if (ea.pack != eb.pack)
				return ea.pack < eb.pack;
			return ea.offset < eb.offset;
		});
		std::vector<FetchRange> ranges;
		for (size_t idx : sorted)
		{
			const ManifestEntry& e = manifest.entries[idx];
			const uint64_t b = e.offset;
			const uint64_t en = e.offset + e.csize;
			if (!ranges.empty())
			{
				FetchRange& r = ranges.back();
				if (r.pack == e.pack && b >= r.end && b - r.end <= maxGap && en - r.begin <= maxRange)
				{
					r.end = en;
					r.entries.push_back(idx);
					continue;
				}
				// Objet déjà couvert (doublon d'empreinte : deux chemins, même objet).
				if (r.pack == e.pack && b >= r.begin && en <= r.end)
				{
					r.entries.push_back(idx);
					continue;
				}
			}
			ranges.push_back(FetchRange{ e.pack, b, en, { idx } });
		}
		return ranges;
	}

	bool ParseGameVersion(std::string_view text, GameVersion& out)
	{
		uint32_t v[4] = {};
		size_t start = 0;
		for (int i = 0; i < 4; ++i)
		{
			size_t end = text.find('.', start);
			if (i == 3)
			{
				if (end != std::string_view::npos)
					return false;
				end = text.size();
			}
			else if (end == std::string_view::npos)
			{
				return false;
			}
			const std::string_view part = text.substr(start, end - start);
			if (part.empty())
				return false;
			const auto r = std::from_chars(part.data(), part.data() + part.size(), v[i]);
			if (r.ec != std::errc() || r.ptr != part.data() + part.size())
				return false;
			start = end + 1;
		}
		out = GameVersion{ v[0], v[1], v[2], v[3] };
		return out.month >= 1 && out.month <= 12;
	}

	namespace
	{
		/// Lit une longueur DER (forme courte, ou longue sur 1 octet) à partir de \p pos.
		bool ReadDerLength(const uint8_t* der, size_t size, size_t& pos, size_t& len)
		{
			if (pos >= size)
				return false;
			const uint8_t b = der[pos++];
			if (b < 0x80)
			{
				len = b;
				return true;
			}
			if (b != 0x81 || pos >= size)
				return false;
			len = der[pos++];
			return true;
		}

		/// Lit un INTEGER DER et le recopie, aligné à droite, sur 32 octets.
		bool ReadDerInteger(const uint8_t* der, size_t size, size_t& pos, uint8_t out[32])
		{
			if (pos >= size || der[pos++] != 0x02)
				return false;
			size_t len = 0;
			if (!ReadDerLength(der, size, pos, len) || len == 0 || len > size - pos)
				return false;
			const uint8_t* p = der + pos;
			pos += len;
			while (len > 1 && *p == 0) // zéros de signe
			{
				++p;
				--len;
			}
			if (len > 32)
				return false;
			std::memset(out, 0, 32);
			std::memcpy(out + (32 - len), p, len);
			return true;
		}
	}

	bool EcdsaDerToRaw(const uint8_t* der, size_t size, uint8_t raw[64])
	{
		size_t pos = 0;
		if (size < 8 || der[pos++] != 0x30)
			return false;
		size_t seqLen = 0;
		if (!ReadDerLength(der, size, pos, seqLen) || seqLen != size - pos)
			return false;
		return ReadDerInteger(der, size, pos, raw) && ReadDerInteger(der, size, pos, raw + 32) && pos == size;
	}
}

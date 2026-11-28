// Moteur d'installation portable du launcher (voir Installer.h).
#include "src/launcher/core/Installer.h"

#include "src/launcher/core/Codec.h"
#include "src/launcher/core/Sha256.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <system_error>
#include <thread>

namespace fs = std::filesystem;

namespace lcdlln::launcher
{
	namespace
	{
		int64_t NowNs()
		{
			return std::chrono::duration_cast<std::chrono::nanoseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		/// Chemin → texte UTF-8 (messages d'erreur ; dossier d'installation éventuellement accentué).
		std::string PathText(const fs::path& p)
		{
			const std::u8string u = p.u8string();
			return std::string(u.begin(), u.end());
		}

		/// Écrit un fichier en entier ; crée les dossiers parents.
		bool WriteWhole(const fs::path& p, const uint8_t* data, size_t size, std::string& error)
		{
			std::error_code ec;
			fs::create_directories(p.parent_path(), ec);
			std::ofstream out(p, std::ios::binary | std::ios::trunc);
			if (out && size > 0)
				out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
			out.close();
			if (!out)
			{
				error = "écriture impossible : " + PathText(p);
				return false;
			}
			return true;
		}

		/// Chemin d'un fichier du manifeste sous la racine (séparateurs du système).
		fs::path Under(const fs::path& root, const std::string& rel)
		{
			return root / fs::path(std::u8string(rel.begin(), rel.end()));
		}
	}

	int64_t FileTimeValue(const fs::path& p)
	{
		std::error_code ec;
		const auto t = fs::last_write_time(p, ec);
		return ec ? 0 : static_cast<int64_t>(t.time_since_epoch().count());
	}

	void RateLimiter::Consume(uint64_t bytes)
	{
		const uint64_t limit = m_limit.load();
		if (limit == 0)
			return;
		double waitSeconds = 0.0;
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			const int64_t now = NowNs();
			if (m_lastNs == 0)
				m_lastNs = now;
			m_budget += static_cast<double>(now - m_lastNs) * 1e-9 * static_cast<double>(limit);
			if (m_budget > static_cast<double>(limit))
				m_budget = static_cast<double>(limit); // au plus une seconde d'avance
			m_lastNs = now;
			m_budget -= static_cast<double>(bytes);
			if (m_budget < 0)
				waitSeconds = -m_budget / static_cast<double>(limit);
		}
		if (waitSeconds > 0)
			std::this_thread::sleep_for(std::chrono::duration<double>(waitSeconds));
	}

	Installer::Installer(fs::path root, FetchFunction fetch) : m_root(std::move(root)), m_fetch(std::move(fetch)) {}

	void Installer::LoadState()
	{
		m_state.clear();
		std::ifstream in(m_root / kStateFileName, std::ios::binary);
		if (!in)
			return;
		const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		m_state = ParseLocalState(text);
	}

	bool Installer::SaveState(std::string& error) const
	{
		const std::string text = SerializeLocalState(m_state);
		const fs::path tmp = m_root / (std::string(kStateFileName) + ".tmp");
		if (!WriteWhole(tmp, reinterpret_cast<const uint8_t*>(text.data()), text.size(), error))
			return false;
		std::error_code ec;
		fs::rename(tmp, m_root / kStateFileName, ec);
		if (ec)
		{
			error = "enregistrement de l'état impossible : " + ec.message();
			return false;
		}
		return true;
	}

	LocalFileInfo Installer::Stat(const std::string& rel) const
	{
		LocalFileInfo info;
		const fs::path p = Under(m_root, rel);
		std::error_code ec;
		if (!fs::is_regular_file(p, ec))
			return info;
		info.exists = true;
		info.size = static_cast<uint64_t>(fs::file_size(p, ec));
		info.mtime = FileTimeValue(p);
		return info;
	}

	bool Installer::HashFile(const fs::path& p, std::string& hex, InstallProgress& progress, const std::atomic<bool>& cancel) const
	{
		std::ifstream in(p, std::ios::binary);
		if (!in)
			return false;
		Sha256 h;
		std::vector<char> buf(1u << 20);
		while (in)
		{
			if (cancel)
				return false;
			in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
			const std::streamsize n = in.gcount();
			if (n > 0)
			{
				h.Update(buf.data(), static_cast<size_t>(n));
				progress.doneBytes += static_cast<uint64_t>(n);
			}
		}
		hex = Sha256::ToHex(h.Final());
		return true;
	}

	bool Installer::Check(const Manifest& manifest, bool repair, InstallCheck& out, InstallProgress& progress,
		const std::atomic<bool>& cancel)
	{
		out = InstallCheck{};
		const UpdatePlan plan = ComputeUpdatePlan(manifest, m_state, [this](const std::string& rel) { return Stat(rel); }, repair);
		out.download = plan.download;
		out.remove = plan.remove;
		out.downloadCompressedBytes = plan.downloadCompressedBytes;
		out.downloadRawBytes = plan.downloadRawBytes;

		uint64_t verifyBytes = 0;
		for (size_t i : plan.verify)
			verifyBytes += manifest.entries[i].size;
		progress.StartPhase(InstallPhase::Verifying, plan.verify.size(), verifyBytes);
		for (size_t i : plan.verify)
		{
			const ManifestEntry& e = manifest.entries[i];
			const fs::path p = Under(m_root, e.path);
			const LocalFileInfo info = Stat(e.path);
			std::string hex;
			if (!HashFile(p, hex, progress, cancel))
			{
				if (cancel)
					return false;
				hex.clear();
			}
			++progress.doneFiles;
			if (hex == e.sha256)
			{
				m_state[e.path] = LocalStateEntry{ info.size, info.mtime, hex, e.flags };
			}
			else
			{
				out.download.push_back(i);
				out.downloadCompressedBytes += e.csize;
				out.downloadRawBytes += e.size;
			}
		}
		// Drapeaux à jour pour les fichiers inchangés (un fichier peut devenir « config »).
		for (size_t i : plan.upToDate)
		{
			auto it = m_state.find(manifest.entries[i].path);
			if (it != m_state.end())
				it->second.flags = manifest.entries[i].flags;
		}
		std::error_code ec;
		const fs::space_info space = fs::space(m_root, ec);
		out.freeDiskBytes = ec ? 0 : space.available;
		out.enoughDisk = ec || space.available >= out.downloadRawBytes + (1ull << 30);
		std::string ignored;
		(void)SaveState(ignored); // cache : une erreur d'écriture n'empêche pas de continuer
		progress.phase = static_cast<int>(InstallPhase::Idle);
		return true;
	}

	bool Installer::Apply(const Manifest& manifest, const InstallCheck& check, InstallProgress& progress,
		const std::atomic<bool>& cancel, RateLimiter& limiter, unsigned threads, std::string& error)
	{
		progress.StartPhase(InstallPhase::Downloading, check.download.size(), check.downloadRawBytes);

		// Reprise : objets déjà écrits et valides lors d'une session interrompue.
		std::vector<size_t> remaining;
		for (size_t i : check.download)
		{
			const ManifestEntry& e = manifest.entries[i];
			const fs::path tmp = Under(m_root, e.path + kTempSuffix);
			std::error_code ec;
			if (fs::is_regular_file(tmp, ec) && fs::file_size(tmp, ec) == e.size)
			{
				InstallProgress scratch;
				std::string hex;
				if (HashFile(tmp, hex, scratch, cancel) && hex == e.sha256)
				{
					progress.doneBytes += e.size;
					++progress.doneFiles;
					continue;
				}
			}
			remaining.push_back(i);
		}

		const std::vector<FetchRange> ranges = BuildFetchRanges(manifest, remaining);
		std::atomic<size_t> nextRange{ 0 };
		std::atomic<bool> stop{ false };
		std::mutex errorMutex;
		std::string firstError;
		auto fail = [&](const std::string& msg) {
			std::lock_guard<std::mutex> lock(errorMutex);
			if (firstError.empty())
				firstError = msg;
			stop = true;
		};
		auto worker = [&]() {
			std::vector<uint8_t> buffer;
			std::vector<uint8_t> raw;
			while (!stop && !cancel)
			{
				const size_t r = nextRange.fetch_add(1);
				if (r >= ranges.size())
					return;
				const FetchRange& range = ranges[r];
				std::string err;
				const bool ok = m_fetch(manifest.baseUrl + range.pack, range.begin, range.end, buffer, err,
					[&](uint64_t n) {
						progress.networkBytes += n;
						if (cancel)
							stop = true; // interrompt aussi la requête en cours
						limiter.Consume(n);
					},
					stop);
				if (!ok || buffer.size() != range.end - range.begin)
				{
					fail(ok ? "réponse incomplète pour " + range.pack : err);
					return;
				}
				for (size_t idx : range.entries)
				{
					if (stop || cancel)
						return;
					const ManifestEntry& e = manifest.entries[idx];
					raw.assign(static_cast<size_t>(e.size), 0);
					const uint8_t* src = buffer.data() + (e.offset - range.begin);
					if (!Decompress(e.codec, src, static_cast<size_t>(e.csize), raw.data(), raw.size()))
					{
						fail("objet illisible : " + e.path);
						return;
					}
					if (Sha256Hex(raw.data(), raw.size()) != e.sha256)
					{
						fail("empreinte incorrecte : " + e.path);
						return;
					}
					if (!WriteWhole(Under(m_root, e.path + kTempSuffix), raw.data(), raw.size(), err))
					{
						fail(err);
						return;
					}
					progress.doneBytes += e.size;
					++progress.doneFiles;
				}
			}
		};
		std::vector<std::thread> pool;
		const unsigned n = threads == 0 ? 1 : threads;
		for (unsigned t = 0; t < n; ++t)
			pool.emplace_back(worker);
		for (std::thread& t : pool)
			t.join();
		if (cancel)
		{
			error = "mise à jour interrompue";
			progress.phase = static_cast<int>(InstallPhase::Idle);
			return false;
		}
		if (!firstError.empty())
		{
			error = firstError;
			progress.phase = static_cast<int>(InstallPhase::Failed);
			return false;
		}

		// Tout est téléchargé et vérifié : bascule des fichiers.
		progress.StartPhase(InstallPhase::Applying, check.download.size() + check.remove.size(), 0);
		for (size_t i : check.download)
		{
			const ManifestEntry& e = manifest.entries[i];
			const fs::path target = Under(m_root, e.path);
			std::error_code ec;
			fs::rename(Under(m_root, e.path + kTempSuffix), target, ec);
			if (ec)
			{
				error = "remplacement impossible (jeu ouvert ?) : " + e.path;
				progress.phase = static_cast<int>(InstallPhase::Failed);
				(void)SaveState(firstError);
				return false;
			}
			const LocalFileInfo info = Stat(e.path);
			m_state[e.path] = LocalStateEntry{ info.size, info.mtime, e.sha256, e.flags };
			++progress.doneFiles;
		}
		for (const std::string& rel : check.remove)
		{
			std::error_code ec;
			fs::remove(Under(m_root, rel), ec);
			m_state.erase(rel);
			++progress.doneFiles;
		}
		if (!SaveState(error))
		{
			progress.phase = static_cast<int>(InstallPhase::Failed);
			return false;
		}
		progress.phase = static_cast<int>(InstallPhase::Done);
		return true;
	}
}

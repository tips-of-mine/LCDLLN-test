// Logique du launcher Windows (voir LauncherApp.h et docs/LAUNCHER.md).
#include "src/launcher/win/LauncherApp.h"

#include "src/launcher/core/Codec.h"
#include "src/launcher/core/Sha256.h"
#include "src/launcher/win/CryptoWin.h"
#include "src/launcher/win/HttpClientWin.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

// Dépôt de distribution et clé publique de signature : fixés à la compilation par
// CMake (options LCDLLN_RELEASE_REPO et LCDLLN_RELEASE_PUBKEY_HEX, renseignées par la CI).
#ifndef LCDLLN_RELEASE_REPO
#define LCDLLN_RELEASE_REPO "tips-of-mine/LCDLLN-test"
#endif
#ifndef LCDLLN_RELEASE_PUBKEY_HEX
#define LCDLLN_RELEASE_PUBKEY_HEX ""
#endif

namespace fs = std::filesystem;

namespace lcdlln::launcher::win
{
	namespace
	{
		constexpr const char* kSettingsFile = "launcher.ini";
		constexpr const char* kGameExe = "lcdlln.exe";

		/// Clé publique compilée (64 octets X‖Y). \return false si absente ou mal formée.
		bool CompiledPublicKey(uint8_t out[64])
		{
			const std::string hex = LCDLLN_RELEASE_PUBKEY_HEX;
			if (hex.size() != 128)
				return false;
			auto nib = [](char c) -> int {
				if (c >= '0' && c <= '9') return c - '0';
				if (c >= 'a' && c <= 'f') return c - 'a' + 10;
				if (c >= 'A' && c <= 'F') return c - 'A' + 10;
				return -1;
			};
			for (size_t i = 0; i < 64; ++i)
			{
				const int hi = nib(hex[i * 2]);
				const int lo = nib(hex[i * 2 + 1]);
				if (hi < 0 || lo < 0)
					return false;
				out[i] = static_cast<uint8_t>(hi * 16 + lo);
			}
			return true;
		}

		/// Lit un fichier entier (vide si absent).
		std::string ReadText(const fs::path& p)
		{
			std::ifstream in(p, std::ios::binary);
			return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		}

		/// SHA-256 d'un fichier (hex) ; vide si illisible.
		std::string FileSha256(const fs::path& p)
		{
			std::ifstream in(p, std::ios::binary);
			if (!in)
				return {};
			Sha256 h;
			std::vector<char> buf(1u << 20);
			while (in)
			{
				in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
				if (in.gcount() > 0)
					h.Update(buf.data(), static_cast<size_t>(in.gcount()));
			}
			return Sha256::ToHex(h.Final());
		}

		/// Transport de l'installeur : WinHTTP.
		bool WinFetch(const std::string& url, uint64_t begin, uint64_t end, std::vector<uint8_t>& out, std::string& error,
			const std::function<void(uint64_t)>& onBytes, const std::atomic<bool>& cancel)
		{
			return HttpGet(url, begin, end, out, error, onBytes, cancel);
		}

		std::string ToString(const std::vector<uint8_t>& v)
		{
			return std::string(v.begin(), v.end());
		}
	}

	const char* StateLabel(LauncherState state)
	{
		switch (state)
		{
		case LauncherState::Starting: return "Recherche des mises à jour…";
		case LauncherState::SelfUpdating: return "Mise à jour du launcher…";
		case LauncherState::Checking: return "Vérification des fichiers…";
		case LauncherState::UpdateAvailable: return "Mise à jour disponible";
		case LauncherState::Updating: return "Téléchargement…";
		case LauncherState::Ready: return "Le jeu est à jour";
		case LauncherState::Offline: return "Hors ligne";
		case LauncherState::Error: return "Erreur";
		}
		return "";
	}

	LauncherApp::LauncherApp(fs::path exePath, bool selfUpdate)
		: m_exePath(std::move(exePath)), m_root(m_exePath.parent_path()), m_selfUpdate(selfUpdate), m_installer(m_root, WinFetch)
	{
		// Reste d'une mise à jour du launcher : l'ancien exécutable, renommé, peut être supprimé.
		std::error_code ec;
		fs::remove(fs::path(m_exePath.wstring() + L".old"), ec);
		LoadSettings();
		m_snap.installedVersion = ReadInstalledVersion();
		m_snap.gameInstalled = fs::exists(m_root / kGameExe, ec);
		const std::u8string dir = m_root.u8string();
		m_snap.installDir.assign(dir.begin(), dir.end());
	}

	LauncherApp::~LauncherApp()
	{
		// Interruption maintenue jusqu'à la fin de TOUS les fils (JoinWorker la remettrait à
		// false) : statut et images d'actualités s'arrêtent aussi, la fermeture reste immédiate.
		m_cancel = true;
		m_statusStop = true;
		if (m_worker.joinable())
			m_worker.join();
		if (m_statusThread.joinable())
			m_statusThread.join();
		if (m_newsThread.joinable())
			m_newsThread.join();
	}

	void LauncherApp::JoinWorker()
	{
		m_cancel = true;
		if (m_worker.joinable())
			m_worker.join();
		m_cancel = false;
	}

	void LauncherApp::Start(bool repair)
	{
		JoinWorker();
		m_updateRequested = repair;
		m_worker = std::thread([this, repair] { Run(repair); });
	}

	void LauncherApp::RequestUpdate()
	{
		m_updateRequested = true;
	}

	void LauncherApp::Cancel()
	{
		m_cancel = true;
	}

	void LauncherApp::SetState(LauncherState state, const std::string& message)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_snap.state = state;
		m_snap.message = message;
	}

	LauncherSnapshot LauncherApp::Snapshot() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_snap;
	}

	std::string LauncherApp::ReadInstalledVersion() const
	{
		const std::string text = ReadText(m_root / "version.txt");
		std::istringstream in(text);
		std::string line;
		while (std::getline(in, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.rfind("version=", 0) == 0)
				return line.substr(8);
		}
		return {};
	}

	void LauncherApp::LoadSettings()
	{
		std::istringstream in(ReadText(m_root / kSettingsFile));
		std::string line;
		LauncherSettings s;
		while (std::getline(in, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			const size_t eq = line.find('=');
			if (eq == std::string::npos)
				continue;
			const std::string k = line.substr(0, eq);
			const std::string v = line.substr(eq + 1);
			if (k == "channel" && (v == "live" || v == "test"))
				s.channel = v;
			else if (k == "limit_mbps")
				s.limitMBps = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 10));
			else if (k == "close_on_play")
				s.closeOnPlay = v != "0";
			else if (k == "channel_base_url")
				s.channelBaseUrl = v;
		}
		m_snap.settings = s;
		m_limiter.SetLimit(static_cast<uint64_t>(s.limitMBps) * 1024ull * 1024ull);
	}

	void LauncherApp::SaveSettings() const
	{
		LauncherSettings s;
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			s = m_snap.settings;
		}
		std::ofstream out(m_root / kSettingsFile, std::ios::binary | std::ios::trunc);
		out << "channel=" << s.channel << "\n"
		    << "limit_mbps=" << s.limitMBps << "\n"
		    << "close_on_play=" << (s.closeOnPlay ? 1 : 0) << "\n";
		if (!s.channelBaseUrl.empty())
			out << "channel_base_url=" << s.channelBaseUrl << "\n";
	}

	void LauncherApp::ApplySettings(const LauncherSettings& settings)
	{
		bool channelChanged = false;
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			channelChanged = m_snap.settings.channel != settings.channel;
			m_snap.settings = settings;
		}
		m_limiter.SetLimit(static_cast<uint64_t>(settings.limitMBps) * 1024ull * 1024ull);
		SaveSettings();
		if (channelChanged)
			Start(false);
	}

	bool LauncherApp::FetchChannel(ChannelInfo& out, std::string& error)
	{
		uint8_t key[64];
		if (!CompiledPublicKey(key))
		{
			error = "Launcher de développement : clé de signature absente, mises à jour désactivées.";
			return false;
		}
		LauncherSettings s;
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			s = m_snap.settings;
		}
		const std::string base = s.channelBaseUrl.empty()
			? std::string("https://github.com/") + LCDLLN_RELEASE_REPO + "/releases/download/"
			: s.channelBaseUrl;
		const std::string url = base + "channel-" + s.channel + "/channel.txt";
		std::vector<uint8_t> text;
		std::vector<uint8_t> sig;
		if (!HttpGet(url, 0, 0, text, error, nullptr, m_cancel, 1u << 20)
			|| !HttpGet(url + ".sig", 0, 0, sig, error, nullptr, m_cancel, 4096))
		{
			error = "Serveur de mise à jour injoignable : " + error;
			return false;
		}
		std::string verifyError;
		if (!VerifyEcdsaP256(key, text.data(), text.size(), sig.data(), sig.size(), verifyError))
		{
			error = "Fichier de mise à jour refusé (" + verifyError + ").";
			return false;
		}
		const auto parsed = ParseChannel(ToString(text));
		if (!parsed)
		{
			error = "Fichier de mise à jour illisible (format plus récent : téléchargez le launcher sur le site).";
			return false;
		}
		out = *parsed;
		return true;
	}

	bool LauncherApp::SelfUpdateIfNeeded(const ChannelInfo& ch, std::string& error)
	{
		if (ch.launcherSha256.empty() || ch.launcherPackUrl.empty())
			return false;
		const std::string mine = FileSha256(m_exePath);
		if (mine == ch.launcherSha256)
			return false;
		if (!m_selfUpdate)
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.launcherIsDev = true;
			return false;
		}
		SetState(LauncherState::SelfUpdating, "Mise à jour du launcher…");
		std::vector<uint8_t> comp;
		if (!HttpGet(ch.launcherPackUrl, ch.launcherOffset, ch.launcherOffset + ch.launcherCsize, comp, error, nullptr, m_cancel))
			return false;
		std::vector<uint8_t> raw(static_cast<size_t>(ch.launcherSize));
		if (!Decompress(ch.launcherCodec, comp.data(), comp.size(), raw.data(), raw.size())
			|| Sha256Hex(raw.data(), raw.size()) != ch.launcherSha256)
		{
			error = "launcher téléchargé invalide";
			return false;
		}
		const std::wstring self = m_exePath.wstring();
		const std::wstring fresh = self + L".new";
		const std::wstring old = self + L".old";
		{
			std::ofstream out(fs::path(fresh), std::ios::binary | std::ios::trunc);
			out.write(reinterpret_cast<const char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
			if (!out)
			{
				error = "écriture du nouveau launcher impossible";
				return false;
			}
		}
		// Windows interdit d'écraser un exécutable en cours d'exécution mais autorise
		// à le renommer : on écarte l'actuel, on met le nouveau à sa place, on relance.
		if (!MoveFileExW(self.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING))
		{
			error = "remplacement du launcher impossible";
			return false;
		}
		if (!MoveFileExW(fresh.c_str(), self.c_str(), MOVEFILE_REPLACE_EXISTING))
		{
			MoveFileExW(old.c_str(), self.c_str(), MOVEFILE_REPLACE_EXISTING);
			error = "installation du nouveau launcher impossible";
			return false;
		}
		std::wstring cmd = L"\"" + self + L"\" --updated";
		STARTUPINFOW si{};
		si.cb = sizeof(si);
		PROCESS_INFORMATION pi{};
		if (!CreateProcessW(self.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, m_root.wstring().c_str(), &si, &pi))
		{
			error = "redémarrage du launcher impossible";
			return false;
		}
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		m_exitRequested = true;
		return true;
	}

	void LauncherApp::FetchServerStatus(const std::string& url)
	{
		// Même adresse et fil actif : la relecture périodique continue telle quelle.
		if (m_statusThread.joinable() && url == m_statusUrl && !m_statusStop)
			return;
		m_statusStop = true;
		if (m_statusThread.joinable())
			m_statusThread.join();
		m_statusStop = false;
		m_statusUrl = url;
		if (url.empty())
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.server = ServerStatus::Unknown;
			m_snap.maintenance.reset();
			return;
		}
		m_statusThread = std::thread([this, url] {
			while (!m_statusStop)
			{
				std::vector<uint8_t> body;
				std::string err;
				ServerStatus st = ServerStatus::Unreachable;
				std::optional<MaintenanceWindow> window;
				// m_statusStop : la fermeture du launcher interrompt aussi cette requête.
				if (HttpGet(url, 0, 0, body, err, nullptr, m_statusStop, 16 * 1024))
				{
					// Réponse du portail : {"status":…, "window":{…}} (ServerStatus.h).
					if (const auto info = ParseServerStatus(ToString(body)))
					{
						window = info->window;
						switch (info->state)
						{
						case PortalServerState::Online: st = ServerStatus::Online; break;
						case PortalServerState::Offline: st = ServerStatus::Offline; break;
						case PortalServerState::Maintenance: st = ServerStatus::Maintenance; break;
						case PortalServerState::Unknown: st = ServerStatus::Unknown; break;
						}
					}
				}
				if (m_statusStop)
					break; // requête interrompue : pas de faux « injoignable »
				{
					std::lock_guard<std::mutex> lock(m_mutex);
					m_snap.server = st;
					m_snap.maintenance = std::move(window);
				}
				for (int k = 0; k < kStatusPeriodSeconds * 4 && !m_statusStop; ++k)
					std::this_thread::sleep_for(std::chrono::milliseconds(250));
			}
		});
	}

	void LauncherApp::FetchPortalNews(const std::string& url)
	{
		if (m_newsThread.joinable())
			m_newsThread.join();
		if (url.empty())
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.portalNews.clear();
			m_snap.portalNewsImages.clear();
			++m_snap.newsImagesGeneration;
			return;
		}
		m_newsThread = std::thread([this, url] {
			std::vector<uint8_t> body;
			std::string err;
			std::vector<PortalNews> news;
			// 64 Kio suffisent largement à 5 actualités ; au-delà la réponse est refusée.
			if (HttpGet(url, 0, 0, body, err, nullptr, m_cancel, 64 * 1024))
			{
				if (auto parsed = ParseNewsFeed(ToString(body)))
					news = std::move(*parsed);
			}
			// Texte affiché tout de suite ; les vignettes suivent une fois chargées.
			std::vector<std::vector<std::string>> urls;
			for (const PortalNews& n : news)
				urls.push_back(n.images);
			{
				std::lock_guard<std::mutex> lock(m_mutex);
				m_snap.portalNews = std::move(news);
				m_snap.portalNewsImages.clear();
				++m_snap.newsImagesGeneration;
			}
			auto images = LoadNewsImages(m_root / "launcher_cache" / "news", urls, m_cancel);
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.portalNewsImages = std::move(images);
			++m_snap.newsImagesGeneration;
		});
	}

	void LauncherApp::Run(bool repair)
	{
		SetState(LauncherState::Starting, StateLabel(LauncherState::Starting));
		ChannelInfo ch;
		std::string error;
		std::error_code ec;
		const bool installed = fs::exists(m_root / kGameExe, ec);
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.gameInstalled = installed;
			m_snap.installedVersion = ReadInstalledVersion();
		}
		if (!FetchChannel(ch, error))
		{
			SetState(installed ? LauncherState::Offline : LauncherState::Error, error);
			return;
		}
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.availableVersion = ch.version;
			m_snap.launcherBuild = ch.launcherBuild;
			m_snap.news = ch.news;
		}
		FetchServerStatus(ch.statusUrl);
		FetchPortalNews(ch.newsUrl);
		if (SelfUpdateIfNeeded(ch, error))
			return; // le nouveau launcher a démarré
		if (!error.empty())
		{
			SetState(LauncherState::Error, "Mise à jour du launcher impossible : " + error);
			return;
		}

		std::vector<uint8_t> manifestBytes;
		if (!HttpGet(ch.manifestUrl, 0, 0, manifestBytes, error, nullptr, m_cancel, 256ull << 20))
		{
			SetState(installed ? LauncherState::Offline : LauncherState::Error, "Manifeste injoignable : " + error);
			return;
		}
		if (manifestBytes.size() != ch.manifestSize || Sha256Hex(manifestBytes.data(), manifestBytes.size()) != ch.manifestSha256)
		{
			SetState(LauncherState::Error, "Manifeste altéré (empreinte incorrecte).");
			return;
		}
		const auto manifest = ParseManifest(ToString(manifestBytes));
		if (!manifest)
		{
			SetState(LauncherState::Error, "Manifeste illisible.");
			return;
		}
		m_manifest = *manifest;

		SetState(LauncherState::Checking, StateLabel(LauncherState::Checking));
		m_installer.LoadState();
		if (!m_installer.Check(m_manifest, repair, m_check, m_progress, m_cancel))
		{
			SetState(LauncherState::Error, "Vérification interrompue.");
			return;
		}
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.downloadBytes = m_check.downloadCompressedBytes;
			m_snap.installBytes = m_check.downloadRawBytes;
			m_snap.downloadIsMaximum = std::any_of(m_check.download.begin(), m_check.download.end(),
				[&](size_t i) { return m_manifest.entries[i].IsBlockRecipe(); });
			m_snap.enoughDisk = m_check.enoughDisk;
		}
		if (m_check.download.empty() && m_check.remove.empty())
		{
			SetState(LauncherState::Ready, StateLabel(LauncherState::Ready));
			return;
		}
		SetState(LauncherState::UpdateAvailable, installed ? StateLabel(LauncherState::UpdateAvailable) : "Installation du jeu");
		while (!m_updateRequested)
		{
			if (m_cancel)
				return;
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
		if (!m_check.enoughDisk)
		{
			SetState(LauncherState::Error, "Espace disque insuffisant.");
			return;
		}
		SetState(LauncherState::Updating, StateLabel(LauncherState::Updating));
		if (!m_installer.Apply(m_manifest, m_check, m_progress, m_cancel, m_limiter, 4, error))
		{
			SetState(LauncherState::Error, error);
			return;
		}
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_snap.installedVersion = ReadInstalledVersion();
			m_snap.gameInstalled = true;
			m_snap.downloadBytes = 0;
			m_snap.installBytes = 0;
		}
		SetState(LauncherState::Ready, StateLabel(LauncherState::Ready));
	}

	bool LauncherApp::Play(std::string& error)
	{
		const fs::path exe = m_root / kGameExe;
		std::string channel;
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			channel = m_snap.settings.channel;
		}
		std::wstring cmd = L"\"" + exe.wstring() + L"\" --launcher-channel=" + std::wstring(channel.begin(), channel.end());
		STARTUPINFOW si{};
		si.cb = sizeof(si);
		PROCESS_INFORMATION pi{};
		if (!CreateProcessW(exe.wstring().c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, m_root.wstring().c_str(), &si, &pi))
		{
			error = "Lancement du jeu impossible (erreur " + std::to_string(GetLastError()) + ").";
			return false;
		}
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return true;
	}
}

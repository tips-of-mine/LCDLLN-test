#pragma once
// LauncherApp — logique du launcher Windows (LAUNCHER.16/17) : lecture du canal
// signé, mise à jour du launcher lui-même, analyse et installation du jeu,
// statut du serveur, paramètres, lancement du jeu.
//
// Tout le travail réseau / disque se fait sur un fil de fond ; l'interface
// (Main.cpp) lit un instantané protégé par mutex à chaque image. Ordre au
// démarrage (docs/LAUNCHER.md) :
//   1. canal (`channel.txt` + `channel.txt.sig`) téléchargé et signature vérifiée ;
//   2. si le launcher publié diffère de celui qui tourne : il se met à jour et
//      redémarre AVANT de toucher au jeu ;
//   3. manifeste du jeu (empreinte contrôlée) puis analyse de l'installation ;
//   4. bouton « Mettre à jour » → installation → bouton « Jouer ».

#include "src/launcher/core/Formats.h"
#include "src/launcher/core/Installer.h"
#include "src/launcher/core/ServerStatus.h"
#include "src/launcher/win/NewsImages.h"

#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace lcdlln::launcher::win
{
	/// État affiché par l'interface.
	enum class LauncherState
	{
		Starting,         ///< Lecture du canal.
		SelfUpdating,     ///< Le launcher se met à jour (redémarrage imminent).
		Checking,         ///< Analyse de l'installation.
		UpdateAvailable,  ///< Téléchargement nécessaire : attente du clic.
		Updating,         ///< Installation en cours.
		Ready,            ///< Jeu à jour : « Jouer ».
		Offline,          ///< Canal injoignable : jeu installé jouable tel quel.
		Error,            ///< Échec (message), « Réessayer ».
	};

	/// Statut du serveur (portail : /api/server-status).
	/// Période de relecture du statut du serveur (secondes ; cache du portail : 30 s).
	inline constexpr int kStatusPeriodSeconds = 30;

	/// Pastille « Serveur » : Unknown avant la première réponse, Unreachable quand le
	/// portail ne répond plus (redémarrage du serveur, réseau coupé).
	enum class ServerStatus { Unknown, Online, Offline, Maintenance, Unreachable };

	/// Paramètres enregistrés dans `launcher.ini` (dossier d'installation).
	struct LauncherSettings
	{
		std::string channel = "live";   ///< `live` ou `test`.
		uint32_t limitMBps = 0;          ///< Limite de débit en Mo/s (0 = illimitée).
		bool closeOnPlay = true;         ///< Fermer le launcher au lancement du jeu.
		std::string channelBaseUrl;      ///< Remplace l'URL des canaux (dépôt de distribution déplacé).
	};

	/// Instantané lu par l'interface.
	struct LauncherSnapshot
	{
		LauncherState state = LauncherState::Starting;
		std::string message;              ///< Ligne d'état ou message d'erreur.
		std::string installedVersion;     ///< Version installée (version.txt), vide si aucune.
		std::string availableVersion;     ///< Version publiée sur le canal.
		uint32_t launcherBuild = 0;       ///< Build du launcher publié (0 = inconnu).
		bool launcherIsDev = false;       ///< Launcher différent du publié et mise à jour désactivée.
		std::vector<NewsItem> news;       ///< 5 dernières entrées du journal (onglet « Mises à jour »).
		std::vector<PortalNews> portalNews; ///< Actualités du portail (onglet « Actualités ») ; vide = onglet absent.
		/// Images décodées, une liste par actualité (même ordre que portalNews ; vide tant
		/// qu'elles se chargent, nullptr pour une image illisible).
		std::vector<std::vector<ImageHandle>> portalNewsImages;
		uint32_t newsImagesGeneration = 0; ///< Change à chaque nouveau lot d'images (textures à recréer).
		ServerStatus server = ServerStatus::Unknown;
		std::optional<MaintenanceWindow> maintenance; ///< Plage en cours ou prochaine (portail).
		uint64_t downloadBytes = 0;       ///< Volume réseau de la mise à jour en attente.
		uint64_t installBytes = 0;        ///< Volume disque de la mise à jour en attente.
		bool downloadIsMaximum = false;   ///< Fichiers par blocs : volume réseau majorant (blocs déjà
		                                  ///< présents localement non retéléchargés).
		bool enoughDisk = true;
		bool gameInstalled = false;       ///< lcdlln.exe présent.
		std::string installDir;           ///< Dossier d'installation (UTF-8) = dossier du launcher.
		LauncherSettings settings;
	};

	/// Session du launcher (une par processus).
	class LauncherApp
	{
	public:
		/// \param exePath     Chemin du launcher en cours d'exécution (dossier = installation).
		/// \param selfUpdate  false pour un launcher de développement (`--no-self-update`).
		LauncherApp(std::filesystem::path exePath, bool selfUpdate);
		~LauncherApp();

		/// (Re)lance l'analyse sur le fil de fond. \param repair « Vérifier et réparer ».
		void Start(bool repair = false);
		/// Clic « Mettre à jour » / « Installer ».
		void RequestUpdate();
		/// Interrompt l'opération en cours (les fichiers déjà vérifiés sont gardés).
		void Cancel();
		/// Lance le jeu. \return false si le lancement échoue (\p error).
		bool Play(std::string& error);

		/// Enregistre de nouveaux paramètres ; relance l'analyse si le canal change.
		void ApplySettings(const LauncherSettings& settings);

		/// Copie de l'état courant (thread-safe).
		LauncherSnapshot Snapshot() const;
		/// Progression de l'installation (compteurs atomiques).
		const InstallProgress& Progress() const { return m_progress; }
		/// true quand le launcher doit se fermer (redémarrage après mise à jour de lui-même).
		bool ExitRequested() const { return m_exitRequested; }

	private:
		/// Corps du fil de fond.
		void Run(bool repair);
		/// Télécharge et vérifie le fichier de canal. \return false + message si échec.
		bool FetchChannel(ChannelInfo& out, std::string& error);
		/// Met le launcher à jour s'il diffère du publié. \return true si un redémarrage est lancé.
		bool SelfUpdateIfNeeded(const ChannelInfo& channel, std::string& error);
		/// Relit le statut du serveur sur le portail toutes les \ref kStatusPeriodSeconds
		/// secondes (fil séparé), tant que le launcher est ouvert. Relance le fil si
		/// l'adresse change (canal). \param url Adresse `status_url` du canal ; vide = pas de pastille.
		void FetchServerStatus(const std::string& url);
		/// Lit les actualités du portail puis leurs images (fil séparé) ; un échec laisse le journal seul.
		/// \param url Adresse `news_url` du canal signé ; vide = pas d'onglet « Actualités ».
		/// Effet de bord : met à jour `launcher_cache/news/` du dossier d'installation.
		void FetchPortalNews(const std::string& url);
		/// Met à jour l'état et le message (thread-safe).
		void SetState(LauncherState state, const std::string& message);
		/// Charge / enregistre `launcher.ini`.
		void LoadSettings();
		void SaveSettings() const;
		/// Lit la version installée (`version.txt`).
		std::string ReadInstalledVersion() const;
		/// Attend la fin du fil de fond courant.
		void JoinWorker();

		std::filesystem::path m_exePath;
		std::filesystem::path m_root;
		bool m_selfUpdate = true;
		mutable std::mutex m_mutex;
		LauncherSnapshot m_snap;
		Manifest m_manifest;
		InstallCheck m_check;
		InstallProgress m_progress;
		RateLimiter m_limiter;
		Installer m_installer;
		std::thread m_worker;
		std::thread m_statusThread;
		/// Arrêt de la relecture périodique du statut (fermeture, changement de canal).
		/// Distinct de m_cancel, que JoinWorker remet à false entre deux analyses.
		std::atomic<bool> m_statusStop{ false };
		std::string m_statusUrl; ///< Adresse relue par m_statusThread (fil de l'analyse uniquement).
		std::thread m_newsThread;
		std::atomic<bool> m_cancel{ false };
		std::atomic<bool> m_updateRequested{ false };
		std::atomic<bool> m_exitRequested{ false };
	};

	/// Libellé français d'un état (interface).
	const char* StateLabel(LauncherState state);
}

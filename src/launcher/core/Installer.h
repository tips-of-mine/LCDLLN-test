#pragma once
// Installer — applique un manifeste à une installation locale (LAUNCHER.17).
//
// Portable (std::filesystem + threads) : le transport réseau est injecté
// (FetchFunction), ce qui permet de tester l'installation complète sous Linux à
// partir de paquets locaux (tests/LauncherCoreTests.cpp) ; sous Windows le
// launcher branche WinHTTP (src/launcher/win/HttpClientWin.cpp).
//
// Garanties :
//  - chaque fichier est vérifié par SHA-256 après décompression, avant écriture ;
//  - un fichier publié par blocs (entrée `k`, recette) est reconstruit en reprenant
//    les blocs inchangés de l'ancienne version locale : seuls les blocs modifiés
//    sont téléchargés (chaque bloc, puis le fichier entier, sont contrôlés) ;
//  - les fichiers sont d'abord écrits à côté de leur cible (`.lcdlln-new`), puis
//    tous renommés à la fin : une coupure en cours de téléchargement ne laisse
//    jamais un fichier du jeu à moitié écrit ;
//  - reprise : un `.lcdlln-new` complet et valide d'une session interrompue est
//    réutilisé sans nouveau téléchargement ;
//  - aucun chemin du manifeste ne peut sortir du dossier d'installation
//    (IsSafeRelativePath, vérifié à l'analyse du manifeste).

#include "src/launcher/core/Formats.h"
#include "src/launcher/core/UpdatePlan.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace lcdlln::launcher
{
	/// Transport : télécharge les octets [begin, end) de \p url dans \p out.
	/// \param onBytes Appelé au fil de la réception (octets reçus depuis le dernier appel) ;
	///                sert à la progression et à la limite de débit.
	/// \param cancel  Demande d'arrêt (à tester régulièrement).
	/// \return false en cas d'échec (\p error renseigné).
	using FetchFunction = std::function<bool(const std::string& url, uint64_t begin, uint64_t end, std::vector<uint8_t>& out,
		std::string& error, const std::function<void(uint64_t)>& onBytes, const std::atomic<bool>& cancel)>;

	/// Limiteur de débit partagé entre les fils de téléchargement (seau à jetons).
	class RateLimiter
	{
	public:
		/// \param bytesPerSecond 0 = illimité.
		void SetLimit(uint64_t bytesPerSecond) { m_limit.store(bytesPerSecond); }

		/// Bloque le fil appelant autant que nécessaire pour respecter la limite.
		void Consume(uint64_t bytes);

	private:
		std::atomic<uint64_t> m_limit{ 0 };
		std::mutex m_mutex;
		double m_budget = 0.0;
		int64_t m_lastNs = 0;
	};

	/// Étape en cours (affichée par l'interface).
	enum class InstallPhase : int
	{
		Idle = 0,
		Verifying = 1,   ///< Calcul des empreintes locales.
		Downloading = 2, ///< Téléchargement + décompression + contrôle.
		Applying = 3,    ///< Renommage des fichiers, suppression des obsolètes.
		Done = 4,
		Failed = 5,
	};

	/// Progression observable depuis le fil de l'interface.
	struct InstallProgress
	{
		std::atomic<int> phase{ static_cast<int>(InstallPhase::Idle) };
		std::atomic<uint64_t> doneBytes{ 0 };   ///< Octets traités dans la phase courante.
		std::atomic<uint64_t> totalBytes{ 0 };  ///< Octets à traiter dans la phase courante.
		std::atomic<uint64_t> doneFiles{ 0 };
		std::atomic<uint64_t> totalFiles{ 0 };
		std::atomic<uint64_t> networkBytes{ 0 }; ///< Octets reçus du réseau (débit affiché).

		/// Remet à zéro les compteurs pour une nouvelle phase.
		void StartPhase(InstallPhase p, uint64_t files, uint64_t bytes)
		{
			doneBytes = 0;
			totalBytes = bytes;
			doneFiles = 0;
			totalFiles = files;
			phase = static_cast<int>(p);
		}
	};

	/// Résultat d'une analyse (avant téléchargement).
	struct InstallCheck
	{
		std::vector<size_t> download;          ///< Entrées à télécharger.
		std::vector<std::string> remove;       ///< Fichiers à supprimer.
		uint64_t downloadCompressedBytes = 0;  ///< Volume réseau.
		uint64_t downloadRawBytes = 0;         ///< Volume disque.
		uint64_t freeDiskBytes = 0;            ///< Espace libre du volume d'installation.
		bool enoughDisk = true;                ///< Espace suffisant (marge de 1 Go incluse).
	};

	/// Moteur d'installation (une instance par dossier d'installation).
	class Installer
	{
	public:
		/// \param root  Dossier d'installation (contient lcdlln.exe et game/data).
		/// \param fetch Transport réseau.
		Installer(std::filesystem::path root, FetchFunction fetch);

		/// Charge l'état local (`launcher_state.tsv`) ; absent = installation neuve.
		void LoadState();

		/// Analyse : plan + calcul des empreintes douteuses (avec progression).
		/// \param repair true = « Vérifier et réparer » (tout fichier présent est re-haché).
		/// \return false si annulé.
		bool Check(const Manifest& manifest, bool repair, InstallCheck& out, InstallProgress& progress,
			const std::atomic<bool>& cancel);

		/// Télécharge, vérifie et installe ce que Check() a retenu.
		/// \param threads Requêtes simultanées.
		/// \return false en cas d'échec ou d'annulation (\p error renseigné) ; l'installation
		///         précédente reste intacte (aucun renommage n'a eu lieu).
		bool Apply(const Manifest& manifest, const InstallCheck& check, InstallProgress& progress,
			const std::atomic<bool>& cancel, RateLimiter& limiter, unsigned threads, std::string& error);

		/// Nom du fichier d'état dans le dossier d'installation.
		static constexpr const char* kStateFileName = "launcher_state.tsv";
		/// Suffixe des fichiers en cours d'installation.
		static constexpr const char* kTempSuffix = ".lcdlln-new";

	private:
		/// État d'un fichier local (taille, date).
		LocalFileInfo Stat(const std::string& rel) const;
		/// Enregistre l'état local sur disque (écriture atomique via fichier temporaire).
		bool SaveState(std::string& error) const;
		/// Calcule le SHA-256 d'un fichier local (lecture par blocs, progression).
		bool HashFile(const std::filesystem::path& p, std::string& hex, InstallProgress& progress,
			const std::atomic<bool>& cancel) const;

		/// Télécharge la plage [begin, end) d'un paquet (progression, débit et arrêt gérés par l'appelant).
		using RangeFetch = std::function<bool(const std::string& pack, uint64_t begin, uint64_t end,
			std::vector<uint8_t>& out, std::string& error)>;

		/// Reconstruit le fichier d'une entrée `k` dans son `.lcdlln-new` à partir de sa recette :
		/// les blocs présents dans l'ancienne version locale (même position, ou même bloc
		/// par découpage CDC) sont recopiés, les autres téléchargés par plages contiguës,
		/// décompressés et contrôlés un à un ; le fichier complet est contrôlé à la fin.
		/// \param stop Arrêt demandé (annulation ou échec d'un autre fil).
		/// \return false en cas d'échec ou d'arrêt (\p error renseigné).
		bool BuildFromRecipe(const ManifestEntry& entry, const std::vector<BlockRef>& blocks, const RangeFetch& fetch,
			InstallProgress& progress, const std::atomic<bool>& stop, std::string& error) const;

		std::filesystem::path m_root;
		FetchFunction m_fetch;
		LocalState m_state;
	};

	/// Date de modification d'un fichier sous forme d'entier comparable (0 si erreur).
	int64_t FileTimeValue(const std::filesystem::path& p);
}

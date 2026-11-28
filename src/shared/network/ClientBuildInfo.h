#pragma once
// ClientBuildInfo — identité du build client envoyée au Master à l'AUTH (LAUNCHER.19).
//
// Le client ne connaît pas son numéro de version à la compilation : la version
// `AAAA.MM.U.C` et le numéro interne `build` sont calculés par la CI au moment
// de la publication (docs/VERSIONING.md), APRÈS la compilation, puis écrits dans
// `version.txt` à la racine de l'installation par le launcher (fichier du
// manifeste). Le canal (live / test) est passé par le launcher sur la ligne de
// commande (`--launcher-channel=test`) : un même binaire peut être promu de
// test vers live sans recompilation.
//
// Ce fichier est header-only (aucune entrée CMake à ajouter) : il ne dépend que
// de la bibliothèque standard et peut être inclus par le client comme par les
// tests. Le serveur n'en lit que les constantes (enum de canal).

#include <cstdint>
#include <fstream>
#include <string>
#include <string_view>

namespace engine::network
{
	/// Canal de distribution déclaré par le client.
	/// Valeurs figées : elles transitent sur le réseau (octet `channel` de l'AUTH_REQUEST).
	enum class ClientChannel : uint8_t
	{
		Unknown = 0, ///< Build de développement ou lancé sans launcher.
		Live = 1,    ///< Canal public.
		Test = 2,    ///< Canal de test (réservé aux comptes GameMaster et au-dessus).
	};

	/// Identité du build client courant (renseignée une fois au démarrage).
	struct ClientBuildInfo
	{
		uint32_t build = 0;                          ///< Numéro interne croissant (0 = inconnu / dev).
		std::string version;                         ///< Version affichée `AAAA.MM.U.C` (vide si inconnue).
		ClientChannel channel = ClientChannel::Unknown; ///< Canal déclaré par le launcher.
	};

	/// Instance de processus (lecture seule après `InitClientBuildInfo`).
	/// \note Non thread-safe en écriture : à initialiser dans `main()` avant tout thread réseau.
	inline ClientBuildInfo& MutableClientBuildInfo()
	{
		static ClientBuildInfo s_info;
		return s_info;
	}

	/// Accès en lecture à l'identité du build client.
	inline const ClientBuildInfo& GetClientBuildInfo()
	{
		return MutableClientBuildInfo();
	}

	/// Convertit le texte d'un canal (`live`, `test`) en valeur réseau.
	/// \return ClientChannel::Unknown pour toute autre valeur.
	inline ClientChannel ParseClientChannel(std::string_view text)
	{
		if (text == "live")
			return ClientChannel::Live;
		if (text == "test")
			return ClientChannel::Test;
		return ClientChannel::Unknown;
	}

	/// Lit `version.txt` (format `cle=valeur`, une clé par ligne : `version=`, `build=`).
	/// \param path Chemin du fichier (à côté de l'exécutable).
	/// \param out  Champs `version` et `build` mis à jour si présents.
	/// \return true si le fichier a été lu (même partiellement).
	inline bool LoadClientVersionFile(const std::string& path, ClientBuildInfo& out)
	{
		std::ifstream in(path, std::ios::binary);
		if (!in)
			return false;
		std::string line;
		while (std::getline(in, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			const size_t eq = line.find('=');
			if (eq == std::string::npos)
				continue;
			const std::string_view key(line.data(), eq);
			const std::string value = line.substr(eq + 1);
			if (key == "version")
				out.version = value;
			else if (key == "build")
			{
				uint32_t b = 0;
				for (char c : value)
				{
					if (c < '0' || c > '9')
						break;
					b = b * 10u + static_cast<uint32_t>(c - '0');
				}
				out.build = b;
			}
		}
		return true;
	}

	/// Initialise l'identité du build depuis la ligne de commande et `version.txt`.
	/// \param argc,argv Arguments du processus ; `--launcher-channel=<live|test>` est reconnu.
	/// \param exeDir    Dossier de l'exécutable (avec séparateur final ou vide = dossier courant).
	/// \note Sans launcher (lancement manuel, build de dev), build = 0 et canal Unknown :
	///       le Master accepte ce client tant que `kProtocolVersion` correspond.
	inline void InitClientBuildInfo(int argc, char** argv, const std::string& exeDir)
	{
		ClientBuildInfo& info = MutableClientBuildInfo();
		(void)LoadClientVersionFile(exeDir + "version.txt", info);
		constexpr std::string_view kChannelArg = "--launcher-channel=";
		for (int i = 1; i < argc; ++i)
		{
			if (argv[i] == nullptr)
				continue;
			const std::string_view arg(argv[i]);
			if (arg.substr(0, kChannelArg.size()) == kChannelArg)
				info.channel = ParseClientChannel(arg.substr(kChannelArg.size()));
		}
	}
}

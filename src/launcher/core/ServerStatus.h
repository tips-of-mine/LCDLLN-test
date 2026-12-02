#pragma once
// ServerStatus — réponse de GET /api/server-status du portail (statut + maintenance).
//
//   {"status":"online"|"offline"|"maintenance",
//    "window":{"start":"AAAA-MM-JJTHH:MM:SSZ","end":"…Z","active":true,"message":"…"}}
// `window` (facultatif) : plage de maintenance en cours ou prochaine. Analyse JSON
// minimale et bornée (aucune bibliothèque tierce), testée sous Linux.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace lcdlln::launcher
{
	/// État public du serveur de jeu.
	enum class PortalServerState
	{
		Unknown,     ///< Réponse sans statut reconnu.
		Online,
		Offline,
		Maintenance,
	};

	/// Plage de maintenance annoncée par le portail.
	struct MaintenanceWindow
	{
		int64_t start = 0;   ///< Début, secondes depuis 1970 (UTC).
		int64_t end = 0;     ///< Fin, secondes depuis 1970 (UTC).
		bool active = false; ///< En cours au moment de la réponse.
		std::string message; ///< Raison facultative (UTF-8, 300 caractères au portail).
	};

	/// Réponse analysée du portail.
	struct ServerStatusInfo
	{
		PortalServerState state = PortalServerState::Unknown;
		std::optional<MaintenanceWindow> window;
	};

	/// Analyse la réponse JSON du portail.
	/// \return nullopt si le texte n'est pas un objet JSON valide (page d'erreur HTML,
	///         réponse tronquée…). Une plage aux dates illisibles ou incohérentes est ignorée.
	std::optional<ServerStatusInfo> ParseServerStatus(std::string_view json);

	/// « AAAA-MM-JJTHH:MM:SS(.fff)Z » → secondes depuis 1970 (UTC). \return nullopt si invalide.
	std::optional<int64_t> ParseIsoUtc(std::string_view iso);
}

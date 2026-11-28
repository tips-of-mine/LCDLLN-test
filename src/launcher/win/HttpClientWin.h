#pragma once
// HttpClientWin — téléchargements HTTPS du launcher via WinHTTP (API système de
// Windows : aucune bibliothèque tierce livrée au joueur).
//
// Gère les requêtes partielles (Range) vers les paquets du stockage, les
// redirections (GitHub Releases redirige vers son CDN : la redirection est suivie
// à la main pour garantir que l'en-tête Range est renvoyé), l'annulation et la
// progression octet par octet. Windows uniquement.

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace lcdlln::launcher::win
{
	/// Télécharge \p url (plage [begin, end) si end > begin, sinon le document entier).
	/// \param out     Corps de la réponse.
	/// \param error   Message en cas d'échec.
	/// \param onBytes Appelé au fil de la réception (octets reçus depuis le dernier appel).
	/// \param cancel  Interrompt la requête si true.
	/// \param maxBytes Taille maximale acceptée pour un document entier (protection mémoire).
	/// \return true si la réponse est complète (206 pour une plage, 200 sinon).
	bool HttpGet(const std::string& url, uint64_t begin, uint64_t end, std::vector<uint8_t>& out, std::string& error,
		const std::function<void(uint64_t)>& onBytes, const std::atomic<bool>& cancel, uint64_t maxBytes = 64ull << 20);
}

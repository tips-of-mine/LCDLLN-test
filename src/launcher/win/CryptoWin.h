#pragma once
// CryptoWin — vérification de la signature du fichier de canal par l'API
// cryptographique de Windows (CNG / bcrypt.dll). Aucune bibliothèque tierce.
//
// Algorithme : ECDSA sur la courbe P-256 avec SHA-256 (signature produite par la
// CI avec `openssl dgst -sha256 -sign`, encodée DER). La clé publique est
// compilée dans le launcher (64 octets X‖Y, option CMake LCDLLN_RELEASE_PUBKEY_HEX) :
// un fichier de canal non signé par la clé privée de la CI est refusé.

#include <cstddef>
#include <cstdint>
#include <string>

namespace lcdlln::launcher::win
{
	/// Vérifie \p derSignature sur \p data avec la clé publique P-256 \p publicKeyXY (64 octets).
	/// \param error Raison de l'échec (clé invalide, signature mal formée, signature fausse).
	bool VerifyEcdsaP256(const uint8_t publicKeyXY[64], const uint8_t* data, size_t size, const uint8_t* derSignature,
		size_t signatureSize, std::string& error);
}

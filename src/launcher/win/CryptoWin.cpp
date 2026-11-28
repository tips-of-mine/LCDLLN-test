// Vérification ECDSA P-256 via CNG (voir CryptoWin.h).
#include "src/launcher/win/CryptoWin.h"

#include "src/launcher/core/Sha256.h"
#include "src/launcher/core/UpdatePlan.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>

#include <cstring>
#include <vector>

#ifndef NT_SUCCESS
#define NT_SUCCESS(status) (((NTSTATUS)(status)) >= 0)
#endif

namespace lcdlln::launcher::win
{
	bool VerifyEcdsaP256(const uint8_t publicKeyXY[64], const uint8_t* data, size_t size, const uint8_t* derSignature,
		size_t signatureSize, std::string& error)
	{
		uint8_t rawSignature[64];
		if (!EcdsaDerToRaw(derSignature, signatureSize, rawSignature))
		{
			error = "signature mal formée";
			return false;
		}
		BCRYPT_ALG_HANDLE alg = nullptr;
		if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0)))
		{
			error = "ECDSA P-256 indisponible";
			return false;
		}
		// Blob CNG : en-tête BCRYPT_ECCKEY_BLOB puis X et Y (32 octets chacun, gros-boutistes).
		std::vector<uint8_t> blob(sizeof(BCRYPT_ECCKEY_BLOB) + 64);
		BCRYPT_ECCKEY_BLOB header{};
		header.dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
		header.cbKey = 32;
		std::memcpy(blob.data(), &header, sizeof(header));
		std::memcpy(blob.data() + sizeof(header), publicKeyXY, 64);
		BCRYPT_KEY_HANDLE key = nullptr;
		bool ok = false;
		if (NT_SUCCESS(BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, blob.data(),
				static_cast<ULONG>(blob.size()), 0)))
		{
			const Sha256Digest digest = Sha256::Hash(data, size);
			ok = NT_SUCCESS(BCryptVerifySignature(key, nullptr, const_cast<PUCHAR>(digest.data()),
				static_cast<ULONG>(digest.size()), rawSignature, sizeof(rawSignature), 0));
			if (!ok)
				error = "signature invalide";
			BCryptDestroyKey(key);
		}
		else
		{
			error = "clé publique invalide";
		}
		BCryptCloseAlgorithmProvider(alg, 0);
		return ok;
	}
}

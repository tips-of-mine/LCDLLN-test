#pragma once
// Sha256 — empreinte SHA-256 (FIPS 180-4), implémentation du projet (aucune dépendance).
//
// Utilisée par le launcher (vérification de chaque fichier installé, du launcher
// lui-même et du manifeste) et par l'outil de publication lcdlln_release
// (adressage des objets par contenu). Portable, testée sur les vecteurs officiels
// (src/launcher/core/tests/LauncherCoreTests.cpp).

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace lcdlln::launcher
{
	/// Empreinte binaire de 32 octets.
	using Sha256Digest = std::array<uint8_t, 32>;

	/// Calcul incrémental : Update() autant de fois que nécessaire, puis Final().
	/// \note Un objet n'est pas réutilisable après Final() (appeler Reset()).
	class Sha256
	{
	public:
		Sha256() { Reset(); }

		/// Remet l'état initial (nouveau calcul).
		void Reset();

		/// Ajoute \p size octets au calcul.
		void Update(const void* data, size_t size);

		/// Termine le calcul et renvoie l'empreinte.
		Sha256Digest Final();

		/// Empreinte d'un tampon complet.
		static Sha256Digest Hash(const void* data, size_t size);

		/// Empreinte en hexadécimal minuscule (64 caractères).
		static std::string ToHex(const Sha256Digest& digest);

	private:
		/// Traite un bloc de 64 octets.
		void Transform(const uint8_t* block);

		uint32_t m_state[8] = {};
		uint64_t m_totalBytes = 0;
		uint8_t m_buffer[64] = {};
		size_t m_bufferSize = 0;
	};

	/// Raccourci : empreinte hexadécimale d'un tampon.
	std::string Sha256Hex(const void* data, size_t size);
}

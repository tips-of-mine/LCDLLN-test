#pragma once

// Playtest HUD-21 (25/12/2026, « Échap ferme la fenêtre de derrière ») — ordre d'ouverture des
// fenêtres du jeu. Échap suivait un ordre fixe (Personnage avant Atelier) ; il ferme désormais la
// dernière ouverte, celle que FocusWindowOnOpen a placée devant.
//
// Module PUR, header-only, sans ImGui : testé en CI (window_open_order_tests).

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::client
{
	/// Suit l'ordre d'ouverture de \p N fenêtres repérées par leur indice.
	template <std::size_t N>
	class WindowOpenOrder
	{
	public:
		/// À appeler une fois par image (et juste avant Top) avec l'état visible de chaque fenêtre :
		/// une fenêtre qui vient de s'ouvrir passe devant ; une fenêtre fermée quitte l'ordre.
		void Update(const std::array<bool, N>& visible)
		{
			for (std::size_t i = 0; i < N; ++i)
			{
				if (!visible[i]) m_serial[i] = 0;
				else if (m_serial[i] == 0) m_serial[i] = ++m_next;
			}
		}

		/// \return indice de la dernière fenêtre ouverte encore visible, -1 si aucune.
		int Top() const
		{
			int best = -1;
			for (std::size_t i = 0; i < N; ++i)
				if (m_serial[i] != 0 && (best < 0 || m_serial[i] > m_serial[static_cast<std::size_t>(best)]))
					best = static_cast<int>(i);
			return best;
		}

	private:
		std::array<uint64_t, N> m_serial{};
		uint64_t m_next = 0;
	};
}

#pragma once

#include "imgui.h"

namespace engine::client
{
	/// Playtest HUD-09 (18/12/2026) : les fenêtres principales (Personnage, Atelier, Journal,
	/// Combat avancé) s'empilaient dans l'ordre du code, une fenêtre ouverte pouvait rester
	/// cachée derrière une autre. Appelée juste avant ImGui::Begin d'une fenêtre qui n'est
	/// dessinée que lorsqu'elle est visible : la fenêtre qui vient de s'ouvrir passe devant.
	/// \p lastDrawnFrame : compteur propre à la fenêtre (dernière image où elle a été dessinée).
	inline void FocusWindowOnOpen(int& lastDrawnFrame)
	{
		const int frame = ImGui::GetFrameCount();
		if (frame - lastDrawnFrame > 1)
			ImGui::SetNextWindowFocus();
		lastDrawnFrame = frame;
	}
}

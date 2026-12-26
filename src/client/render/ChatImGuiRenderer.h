#pragma once

#include <string>

#include <cstdint>

namespace engine::client { class ChatUiPresenter; }
namespace engine::core   { class Config; }

namespace engine::render
{
	/// Phase 3.11.1 — Rendu ImGui du panneau chat post-auth (Windows uniquement,
	/// car le contexte ImGui est porté par ImGuiOverlay qui n'existe que sous WIN32).
	/// Affichage seul : la logique d'input (focus '/', filtres 1-0, scroll, submit Enter)
	/// reste dans \ref engine::client::ChatUiPresenter::Update. Le renderer lit l'historique,
	/// la ligne en cours et le mask de filtres via les accesseurs publics const ajoutés en 3.11.1.
	///
	/// Position : panneau ancré en bas-gauche, taille configurable via
	/// \c render.chat_imgui.{width_px, height_px, anchor_margin_px}.
	class ChatImGuiRenderer final
	{
	public:
		/// Bind les pointeurs (non possédés). À appeler une fois après init ImGui.
		void BindChatUi(engine::client::ChatUiPresenter* presenter, const engine::core::Config* cfg);

		/// Émet les commandes ImGui pour la frame courante. Suppose que
		/// \c m_worldEditorImGui->NewFrame a déjà été appelé.
		/// No-op si le presenter n'est pas bindé ou pas initialisé.
		///
		/// \p inWorldShard : si true, expose le canal Zone (en plus de Global et
		/// Friends). Sinon (post-auth mais pas encore branché sur un shard),
		/// seuls Global + Friends sont exposés -- le canal Zone n'a pas de sens
		/// hors shard (pas de monde courant).
		void Render(float viewportW, float viewportH, bool inWorldShard = true);

	private:
		engine::client::ChatUiPresenter* m_chat = nullptr;
		const engine::core::Config*      m_cfg  = nullptr;

		/// Mémorise le focus de la frame précédente pour détecter la transition
		/// non-focus → focus (et faire ImGui::SetKeyboardFocusHere sur l'input).
		bool m_lastFocus = false;
		/// Playtest CHT-03 (18/12/2026) : faux dès que le joueur remonte l'historique à la
		/// molette (le chat ne se recolle plus en bas à chaque image), vrai quand il revient en bas.
		bool m_stickToBottom = true;
		/// Horodatage (ms) du dernier message lu en bas de l'historique (CHT-07, 25/12/2026).
		uint64_t m_lastReadTs = 0;

		/// Phase 3.11.3 — Buffer mutable consommé par \c ImGui::InputText.
		/// Synchronisé avec \c ChatUiPresenter::InputLine chaque frame.
		/// 257 octets = \c ChatUiPresenter::kMaxInputUtf8Bytes (256) + terminateur NUL.
		char m_inputBuf[257]{};

		/// Playtest CHT-05 / CHT-06 (20/12/2026) — caractères tapés entre l'ouverture du chat et
		/// l'activation réelle du champ (« /pos » partait en « pos », « /places » en « falaised ») :
		/// recueillis ici puis insérés au bout du champ dès qu'il est actif, curseur en fin de
		/// ligne (l'activation par le code sélectionnait tout, et le caractère suivant remplaçait
		/// la sélection).
		std::string m_pendingChars;
		/// Vrai si le champ de saisie était actif à la frame précédente.
		bool m_inputWasActive = false;
		/// Vrai tant que le curseur doit être remis en fin de ligne (première frame active).
		bool m_needCursorAtEnd = false;
		/// Rappel ImGui (CallbackAlways) : insère m_pendingChars et place le curseur en fin de ligne.
		static int InputCallback(void* data);
	};
}

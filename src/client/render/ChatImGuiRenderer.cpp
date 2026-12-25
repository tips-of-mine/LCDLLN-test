#include "src/client/render/ChatImGuiRenderer.h"

#include "src/client/chat/ChatUi.h"
#include "src/shared/core/Config.h"
#include "src/shared/net/ChatSystem.h"
#include "src/client/render/LnTheme.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/LnThemeImGui.h"

namespace engine::render
{
	namespace
	{
		using LnTheme::ToImVec4;

		/// Convertit ARGB8888 (cf. \ref engine::net::ChannelColorArgb) en ImVec4.
		/// ImGui n'a pas d'overload qui prend un ARGB direct ; on décompose via masques.
		ImVec4 ArgbToIm(uint32_t argb)
		{
			const float a = static_cast<float>((argb >> 24) & 0xFFu) / 255.f;
			const float r = static_cast<float>((argb >> 16) & 0xFFu) / 255.f;
			const float g = static_cast<float>((argb >>  8) & 0xFFu) / 255.f;
			const float b = static_cast<float>((argb >>  0) & 0xFFu) / 255.f;
			return ImVec4(r, g, b, a);
		}

		const char* ChannelTag(engine::net::ChatChannel ch)
		{
			using engine::net::ChatChannel;
			switch (ch)
			{
				case ChatChannel::Say:     return "SAY";
				case ChatChannel::Yell:    return "YEL";
				case ChatChannel::Whisper: return "WSP";
				case ChatChannel::Party:   return "PTY";
				case ChatChannel::Guild:   return "GLD";
				case ChatChannel::Zone:    return "ZON";
				case ChatChannel::Global:  return "GLB";
				case ChatChannel::Server:  return "SRV";
				case ChatChannel::Raid:    return "RAI";
				case ChatChannel::Friends: return "AMI";
			}
			return "???";
		}
	}

	void ChatImGuiRenderer::BindChatUi(engine::client::ChatUiPresenter* presenter, const engine::core::Config* cfg)
	{
		m_chat = presenter;
		m_cfg = cfg;
	}

	int ChatImGuiRenderer::InputCallback(void* data)
	{
		ImGuiInputTextCallbackData* d = static_cast<ImGuiInputTextCallbackData*>(data);
		ChatImGuiRenderer* self = static_cast<ChatImGuiRenderer*>(d->UserData);
		if (self == nullptr || d->EventFlag != ImGuiInputTextFlags_CallbackAlways)
			return 0;
		if (!self->m_pendingChars.empty())
		{
			// Place restante dans le tampon (terminateur compris).
			const int room = d->BufSize - 1 - d->BufTextLen;
			if (room > 0)
			{
				std::string add = self->m_pendingChars.substr(0, static_cast<size_t>(room));
				// Ne pas couper un caractère UTF-8 en deux.
				while (!add.empty() && (static_cast<unsigned char>(add.back()) & 0xC0u) == 0x80u
					&& add.size() == static_cast<size_t>(room)) add.pop_back();
				d->InsertChars(d->BufTextLen, add.c_str());
			}
			self->m_pendingChars.clear();
		}
		if (self->m_needCursorAtEnd)
		{
			d->CursorPos = d->BufTextLen;
			d->SelectionStart = d->SelectionEnd = d->BufTextLen;
			self->m_needCursorAtEnd = false;
		}
		return 0;
	}

	void ChatImGuiRenderer::Render(float viewportW, float viewportH, bool inWorldShard)
	{
		if (m_chat == nullptr || !m_chat->IsInitialized())
			return;

		// Geometrie configurable, ancree en bas-gauche, marge 24 px. Largeur par defaut 960 px
		// (2026-12-01, 640 auparavant) : une ligne d'aide serveur complete, heure comprise
		// ("21:24 [SRV] SYSTEM: /forward — Avancer tout droit d'une distance donnee.", ~850 px
		// en Cinzel 21 px) tient sur une seule ligne. Bornee a la largeur de la vue.
		const float margin = m_cfg ? static_cast<float>(m_cfg->GetInt("render.chat_imgui.anchor_margin_px", 24)) : 24.f;
		const float panelWCfg = m_cfg ? static_cast<float>(m_cfg->GetInt("render.chat_imgui.width_px", 960)) : 960.f;
		const float panelW = (viewportW > 2.f * margin) ? std::min(panelWCfg, viewportW - 2.f * margin) : panelWCfg;
		const float panelH = m_cfg ? static_cast<float>(m_cfg->GetInt("render.chat_imgui.height_px", 300)) : 300.f;
		// Heure devant chaque ligne : option Options > Interface, desactivee par defaut.
		const bool showTimestamps = m_cfg != nullptr && m_cfg->GetBool("render.chat_imgui.show_timestamps", false);

		const float posX = margin;
		const float posY = std::max(0.f, viewportH - panelH - margin);

		ImGui::SetNextWindowPos(ImVec2(posX, posY));
		ImGui::SetNextWindowSize(ImVec2(panelW, panelH));
		// Background opaque (alpha=0.95) au lieu de 0.78 pour bien le voir sur fonds clairs et sombres.
		ImGui::SetNextWindowBgAlpha(0.95f);

		ImGui::PushStyleColor(ImGuiCol_WindowBg, ToImVec4(LnTheme::PanelBg(0.95f)));
		ImGui::PushStyleColor(ImGuiCol_Border,   ToImVec4(LnTheme::kBorder));

		// inWorldShard ignore : le chat n'est rendu que post-EnterWorld (gating cote
		// Engine.cpp), donc inWorldShard est toujours true ici en pratique. On garde
		// le parametre pour compat / futur retablissement du chat pre-game.
		(void)inWorldShard;
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration
			| ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoFocusOnAppearing
			| ImGuiWindowFlags_NoBringToFrontOnFocus
			| ImGuiWindowFlags_NoNav;

		if (ImGui::Begin("##ln_chat_panel", nullptr, flags))
		{
			// Phase 3.11.2 — Chips canal cliquables. Click toggle le bit via
			// ChatUiPresenter::ToggleChannelFilter (mirror du raccourci 1-0 clavier dans
			// ChatUiPresenter::Update). Couleur : ARGB du canal si visible, gris atténué si masqué.
			//
			// Restriction utilisateur : in-world on n'expose que Global / Zone / Friends
			// (les seuls canaux fonctionnels demandes). Les autres (Say, Yell, Whisper,
			// Party, Guild, Server, Raid) restent supportes par le wire mais ne sont
			// pas exposes en UI tant que les fonctionnalites associees (groupe, guilde,
			// raid...) ne sont pas branchees cote serveur.
			// Set de canaux exposes selon le contexte. Demande utilisateur :
			//   * Post-auth mais pas encore in-world : Global + Friends.
			//   * Une fois le royaume rejoint (in-world)  : + Zone.
			static constexpr uint8_t kChannelsPostAuth[] = {
				static_cast<uint8_t>(engine::net::ChatChannel::Global),  // 6
				static_cast<uint8_t>(engine::net::ChatChannel::Friends), // 9
			};
			static constexpr uint8_t kChannelsPostShard[] = {
				static_cast<uint8_t>(engine::net::ChatChannel::Global),  // 6
				static_cast<uint8_t>(engine::net::ChatChannel::Zone),    // 5
				static_cast<uint8_t>(engine::net::ChatChannel::Friends), // 9
			};
			const uint8_t* kVisibleChannels = inWorldShard ? kChannelsPostShard : kChannelsPostAuth;
			const size_t   kVisibleChannelsCount = inWorldShard
				? (sizeof(kChannelsPostShard) / sizeof(kChannelsPostShard[0]))
				: (sizeof(kChannelsPostAuth) / sizeof(kChannelsPostAuth[0]));
			const uint16_t mask = m_chat->ChannelFilterMask();
			ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.f, 0.f, 0.f, 0.f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ToImVec4(LnTheme::AccentDim(0.20f)));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ToImVec4(LnTheme::AccentDim(0.35f)));
			for (size_t k = 0; k < kVisibleChannelsCount; ++k)
			{
				const uint8_t i = kVisibleChannels[k];
				if (k > 0) ImGui::SameLine(0.f, 4.f);
				const bool visible = (mask & (1u << i)) != 0u;
				const ImVec4 color = visible
					? ArgbToIm(engine::net::ChannelColorArgb(static_cast<engine::net::ChatChannel>(i)))
					: ToImVec4(LnTheme::kMuted);
				ImGui::PushStyleColor(ImGuiCol_Text, color);
				char buttonId[32];
				// Pas de crochets [ ] autour du tag (choix d'affichage).
				std::snprintf(buttonId, sizeof(buttonId), "%s##ch%u",
					ChannelTag(static_cast<engine::net::ChatChannel>(i)), static_cast<unsigned>(i));
				if (ImGui::SmallButton(buttonId))
				{
					m_chat->ToggleChannelFilter(i);
				}
				ImGui::PopStyleColor();
				if (ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("%s : clic pour %s (raccourci %u)",
						ChannelTag(static_cast<engine::net::ChatChannel>(i)),
						visible ? "masquer" : "afficher",
						static_cast<unsigned>((i + 1u) % 10u));
				}
			}
			ImGui::PopStyleColor(3);
			ImGui::Separator();

			// Zone scrollable : on calcule la hauteur en réservant 28 px pour la ligne d'invite/saisie en bas.
			const float bottomBar = 28.f;
			const float scrollH = std::max(40.f, ImGui::GetContentRegionAvail().y - bottomBar);

			// Pas de HorizontalScrollbar : le wrap (PushTextWrapPos) gere les lignes longues.
			ImGui::BeginChild("##ln_chat_scroll", ImVec2(0.f, scrollH), false, 0);

			// ItemSpacing.y bumpe de 4 a 8 px : sans ca, les jambages des lignes (g, p, y)
			// chevauchent visuellement la ligne suivante (cf. AuthImGuiRenderer ligne 592).
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
				ImVec2(ImGui::GetStyle().ItemSpacing.x, 8.f));

			// Word-wrap a la largeur du child window moins une gouttiere de 8 px (evite
			// que le texte ne colle au bord droit / a la scrollbar verticale).
			const float wrapWidth = ImGui::GetContentRegionAvail().x - 8.f;
			ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapWidth);

			const auto& lines = m_chat->History().Lines();

			// Playtest CHT-07 (25/12/2026) : tant que le joueur lit l'historique, compter les lignes
			// arrivées depuis (l'historique étant borné, l'horodatage le plus récent fait foi).
			uint64_t newestTs = 0;
			size_t unread = 0;

			// Filtre côté renderer : on saute les lignes hors mask sans toucher au presenter.
			for (const auto& msg : lines)
			{
				const auto chBit = static_cast<uint8_t>(msg.channel);
				if (chBit < 10u && (mask & (1u << chBit)) == 0u)
					continue;
				newestTs = std::max(newestTs, static_cast<uint64_t>(msg.timestampUnixMs));
				if (!m_stickToBottom && static_cast<uint64_t>(msg.timestampUnixMs) > m_lastReadTs)
					++unread;

				const ImVec4 color = ArgbToIm(engine::net::ChannelColorArgb(msg.channel));
				// Prefixe horaire "HH:MM " seulement si l'option est activee.
				const std::string timePrefix = showTimestamps
					? engine::net::FormatTimeHHMMLocal(msg.timestampUnixMs) + " "
					: std::string();
				// Format epure demande : canal Say (defaut) -> pas de tag, separateur
				// « - » : "HH:MM - sender: text" (sans heure : "sender: text"). Autres
				// canaux -> tag entre crochets (l'info canal reste, en plus de la couleur).
				// Playtest TRV-16 (15/12/2026) : l'expéditeur technique « system » / « System »
				// (avis du serveur) s'affiche « Système » pour le joueur.
				// Playtest TXT-05 (18/12/2026) : les étiquettes techniques des échos de
				// commandes MJ (« [Sky] », « [AdminCommand] ») s'affichent aussi « Système ».
				const bool systemSender = msg.sender == "system" || msg.sender == "System"
					|| msg.sender == "[Sky]" || msg.sender == "[AdminCommand]";
				const char* senderLabel = systemSender ? "Syst\xC3\xA8me" : msg.sender.c_str();
				if (msg.channel == engine::net::ChatChannel::Server)
				{
					// Playtest TXT-05 : « [SRV] Système : … » était redondant et en anglais ;
					// le canal serveur garde sa couleur, sans étiquette.
					ImGui::TextColored(color, "%s%s: %s", timePrefix.c_str(), senderLabel, msg.text.c_str());
				}
				else if (msg.channel == engine::net::ChatChannel::Say)
				{
					ImGui::TextColored(color, "%s%s%s: %s",
						timePrefix.c_str(), showTimestamps ? "- " : "", senderLabel, msg.text.c_str());
				}
				else
				{
					ImGui::TextColored(color, "%s[%s] %s: %s",
						timePrefix.c_str(), ChannelTag(msg.channel), senderLabel, msg.text.c_str());
				}
			}

			ImGui::PopTextWrapPos();
			ImGui::PopStyleVar();

			// Auto-scroll bottom uniquement si l'utilisateur n'a pas remonté manuellement
			// (ChatUiPresenter::m_scrollLinesFromEnd > 0 = remonté ; 0 = en bas).
			// Playtest CHT-03 (18/12/2026) : la molette remontait l'historique, mais le
			// recollage en bas de chaque image l'annulait aussitôt. La molette vers le haut
			// suspend le recollage ; revenir tout en bas le rétablit.
			if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel > 0.0f)
				m_stickToBottom = false;
			else if (!m_stickToBottom && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 2.0f)
				m_stickToBottom = true;
			if (m_stickToBottom && m_chat->ScrollLinesFromEnd() == 0u)
			{
				ImGui::SetScrollHereY(1.f);
			}
			if (m_stickToBottom)
				m_lastReadTs = newestTs;
			ImGui::EndChild();

			// CHT-07 : bouton posé en bas de l'historique, seulement quand des messages sont arrivés
			// hors de vue ; il ramène à la fin.
			if (unread > 0)
			{
				char unreadLabel[96];
				std::snprintf(unreadLabel, sizeof(unreadLabel), unread > 1
					? "%zu nouveaux messages###chat_unread"
					: "%zu nouveau message###chat_unread", unread);
				const ImVec2 histMin = ImGui::GetItemRectMin();
				const ImVec2 histMax = ImGui::GetItemRectMax();
				const ImVec2 after = ImGui::GetCursorScreenPos();
				const float bw = ImGui::CalcTextSize(unreadLabel, nullptr, true).x + 20.f;
				ImGui::SetCursorScreenPos(ImVec2((histMin.x + histMax.x - bw) * 0.5f, histMax.y - 26.f));
				ImGui::BeginChild("##chat_unread_box", ImVec2(bw, 24.f), false,
					ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
				if (ImGui::Button(unreadLabel, ImVec2(bw, 22.f)))
					m_stickToBottom = true;
				ImGui::EndChild();
				ImGui::SetCursorScreenPos(after);
			}

			ImGui::Separator();

			// Phase 3.11.3 — Vrai ImGui::InputText quand le focus est actif.
			// Le presenter passe en mode "ImGui owns input" (cf. SetImGuiInputActive depuis
			// Engine.cpp) pour ne pas dupliquer la saisie. Sync entre m_inputBuf et le
			// presenter chaque frame : 1) si l'InputLine() externe a changé sans nous, on
			// recopie ; 2) après l'InputText, on pousse m_inputBuf -> SetInputLine.
			const bool focused = m_chat->IsChatFocusActive();
			const std::string& presenterLine = m_chat->InputLine();
			if (presenterLine.size() > sizeof(m_inputBuf) - 1u
				|| presenterLine != std::string_view(m_inputBuf))
			{
				const size_t n = (presenterLine.size() < sizeof(m_inputBuf) - 1u)
					? presenterLine.size() : (sizeof(m_inputBuf) - 1u);
				if (n > 0u)
					std::memcpy(m_inputBuf, presenterLine.data(), n);
				m_inputBuf[n] = '\0';
			}

			if (focused)
			{
				// Première frame de focus : pousser le focus clavier sur l'InputText.
				if (!m_lastFocus)
				{
					// CHT-05 / CHT-06 : ligne neuve à chaque ouverture (un reste de saisie
					// précédente se retrouvait devant la commande).
					m_inputBuf[0] = '\0';
					m_chat->SetInputLine("");
					m_pendingChars.clear();
					ImGui::SetKeyboardFocusHere();
				}
				// CHT-05 / CHT-06 : tant que le champ n'est pas actif, les caractères tapés ne lui
				// parviendraient pas (perdus en fin de frame) : on les garde pour les insérer.
				if (!m_inputWasActive)
				{
					ImGuiIO& io = ImGui::GetIO();
					for (int qi = 0; qi < io.InputQueueCharacters.Size; ++qi)
					{
						const unsigned int c = static_cast<unsigned int>(io.InputQueueCharacters[qi]);
						if (c < 32u || c == 127u) continue; // Entrée qui ouvre le chat, contrôles
						char utf8[5] = {};
						if (c < 0x80u) { utf8[0] = static_cast<char>(c); }
						else if (c < 0x800u) { utf8[0] = static_cast<char>(0xC0u | (c >> 6)); utf8[1] = static_cast<char>(0x80u | (c & 0x3Fu)); }
						else { utf8[0] = static_cast<char>(0xE0u | (c >> 12)); utf8[1] = static_cast<char>(0x80u | ((c >> 6) & 0x3Fu)); utf8[2] = static_cast<char>(0x80u | (c & 0x3Fu)); }
						m_pendingChars += utf8;
					}
					io.InputQueueCharacters.resize(0);
					m_needCursorAtEnd = true;
				}

				ImGui::PushStyleColor(ImGuiCol_Text,    ToImVec4(LnTheme::kAccent));
				ImGui::PushStyleColor(ImGuiCol_FrameBg, ToImVec4(LnTheme::kSurface));
				ImGui::PushStyleColor(ImGuiCol_Border,  ToImVec4(LnTheme::kBorder));
				ImGui::Text("> ");
				ImGui::SameLine(0.f, 4.f);
				ImGui::SetNextItemWidth(-FLT_MIN); // remplit la ligne restante
				// CHT-05 / CHT-06 : plus de sélection de toute la ligne à l'activation (le
				// caractère suivant la remplaçait) ; rappel qui insère les caractères en attente.
				const ImGuiInputTextFlags inputFlags = ImGuiInputTextFlags_EnterReturnsTrue
					| ImGuiInputTextFlags_CallbackAlways;
				const bool submitted = ImGui::InputText("##ln_chat_input", m_inputBuf, sizeof(m_inputBuf), inputFlags,
					[](ImGuiInputTextCallbackData* d) { return ChatImGuiRenderer::InputCallback(d); }, this);
				m_inputWasActive = ImGui::IsItemActive();
				if (submitted)
				{
					m_chat->SetInputLine(m_inputBuf);
					m_chat->SubmitFromUi();
					m_inputBuf[0] = '\0';
					m_inputWasActive = false;
				}
				else
				{
					// Push permanent du buffer vers le presenter (l'utilisateur tape sans Enter).
					m_chat->SetInputLine(m_inputBuf);
				}
				ImGui::PopStyleColor(3);
			}
			else
			{
				ImGui::PushStyleColor(ImGuiCol_Text, ToImVec4(LnTheme::kMuted));
				ImGui::TextUnformatted("/ pour tchatter  -  1..0 filtres canal");
				ImGui::PopStyleColor();
			}

			if (!focused)
			{
				m_inputWasActive = false;
				m_pendingChars.clear();
			}
			m_lastFocus = focused;
		}
		ImGui::End();

		ImGui::PopStyleColor(2);
	}
}

#else // !_WIN32

namespace engine::render
{
	void ChatImGuiRenderer::BindChatUi(engine::client::ChatUiPresenter*, const engine::core::Config*) {}
	void ChatImGuiRenderer::Render(float, float, bool) {}
}

#endif

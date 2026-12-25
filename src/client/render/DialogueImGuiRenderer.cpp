#include "src/client/render/DialogueImGuiRenderer.h"
#include "src/client/ui_common/CurrencyFormat.h"

#include "src/client/dialogue/DialoguePresenter.h"
#include "src/client/quest/QuestTextCatalog.h"
#include "src/client/quest/QuestUi.h"
#include "src/client/ui_common/UIModel.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace engine::render
{
	void DialogueImGuiRenderer::ResetSession()
	{
		m_page = Page::Conversation;
		m_pageQuestId.clear();
		m_bannerText.clear();
		m_prevNodeId.clear();
		m_askedChoices.clear();
	}
}

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/LnThemeImGui.h"

namespace engine::render
{
	namespace
	{
		// --- Palette « parchemin et cadre or » (maquette validée le 11/12/2026, FIX.22) ---
		// Palette partagée avec le journal, le suivi et le radar (LnTheme::Parchment).
		const ImVec4 kParchment   = LnTheme::ToImVec4(LnTheme::Parchment::kBg);
		const ImVec4 kGold        = LnTheme::ToImVec4(LnTheme::Parchment::kGold);
		const ImVec4 kInk         = LnTheme::ToImVec4(LnTheme::Parchment::kInk);
		const ImVec4 kInkSoft     = LnTheme::ToImVec4(LnTheme::Parchment::kInkSoft);
		const ImVec4 kRow         = LnTheme::ToImVec4(LnTheme::Parchment::kRow);
		const ImVec4 kRowHover    = LnTheme::ToImVec4(LnTheme::Parchment::kRowHover);
		const ImVec4 kQuestNew    = LnTheme::ToImVec4(LnTheme::Parchment::kQuestNew);
		const ImVec4 kQuestTurnIn = LnTheme::ToImVec4(LnTheme::Parchment::kQuestDone);
		const ImVec4 kQuestLocked = LnTheme::ToImVec4(LnTheme::Parchment::kLocked);
		const ImVec4 kBannerBg    = LnTheme::ToImVec4(LnTheme::Parchment::kBannerBg);
		const ImVec4 kBannerInk   = LnTheme::ToImVec4(LnTheme::Parchment::kBannerInk);

		/// Nombre maximal de choix numérotés au clavier (touches 1 à 9).
		constexpr int kMaxKeyed = 9;

		ImU32 Col(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

		/// Libellé de section (« QUÊTES », « RÉPONSES »…), petites capitales atténuées.
		void SectionLabel(const char* text)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, kInkSoft);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
		}

		/// Une ligne de choix pleine largeur : pastille de touche, marqueur optionnel
		/// (« ! », « ? », « × »), texte replié sur plusieurs lignes, étiquette à droite.
		/// \param key   chiffre affiché dans la pastille ("" : pas de touche, ligne inactive)
		/// \param dim   texte atténué (question déjà posée)
		/// \return true si la ligne est cliquée (jamais si \p enabled est faux).
		bool ChoiceRow(const char* id, const std::string& key, const char* marker, const ImVec4& markerCol,
		               const std::string& text, const char* tag, bool enabled, bool dim, float width)
		{
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const float pad = 10.0f;
			const float keyW = ImGui::GetFontSize() + 6.0f;
			const float markW = (marker != nullptr) ? ImGui::GetFontSize() + 8.0f : 0.0f;
			const float tagW = (tag != nullptr && tag[0] != '\0') ? ImGui::CalcTextSize(tag).x + pad : 0.0f;
			const float textX = pad + keyW + 8.0f + markW;
			const float wrapW = width - textX - tagW - pad;
			const ImVec2 textSize = ImGui::CalcTextSize(text.c_str(), nullptr, false, wrapW > 40.0f ? wrapW : 40.0f);
			const float h = textSize.y + 2.0f * 7.0f;

			const ImVec2 p0 = ImGui::GetCursorScreenPos();
			ImGui::PushID(id);
			const bool pressed = ImGui::InvisibleButton("##row", ImVec2(width, h)) && enabled;
			const bool hovered = enabled && ImGui::IsItemHovered();
			ImGui::PopID();
			const ImVec2 p1(p0.x + width, p0.y + h);

			dl->AddRectFilled(p0, p1, Col(hovered ? kRowHover : kRow), 5.0f);
			dl->AddRect(p0, p1, Col(hovered ? kGold : ImVec4(kGold.x, kGold.y, kGold.z, 0.55f)), 5.0f);

			// Pastille de touche.
			const float midY = p0.y + h * 0.5f;
			const ImVec2 k0(p0.x + pad, midY - keyW * 0.5f), k1(k0.x + keyW, k0.y + keyW);
			if (!key.empty())
			{
				dl->AddRectFilled(k0, k1, Col(ImVec4(0.98f, 0.95f, 0.886f, 1.0f)), 3.0f);
				dl->AddRect(k0, k1, Col(kGold), 3.0f);
				const ImVec2 ks = ImGui::CalcTextSize(key.c_str());
				dl->AddText(ImVec2(k0.x + (keyW - ks.x) * 0.5f, k0.y + (keyW - ks.y) * 0.5f), Col(kInk), key.c_str());
			}

			// Marqueur de quête (pastille ronde colorée).
			if (marker != nullptr)
			{
				const float r = ImGui::GetFontSize() * 0.55f;
				const ImVec2 c(k1.x + 8.0f + r, midY);
				dl->AddCircleFilled(c, r, Col(markerCol), 20);
				const ImVec2 ms = ImGui::CalcTextSize(marker);
				dl->AddText(ImVec2(c.x - ms.x * 0.5f, c.y - ms.y * 0.5f), Col(ImVec4(1.0f, 0.97f, 0.9f, 1.0f)), marker);
			}

			// Texte replié + étiquette à droite.
			const ImVec4 ink = (!enabled || dim) ? kInkSoft : kInk;
			dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p0.x + textX, p0.y + 7.0f), Col(ink),
				text.c_str(), nullptr, wrapW > 40.0f ? wrapW : 40.0f);
			if (tagW > 0.0f)
			{
				const ImVec2 ts = ImGui::CalcTextSize(tag);
				dl->AddText(ImVec2(p1.x - pad - ts.x, midY - ts.y * 0.5f), Col(kInkSoft), tag);
			}
			ImGui::Dummy(ImVec2(0.0f, 2.0f));
			return pressed;
		}

		/// Bouton d'action de la page de détail (Accepter, Rendre, Plus tard).
		bool ActionButton(const char* label, const ImVec4& bg, const ImVec4& ink)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, bg);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(bg.x * 1.1f, bg.y * 1.1f, bg.z * 1.1f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(bg.x * 0.9f, bg.y * 0.9f, bg.z * 0.9f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Text, ink);
			const bool clicked = ImGui::Button(label, ImVec2(0.0f, ImGui::GetFrameHeight() * 1.3f));
			ImGui::PopStyleColor(4);
			return clicked;
		}

		/// Touche 1..9 (rangée du haut ou pavé numérique) pressée pour l'index \p i (0-based).
		bool KeyForIndex(int i)
		{
			if (i < 0 || i >= kMaxKeyed) return false;
			return ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_1 + i), false)
				|| ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_Keypad1 + i), false);
		}
	}

	/// Dessine la fenêtre de dialogue PNJ (FIX.22 : maquette « parchemin et cadre or »
	/// validée le 11/12/2026).
	/// - Page Conversation : texte du PNJ (zone défilante, barre verticale dès que le
	///   texte dépasse), puis UNE liste numérotée : quêtes d'abord (« ! » nouvelle,
	///   « ? » à rendre, « × » grisée avec la raison), puis les réponses du dialogue
	///   (question déjà posée = grisée). Touches 1 à 9 sur toute la liste.
	/// - Page de détail : récit, objectifs, récompenses, puis Accepter / Rendre (1) ou
	///   Plus tard (2). Échap revient à la conversation (\ref HandleEscape).
	/// - Après Accepter / Rendre : retour à la conversation avec un bandeau de
	///   confirmation ; la liste se met à jour quand le shard renvoie celle du PNJ.
	void DialogueImGuiRenderer::Render(engine::client::DialoguePresenter& presenter,
	                                   float viewportWidth, float viewportHeight)
	{
		using namespace engine::client;

		if (!presenter.IsActive() || presenter.CurrentNode() == nullptr)
		{
			m_wasActive = false;
			return;
		}
		// Nouvelle conversation (ouverture, ou autre PNJ) : état de fenêtre remis à zéro.
		if (!m_wasActive || m_sessionNpc != presenter.Npc().label)
		{
			ResetSession();
			m_sessionNpc = presenter.Npc().label;
		}
		m_wasActive = true;

		const DialogueNode& node = *presenter.CurrentNode();

		// --- Taille : proportionnelle à la hauteur d'écran, centrée, hauteur ajustée au contenu ---
		const float winW = std::clamp(viewportHeight * 0.62f, 560.0f, 780.0f);
		const float maxTextH = std::max(120.0f, viewportHeight * 0.30f);
		ImGui::SetNextWindowPos(ImVec2(viewportWidth * 0.5f, viewportHeight * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSizeConstraints(ImVec2(winW, 0.0f), ImVec2(winW, viewportHeight * 0.88f));

		ImGui::PushStyleColor(ImGuiCol_WindowBg, kParchment);
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		ImGui::PushStyleColor(ImGuiCol_Border, kGold);
		ImGui::PushStyleColor(ImGuiCol_Separator, kGold);
		ImGui::PushStyleColor(ImGuiCol_Text, kInk);
		ImGui::PushStyleColor(ImGuiCol_TextDisabled, kInkSoft);
		ImGui::PushStyleColor(ImGuiCol_Button, kRow);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kRowHover);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, kRowHover);
		ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.0f, 0.0f, 0.0f, 0.06f));
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(kGold.x, kGold.y, kGold.z, 0.65f));
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, kGold);
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, kGold);
		constexpr int kColors = 13;
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f, 18.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 12.0f);
		constexpr int kVars = 6;

		const ImGuiWindowFlags winFlags =
			  ImGuiWindowFlags_NoTitleBar
			| ImGuiWindowFlags_NoCollapse
			| ImGuiWindowFlags_NoResize
			| ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_AlwaysAutoResize;

		bool requestClose = false;
		if (ImGui::Begin("##dialogue_pnj", nullptr, winFlags))
		{
			ImGui::SetWindowFontScale(1.1f);
			const float contentW = winW - 2.0f * 22.0f;

			// --- En-tête : nom (grand), rôle (atténué), bouton fermer ---
			const float closeW = ImGui::GetFrameHeight();
			ImGui::BeginGroup();
			ImGui::SetWindowFontScale(1.4f);
			ImGui::TextUnformatted(presenter.Npc().label.c_str());
			ImGui::SetWindowFontScale(1.1f);
			if (!presenter.Npc().role.empty())
				ImGui::TextDisabled("%s", presenter.Npc().role.c_str());
			ImGui::EndGroup();
			ImGui::SameLine(contentW + 22.0f - closeW);
			if (ImGui::Button("X##dlg_close", ImVec2(closeW, closeW)))
				requestClose = true;
			ImGui::Separator();

			// --- Bandeau de confirmation (quête acceptée / rendue) ---
			// Playtest HUD-23 (25/12/2026, bandeau affiché à nouveau plusieurs minutes après) : il
			// s'efface seul au bout de kBannerSeconds, même si le joueur ferme la fenêtre sans choix.
			if (!m_bannerText.empty() && ImGui::GetTime() - m_bannerSince > kBannerSeconds)
				m_bannerText.clear();
			if (!m_bannerText.empty())
			{
				ImDrawList* dl = ImGui::GetWindowDrawList();
				const ImVec2 bs = ImGui::CalcTextSize(m_bannerText.c_str(), nullptr, false, contentW - 20.0f);
				const ImVec2 b0 = ImGui::GetCursorScreenPos();
				const ImVec2 b1(b0.x + contentW, b0.y + bs.y + 14.0f);
				dl->AddRectFilled(b0, b1, Col(kBannerBg), 5.0f);
				dl->AddRect(b0, b1, Col(kQuestTurnIn), 5.0f);
				dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(b0.x + 10.0f, b0.y + 7.0f), Col(kBannerInk),
					m_bannerText.c_str(), nullptr, contentW - 20.0f);
				ImGui::Dummy(ImVec2(contentW, bs.y + 14.0f));
			}

			const engine::client::UIQuestGiverList* giverList =
				(m_uiModelBinding != nullptr && m_textCatalog != nullptr && m_giverAction)
				? &m_uiModelBinding->GetModel().giverList : nullptr;

			// Une page de détail dont la quête a quitté la liste (acceptée ailleurs, rendue) se referme.
			if (m_page != Page::Conversation)
			{
				bool stillListed = false;
				if (giverList != nullptr)
					for (const UIQuestGiverEntry& e : giverList->entries)
						stillListed = stillListed || e.questId == m_pageQuestId;
				if (!stillListed)
					m_page = Page::Conversation;
			}

			if (m_page == Page::Conversation)
			{
				// --- Texte du PNJ : zone défilante, barre verticale si le texte dépasse ---
				const float wrapW = contentW - 16.0f; // place de la barre de défilement
				float textH = 0.0f;
				for (const DialogueLine& line : node.lines)
					textH += ImGui::CalcTextSize(line.text.c_str(), nullptr, false, wrapW).y + ImGui::GetStyle().ItemSpacing.y * 2.0f;
				const float childH = std::min(std::max(textH + 8.0f, ImGui::GetFontSize() * 2.0f), maxTextH);
				ImGui::BeginChild("##dlg_text", ImVec2(contentW, childH), false);
				{
					ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW);
					for (const DialogueLine& line : node.lines)
					{
						if (line.isCue)
							ImGui::TextDisabled("%s", line.text.c_str());
						else
							ImGui::TextUnformatted(line.text.c_str());
						ImGui::Spacing();
					}
					ImGui::PopTextWrapPos();
					// Métriques auto-défilement → presenter (texte long qui s'affiche).
					const float contentH = ImGui::GetScrollMaxY() + ImGui::GetWindowHeight();
					presenter.SetViewMetrics(contentH, ImGui::GetWindowHeight());
					if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0.0f)
						presenter.OnUserScroll(ImGui::GetScrollY());
					if (presenter.AutoScrollEnabled())
						ImGui::SetScrollY(presenter.ScrollOffset());
				}
				ImGui::EndChild();

				int keyIndex = 0; // numérotation commune aux quêtes et aux réponses
				bool acted = false;

				// --- Quêtes du PNJ (liste du shard, instantané du dernier Talk) ---
				if (giverList != nullptr && !giverList->entries.empty())
				{
					ImGui::Spacing();
					SectionLabel("QUÊTES");
					for (const UIQuestGiverEntry& entry : giverList->entries)
					{
						const bool isTurnIn = (entry.role == 1u);
						const bool locked = !isTurnIn && entry.eligibility != 0u;
						const std::string title = m_textCatalog->Title(entry.questId);
						const std::string key = locked || keyIndex >= kMaxKeyed ? std::string() : std::to_string(keyIndex + 1);
						const char* tag = locked ? engine::client::QuestEligibilityReason(entry.eligibility)
							: (isTurnIn ? "à rendre" : "nouvelle quête");
						const std::string rowId = "q_" + entry.questId + "_" + std::to_string(entry.role);
						const bool clicked = ChoiceRow(rowId.c_str(), key, locked ? "x" : (isTurnIn ? "?" : "!"),
							locked ? kQuestLocked : (isTurnIn ? kQuestTurnIn : kQuestNew), title, tag, !locked, false, contentW);
						const bool keyed = !locked && KeyForIndex(keyIndex);
						if (!locked) ++keyIndex;
						if (!acted && (clicked || keyed))
						{
							m_page = isTurnIn ? Page::QuestTurnIn : Page::QuestOffer;
							m_pageQuestId = entry.questId;
							m_bannerText.clear();
							acted = true;
						}
					}
				}

				// --- Réponses du dialogue ---
				ImGui::Spacing();
				SectionLabel("RÉPONSES");
				const std::string nodeId = node.id;
				for (size_t i = 0; i < node.choices.size(); ++i)
				{
					const DialogueChoice& choice = node.choices[i];
					const std::string askKey = nodeId + "#" + std::to_string(i);
					// « Revenir » (retour au nœud d'où l'on vient) n'est jamais grisé.
					const bool isBack = choice.action == DialogueAction::Continue && !m_prevNodeId.empty()
						&& choice.nextNodeId == m_prevNodeId;
					const bool asked = !isBack && m_askedChoices.count(askKey) != 0u;
					const bool isEnd = choice.action == DialogueAction::End;
					const char* tag = isEnd ? "Échap" : (asked ? "déjà demandé" : "");
					std::string text = choice.icon.empty() ? choice.text : (choice.icon + " " + choice.text);
					const std::string key = keyIndex < kMaxKeyed ? std::to_string(keyIndex + 1) : std::string();
					const std::string rowId = "c_" + std::to_string(i);
					const bool clicked = ChoiceRow(rowId.c_str(), key, nullptr, kInk, text, tag, true, asked, contentW);
					const bool keyed = KeyForIndex(keyIndex);
					++keyIndex;
					if (!acted && (clicked || keyed))
					{
						if (choice.action == DialogueAction::Continue && !isBack)
							m_askedChoices.insert(askKey);
						m_prevNodeId = nodeId;
						m_bannerText.clear();
						acted = true;
						// SelectChoice peut fermer le dialogue ou changer de nœud : on sort.
						presenter.SelectChoice(i);
						break;
					}
				}
			}
			else
			{
				// --- Page de détail d'une quête ---
				const bool turnIn = (m_page == Page::QuestTurnIn);
				const std::string& qid = m_pageQuestId;
				ImGui::Spacing();
				{
					ImDrawList* dl = ImGui::GetWindowDrawList();
					const float r = ImGui::GetFontSize() * 0.6f;
					const ImVec2 p = ImGui::GetCursorScreenPos();
					dl->AddCircleFilled(ImVec2(p.x + r, p.y + r + 2.0f), r, Col(turnIn ? kQuestTurnIn : kQuestNew), 20);
					const char* m = turnIn ? "?" : "!";
					const ImVec2 ms = ImGui::CalcTextSize(m);
					dl->AddText(ImVec2(p.x + r - ms.x * 0.5f, p.y + r + 2.0f - ms.y * 0.5f), Col(ImVec4(1.0f, 0.97f, 0.9f, 1.0f)), m);
					ImGui::Dummy(ImVec2(2.0f * r + 6.0f, 2.0f * r));
					ImGui::SameLine();
					ImGui::SetWindowFontScale(1.25f);
					ImGui::TextUnformatted(m_textCatalog->Title(qid).c_str());
					ImGui::SetWindowFontScale(1.1f);
				}

				const std::string story = turnIn ? m_textCatalog->Completion(qid) : m_textCatalog->Description(qid);
				if (!story.empty())
				{
					const float wrapW = contentW - 16.0f;
					const float h = std::min(ImGui::CalcTextSize(story.c_str(), nullptr, false, wrapW).y + 8.0f, maxTextH);
					ImGui::BeginChild("##dlg_story", ImVec2(contentW, h), false);
					ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW);
					ImGui::TextUnformatted(story.c_str());
					ImGui::PopTextWrapPos();
					ImGui::EndChild();
				}

				// Objectifs (quête proposée) : étapes connues du journal (bootstrap des quêtes).
				if (!turnIn)
				{
					const UIQuestEntry* quest = nullptr;
					for (const UIQuestEntry& q : m_uiModelBinding->GetModel().quests)
						if (q.questId == qid) { quest = &q; break; }
					if (quest != nullptr && !quest->steps.empty())
					{
						ImGui::Spacing();
						SectionLabel("OBJECTIFS");
						ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + contentW);
						for (size_t s = 0; s < quest->steps.size(); ++s)
						{
							const std::string label = m_textCatalog->StepLabel(qid, s,
								quest->steps[s].currentCount, quest->steps[s].requiredCount);
							ImGui::Text("- %s", label.c_str());
						}
						ImGui::PopTextWrapPos();
					}
				}

				// Récompenses (quest_definitions.json, affichage seul : le shard les verse).
				const QuestRewardSummary reward = m_textCatalog->Reward(qid);
				if (reward.known && (reward.experience > 0u || reward.gold > 0u || reward.itemCount > 0u))
				{
					ImGui::Spacing();
					SectionLabel("RÉCOMPENSES");
					std::string line;
					if (reward.experience > 0u) line += std::to_string(reward.experience) + " XP";
					if (reward.gold > 0u) line += (line.empty() ? "" : "   ·   ") + engine::client::FormatCoinsText(reward.gold);
					if (reward.itemCount > 0u)
						line += (line.empty() ? "" : "   ·   ") + std::to_string(reward.itemCount)
							+ (reward.itemCount > 1u ? " objets" : " objet");
					ImGui::TextUnformatted(line.c_str());
				}

				ImGui::Spacing();
				ImGui::Spacing();
				const bool confirm = ActionButton(turnIn ? "  1   Rendre la quête  " : "  1   Accepter  ",
					turnIn ? kQuestTurnIn : kQuestNew, ImVec4(1.0f, 0.97f, 0.9f, 1.0f)) || KeyForIndex(0);
				ImGui::SameLine();
				const bool later = ActionButton("  2   Plus tard  ", kRow, kInk) || KeyForIndex(1);
				if (confirm)
				{
					const std::string title = m_textCatalog->Title(qid);
					if (turnIn)
					{
						m_bannerText = "Quête rendue : " + title;
						if (reward.known && reward.experience > 0u)
							m_bannerText += "  ·  +" + std::to_string(reward.experience) + " XP";
						if (reward.known && reward.gold > 0u)
							m_bannerText += "  ·  +" + engine::client::FormatCoinsText(reward.gold);
					}
					else
					{
						m_bannerText = "Quête acceptée : " + title + ". Elle est inscrite au journal.";
					}
					m_bannerSince = ImGui::GetTime();
					m_page = Page::Conversation;
					m_giverAction(qid, turnIn ? 1u : 0u);
				}
				else if (later)
				{
					m_page = Page::Conversation;
				}
			}

			// --- Pied : rappel des touches ---
			ImGui::Spacing();
			ImGui::Separator();
			ImGui::TextDisabled("Touches 1 à 9 : choisir");
			const char* esc = (m_page == Page::Conversation) ? "Échap : au revoir" : "Échap : retour";
			ImGui::SameLine(contentW + 22.0f - ImGui::CalcTextSize(esc).x);
			ImGui::TextDisabled("%s", esc);
		}
		ImGui::End();

		ImGui::PopStyleVar(kVars);
		ImGui::PopStyleColor(kColors);

		if (requestClose)
			presenter.Close(DialogueCloseReason::UserClose);
	}

} // namespace engine::render

#else // !_WIN32

namespace engine::render
{
	/// Stub non-Windows : le renderer ImGui n'existe pas hors Windows.
	void DialogueImGuiRenderer::Render(engine::client::DialoguePresenter&, float, float) {}
}

#endif // _WIN32

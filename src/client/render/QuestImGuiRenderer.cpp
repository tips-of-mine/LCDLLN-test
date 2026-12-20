#include "src/client/render/QuestImGuiRenderer.h"

#include "src/client/quest/QuestUi.h"
#include "src/client/quest/QuestTextCatalog.h"
#include "src/client/ui_common/UIModel.h"
#include "src/client/ui_common/CurrencyFormat.h"
#include "src/shared/core/Config.h"
#include "src/client/render/LnTheme.h"

#include <algorithm>
#include <chrono>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/ImGuiWindowFocus.h"
#	include "src/client/render/LnThemeImGui.h"

namespace engine::render
{
	namespace
	{
		using LnTheme::ToImVec4;

		/// Statuts quête (miroir de `engine::client::QuestStatus` / `quests::QuestStatus`,
		/// wire uint8) — dupliqués ici en constantes locales pour ne pas tirer une
		/// dépendance supplémentaire depuis un simple renderer d'affichage.
		constexpr uint8_t kQuestStatusOffered = 1;
		constexpr uint8_t kQuestStatusActive = 2;
		constexpr uint8_t kQuestStatusReadyToTurnIn = 3;

		/// SP3 Task 3 — miroir de `engine::server::QuestStepType` (QuestRuntime.h),
		/// duplique ici pour la meme raison que les constantes de statut
		/// ci-dessus (pas de dependance shardd depuis un renderer client).
		constexpr uint8_t kQuestStepTypeKill = 1;
		constexpr uint8_t kQuestStepTypeCollect = 2;
		constexpr uint8_t kQuestStepTypeTalk = 3;
		constexpr uint8_t kQuestStepTypeEnter = 4;

		// --- FIX.23 (12/12/2026) : habillage « parchemin et cadre or » (maquette validée) ---

		/// Pastille ronde colorée portant une lettre (« ! », « ? »), centrée en \p c.
		void DrawQuestBadge(ImDrawList* dl, const ImVec2& c, float r, const LnTheme::Rgba& fill, const char* letter)
		{
			dl->AddCircleFilled(c, r, LnTheme::ToU32(fill), 20);
			const ImVec2 ls = ImGui::CalcTextSize(letter);
			dl->AddText(ImVec2(c.x - ls.x * 0.5f, c.y - ls.y * 0.5f), LnTheme::ToU32(LnTheme::Parchment::kMarkInk), letter);
		}

		/// Libellé de section atténué (« OBJECTIFS », « RÉCOMPENSES »).
		void ParchmentSection(const char* text)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(LnTheme::Parchment::kInkSoft));
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
		}

		/// Ligne cliquable du journal : pastille, titre replié, étiquette à droite.
		/// \return true si la ligne est cliquée.
		bool JournalRow(const char* id, bool selected, bool ready, const std::string& title, const char* tag, float width)
		{
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const float pad = 8.0f;
			const float badgeR = ImGui::GetFontSize() * 0.5f;
			const float tagW = ImGui::CalcTextSize(tag).x + pad;
			const float textX = pad + 2.0f * badgeR + 8.0f;
			const float wrapW = std::max(40.0f, width - textX - tagW - pad);
			const float h = ImGui::CalcTextSize(title.c_str(), nullptr, false, wrapW).y + 12.0f;
			const ImVec2 p0 = ImGui::GetCursorScreenPos();
			ImGui::PushID(id);
			const bool pressed = ImGui::InvisibleButton("##row", ImVec2(width, h));
			const bool hovered = ImGui::IsItemHovered();
			ImGui::PopID();
			const ImVec2 p1(p0.x + width, p0.y + h);
			using namespace LnTheme::Parchment;
			dl->AddRectFilled(p0, p1, LnTheme::ToU32(selected ? kRowActive : (hovered ? kRowHover : kRow)), 5.0f);
			dl->AddRect(p0, p1, LnTheme::ToU32(selected || hovered ? kGold : LnTheme::Rgba{ kGold.r, kGold.g, kGold.b, 0.5f }), 5.0f);
			const float midY = p0.y + h * 0.5f;
			DrawQuestBadge(dl, ImVec2(p0.x + pad + badgeR, midY), badgeR, ready ? kQuestDone : kQuestNew, ready ? "?" : "!");
			dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p0.x + textX, p0.y + 6.0f),
				LnTheme::ToU32(ready ? kQuestDone : kInk), title.c_str(), nullptr, wrapW);
			const ImVec2 ts = ImGui::CalcTextSize(tag);
			dl->AddText(ImVec2(p1.x - pad - ts.x, midY - ts.y * 0.5f), LnTheme::ToU32(ready ? kQuestDone : kInkSoft), tag);
			ImGui::Dummy(ImVec2(0.0f, 1.0f));
			return pressed;
		}

		/// Case d'objectif (cochée si atteint) suivie du libellé replié.
		void ObjectiveLine(const std::string& label, bool done, float width)
		{
			using namespace LnTheme::Parchment;
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const float box = ImGui::GetFontSize() * 0.85f;
			const ImVec2 p0 = ImGui::GetCursorScreenPos();
			const ImVec2 b0(p0.x, p0.y + 2.0f), b1(b0.x + box, b0.y + box);
			dl->AddRectFilled(b0, b1, LnTheme::ToU32(done ? kQuestDone : kRow), 2.0f);
			dl->AddRect(b0, b1, LnTheme::ToU32(done ? kQuestDone : kGold), 2.0f);
			if (done)
			{
				// Coche dessinée (pas de glyphe : la police du jeu n'a pas toujours ✓).
				dl->AddLine(ImVec2(b0.x + box * 0.2f, b0.y + box * 0.55f), ImVec2(b0.x + box * 0.42f, b0.y + box * 0.78f),
					LnTheme::ToU32(kMarkInk), 2.0f);
				dl->AddLine(ImVec2(b0.x + box * 0.42f, b0.y + box * 0.78f), ImVec2(b0.x + box * 0.82f, b0.y + box * 0.25f),
					LnTheme::ToU32(kMarkInk), 2.0f);
			}
			ImGui::Dummy(ImVec2(box + 6.0f, box));
			ImGui::SameLine();
			ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(done ? kQuestDone : kInk));
			ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::max(40.0f, width - box - 6.0f));
			ImGui::TextUnformatted(label.c_str());
			ImGui::PopTextWrapPos();
			ImGui::PopStyleColor();
		}

		/// Couleurs de fenêtre parchemin (13 couleurs, 5 variables) ; à dépiler par
		/// PopParchmentWindowStyle. \p bgAlpha : opacité du fond.
		void PushParchmentWindowStyle(float bgAlpha)
		{
			using namespace LnTheme::Parchment;
			ImGui::PushStyleColor(ImGuiCol_WindowBg, LnTheme::ToImVec4(LnTheme::Rgba{ kBg.r, kBg.g, kBg.b, bgAlpha }));
			ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
			ImGui::PushStyleColor(ImGuiCol_Border, LnTheme::ToImVec4(kGold));
			ImGui::PushStyleColor(ImGuiCol_Separator, LnTheme::ToImVec4(kGold));
			ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(kInk));
			ImGui::PushStyleColor(ImGuiCol_TitleBg, LnTheme::ToImVec4(kRowActive));
			ImGui::PushStyleColor(ImGuiCol_TitleBgActive, LnTheme::ToImVec4(kRowActive));
			ImGui::PushStyleColor(ImGuiCol_TitleBgCollapsed, LnTheme::ToImVec4(kRowActive));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.0f, 0.0f, 0.0f, 0.06f));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, LnTheme::ToImVec4(LnTheme::Rgba{ kGold.r, kGold.g, kGold.b, 0.65f }));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, LnTheme::ToImVec4(kGold));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, LnTheme::ToImVec4(kGold));
			ImGui::PushStyleColor(ImGuiCol_ResizeGrip, LnTheme::ToImVec4(LnTheme::Rgba{ kGold.r, kGold.g, kGold.b, 0.5f }));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 5.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 11.0f);
		}
		void PopParchmentWindowStyle()
		{
			ImGui::PopStyleVar(5);
			ImGui::PopStyleColor(13);
		}
	}

	void QuestImGuiRenderer::BindQuestUi(engine::client::QuestUiPresenter* presenter,
		const engine::client::QuestTextCatalog* textCatalog,
		const engine::client::UIModelBinding* uiModelBinding,
		const engine::core::Config* cfg)
	{
		m_presenter = presenter;
		m_textCatalog = textCatalog;
		m_uiModelBinding = uiModelBinding;
		m_cfg = cfg;
	}

	void QuestImGuiRenderer::Render(float viewportW, float viewportH, bool inWorldShard, bool showMapCluster)
	{
		(void)viewportW;
		(void)viewportH;

		if (m_presenter == nullptr || m_textCatalog == nullptr || m_uiModelBinding == nullptr)
			return;

		// Pas de quêtes hors monde (pas de shard courant, donc pas d'état quête valide).
		if (!inWorldShard)
			return;

		m_trackerShown = false; // FIX.23 : remis à vrai par RenderTracker s'il dessine
		RenderJournal();
		// Le tracker et le radar forment le « cluster carte » masquable par le
		// joueur (avec la boussole, gérée côté Engine). Le journal et le panneau
		// donneur restent toujours visibles (interactifs).
		if (showMapCluster)
		{
			RenderTracker();
			RenderMinimap();
		}
		RenderGiverPanel();
	}

	void QuestImGuiRenderer::RenderJournal()
	{
		// FIX.23 (12/12/2026) — journal « parchemin et cadre or » (maquette validée) : liste des
		// quêtes en cours avec pastille (« ! » en cours, « ? » à rendre) et progression, puis le
		// détail de la quête choisie (type, minuteur, récit, objectifs cochés, récompenses,
		// abandon confirmé). Fenêtre repliable et déplaçable comme avant.
		const engine::client::QuestUiState& state = m_presenter->GetState();
		if (!state.layoutValid || !m_journalVisible)
			return;
		using namespace LnTheme::Parchment;

		const engine::client::QuestUiRect& bounds = state.journalPanelBounds;
		ImGui::SetNextWindowPos(ImVec2(bounds.x, bounds.y), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(std::max(bounds.width, 380.0f), std::max(bounds.height, 460.0f)), ImGuiCond_FirstUseEver);
		PushParchmentWindowStyle(0.96f);

		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoFocusOnAppearing;
		// FIX.24 — croix de fermeture (p_open) : le journal se masque ; touche F2 ou menu
		// « Panneaux » pour le rouvrir. Le repli par la flèche reste possible.
		{ static int s_lastDrawnFrame = -10; engine::client::FocusWindowOnOpen(s_lastDrawnFrame); } // HUD-09
		if (ImGui::Begin("Journal de quêtes###ln_quest_journal_v2", &m_journalVisible, flags))
		{
			const float contentW = ImGui::GetContentRegionAvail().x;

			// Quêtes affichées : Active / ReadyToTurnIn (Offered vit dans le dialogue du PNJ).
			size_t shown = 0;
			for (const engine::client::QuestJournalEntryView& entry : state.journalEntries)
				if (entry.status == kQuestStatusActive || entry.status == kQuestStatusReadyToTurnIn)
					++shown;
			ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(kInkSoft));
			ImGui::Text("%zu %s", shown, shown > 1 ? "quêtes en cours" : "quête en cours");
			ImGui::PopStyleColor();
			ImGui::Separator();

			// Liste : un quart de la hauteur au plus, défilante au-delà.
			const float listH = std::min(ImGui::GetContentRegionAvail().y * 0.38f,
				static_cast<float>(std::max<size_t>(shown, 1)) * (ImGui::GetFontSize() + 18.0f) + 4.0f);
			ImGui::BeginChild("##ln_quest_journal_list", ImVec2(0.f, listH), false);
			for (const engine::client::QuestJournalEntryView& entry : state.journalEntries)
			{
				if (entry.status != kQuestStatusActive && entry.status != kQuestStatusReadyToTurnIn)
					continue;
				const bool ready = (entry.status == kQuestStatusReadyToTurnIn);
				char tag[32];
				if (ready)
					std::snprintf(tag, sizeof(tag), "à rendre");
				else
				{
					// Playtest QST-07 (18/12/2026) : « 0/1 » dans la liste, « 0/6 » dans le détail.
					// Quête à une seule étape : la liste montre le même compteur que l'objectif.
					const engine::client::UIQuestEntry* modelQuest = nullptr;
					if (m_uiModelBinding != nullptr)
						for (const engine::client::UIQuestEntry& q : m_uiModelBinding->GetModel().quests)
							if (q.questId == entry.questId) { modelQuest = &q; break; }
					if (modelQuest != nullptr && modelQuest->steps.size() == 1u && modelQuest->steps[0].requiredCount > 1u)
						std::snprintf(tag, sizeof(tag), "%u/%u",
							std::min(modelQuest->steps[0].currentCount, modelQuest->steps[0].requiredCount),
							modelQuest->steps[0].requiredCount);
					else
						std::snprintf(tag, sizeof(tag), "%u/%u", entry.completedSteps, entry.totalSteps);
				}
				const std::string rowId = "jq_" + entry.questId;
				if (JournalRow(rowId.c_str(), entry.selected, ready, m_textCatalog->Title(entry.questId), tag,
					ImGui::GetContentRegionAvail().x))
				{
					m_presenter->SelectQuest(entry.questId);
					m_abandonConfirmQuestId.clear();
				}
			}
			ImGui::EndChild();
			ImGui::Separator();

			// Détail, défilant si le texte est long.
			ImGui::BeginChild("##ln_quest_journal_detail", ImVec2(0.f, 0.f), false);
			const float detailW = ImGui::GetContentRegionAvail().x - 14.0f;
			if (!state.selectedQuestId.empty() && shown > 0)
			{
				const std::string& qid = state.selectedQuestId;
				ImGui::SetWindowFontScale(1.2f);
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + detailW);
				ImGui::TextUnformatted(m_textCatalog->Title(qid).c_str());
				ImGui::PopTextWrapPos();
				ImGui::SetWindowFontScale(1.0f);

				const engine::client::UIModel& model = m_uiModelBinding->GetModel();
				const engine::client::UIQuestEntry* quest = nullptr;
				for (const engine::client::UIQuestEntry& q : model.quests)
					if (q.questId == qid) { quest = &q; break; }

				// Lot 3 (08/12/2026) — type de la quête et temps restant (quête à délai).
				if (quest != nullptr)
				{
					const char* kindLabel = engine::client::QuestKindLabel(quest->kind);
					if (kindLabel[0] != '\0')
					{
						ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(kInkSoft));
						ImGui::TextUnformatted(kindLabel);
						ImGui::PopStyleColor();
					}
					if (quest->remainingSeconds != 0u && quest->status == 2u)
					{
						const uint64_t nowMs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
							std::chrono::steady_clock::now().time_since_epoch()).count());
						const uint32_t left = engine::client::QuestSecondsLeft(quest->remainingSeconds, quest->remainingStampMs, nowMs);
						// Sous 30 s, le décompte passe en couleur d'alerte.
						ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(left <= 30u ? kDanger : kQuestNew));
						ImGui::Text("Temps restant : %s", engine::client::FormatQuestCountdown(left).c_str());
						ImGui::PopStyleColor();
					}
				}

				const std::string description = m_textCatalog->Description(qid);
				if (!description.empty())
				{
					ImGui::Spacing();
					ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + detailW);
					ImGui::TextUnformatted(description.c_str());
					ImGui::PopTextWrapPos();
				}

				ImGui::Spacing();
				ParchmentSection("OBJECTIFS");
				for (size_t i = 0; i < state.selectedQuestSteps.size(); ++i)
				{
					const engine::client::QuestStepView& step = state.selectedQuestSteps[i];
					// StepLabel inclut DÉJÀ le compteur (« … {current}/{required} »).
					ObjectiveLine(m_textCatalog->StepLabel(qid, i, step.currentCount, step.requiredCount), step.completed, detailW);
				}
				if (state.selectedQuestStatus == kQuestStatusReadyToTurnIn)
				{
					ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(kQuestDone));
					ImGui::TextUnformatted("Quête terminée : à rendre.");
					ImGui::PopStyleColor();
				}

				// Récompenses (modèle ; à défaut, quest_definitions.json via le catalogue).
				uint32_t xp = quest ? quest->rewardExperience : 0u;
				uint32_t gold = quest ? quest->rewardGold : 0u;
				if (xp == 0u && gold == 0u)
				{
					const engine::client::QuestRewardSummary r = m_textCatalog->Reward(qid);
					if (r.known) { xp = r.experience; gold = r.gold; }
				}
				if (xp > 0u || gold > 0u || (quest && !quest->rewardItems.empty()))
				{
					ImGui::Spacing();
					ParchmentSection("RÉCOMPENSES");
					std::string line;
					if (xp > 0u) line += std::to_string(xp) + " XP";
					if (gold > 0u) line += (line.empty() ? "" : "   ·   ") + engine::client::FormatCoinsText(gold);
					if (quest)
						for (const auto& item : quest->rewardItems)
							line += (line.empty() ? "" : "   ·   ") + std::string("Objet #") + std::to_string(item.itemId)
								+ " x" + std::to_string(item.quantity);
					ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + detailW);
					ImGui::TextUnformatted(line.c_str());
					ImGui::PopTextWrapPos();
				}

				// Lot 3 — abandon en deux temps : bouton discret, puis confirmation explicite.
				if (engine::client::IsQuestAbandonable(state.selectedQuestStatus) && m_giverAction)
				{
					ImGui::Spacing();
					ImGui::Spacing();
					const bool confirming = (m_abandonConfirmQuestId == qid);
					ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(confirming ? kMarkInk : kDanger));
					ImGui::PushStyleColor(ImGuiCol_Button, confirming ? LnTheme::ToImVec4(kDanger) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
					ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LnTheme::ToImVec4(LnTheme::Rgba{ kDanger.r, kDanger.g, kDanger.b, confirming ? 0.85f : 0.15f }));
					ImGui::PushStyleColor(ImGuiCol_ButtonActive, LnTheme::ToImVec4(kDanger));
					ImGui::PushStyleColor(ImGuiCol_Border, LnTheme::ToImVec4(kDanger));
					ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
					ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
					const std::string abandonId = std::string(confirming ? "Confirmer : la progression sera perdue" : "Abandonner la quête")
						+ "##abandon_" + qid;
					const bool clicked = ImGui::Button(abandonId.c_str());
					ImGui::PopStyleVar(2);
					ImGui::PopStyleColor(5);
					if (clicked)
					{
						if (confirming)
						{
							m_giverAction(qid, engine::client::kQuestActionAbandon);
							m_abandonConfirmQuestId.clear();
						}
						else
						{
							m_abandonConfirmQuestId = qid;
						}
					}
					if (confirming)
					{
						ImGui::SameLine();
						ImGui::PushStyleColor(ImGuiCol_Button, LnTheme::ToImVec4(kRow));
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LnTheme::ToImVec4(kRowHover));
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, LnTheme::ToImVec4(kRowActive));
						const std::string cancelId = "Annuler##abandon_cancel_" + qid;
						if (ImGui::Button(cancelId.c_str()))
							m_abandonConfirmQuestId.clear();
						ImGui::PopStyleColor(3);
					}
				}
				else
				{
					m_abandonConfirmQuestId.clear();
				}
			}
			else
			{
				ImGui::SetWindowFontScale(1.2f);
				ImGui::TextUnformatted("Aucune quête en cours");
				ImGui::SetWindowFontScale(1.0f);
				ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(kInkSoft));
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + detailW);
				ImGui::TextUnformatted(shown > 0 ? "Choisissez une quête dans la liste."
					: "Parlez aux personnages surmontés d'une rune pour recevoir une quête.");
				ImGui::PopTextWrapPos();
				ImGui::PopStyleColor();
			}
			ImGui::EndChild();
			(void)contentW;
		}
		ImGui::End();
		PopParchmentWindowStyle();
	}

	void QuestImGuiRenderer::RenderTracker()
	{
		// FIX.23 (12/12/2026) — suivi « parchemin » : jusqu'à 3 quêtes en cours ou à rendre, la
		// quête choisie dans le journal en premier ; objectif atteint en vert, quête terminée
		// « À rendre ». Non cliquable (ne gêne pas le jeu). Hauteur = contenu, exposée par
		// TrackerHeight() pour placer le décompte d'instance dessous.
		const engine::client::QuestUiState& state = m_presenter->GetState();
		if (!state.layoutValid)
			return;
		using namespace LnTheme::Parchment;

		const engine::client::UIModel& model = m_uiModelBinding->GetModel();
		std::vector<const engine::client::UIQuestEntry*> tracked;
		for (const engine::client::UIQuestEntry& q : model.quests)
			if ((q.status == 2u || q.status == 3u) && q.questId == state.selectedQuestId)
				tracked.push_back(&q);
		for (const engine::client::UIQuestEntry& q : model.quests)
		{
			if (tracked.size() >= 3u) break;
			if ((q.status == 2u || q.status == 3u) && q.questId != state.selectedQuestId)
				tracked.push_back(&q);
		}
		if (tracked.empty())
			return;

		// Position : empilé SOUS le radar minimap, coin haut-droit, aligné à droite
		// (rectangle réel du radar via ComputeRadarScreenRect : zéro dérive ; retour joueur
		// 2026-07-08). Radar désactivé : sous le dégagement HUD haut (marge + météo).
		const ImGuiIO& io = ImGui::GetIO();
		const float trackerMargin = 16.0f;
		const float weatherHudHeightPx = 70.0f;
		const engine::client::RadarScreenRect radarRect =
			engine::client::ComputeRadarScreenRect(*m_cfg, io.DisplaySize.x, io.DisplaySize.y);
		const float radarBottom = radarRect.enabled
			? (radarRect.y0 + radarRect.size)
			: (trackerMargin + weatherHudHeightPx);
		const float trackerW = state.trackerBounds.width;
		ImGui::SetNextWindowPos(
			ImVec2(io.DisplaySize.x - trackerMargin - trackerW, radarBottom + 12.0f), ImGuiCond_Always);
		ImGui::SetNextWindowSizeConstraints(ImVec2(trackerW, 0.0f), ImVec2(trackerW, io.DisplaySize.y * 0.5f));
		PushParchmentWindowStyle(0.90f);

		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration
			| ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_NoFocusOnAppearing
			| ImGuiWindowFlags_NoBringToFrontOnFocus
			| ImGuiWindowFlags_NoNav
			| ImGuiWindowFlags_NoInputs
			| ImGuiWindowFlags_AlwaysAutoResize;

		if (ImGui::Begin("##ln_quest_tracker", nullptr, flags))
		{
			ParchmentSection("SUIVI DES QUÊTES");
			const float w = trackerW - 28.0f;
			ImDrawList* dl = ImGui::GetWindowDrawList();
			for (const engine::client::UIQuestEntry* q : tracked)
			{
				const bool ready = (q->status == 3u);
				ImGui::Spacing();
				const float badgeR = ImGui::GetFontSize() * 0.45f;
				const ImVec2 p = ImGui::GetCursorScreenPos();
				DrawQuestBadge(dl, ImVec2(p.x + badgeR, p.y + ImGui::GetFontSize() * 0.5f), badgeR,
					ready ? kQuestDone : kQuestNew, ready ? "?" : "!");
				ImGui::Dummy(ImVec2(2.0f * badgeR + 4.0f, ImGui::GetFontSize()));
				ImGui::SameLine();
				ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(ready ? kQuestDone : kInk));
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - 2.0f * badgeR - 4.0f);
				ImGui::TextUnformatted(m_textCatalog->Title(q->questId).c_str());
				ImGui::PopTextWrapPos();
				ImGui::PopStyleColor();

				ImGui::Indent(2.0f * badgeR + 4.0f);
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - 2.0f * badgeR - 4.0f);
				if (ready)
				{
					ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(kQuestDone));
					ImGui::TextUnformatted("À rendre");
					ImGui::PopStyleColor();
				}
				else
				{
					for (size_t i = 0; i < q->steps.size(); ++i)
					{
						const engine::client::UIQuestStep& step = q->steps[i];
						const bool done = step.requiredCount > 0 && step.currentCount >= step.requiredCount;
						// Même libellé que le journal (quest_texts, compteur inclus).
						const std::string label = m_textCatalog->StepLabel(q->questId, i, step.currentCount, step.requiredCount);
						ImGui::PushStyleColor(ImGuiCol_Text, LnTheme::ToImVec4(done ? kQuestDone : kInkSoft));
						ImGui::TextUnformatted(label.c_str());
						ImGui::PopStyleColor();
					}
				}
				ImGui::PopTextWrapPos();
				ImGui::Unindent(2.0f * badgeR + 4.0f);
			}
			m_trackerShown = true;
			m_trackerHeight = ImGui::GetWindowSize().y;
		}
		ImGui::End();
		PopParchmentWindowStyle();
	}

	void QuestImGuiRenderer::RenderMinimap()
	{
		// Config : desactivable (client.quest.minimap.enabled, defaut true) et
		// taille pixels du cadre carre (client.quest.minimap.size_px, defaut 200).
		// m_cfg est non-null : invariant maintenu par l'unique appelant BindQuestUi
		// (les 4 pointeurs sont liés ensemble ; Render() vérifie les 3 autres).
		const engine::client::QuestUiState& state = m_presenter->GetState();
		if (!state.layoutValid)
			return;

		// Géométrie du radar partagée avec le hit-test Engine (molette/clic de zoom)
		// via ComputeRadarScreenRect -> zéro dérive rendu/interaction. `enabled` et
		// `size_px` (config) sont résolus dans le helper. Ancrage : coin haut-droit,
		// sous le HUD météo + la boussole (cf. helper).
		const ImGuiIO& io = ImGui::GetIO();
		const engine::client::RadarScreenRect rect =
			engine::client::ComputeRadarScreenRect(*m_cfg, io.DisplaySize.x, io.DisplaySize.y);
		if (!rect.enabled)
			return;

		const float sizePx = rect.size;
		const float x0 = rect.x0;
		const float y0 = rect.y0;
		const float x1 = x0 + sizePx;
		const float y1 = y0 + sizePx;
		const ImVec2 center((x0 + x1) * 0.5f, (y0 + y1) * 0.5f);

		ImDrawList* dl = ImGui::GetForegroundDrawList();

		// Fond + bordure CIRCULAIRE + croix centrale (repere joueur). Les données
		// sont déjà radiales (WorldToRadarUv teste dist > rayon) : seul le dessin
		// devient circulaire (retour joueur 2026-07-04 : radar carré -> rond).
		const float radiusPx = sizePx * 0.5f;
		dl->AddCircleFilled(center, radiusPx, IM_COL32(10, 12, 16, 170), 48);
		dl->AddCircle(center, radiusPx, LnTheme::ToU32(LnTheme::kBorder), 48, 2.0f);
		dl->AddLine(ImVec2(center.x - 6.0f, center.y), ImVec2(center.x + 6.0f, center.y), LnTheme::ToU32(LnTheme::kMuted), 1.0f);
		dl->AddLine(ImVec2(center.x, center.y - 6.0f), ImVec2(center.x, center.y + 6.0f), LnTheme::ToU32(LnTheme::kMuted), 1.0f);

		// Playtest MMP-01 (20/12/2026, « le pictogramme représentant le joueur ne bouge pas et c'est
		// le reste qui bouge en fonction de la rotation du personnage, un peu comme la boussole ») :
		// la mini-carte tourne avec le regard, l'avant est toujours en haut. Repère des données :
		// u = +X (droite), v = +Z (bas), joueur en (0,5 ; 0,5) ; \c rotUv les place à l'écran.
		float headX = m_minimapHeadingX, headZ = m_minimapHeadingZ;
		{
			const float hl = std::sqrt(headX * headX + headZ * headZ);
			if (hl > 1e-4f) { headX /= hl; headZ /= hl; } else { headX = 0.0f; headZ = -1.0f; }
		}
		const float rightX = -headZ, rightZ = headX; // droite du regard (nord en haut : +X)
		auto rotDir = [&](float du, float dv) -> ImVec2 {
			// Composantes droite / avant du décalage, puis écran (avant = haut).
			return ImVec2(du * rightX + dv * rightZ, -(du * headX + dv * headZ));
		};
		auto rotUv = [&](float u, float v) -> ImVec2 {
			const ImVec2 r = rotDir(u - 0.5f, v - 0.5f);
			return ImVec2(center.x + r.x * sizePx, center.y + r.y * sizePx);
		};
		// Repère du nord sur le bord (« N »), qui tourne avec la carte.
		{
			const ImVec2 n = rotDir(0.0f, -1.0f);
			const ImVec2 np(center.x + n.x * (radiusPx - 9.0f), center.y + n.y * (radiusPx - 9.0f));
			const ImVec2 nts = ImGui::CalcTextSize("N");
			dl->AddCircleFilled(np, 8.0f, IM_COL32(15, 12, 8, 200), 16);
			dl->AddText(ImVec2(np.x - nts.x * 0.5f, np.y - nts.y * 0.5f), IM_COL32(235, 90, 70, 245), "N");
		}

		// Playtest du 17/12/2026 (soir) — entités vivantes proches, sous les marqueurs de quête :
		// autres joueurs en bleu, créatures et PNJ en beige (petits points).
		for (const engine::client::MinimapEntityDot& dot : state.entityDots)
		{
			const ImVec2 p = rotUv(dot.u, dot.v);
			const ImU32 fill = dot.kind == 1u ? IM_COL32(110, 170, 255, 235) : IM_COL32(225, 205, 160, 210);
			dl->AddCircleFilled(p, dot.kind == 1u ? 3.2f : 2.4f, fill, 10);
		}

		// FIX.23 (12/12/2026) — marqueurs et guidage de la quête suivie (maquette validée) :
		//  - dans le disque : icône par type (« ? » vert à rendre, « ! » or à aller voir ou
		//    atteindre, point rouge à abattre, point or à ramasser) ;
		//  - cible de guidage hors du disque : ARC LUMINEUX sur le bord dans sa direction,
		//    d'autant plus large et épais qu'elle est proche, + PASTILLE de la cible sur le
		//    bord + distance en mètres ;
		//  - cible de guidage dans le disque : halo autour du radar + distance sous l'icône.
		// (Retour joueur 2026-07-08 « seulement des points, pas de texte » : levé le 12/12/2026,
		// le joueur a demandé la distance en mètres et les icônes.)
		const ImU32 inkMark = LnTheme::ToU32(LnTheme::Parchment::kMarkInk);
		const ImU32 colObjective = LnTheme::ToU32(LnTheme::Parchment::kQuestNew);
		const ImU32 colTurnIn = LnTheme::ToU32(LnTheme::Parchment::kQuestDone);
		const ImU32 colKill = LnTheme::ToU32(LnTheme::Parchment::kQuestKill);
		auto drawBadge = [&](const ImVec2& p, float r, ImU32 fill, const char* letter)
		{
			dl->AddCircleFilled(p, r, fill, 20);
			dl->AddCircle(p, r, IM_COL32(233, 223, 200, 230), 20, 1.5f);
			const ImVec2 ls = ImGui::CalcTextSize(letter);
			dl->AddText(ImVec2(p.x - ls.x * 0.5f, p.y - ls.y * 0.5f), inkMark, letter);
		};
		auto drawMarker = [&](const engine::client::MinimapPoiView& poi, const ImVec2& p, float badgeR)
		{
			if (poi.turnIn)
				drawBadge(p, badgeR, colTurnIn, "?");
			else if (poi.stepType == kQuestStepTypeKill)
				dl->AddCircleFilled(p, 4.5f, colKill);
			else if (poi.stepType == kQuestStepTypeTalk || poi.stepType == kQuestStepTypeEnter)
				drawBadge(p, badgeR, colObjective, "!");
			else
				dl->AddCircleFilled(p, 4.5f, colObjective); // ramasser / inconnu
		};

		for (const engine::client::MinimapPoiView& poi : state.questPois)
		{
			// Hors du disque : seule la cible de guidage est montrée (sur le bord, plus bas).
			if (!poi.visible || poi.offRadar)
				continue;
			drawMarker(poi, rotUv(poi.u, poi.v), 8.0f);
		}

		const engine::client::MinimapPoiView& guide = state.questGuide;
		if (guide.visible)
		{
			const ImU32 guideCol = guide.turnIn ? colTurnIn : (guide.stepType == kQuestStepTypeKill ? colKill : colObjective);
			char distText[32];
			std::snprintf(distText, sizeof(distText), "%.0f m", guide.distanceM);
			const ImVec2 ds = ImGui::CalcTextSize(distText);
			if (guide.offRadar && (guide.dirU != 0.0f || guide.dirV != 0.0f))
			{
				// Proximité 0 (loin : 5 rayons et plus) → 1 (juste au-delà du bord).
				const float radiusM = engine::client::RadiusForZoomIndex(m_minimapZoomIndex);
				const float beyond = radiusM > 0.0f ? (guide.distanceM - radiusM) / (4.0f * radiusM) : 1.0f;
				const float near01 = 1.0f - std::clamp(beyond, 0.0f, 1.0f);
				const float halfArc = (12.0f + 28.0f * near01) * 3.14159265f / 180.0f; // 12° → 40°
				const float thick = 4.0f + 3.0f * near01;                                // 4 → 7 px
				const ImVec2 gd = rotDir(guide.dirU, guide.dirV); // MMP-01 : direction tournée
				const float a = std::atan2(gd.y, gd.x);
				const ImU32 glow = (guideCol & 0x00FFFFFFu) | (static_cast<ImU32>(50 + 40 * near01) << 24);
				dl->PathArcTo(center, radiusPx, a - halfArc * 1.35f, a + halfArc * 1.35f, 32);
				dl->PathStroke(glow, ImDrawFlags_None, thick * 2.4f);
				dl->PathArcTo(center, radiusPx, a - halfArc, a + halfArc, 32);
				dl->PathStroke(guideCol, ImDrawFlags_None, thick);
				// Pastille de la cible sur le bord, distance juste à l'intérieur.
				const ImVec2 edge(center.x + gd.x * radiusPx, center.y + gd.y * radiusPx);
				drawMarker(guide, edge, 10.0f);
				const ImVec2 inner(center.x + gd.x * (radiusPx - 30.0f), center.y + gd.y * (radiusPx - 30.0f));
				dl->AddText(ImVec2(inner.x - ds.x * 0.5f, inner.y - ds.y * 0.5f), IM_COL32(233, 223, 200, 240), distText);
			}
			else
			{
				// Dans le rayon : halo discret autour du radar, distance sous l'icône.
				dl->AddCircle(center, radiusPx + 3.0f, (guideCol & 0x00FFFFFFu) | (140u << 24), 48, 3.0f);
				const ImVec2 p = rotUv(guide.u, guide.v);
				dl->AddText(ImVec2(p.x - ds.x * 0.5f, p.y + 11.0f), IM_COL32(233, 223, 200, 240), distText);
			}
		}

		// Marqueur joueur : petit triangle plein au centre du radar (toujours
		// (0.5, 0.5), cf. QuestUiPresenter::RebuildMinimap).
		if (state.playerMarker.visible)
		{
			// Playtest MMP-01 (20/12/2026) : la carte tourne autour du joueur ; sa flèche reste
			// fixe, pointée vers le haut (avant du regard). Liseré sombre lisible sur tous les fonds.
			const ImVec2 p = rotUv(state.playerMarker.u, state.playerMarker.v);
			const ImU32 playerColor = LnTheme::ToU32(LnTheme::kAccent);
			const float fx = 0.0f, fz = -1.0f;
			// Repère écran du radar : u = +X (droite), v = +Z (bas).
			const ImVec2 tip(p.x + fx * 8.0f, p.y + fz * 8.0f);
			const ImVec2 left(p.x - fx * 5.0f + fz * 5.5f, p.y - fz * 5.0f - fx * 5.5f);
			const ImVec2 right(p.x - fx * 5.0f - fz * 5.5f, p.y - fz * 5.0f + fx * 5.5f);
			const ImVec2 notch(p.x - fx * 2.0f, p.y - fz * 2.0f);
			dl->AddTriangleFilled(tip, left, notch, playerColor);
			dl->AddTriangleFilled(tip, notch, right, playerColor);
			dl->AddPolyline(std::array<ImVec2, 4>{ tip, left, notch, right }.data(), 4, IM_COL32(15, 12, 8, 220), ImDrawFlags_Closed, 1.2f);
		}

		// --- Contrôle de zoom : glissière en arc sur la moitié haute du radar.
		// Rail lisse + portion remplie jusqu'au cran courant + 5 encoches de détente
		// + poignée (au lieu des points « constellation » précédents). Piloté par Engine
		// (molette + clic, cf. SetMinimapZoomIndex) ; ici on ne fait que dessiner.
		// Géométrie (centre, rayon d'arc, angles) IDENTIQUE à
		// engine::client::RadarZoomTickPos pour que poignée/encoches coïncident avec le
		// hit-test du clic côté Engine.
		{
			const int zoomIdx = engine::client::ClampZoomIndex(m_minimapZoomIndex);
			const float cx = center.x;
			const float cy = center.y;
			const float rArc = sizePx * 0.5f + 6.0f; // == RadarZoomTickPos
			constexpr float kDegToRad = 3.14159265f / 180.0f;
			constexpr float aStartDeg = 150.0f; // cran 0 (200 m), haut-gauche
			constexpr float aEndDeg = 30.0f;    // cran 4 (1000 m), haut-droite
			const float aCurDeg = aStartDeg - 30.0f * static_cast<float>(zoomIdx);
			// Repère écran (y vers le bas) : point = (cx + r cos θ, cy - r sin θ).
			auto arcPt = [&](float deg, float radius) -> ImVec2 {
				const float t = deg * kDegToRad;
				return ImVec2(cx + radius * std::cos(t), cy - radius * std::sin(t));
			};

			// Playtest du 18/12/2026 : rail plus contrasté (liseré sombre + rail clair), lisible
			// sur un ciel clair — la glissière était presque invisible et passait inaperçue.
			const ImU32 trackCol = IM_COL32(120, 112, 96, 230);
			const ImU32 trackShadow = IM_COL32(12, 10, 8, 200);
			const ImU32 fillCol = LnTheme::ToU32(LnTheme::kAccent);
			const ImU32 tickCol = IM_COL32(235, 225, 200, 220);
			const ImU32 knobRing = IM_COL32(255, 255, 255, 235);
			constexpr int kSeg = 40;

			// 1) Rail de fond (arc lisse, segments AddLine) sur un liseré sombre.
			for (int pass = 0; pass < 2; ++pass)
			{
				ImVec2 prev = arcPt(aStartDeg, rArc);
				for (int i = 1; i <= kSeg; ++i)
				{
					const float a = aStartDeg + (aEndDeg - aStartDeg) * (static_cast<float>(i) / static_cast<float>(kSeg));
					const ImVec2 cur = arcPt(a, rArc);
					dl->AddLine(prev, cur, pass == 0 ? trackShadow : trackCol, pass == 0 ? 7.0f : 4.0f);
					prev = cur;
				}
			}
			// 2) Portion remplie (de aStart jusqu'au cran courant), teinte accent.
			if (zoomIdx > 0)
			{
				ImVec2 fprev = arcPt(aStartDeg, rArc);
				for (int i = 1; i <= kSeg; ++i)
				{
					const float a = aStartDeg + (aCurDeg - aStartDeg) * (static_cast<float>(i) / static_cast<float>(kSeg));
					const ImVec2 cur = arcPt(a, rArc);
					dl->AddLine(fprev, cur, fillCol, 4.0f);
					fprev = cur;
				}
			}
			// 3) Encoches de détente (petits traits radiaux aux 5 crans).
			for (int t = 0; t < engine::client::kMinimapZoomLevelCount; ++t)
			{
				const float a = aStartDeg - 30.0f * static_cast<float>(t);
				dl->AddLine(arcPt(a, rArc - 3.5f), arcPt(a, rArc + 3.5f), tickCol, 1.5f);
			}
			// 4) Poignée (knob) au cran courant.
			const ImVec2 knob = arcPt(aCurDeg, rArc);
			dl->AddCircleFilled(knob, 5.5f, fillCol);
			dl->AddCircle(knob, 5.5f, knobRing, 20, 1.5f);

			// 5) Valeur numérique du cran courant (« 600 m »), centrée AU-DESSUS de la
			// glissière en arc (retour joueur 2026-07-09 : le texte était sous l'arc,
			// dans le disque du radar). L'arc culmine à cy - rArc (90°) ; on place le
			// texte juste au-dessus.
			const std::string zoomText =
				std::to_string(static_cast<int>(engine::client::RadiusForZoomIndex(zoomIdx))) + " m";
			const ImVec2 zts = ImGui::CalcTextSize(zoomText.c_str());
			const ImVec2 ztp(cx - zts.x * 0.5f, cy - rArc - zts.y - 4.0f);
			dl->AddText(ImVec2(ztp.x + 1.0f, ztp.y + 1.0f), IM_COL32(10, 8, 6, 220), zoomText.c_str());
			dl->AddText(ztp, IM_COL32(235, 228, 210, 245), zoomText.c_str());
		}
	}

	void QuestImGuiRenderer::RenderGiverPanel()
	{
		// PR-B — Masqué tant qu'un dialogue PNJ est actif : dans ce cas
		// l'acceptation/rendu se fait DANS la conversation (DialogueImGuiRenderer).
		// Ce panneau ne subsiste que comme fallback (donneur sans arbre de dialogue).
		if (m_giverPanelSuppressed)
			return;

		const engine::client::UIModel& model = m_uiModelBinding->GetModel();
		const engine::client::UIQuestGiverList& giverList = model.giverList;
		if (giverList.entries.empty())
			return;

		ImGui::SetNextWindowPos(ImVec2(0.f, 0.f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.f));
		ImGui::SetNextWindowBgAlpha(0.92f);

		ImGui::PushStyleColor(ImGuiCol_WindowBg, ToImVec4(LnTheme::PanelBg(0.92f)));
		ImGui::PushStyleColor(ImGuiCol_Border, ToImVec4(LnTheme::kBorder));

		const ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing;
		if (ImGui::Begin("Quetes du PNJ##ln_quest_giver_panel", nullptr, flags))
		{
			for (const engine::client::UIQuestGiverEntry& entry : giverList.entries)
			{
				const bool turnIn = (entry.role == 1);
				const std::string title = m_textCatalog->Title(entry.questId);

				// Titre coloré : doré = à proposer, vert = à rendre.
				ImGui::PushStyleColor(ImGuiCol_Text, ToImVec4(turnIn ? LnTheme::kSuccess : LnTheme::kAccent));
				ImGui::TextUnformatted(title.c_str());
				ImGui::PopStyleColor();

				// Texte spécifique : description à l'offre, texte de clôture au turn-in.
				const std::string body = turnIn
					? m_textCatalog->Completion(entry.questId)
					: m_textCatalog->Description(entry.questId);
				if (!body.empty())
				{
					ImGui::PushStyleColor(ImGuiCol_Text, ToImVec4(LnTheme::kMuted));
					ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 320.0f);
					ImGui::TextUnformatted(body.c_str());
					ImGui::PopTextWrapPos();
					ImGui::PopStyleColor();
				}

				// Récompense (surtout parlante au turn-in) : lue sur le modèle.
				for (const engine::client::UIQuestEntry& q : model.quests)
				{
					if (q.questId != entry.questId)
						continue;
					if (q.rewardExperience > 0 || q.rewardGold > 0)
					{
						std::string reward = "Recompense :";
						if (q.rewardExperience > 0)
							reward += "  " + std::to_string(q.rewardExperience) + " XP";
						if (q.rewardGold > 0)
							reward += "  " + engine::client::FormatCoinsText(q.rewardGold);
						ImGui::PushStyleColor(ImGuiCol_Text, ToImVec4(LnTheme::kMuted));
						ImGui::TextUnformatted(reward.c_str());
						ImGui::PopStyleColor();
					}
					break;
				}

				// role 0 = offer (pas encore acceptée) -> bouton Accepter.
				// role 1 = turnin (étapes remplies, à rendre) -> bouton Terminer.
				if (entry.role == 0 && entry.eligibility != 0u)
				{
					// Lot 3 — conditions non remplies : pas de bouton, la raison à la place.
					ImGui::PushStyleColor(ImGuiCol_Text, ToImVec4(LnTheme::kMuted));
					ImGui::Text("Indisponible : %s", engine::client::QuestEligibilityReason(entry.eligibility));
					ImGui::PopStyleColor();
				}
				else if (entry.role == 0)
				{
					char buttonId[160];
					std::snprintf(buttonId, sizeof(buttonId), "Accepter##accept_%s", entry.questId.c_str());
					if (ImGui::SmallButton(buttonId) && m_giverAction)
					{
						m_giverAction(entry.questId, entry.role);
					}
				}
				else
				{
					char buttonId[160];
					std::snprintf(buttonId, sizeof(buttonId), "Terminer##turnin_%s", entry.questId.c_str());
					if (ImGui::SmallButton(buttonId) && m_giverAction)
					{
						m_giverAction(entry.questId, entry.role);
					}
				}
			}
		}
		ImGui::End();

		ImGui::PopStyleColor(2);
	}
}

#else // !_WIN32

namespace engine::render
{
	void QuestImGuiRenderer::BindQuestUi(engine::client::QuestUiPresenter*,
		const engine::client::QuestTextCatalog*,
		const engine::client::UIModelBinding*,
		const engine::core::Config*) {}
	void QuestImGuiRenderer::Render(float, float, bool, bool) {}
}

#endif

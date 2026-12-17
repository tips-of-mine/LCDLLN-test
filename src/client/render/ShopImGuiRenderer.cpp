#include "src/client/render/ShopImGuiRenderer.h"
#include "src/client/render/SkillIconCache.h"

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/LnThemeImGui.h"
#	include "src/client/ui_common/CurrencyFormat.h"
#	include "src/shared/crafting/ProfessionCatalog.h"
#	include "src/shared/items/ItemCatalog.h"
#	include "src/shared/network/ServerProtocol.h"

#	include <algorithm>
#	include <cstdio>
#	include <string>

namespace engine::render
{
	namespace
	{
		// Palette parchemin partagée avec le dialogue PNJ et le journal (LnTheme::Parchment).
		const ImVec4 kParchment = LnTheme::ToImVec4(LnTheme::Parchment::kBg);
		const ImVec4 kGold      = LnTheme::ToImVec4(LnTheme::Parchment::kGold);
		const ImVec4 kInk       = LnTheme::ToImVec4(LnTheme::Parchment::kInk);
		const ImVec4 kInkSoft   = LnTheme::ToImVec4(LnTheme::Parchment::kInkSoft);
		const ImVec4 kRow       = LnTheme::ToImVec4(LnTheme::Parchment::kRow);
		const ImVec4 kRowHover  = LnTheme::ToImVec4(LnTheme::Parchment::kRowHover);

		ImU32 Col(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

		/// Renvoie \p text tel quel s'il tient dans \p maxW pixels (police courante), sinon le plus
		/// long préfixe suivi de « ... » qui tient. Coupe sur une frontière de caractère UTF-8.
		/// Doit être appelée entre ImGui::NewFrame et ImGui::Render (utilise CalcTextSize).
		std::string FitText(const std::string& text, float maxW)
		{
			if (ImGui::CalcTextSize(text.c_str()).x <= maxW)
				return text;
			const std::string ellipsis = "..."; // ASCII : la police du jeu n'a pas forcément le glyphe « … »
			std::string cut = text;
			while (!cut.empty())
			{
				// Retire un caractère UTF-8 complet (octets de continuation 10xxxxxx compris).
				while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0u) == 0x80u)
					cut.pop_back();
				if (!cut.empty())
					cut.pop_back();
				while (!cut.empty() && cut.back() == ' ')
					cut.pop_back();
				const std::string candidate = cut + ellipsis;
				if (ImGui::CalcTextSize(candidate.c_str()).x <= maxW)
					return candidate;
			}
			return ellipsis;
		}

		/// Montant en bronze écrit « 1 po 25 pa 3 pb » (unités nulles omises, « 0 pb » si tout est nul).
		std::string FormatPrice(uint32_t bronze)
		{
			const engine::client::CoinBreakdown c = engine::client::SplitCoins(bronze);
			std::string out;
			auto add = [&](uint32_t v, const char* unit)
			{
				if (v == 0u) return;
				if (!out.empty()) out += ' ';
				out += std::to_string(v);
				out += ' ';
				out += unit;
			};
			add(c.gold, "po");
			add(c.silver, "pa");
			add(c.bronze, "pb");
			return out.empty() ? std::string("0 pb") : out;
		}
	}

	ShopImGuiAction ShopImGuiRenderer::Render(const engine::client::UIShopPanel& shop, uint32_t walletGold,
		const engine::client::UICraftingState& crafting, uint32_t viewportW, uint32_t viewportH)
	{
		ShopImGuiAction action{};
		if (!shop.isOpen || viewportW == 0u || viewportH == 0u)
			return action;

		const float vw = static_cast<float>(viewportW);
		const float vh = static_cast<float>(viewportH);
		// Playtest 17/12/2026 : un peu plus large pour que nom, stock et prix tiennent sur la ligne.
		const float winW = std::clamp(vh * 0.62f, 520.0f, 760.0f);
		// Centre gauche de l'écran : la fenêtre Personnage (inventaire) reste visible à droite
		// pour y prendre l'objet à vendre.
		// Playtest ECO-05 (16/12/2026) : la fenêtre Personnage (1300 px de large, centrée)
		// recouvrait la boutique ; le bord droit de la boutique s'arrête 16 px avant elle.
		const float shopRight = std::max(winW + 16.0f, vw * 0.5f - 650.0f - 16.0f);
		ImGui::SetNextWindowPos(ImVec2(shopRight, vh * 0.5f), ImGuiCond_Always, ImVec2(1.0f, 0.5f));
		ImGui::SetNextWindowSizeConstraints(ImVec2(winW, 0.0f), ImVec2(winW, vh * 0.85f));

		ImGui::PushStyleColor(ImGuiCol_WindowBg, kParchment);
		ImGui::PushStyleColor(ImGuiCol_Border, kGold);
		ImGui::PushStyleColor(ImGuiCol_Separator, kGold);
		ImGui::PushStyleColor(ImGuiCol_Text, kInk);
		ImGui::PushStyleColor(ImGuiCol_TextDisabled, kInkSoft);
		ImGui::PushStyleColor(ImGuiCol_Button, kRow);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kRowHover);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, kRowHover);
		constexpr int kColors = 8;
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20.0f, 16.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		constexpr int kVars = 5;

		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse
			| ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_AlwaysAutoResize;
		if (ImGui::Begin("##boutique_marchand", nullptr, flags))
		{
			const float contentW = winW - 40.0f;
			// En-tête : nom de la boutique, bouton fermer.
			ImGui::SetWindowFontScale(1.25f);
			ImGui::TextUnformatted(shop.displayName.empty() ? "Boutique" : shop.displayName.c_str());
			ImGui::SetWindowFontScale(1.0f);
			ImGui::SameLine(contentW - ImGui::GetFrameHeight() + 20.0f);
			if (ImGui::Button("X##fermer_boutique", ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight())))
				action.close = true;
			ImGui::PushStyleColor(ImGuiCol_Text, kInkSoft);
			ImGui::Text("Votre bourse : %s", FormatPrice(walletGold).c_str());
			ImGui::PopStyleColor();
			ImGui::Separator();

			if (shop.offers.empty())
			{
				ImGui::PushStyleColor(ImGuiCol_Text, kInkSoft);
				ImGui::TextUnformatted("Ce marchand n'a rien à vendre pour le moment.");
				ImGui::PopStyleColor();
			}

			// Une ligne par article : nom (et description au survol), stock, prix, bouton Acheter.
			ImDrawList* dl = ImGui::GetWindowDrawList();
			for (size_t i = 0; i < shop.offers.size(); ++i)
			{
				const engine::client::UIShopOfferLine& o = shop.offers[i];
				const engine::items::ItemDefinition* def =
					(m_itemCatalog != nullptr) ? m_itemCatalog->Find(o.itemId) : nullptr;
				const std::string name = (def != nullptr && !def->name.empty()) ? def->name : ("Objet n° " + std::to_string(o.itemId));
				const bool soldOut = o.stock == 0u;
				const bool affordable = walletGold >= o.buyPrice;
				const bool canBuy = !soldOut && affordable;
				const std::string price = FormatPrice(o.buyPrice);
				std::string stock;
				if (o.stock != engine::server::kShopInfiniteStockWire)
					stock = soldOut ? "épuisé" : ("reste " + std::to_string(o.stock));

				const float rowH = ImGui::GetFrameHeight() + 10.0f;
				const ImVec2 p0 = ImGui::GetCursorScreenPos();
				const ImVec2 p1(p0.x + contentW, p0.y + rowH);
				ImGui::PushID(static_cast<int>(i));
				ImGui::InvisibleButton("##ligne", ImVec2(contentW - 110.0f, rowH));
				const bool hovered = ImGui::IsItemHovered();
				if (hovered && def != nullptr && !def->description.empty())
					ImGui::SetTooltip("%s\n%s", name.c_str(), def->description.c_str());
				dl->AddRectFilled(p0, p1, Col(hovered ? kRowHover : kRow), 5.0f);
				dl->AddRect(p0, p1, Col(ImVec4(kGold.x, kGold.y, kGold.z, hovered ? 1.0f : 0.55f)), 5.0f);
				const float textY = p0.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
				// Icône de l'objet (playtest 16/12/2026) à gauche du nom, si elle se charge.
				float nameX = p0.x + 10.0f;
				if (m_icons != nullptr && def != nullptr && !def->iconPath.empty())
					if (const uint64_t tex = m_icons->GetOrLoad(def->iconPath); tex != 0)
					{
						const float isz = rowH - 8.0f;
						dl->AddImage(static_cast<ImTextureID>(tex), ImVec2(p0.x + 6.0f, p0.y + 4.0f),
							ImVec2(p0.x + 6.0f + isz, p0.y + 4.0f + isz));
						nameX = p0.x + 12.0f + isz;
					}
				// Prix (et stock) alignés à droite, avant le bouton.
				const std::string right = stock.empty() ? price : (stock + "  ·  " + price);
				const ImVec2 rs = ImGui::CalcTextSize(right.c_str());
				const float rightX = p1.x - 110.0f - rs.x - 8.0f;
				// Playtest 17/12/2026 : « Petite potion de soin » chevauchait « reste 50 ».
				// Le nom est tronqué avec « ... » avant la colonne prix/stock (nom complet au survol).
				const float nameMaxW = std::max(0.0f, rightX - 12.0f - nameX);
				const std::string shown = FitText(name, nameMaxW);
				dl->AddText(ImVec2(nameX, textY), Col(canBuy ? kInk : kInkSoft), shown.c_str());
				if (hovered && shown != name && (def == nullptr || def->description.empty()))
					ImGui::SetTooltip("%s", name.c_str());
				dl->AddText(ImVec2(rightX, textY), Col(affordable ? kInk : kInkSoft), right.c_str());
				ImGui::SameLine(0.0f, 0.0f);
				ImGui::SetCursorScreenPos(ImVec2(p1.x - 104.0f, p0.y + 5.0f));
				ImGui::BeginDisabled(!canBuy);
				if (ImGui::Button("Acheter", ImVec2(98.0f, rowH - 10.0f)) && action.buyOfferIndex < 0)
					action.buyOfferIndex = static_cast<int>(i);
				ImGui::EndDisabled();
				if (!affordable && !soldOut && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
					ImGui::SetTooltip("Pas assez d'argent.");
				else if (canBuy && ImGui::IsItemHovered())
					ImGui::SetTooltip("Maj + clic : lot de 5.");
				ImGui::PopID();
				ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y + 4.0f));
			}

			// Zone de vente : cible de glisser-déposer pour un objet de l'inventaire (payload
			// LN_EQUIP_ITEM de la fenêtre Personnage, itemId u32). Le serveur fixe le prix de rachat.
			ImGui::Separator();
			const ImVec2 z0 = ImGui::GetCursorScreenPos();
			const float zoneH = ImGui::GetTextLineHeight() * 2.8f;
			ImGui::InvisibleButton("##zone_vente", ImVec2(contentW, zoneH));
			const bool dragging = ImGui::GetDragDropPayload() != nullptr && ImGui::GetDragDropPayload()->IsDataType("LN_EQUIP_ITEM");
			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("LN_EQUIP_ITEM"))
					if (pl->DataSize == sizeof(uint32_t))
						action.sellItemId = *static_cast<const uint32_t*>(pl->Data);
				ImGui::EndDragDropTarget();
			}
			const ImVec2 z1(z0.x + contentW, z0.y + zoneH);
			dl->AddRect(z0, z1, Col(ImVec4(kGold.x, kGold.y, kGold.z, dragging ? 1.0f : 0.45f)), 5.0f, 0, dragging ? 2.5f : 1.0f);
			// Playtest ECO-05 (16/12/2026) : la phrase d'une ligne débordait de la fenêtre ;
			// deux lignes centrées.
			const char* hintTop = "Glissez ici un objet";
			const char* hintBottom = "de votre inventaire pour le vendre";
			const float lineH = ImGui::GetTextLineHeight();
			const ImVec2 hs1 = ImGui::CalcTextSize(hintTop);
			const ImVec2 hs2 = ImGui::CalcTextSize(hintBottom);
			const float hy = z0.y + (zoneH - 2.0f * lineH) * 0.5f;
			dl->AddText(ImVec2(z0.x + (contentW - hs1.x) * 0.5f, hy), Col(kInkSoft), hintTop);
			dl->AddText(ImVec2(z0.x + (contentW - hs2.x) * 0.5f, hy + lineH), Col(kInkSoft), hintBottom);

			// Leçons de métier (17/12/2026) : ce maître enseigne un ou plusieurs métiers. Deux
			// métiers au plus par personnage ; le serveur vérifie tout.
			const std::vector<const engine::crafting::ProfessionInfo*> lessons =
				(m_professions != nullptr) ? m_professions->TaughtAtVendor(shop.vendorId) : std::vector<const engine::crafting::ProfessionInfo*>{};
			if (!lessons.empty())
			{
				ImGui::Spacing();
				ImGui::PushStyleColor(ImGuiCol_Text, kInkSoft);
				ImGui::Text("Leçons de métier (%zu sur 2)", crafting.professions.size());
				ImGui::PopStyleColor();
				const float lessonW = ImGui::CalcTextSize("Apprendre").x + 24.0f;
				for (const engine::crafting::ProfessionInfo* lesson : lessons)
				{
					const bool known = std::any_of(crafting.professions.begin(), crafting.professions.end(),
						[&](const engine::client::UIProfessionEntry& e) { return e.professionKey == lesson->key; });
					const bool full = !known && crafting.professions.size() >= engine::server::kMaxPrimaryProfessions;
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted(lesson->name.c_str());
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", lesson->description.c_str());
					ImGui::SameLine(contentW - lessonW + 20.0f);
					ImGui::PushID(lesson->key.c_str());
					ImGui::BeginDisabled(known || full);
					if (ImGui::Button(known ? "Appris" : "Apprendre", ImVec2(lessonW, 0.0f)))
						action.learnProfession = lesson->key;
					ImGui::EndDisabled();
					if (full && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
						ImGui::SetTooltip("Vous connaissez déjà deux métiers.");
					ImGui::PopID();
				}
			}

			ImGui::Spacing();
			if (ImGui::Button("Fermer", ImVec2(0.0f, ImGui::GetFrameHeight() * 1.2f)))
				action.close = true;
		}
		ImGui::End();
		ImGui::PopStyleVar(kVars);
		ImGui::PopStyleColor(kColors);
		return action;
	}
}

#else // !_WIN32 — stub (le client graphique n'est construit que sous Windows).

namespace engine::render
{
	ShopImGuiAction ShopImGuiRenderer::Render(const engine::client::UIShopPanel&, uint32_t, const engine::client::UICraftingState&, uint32_t, uint32_t)
	{
		return {};
	}
}

#endif

// LnParchment — implémentation. Voir le header.

#if defined(_WIN32)

#include "src/client/render/LnParchment.h"

#include "src/client/render/LnThemeImGui.h"
#include "src/client/render/SharedFontHandles.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace engine::render::parch
{
	namespace
	{
		namespace P = LnTheme::Parchment;

		/// Nombre de couleurs / variables empilées par PushStyle (PopStyle doit correspondre).
		constexpr int kStyleColors = 17;
		constexpr int kStyleVars = 7;

		ImVec4 V(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
	}

	ImU32 Page()      { return LnTheme::ToU32(LnTheme::Rgba{ P::kBg.r, P::kBg.g, P::kBg.b, 1.0f }); }
	ImU32 Gold()      { return LnTheme::ToU32(P::kGold); }
	ImU32 Ink()       { return LnTheme::ToU32(P::kInk); }
	ImU32 InkSoft()   { return IM_COL32(95, 76, 49, 255); } // plus soutenu que kInkSoft : contraste 4,5:1 sur les cartes
	ImU32 Row()       { return LnTheme::ToU32(P::kRow); }
	ImU32 RowActive() { return LnTheme::ToU32(P::kRowActive); }
	ImU32 Good()      { return LnTheme::ToU32(P::kQuestDone); }

	ImFont* FontOf(Type t)
	{
		void* f = nullptr;
		switch (t)
		{
		case Type::TitleLarge: f = SharedFontHandles::g_parchTitleLarge; break;
		case Type::Title:      f = SharedFontHandles::g_parchTitle; break;
		case Type::Body:       f = SharedFontHandles::g_parchBody; break;
		case Type::Small:      f = SharedFontHandles::g_parchSmall; break;
		}
		return f != nullptr ? static_cast<ImFont*>(f) : ImGui::GetFont();
	}

	void Push(Type t) { ImGui::PushFont(FontOf(t)); }

	ImVec2 Measure(Type t, const char* text, float wrapW)
	{
		ImFont* f = FontOf(t);
		return f->CalcTextSizeA(f->FontSize, FLT_MAX, wrapW, text);
	}

	void Text(ImDrawList* dl, Type t, ImVec2 pos, ImU32 col, const char* text, bool bold, float wrapW)
	{
		ImFont* f = FontOf(t);
		pos = ImVec2(std::floor(pos.x), std::floor(pos.y));
		dl->AddText(f, f->FontSize, pos, col, text, nullptr, wrapW);
		if (bold) // aucune graisse livrée : seconde passe décalée d'une fraction de pixel
			dl->AddText(f, f->FontSize, ImVec2(pos.x + 0.6f, pos.y), col, text, nullptr, wrapW);
	}

	void TextRight(ImDrawList* dl, Type t, float right, float y, ImU32 col, const char* text, bool bold)
	{
		Text(dl, t, ImVec2(right - Measure(t, text).x, y), col, text, bold);
	}

	void TextCenter(ImDrawList* dl, Type t, float centerX, float y, ImU32 col, const char* text, bool bold)
	{
		Text(dl, t, ImVec2(centerX - Measure(t, text).x * 0.5f, y), col, text, bold);
	}

	std::string Fit(Type t, const std::string& text, float maxW)
	{
		if (Measure(t, text.c_str()).x <= maxW)
			return text;
		std::string cut = text;
		while (!cut.empty())
		{
			// Retire un caractère UTF-8 complet (octets de continuation 10xxxxxx compris).
			while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0u) == 0x80u)
				cut.pop_back();
			if (!cut.empty())
				cut.pop_back();
			const std::string candidate = cut + "...";
			if (Measure(t, candidate.c_str()).x <= maxW)
				return candidate;
		}
		return "...";
	}

	void PushStyle()
	{
		const ImVec4 gold = V(Gold());
		const ImVec4 goldSoft(gold.x, gold.y, gold.z, 0.65f);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0)); // le cadre est dessiné à la main
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_PopupBg, V(Page()));
		ImGui::PushStyleColor(ImGuiCol_Border, gold);
		ImGui::PushStyleColor(ImGuiCol_Separator, gold);
		ImGui::PushStyleColor(ImGuiCol_Text, V(Ink()));
		ImGui::PushStyleColor(ImGuiCol_TextDisabled, V(InkSoft()));
		ImGui::PushStyleColor(ImGuiCol_FrameBg, V(Row()));
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, V(RowActive()));
		ImGui::PushStyleColor(ImGuiCol_FrameBgActive, V(RowActive()));
		ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0, 0, 0, 0.06f));
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, goldSoft);
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, gold);
		ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, gold);
		ImGui::PushStyleColor(ImGuiCol_ResizeGrip, goldSoft);
		ImGui::PushStyleColor(ImGuiCol_DragDropTarget, V(kSeal));
		ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, goldSoft);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 6.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 12.0f);
	}

	void PopStyle()
	{
		ImGui::PopStyleVar(kStyleVars);
		ImGui::PopStyleColor(kStyleColors);
	}

	void Section(const char* title, const char* note, float width)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float h = Measure(Type::Title, title).y;
		Text(dl, Type::Title, p, Ink(), title, true);
		if (note != nullptr && note[0] != '\0')
			TextRight(dl, Type::Small, p.x + width, p.y + (h - Measure(Type::Small, note).y) * 0.5f + 1.0f, InkSoft(), note);
		dl->AddLine(ImVec2(p.x, p.y + h + 5.0f), ImVec2(p.x + width, p.y + h + 5.0f), Gold(), 1.0f);
		ImGui::Dummy(ImVec2(width, h + 10.0f));
	}

	void Card(ImDrawList* dl, ImVec2 p0, ImVec2 p1, bool selected, bool hovered)
	{
		// Un pixel en retrait : collée au bord d'une zone défilante, la bordure était rognée.
		p0 = ImVec2(p0.x + 1.0f, p0.y + 1.0f);
		p1 = ImVec2(p1.x - 1.0f, p1.y - 1.0f);
		dl->AddRectFilled(p0, p1, (selected || hovered) ? RowActive() : Row(), 7.0f);
		dl->AddRect(p0, p1, selected ? kSeal : Gold(), 7.0f, 0, selected ? 2.0f : 1.0f);
	}

	void Slot(ImDrawList* dl, ImVec2 p0, float size, bool filled, bool highlighted, ImU32 accent)
	{
		// Même retrait que Card (bordure rognée au bord d'une zone défilante).
		const ImVec2 p1(p0.x + size - 1.0f, p0.y + size - 1.0f);
		p0 = ImVec2(p0.x + 1.0f, p0.y + 1.0f);
		if (highlighted)
			dl->AddRect(ImVec2(p0.x - 3, p0.y - 3), ImVec2(p1.x + 3, p1.y + 3), IM_COL32(138, 58, 36, 90), 8.0f, 0, 3.0f);
		dl->AddRectFilled(p0, p1, filled ? kLeather : RowActive(), 6.0f);
		const ImU32 border = highlighted ? kSeal : (accent != 0 ? accent : (filled ? Gold() : IM_COL32(196, 172, 119, 255)));
		dl->AddRect(p0, p1, border, 6.0f, 0, (filled || highlighted || accent != 0) ? 2.0f : 1.0f);
	}

	bool Button(const char* label, ImVec2 size, bool primary, bool enabled)
	{
		// Le libellé affiché s'arrête à « ## » (convention ImGui pour les identifiants).
		const std::string full(label);
		const std::string shown = full.substr(0, full.find("##"));
		if (size.x <= 0.0f)
			size.x = Measure(Type::Title, shown.c_str()).x + 36.0f;
		const ImVec2 p0 = ImGui::GetCursorScreenPos();
		if (!enabled)
			ImGui::BeginDisabled();
		const bool pressed = ImGui::InvisibleButton(label, size);
		const bool hovered = ImGui::IsItemHovered();
		const bool held = ImGui::IsItemActive();
		if (!enabled)
			ImGui::EndDisabled();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 p1(p0.x + size.x, p0.y + size.y);
		ImU32 fill = primary ? kSealDark : Row();
		if (enabled && (hovered || held))
			fill = primary ? kSeal : RowActive();
		if (!enabled)
			fill = IM_COL32(196, 178, 138, 255);
		dl->AddRectFilled(p0, p1, fill, 5.0f);
		dl->AddRect(p0, p1, Gold(), 5.0f, 0, 1.0f);
		const ImVec2 ts = Measure(Type::Title, shown.c_str());
		const ImU32 col = !enabled ? InkSoft() : (primary ? kSealText : Ink());
		Text(dl, Type::Title, ImVec2(p0.x + (size.x - ts.x) * 0.5f, p0.y + (size.y - ts.y) * 0.5f + (held ? 1.0f : 0.0f)), col, shown.c_str(), true);
		return pressed && enabled;
	}

	bool Chip(const char* label, bool active, float minW)
	{
		const ImVec2 ts = Measure(Type::Small, label);
		const ImVec2 size(std::max(minW, ts.x + 22.0f), ts.y + 12.0f);
		const ImVec2 p0 = ImGui::GetCursorScreenPos();
		const bool pressed = ImGui::InvisibleButton(label, size);
		const bool hovered = ImGui::IsItemHovered();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 p1(p0.x + size.x, p0.y + size.y);
		const float r = size.y * 0.5f;
		dl->AddRectFilled(p0, p1, active ? kLeatherSoft : (hovered ? RowActive() : Row()), r);
		dl->AddRect(p0, p1, Gold(), r);
		Text(dl, Type::Small, ImVec2(p0.x + (size.x - ts.x) * 0.5f, p0.y + 6.0f), active ? kSealText : Ink(), label);
		return pressed;
	}

	void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 c, float size, ImU32 col, float th)
	{
		// Repère 24 x 24 centré, identique aux maquettes.
		const float k = size / 24.0f;
		auto pt = [&](float x, float y) { return ImVec2(c.x + (x - 12.0f) * k, c.y + (y - 12.0f) * k); };
		auto line = [&](std::initializer_list<ImVec2> pts, bool closed)
		{
			for (const ImVec2& p : pts)
				dl->PathLineTo(pt(p.x, p.y));
			dl->PathStroke(col, closed ? ImDrawFlags_Closed : 0, th);
		};
		switch (icon)
		{
		case Icon::Shield:
			line({ { 12, 3 }, { 19, 6 }, { 19, 11 }, { 18, 15 }, { 15.5f, 18.5f }, { 12, 21 }, { 8.5f, 18.5f }, { 6, 15 }, { 5, 11 }, { 5, 6 } }, true);
			break;
		case Icon::Anvil:
			line({ { 3, 7 }, { 13, 7 }, { 13.5f, 9 }, { 15, 10.5f }, { 20, 11 }, { 20, 13 }, { 14, 13 }, { 15, 17 }, { 18, 17 }, { 18, 19.5f },
				{ 6, 19.5f }, { 6, 17 }, { 9, 17 }, { 10, 13 }, { 6.5f, 11 }, { 4, 9 } }, true);
			break;
		case Icon::Book:
			line({ { 12, 7 }, { 9, 5.3f }, { 5, 5 }, { 5, 18 }, { 9, 18.3f }, { 12, 20 }, { 15, 18.3f }, { 19, 18 }, { 19, 5 }, { 15, 5.3f } }, true);
			line({ { 12, 7 }, { 12, 20 } }, false);
			break;
		case Icon::Tree:
			line({ { 12, 21 }, { 12, 6 } }, false);
			line({ { 12, 13 }, { 7.4f, 9 } }, false);
			line({ { 12, 13 }, { 16.6f, 9 } }, false);
			dl->AddCircle(pt(12, 4), 2.0f * k, col, 12, th);
			dl->AddCircle(pt(6, 7.5f), 2.0f * k, col, 12, th);
			dl->AddCircle(pt(18, 7.5f), 2.0f * k, col, 12, th);
			break;
		case Icon::Medal:
			dl->AddCircle(pt(12, 14.5f), 6.0f * k, col, 24, th);
			line({ { 8.5f, 9.3f }, { 6, 3 }, { 10, 3 }, { 12, 7.5f }, { 14, 3 }, { 18, 3 }, { 15.5f, 9.3f } }, false);
			break;
		case Icon::Flask:
			line({ { 9, 3 }, { 15, 3 } }, false);
			line({ { 10.5f, 3 }, { 10.5f, 9 }, { 5.2f, 17.5f }, { 5.6f, 20 }, { 7, 21 }, { 17, 21 }, { 18.4f, 20 }, { 18.8f, 17.5f }, { 13.5f, 9 }, { 13.5f, 3 } }, false);
			line({ { 7.6f, 14.5f }, { 16.4f, 14.5f } }, false);
			break;
		case Icon::Hide:
			line({ { 7.5f, 3 }, { 12, 5.2f }, { 16.5f, 3 }, { 18, 7 }, { 21, 9 }, { 18.8f, 14 }, { 19.5f, 19.5f }, { 15, 21 }, { 12, 19.5f },
				{ 9, 21 }, { 4.5f, 19.5f }, { 5.2f, 14 }, { 3, 9 }, { 6, 7 } }, true);
			line({ { 12, 8 }, { 12, 10 } }, false);
			line({ { 12, 12 }, { 12, 14 } }, false);
			line({ { 12, 16 }, { 12, 17.5f } }, false);
			break;
		case Icon::Lock:
			dl->AddRect(pt(5.5f, 11), pt(18.5f, 20), col, 1.5f * k, 0, th);
			dl->PathArcTo(pt(12, 8.5f), 3.8f * k, 3.14159f, 6.28318f, 12);
			dl->PathLineTo(pt(15.8f, 11));
			dl->PathStroke(col, 0, th);
			line({ { 8.2f, 11 }, { 8.2f, 8.5f } }, false);
			break;
		case Icon::Grave:
			dl->PathLineTo(pt(6, 20));
			dl->PathArcTo(pt(12, 10), 6.0f * k, 3.14159f, 6.28318f, 16);
			dl->PathLineTo(pt(18, 20));
			dl->PathStroke(col, 0, th);
			line({ { 3.5f, 20 }, { 20.5f, 20 } }, false);
			line({ { 12, 8 }, { 12, 16 } }, false);
			line({ { 9.3f, 10.6f }, { 14.7f, 10.6f } }, false);
			break;
		case Icon::Cross:
			line({ { 6, 6 }, { 18, 18 } }, false);
			line({ { 18, 6 }, { 6, 18 } }, false);
			break;
		}
	}

	bool Tab(const char* id, Icon icon, const char* label, bool active, uint32_t badge, ImVec2 pos, ImVec2 size)
	{
		ImGui::SetCursorScreenPos(pos);
		const bool pressed = ImGui::InvisibleButton(id, size);
		const bool hovered = ImGui::IsItemHovered();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		// L'onglet actif est plus haut et déborde de 2 px sur la page : il en fait partie.
		const ImVec2 p0(pos.x, active ? pos.y : pos.y + 8.0f);
		const ImVec2 p1(pos.x + size.x, pos.y + size.y + (active ? 2.0f : 0.0f));
		const ImU32 fill = active ? Page() : (hovered ? IM_COL32(78, 55, 36, 255) : kLeatherSoft);
		dl->AddRectFilled(p0, p1, fill, 8.0f, ImDrawFlags_RoundCornersTop);
		// Contour sans trait du bas, pour que l'onglet actif se fonde dans la page.
		dl->PathLineTo(ImVec2(p0.x, p1.y));
		dl->PathArcTo(ImVec2(p0.x + 8, p0.y + 8), 8.0f, 3.14159f, 4.71239f, 8);
		dl->PathArcTo(ImVec2(p1.x - 8, p0.y + 8), 8.0f, 4.71239f, 6.28318f, 8);
		dl->PathLineTo(ImVec2(p1.x, p1.y));
		dl->PathStroke(Gold(), 0, active ? 2.0f : 1.0f);
		if (active)
			dl->AddRectFilled(ImVec2(p0.x + 7, p0.y + 1), ImVec2(p1.x - 7, p0.y + 5), Gold(), 2.0f);

		const ImU32 ink = active ? Ink() : kOnLeather;
		const float midY = (p0.y + p1.y) * 0.5f;
		char badgeTxt[8] = "";
		if (badge > 0u)
			std::snprintf(badgeTxt, sizeof(badgeTxt), badge > 99u ? "99+" : "%u", badge);
		const float badgeW = badge > 0u ? std::max(24.0f, Measure(Type::Small, badgeTxt).x + 12.0f) : 0.0f;
		// Libellé raccourci si l'onglet est étroit : l'icône suffit alors à le reconnaître.
		const float room = size.x - 34.0f - 16.0f - (badge > 0u ? badgeW + 8.0f : 0.0f);
		const std::string shown = Fit(Type::Title, label, room);
		const ImVec2 ts = Measure(Type::Title, shown.c_str());
		const float total = 34.0f + ts.x + (badge > 0u ? badgeW + 8.0f : 0.0f);
		float x = pos.x + (size.x - total) * 0.5f;
		DrawIcon(dl, icon, ImVec2(x + 12.0f, midY), 24.0f, active ? IM_COL32(122, 90, 30, 255) : kGoldLight);
		x += 34.0f;
		Text(dl, Type::Title, ImVec2(x, midY - ts.y * 0.5f), ink, shown.c_str(), true);
		x += ts.x + 8.0f;
		if (badge > 0u)
		{
			dl->AddRectFilled(ImVec2(x, midY - 12), ImVec2(x + badgeW, midY + 12), kSeal, 12.0f);
			TextCenter(dl, Type::Small, x + badgeW * 0.5f, midY - Measure(Type::Small, badgeTxt).y * 0.5f, kSealText, badgeTxt, true);
		}
		return pressed;
	}

	void Gauge(ImDrawList* dl, ImVec2 p0, ImVec2 size, float ratio, ImU32 fill, ImU32 back)
	{
		const float r = size.y * 0.5f;
		const ImVec2 p1(p0.x + size.x, p0.y + size.y);
		dl->AddRectFilled(p0, p1, back, r);
		const float w = size.x * std::clamp(ratio, 0.0f, 1.0f);
		if (w > 1.0f)
			dl->AddRectFilled(p0, ImVec2(p0.x + std::max(w, size.y), p1.y), fill, r);
		dl->AddRect(p0, p1, Gold(), r);
	}

	void Ring(ImDrawList* dl, ImVec2 c, float radius, float thickness, float ratio, ImU32 fill, ImU32 back)
	{
		dl->AddCircle(c, radius, back, 64, thickness);
		ratio = std::clamp(ratio, 0.0f, 1.0f);
		if (ratio <= 0.0f)
			return;
		const float a0 = -1.570796f;
		dl->PathArcTo(c, radius, a0, a0 + ratio * 6.283185f, std::max(4, static_cast<int>(64.0f * ratio)));
		dl->PathStroke(fill, 0, thickness);
	}

	void Medal(ImDrawList* dl, ImVec2 c, float radius, const char* label, bool unlocked)
	{
		if (!unlocked)
		{
			dl->AddCircleFilled(c, radius, IM_COL32(211, 191, 144, 255), 32);
			dl->AddCircle(c, radius, IM_COL32(165, 142, 92, 255), 32, 2.0f);
			DrawIcon(dl, Icon::Lock, c, radius * 0.95f, IM_COL32(117, 96, 58, 255), 1.6f);
			return;
		}
		// Relief par disques concentriques décalés vers la lumière (haut gauche).
		dl->AddCircleFilled(c, radius, IM_COL32(140, 106, 34, 255), 32);
		dl->AddCircleFilled(c, radius * 0.88f, IM_COL32(201, 154, 59, 255), 32);
		dl->AddCircleFilled(ImVec2(c.x - radius * 0.10f, c.y - radius * 0.12f), radius * 0.70f, IM_COL32(222, 182, 92, 255), 32);
		dl->AddCircleFilled(ImVec2(c.x - radius * 0.20f, c.y - radius * 0.24f), radius * 0.42f, IM_COL32(241, 215, 146, 255), 32);
		dl->AddCircle(c, radius * 0.88f, IM_COL32(248, 228, 168, 160), 32, 1.0f);
		if (label != nullptr && label[0] != '\0')
		{
			const ImVec2 ts = Measure(Type::Title, label);
			Text(dl, Type::Title, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), Ink(), label, true);
		}
		else
		{
			DrawIcon(dl, Icon::Medal, c, radius * 1.1f, Ink(), 1.8f);
		}
	}
}

#endif // _WIN32

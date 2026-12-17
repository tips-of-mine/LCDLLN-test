#include "src/client/render/skinned/NpcOutfit.h"

#include <array>

namespace engine::render::skinned
{
	namespace
	{
		/// Mots-clés (minuscules, sans accents) d'une famille d'habit.
		struct OutfitKeywords
		{
			NpcOutfitKind kind;
			std::array<std::string_view, 12> words;
		};

		// Ordre = priorité : « Chef de guerre » est un garde avant d'être un chef,
		// « Maître de forge » un artisan.
		constexpr std::array<OutfitKeywords, 6> kKeywords = { {
			{ NpcOutfitKind::Guard,    { "garde", "guet", "capitaine", "milicien", "milice", "soldat", "sentinelle", "chef de guerre", "patrouille", "legionnaire", "maitre d'armes", "" } },
			{ NpcOutfitKind::Merchant, { "marchand", "aubergiste", "apothicaire", "commer", "colporteur", "tavernier", "banquier", "boutiqu", "negociant", "", "", "" } },
			{ NpcOutfitKind::Artisan,  { "forgeron", "forge", "armurier", "artisan", "charpentier", "tanneur", "menuisier", "tisserand", "mineur", "fossoyeur", "", "" } },
			{ NpcOutfitKind::Clergy,   { "pretre", "chaman", "moine", "clerc", "druide", "oracle", "serviteur de la lune", "", "", "", "", "" } },
			{ NpcOutfitKind::Noble,    { "doyen", "chef", "seigneur", "noble", "maire", "bourgmestre", "", "", "", "", "", "" } },
			{ NpcOutfitKind::Commoner, { "villageois", "habitant", "colon", "paysan", "fermier", "pecheur", "bucheron", "berger", "mendiant", "citoyen", "voyageur", "pelerin" } },
		} };

		/// Première famille dont un mot-clé apparaît dans \p folded, sinon Default.
		NpcOutfitKind Match(const std::string& folded)
		{
			if (folded.empty())
				return NpcOutfitKind::Default;
			for (const OutfitKeywords& k : kKeywords)
				for (std::string_view w : k.words)
					if (!w.empty() && folded.find(w) != std::string::npos)
						return k.kind;
			return NpcOutfitKind::Default;
		}
	}

	std::string FoldFrenchLower(std::string_view text)
	{
		std::string out;
		out.reserve(text.size());
		for (size_t i = 0; i < text.size(); ++i)
		{
			const unsigned char c = static_cast<unsigned char>(text[i]);
			if (c < 0x80u)
			{
				out.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : static_cast<char>(c));
				continue;
			}
			// Lettres accentuées françaises (UTF-8 sur deux octets C3 xx).
			if (c == 0xC3u && i + 1 < text.size())
			{
				const unsigned char d = static_cast<unsigned char>(text[i + 1]);
				char base = 0;
				switch (d)
				{
				case 0xA0: case 0xA2: case 0xA4: case 0x80: case 0x82: case 0x84: base = 'a'; break; // à â ä À Â Ä
				case 0xA7: case 0x87: base = 'c'; break;                                              // ç Ç
				case 0xA8: case 0xA9: case 0xAA: case 0xAB:
				case 0x88: case 0x89: case 0x8A: case 0x8B: base = 'e'; break;                        // è é ê ë
				case 0xAE: case 0xAF: case 0x8E: case 0x8F: base = 'i'; break;                        // î ï
				case 0xB4: case 0xB6: case 0x94: case 0x96: base = 'o'; break;                        // ô ö
				case 0xB9: case 0xBB: case 0xBC: case 0x99: case 0x9B: case 0x9C: base = 'u'; break;  // ù û ü
				default: break;
				}
				if (base != 0)
				{
					out.push_back(base);
					++i;
					continue;
				}
			}
			out.push_back(static_cast<char>(c));
		}
		return out;
	}

	NpcOutfitKind NpcOutfitForRole(std::string_view name, std::string_view role)
	{
		const NpcOutfitKind byRole = Match(FoldFrenchLower(role));
		if (byRole != NpcOutfitKind::Default)
			return byRole;
		return Match(FoldFrenchLower(name));
	}

	std::string NpcOutfitBaseColorPath(NpcOutfitKind kind)
	{
		switch (kind)
		{
		case NpcOutfitKind::Guard:    return "textures/characters/humains/npc/T_Ranger_Guard_BaseColor.png";
		case NpcOutfitKind::Merchant: return "textures/characters/humains/npc/T_Ranger_Merchant_BaseColor.png";
		case NpcOutfitKind::Artisan:  return "textures/characters/humains/npc/T_Ranger_Artisan_BaseColor.png";
		case NpcOutfitKind::Clergy:   return "textures/characters/humains/npc/T_Ranger_Clergy_BaseColor.png";
		case NpcOutfitKind::Noble:    return "textures/characters/humains/npc/T_Ranger_Noble_BaseColor.png";
		case NpcOutfitKind::Commoner: return "textures/characters/humains/npc/T_Ranger_Commoner_BaseColor.png";
		default:                      return std::string();
		}
	}
}

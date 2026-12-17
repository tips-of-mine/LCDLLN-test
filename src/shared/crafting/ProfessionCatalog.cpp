// ProfessionCatalog — implémentation. Voir le header.

#include "src/shared/crafting/ProfessionCatalog.h"

#include "src/shared/core/Config.h"

#include <algorithm>

namespace engine::crafting
{
	namespace
	{
		/// Chemin « base[i] » dans la configuration aplatie.
		std::string At(const std::string& base, size_t i)
		{
			return base + "[" + std::to_string(i) + "]";
		}

		/// Lit un tableau d'identifiants positifs (ex. "professions[0].vendor_ids").
		std::vector<uint32_t> ReadIds(const engine::core::Config& cfg, const std::string& base)
		{
			std::vector<uint32_t> out;
			for (size_t i = 0; cfg.Has(At(base, i)); ++i)
			{
				const int64_t v = cfg.GetInt(At(base, i), 0);
				if (v > 0)
					out.push_back(static_cast<uint32_t>(v));
			}
			return out;
		}

		bool Contains(const std::vector<uint32_t>& ids, uint32_t id)
		{
			return std::find(ids.begin(), ids.end(), id) != ids.end();
		}
	}

	const char* ProfessionRankLabel(uint32_t skillLevel)
	{
		if (skillLevel >= 300u) return "Maître";
		if (skillLevel >= 225u) return "Artisan";
		if (skillLevel >= 150u) return "Expert";
		if (skillLevel >= 75u)  return "Compagnon";
		return "Apprenti";
	}

	bool ProfessionCatalog::LoadProfessionsFromJson(const std::string& jsonText)
	{
		engine::core::Config cfg;
		if (!cfg.LoadFromString(jsonText))
			return false;
		std::vector<ProfessionInfo> loaded;
		for (size_t i = 0; cfg.Has(At("professions", i) + ".key"); ++i)
		{
			const std::string p = At("professions", i);
			ProfessionInfo info;
			info.key = cfg.GetString(p + ".key", "");
			if (info.key.empty())
				continue;
			info.name = cfg.GetString(p + ".name", info.key);
			info.description = cfg.GetString(p + ".description", "");
			info.icon = cfg.GetString(p + ".icon", "");
			info.trainerArchetypes = ReadIds(cfg, p + ".trainer_archetypes");
			info.vendorIds = ReadIds(cfg, p + ".vendor_ids");
			loaded.push_back(std::move(info));
		}
		if (loaded.empty())
			return false;
		m_professions = std::move(loaded);
		return true;
	}

	bool ProfessionCatalog::LoadRecipesFromJson(const std::string& jsonText)
	{
		engine::core::Config cfg;
		if (!cfg.LoadFromString(jsonText))
			return false;
		std::vector<RecipeInfo> loaded;
		for (size_t i = 0; cfg.Has(At("recipes", i) + ".id"); ++i)
		{
			const std::string p = At("recipes", i);
			RecipeInfo r;
			r.id = cfg.GetString(p + ".id", "");
			r.name = cfg.GetString(p + ".name", "");
			r.professionKey = cfg.GetString(p + ".profession", "");
			r.skillRequired = static_cast<uint32_t>(std::max<int64_t>(1, cfg.GetInt(p + ".skill_required", 1)));
			r.outputItemId = static_cast<uint32_t>(std::max<int64_t>(0, cfg.GetInt(p + ".output.item_id", 0)));
			r.outputQuantity = static_cast<uint32_t>(std::max<int64_t>(1, cfg.GetInt(p + ".output.quantity", 1)));
			r.craftTimeSec = static_cast<float>(cfg.GetDouble(p + ".craft_time", 0.0));
			for (size_t k = 0; cfg.Has(At(p + ".ingredients", k) + ".item_id"); ++k)
			{
				const std::string q = At(p + ".ingredients", k);
				r.ingredients.push_back(RecipeIngredientInfo{
					static_cast<uint32_t>(std::max<int64_t>(0, cfg.GetInt(q + ".item_id", 0))),
					static_cast<uint32_t>(std::max<int64_t>(1, cfg.GetInt(q + ".quantity", 1))) });
			}
			if (r.id.empty() || r.professionKey.empty() || r.outputItemId == 0u)
				continue;
			loaded.push_back(std::move(r));
		}
		if (loaded.empty())
			return false;
		std::stable_sort(loaded.begin(), loaded.end(),
			[](const RecipeInfo& a, const RecipeInfo& b) { return a.skillRequired < b.skillRequired; });
		m_recipes = std::move(loaded);
		return true;
	}

	const ProfessionInfo* ProfessionCatalog::Find(std::string_view key) const
	{
		for (const ProfessionInfo& p : m_professions)
			if (p.key == key)
				return &p;
		return nullptr;
	}

	std::vector<const RecipeInfo*> ProfessionCatalog::RecipesOf(std::string_view professionKey) const
	{
		std::vector<const RecipeInfo*> out;
		for (const RecipeInfo& r : m_recipes)
			if (r.professionKey == professionKey)
				out.push_back(&r);
		return out;
	}

	std::vector<const ProfessionInfo*> ProfessionCatalog::TaughtAtVendor(uint32_t vendorId) const
	{
		std::vector<const ProfessionInfo*> out;
		for (const ProfessionInfo& p : m_professions)
			if (Contains(p.vendorIds, vendorId))
				out.push_back(&p);
		return out;
	}

	bool ProfessionCatalog::IsTrainer(uint32_t archetypeId, std::string_view key) const
	{
		const ProfessionInfo* p = Find(key);
		return p != nullptr && Contains(p->trainerArchetypes, archetypeId);
	}
}

// Chutes des joueurs et défis de saut (voir FallTracker.h).

#include "src/shardd/world/FallTracker.h"

#include "src/shared/network/ReplicationTypes.h"
#include "src/shared/platform/FileSystem.h"
#include "src/shared/world/WorldCells.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace engine::server
{
	namespace cells = engine::world::cells;

	bool IsAirborneAnim(uint8_t animState)
	{
		return animState == static_cast<uint8_t>(AvatarAnimState::Jump)
			|| animState == static_cast<uint8_t>(AvatarAnimState::Fall);
	}

	bool IsSwimAnim(uint8_t animState)
	{
		return animState == static_cast<uint8_t>(AvatarAnimState::SwimIdle)
			|| animState == static_cast<uint8_t>(AvatarAnimState::SwimForward);
	}

	FallResult UpdateFall(FallState& state, bool active, uint8_t animState, float x, float y, float z, uint16_t epoch)
	{
		FallResult result{};
		if (!active || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
		{
			state.airborne = false;
			return result;
		}
		if (IsAirborneAnim(animState))
		{
			// Départ (ou téléport en pleine chute : la chute repart de la nouvelle position).
			if (!state.airborne || state.epoch != epoch)
			{
				state.airborne = true;
				state.epoch = epoch;
				state.peakX = x; state.peakY = y; state.peakZ = z;
			}
			else if (y > state.peakY)
			{
				state.peakX = x; state.peakY = y; state.peakZ = z;
			}
			return result;
		}
		if (!state.airborne)
			return result;
		state.airborne = false;
		if (state.epoch != epoch)
			return result; // téléporté entre le départ et l'arrivée : pas de chute
		result.outcome = IsSwimAnim(animState) ? FallOutcome::LandedWater : FallOutcome::LandedGround;
		result.heightMeters = std::max(0.0f, state.peakY - y);
		result.peakX = state.peakX; result.peakY = state.peakY; result.peakZ = state.peakZ;
		return result;
	}

	uint32_t FallDamage(float heightMeters, uint32_t maxHealth)
	{
		if (!std::isfinite(heightMeters) || heightMeters <= kSafeFallMeters || maxHealth == 0u)
			return 0u;
		const double raw = static_cast<double>(heightMeters - kSafeFallMeters) * kDamagePerMeterFraction * maxHealth;
		const double clamped = std::clamp(std::ceil(raw), 1.0, static_cast<double>(maxHealth));
		return static_cast<uint32_t>(clamped);
	}

	bool JumpChallenges::AddFromText(std::string_view json, std::string& outError)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "jump_challenges: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "jump_challenges: schema_version 1 attendu"; return false; }
		std::vector<JumpChallengeSite> added;
		for (int k = 0; k < 64; ++k)
		{
			const std::string b = std::format("challenges[{}].", k);
			if (!c.Has(b + "id")) break;
			JumpChallengeSite s;
			s.id = c.GetString(b + "id", "");
			s.cityId = c.GetString(b + "city", "");
			s.exploitCode = c.GetString(b + "exploit_code", "");
			s.exploitTitle = c.GetString(b + "exploit_title", s.exploitCode);
			s.centerX = c.GetDouble(b + "center_x", 0.0);
			s.centerZ = c.GetDouble(b + "center_z", 0.0);
			s.summitY = c.GetDouble(b + "summit_y", 0.0);
			s.waterY = c.GetDouble(b + "water_y", 0.0);
			s.socleRadiusM = c.GetDouble(b + "socle_radius_m", 0.0);
			s.lakeRadiusM = c.GetDouble(b + "lake_radius_m", 0.0);
			s.boardTipX = c.GetDouble(b + "board_tip_x", 0.0);
			s.boardTipZ = c.GetDouble(b + "board_tip_z", 0.0);
			s.startRadiusM = c.GetDouble(b + "start_radius_m", 0.0);
			const bool finite = std::isfinite(s.centerX) && std::isfinite(s.centerZ) && std::isfinite(s.summitY)
				&& std::isfinite(s.waterY) && std::isfinite(s.boardTipX) && std::isfinite(s.boardTipZ);
			if (s.id.empty() || s.exploitCode.empty() || !finite || s.summitY <= s.waterY
				|| s.socleRadiusM <= 0.0 || s.lakeRadiusM <= s.socleRadiusM || s.startRadiusM <= 0.0)
				continue;
			added.push_back(std::move(s));
		}
		m_sites.insert(m_sites.end(), added.begin(), added.end());
		return true;
	}

	bool JumpChallenges::LoadForCellWorld(const engine::core::Config& config, std::string& outError)
	{
		Clear();
		for (int i = 0; i < cells::kCellMapCount; ++i)
		{
			const std::string rel = "world/" + std::string(cells::WorldIdOf(static_cast<cells::CellMap>(i))) + "/jump_challenges.json";
			const std::string text = engine::platform::FileSystem::ReadAllTextContent(config, rel);
			if (text.empty()) continue;
			std::string err;
			if (!AddFromText(text, err))
			{
				Clear();
				outError = err + " (" + rel + ")";
				return false;
			}
		}
		return true;
	}

	const JumpChallengeSite* JumpChallenges::Match(const FallResult& fall, float x, float z) const
	{
		if (fall.outcome != FallOutcome::LandedWater)
			return nullptr;
		for (const JumpChallengeSite& s : m_sites)
		{
			const double fromTip = std::hypot(fall.peakX - s.boardTipX, fall.peakZ - s.boardTipZ);
			if (fromTip > s.startRadiusM || fall.peakY < s.summitY - kStartBelowSummitM)
				continue;
			const double r = std::hypot(x - s.centerX, z - s.centerZ);
			if (r <= s.socleRadiusM || r > s.lakeRadiusM * kLakeRadiusSlack)
				continue;
			if (fall.heightMeters < kMinHeightFraction * (s.summitY - s.waterY))
				continue;
			return &s;
		}
		return nullptr;
	}
}

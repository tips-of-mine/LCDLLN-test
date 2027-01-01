#pragma once

// METEO.1 — effet de particules (combat_fx.json) associé à un évènement de combat. Les
// évènements sont ceux des sons (CombatAudioCues.h) : image et son partent ensemble.

#include "src/client/audio/CombatAudioCues.h"

#include <string_view>

namespace engine::render
{
	/// Identifiant de l'effet pour le son \p cue ; vide si l'évènement ne se voit pas.
	inline std::string_view CombatFxForCue(std::string_view cue)
	{
		namespace s = engine::audio::combat_sounds;
		if (cue == s::kHitBlade || cue == s::kHitArrow) return "hit_spark";
		if (cue == s::kHitBlunt || cue == s::kHitClaw || cue == s::kPlayerHurt) return "hit_dust";
		if (cue == s::kHitMagic) return "hit_magic";
		if (cue == s::kCrit) return "hit_crit";
		if (cue == s::kDeath) return "death_dust";
		if (cue == s::kSpellCast) return "spell_cast";
		if (cue == s::kSpellRelease) return "spell_release";
		if (cue == s::kSpellFizzle) return "spell_fizzle";
		if (cue == s::kAuraBuff) return "aura_buff";
		if (cue == s::kAuraDebuff) return "aura_debuff";
		return {};
	}
}

// METEO.1 — tests des particules de combat, sur le vrai combat_fx.json.
#include "src/client/audio/CombatAudioCues.h"
#include "src/client/render/CombatFxRules.h"
#include "src/client/render/ParticleSystem.h"
#include "src/shared/core/Config.h"

#include <cmath>
#include <cstdio>

using engine::math::Vec3;
using engine::render::ParticleInstanceGpu;
using engine::render::ParticleSystem;

namespace
{
	int g_failed = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) ++g_failed;
		std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
	}
}

int main()
{
	namespace s = engine::audio::combat_sounds;
	engine::core::Config cfg;
	ParticleSystem p;
	Check(p.Init(cfg), "combat_fx.json lu");

	// Chaque son de combat qui a un effet désigne un effet existant.
	bool all = true;
	for (const auto id : { s::kHitBlade, s::kHitBlunt, s::kHitArrow, s::kHitMagic, s::kHitClaw, s::kCrit, s::kPlayerHurt,
			s::kDeath, s::kSpellCast, s::kSpellRelease, s::kSpellFizzle, s::kAuraBuff, s::kAuraDebuff })
		all = all && p.HasDefinition(engine::render::CombatFxForCue(id));
	Check(all, "chaque evenement de combat a son effet");
	Check(engine::render::CombatFxForCue(s::kWhoosh).empty() && engine::render::CombatFxForCue(s::kHeartbeat).empty(), "coup rate, coeur : aucun effet");
	Check(!p.Spawn("inconnu", Vec3{}), "effet inconnu refuse");

	Check(p.Spawn("hit_spark", Vec3{ 5.0f, 1.0f, 5.0f }) && p.AliveCount() > 0u, "impact : particules emises");
	std::vector<ParticleInstanceGpu> out;
	p.Build(Vec3{ 0.0f, 1.0f, 0.0f }, out);
	bool sorted = out.size() == p.AliveCount(), finite = true;
	float prev = 1e9f;
	for (const auto& g : out)
	{
		const float d = std::hypot(g.positionSize[0], g.positionSize[1] - 1.0f, g.positionSize[2]);
		sorted = sorted && d <= prev + 1e-4f;
		prev = d;
		finite = finite && std::isfinite(d) && g.positionSize[3] >= 0.0f;
	}
	Check(sorted && finite, "triees de la plus lointaine a la plus proche");
	const float before = out[0].positionSize[0];
	p.Translate(-10000.0f, 0.0f);
	p.Build(Vec3{ -10000.0f, 1.0f, 0.0f }, out);
	Check(std::fabs(out[0].positionSize[0] + 10000.0f - before) < 0.01f, "suit l'origine flottante");
	for (int i = 0; i < 600; ++i) p.Tick(1.0f / 60.0f);
	Check(p.AliveCount() == 0u, "toutes les particules finissent");

	// Réserve fixe : jamais dépassée.
	for (int i = 0; i < 500; ++i) (void)p.Spawn("hit_spark", Vec3{});
	Check(p.AliveCount() == ParticleSystem::kMaxParticles, "reserve bornee");
	p.Tick(1.0f / 60.0f);
	Check(p.AliveCount() <= ParticleSystem::kMaxParticles, "reserve bornee apres simulation");
	p.Clear();
	Check(p.AliveCount() == 0u, "vidage");
	Check(!p.LoadFromText("{") && !p.LoadFromText("{\"emitters\":[]}"), "fichiers invalides refuses");

	std::printf(g_failed == 0 ? "[ALL OK] ParticleSystemTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}

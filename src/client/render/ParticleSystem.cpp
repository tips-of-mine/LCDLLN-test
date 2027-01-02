// METEO.1 — voir ParticleSystem.h.
#include "src/client/render/ParticleSystem.h"

#include "src/shared/core/Config.h"
#include "src/shared/core/Log.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace engine::render
{
	namespace
	{
		constexpr size_t kMaxEmitters = 64;
	}

	bool ParticleSystem::Init(const engine::core::Config& config)
	{
		const std::string path = config.GetString("paths.content", "game/data") + "/particles/combat_fx.json";
		std::ifstream in(path, std::ios::binary);
		std::ostringstream text;
		if (in)
			text << in.rdbuf();
		if (!in || !LoadFromText(text.str()))
		{
			LOG_WARN(Render, "[ParticleSystem] {} absent ou invalide : coups et sorts sans particules", path);
			return false;
		}
		LOG_INFO(Render, "[ParticleSystem] {} effet(s) charge(s)", m_definitions.size());
		return true;
	}

	bool ParticleSystem::LoadFromText(std::string_view json)
	{
		engine::core::Config cfg;
		if (!cfg.LoadFromString(json))
			return false;
		Clear(); // les particules vivantes pointent vers les anciennes définitions
		m_definitions.clear();
		for (size_t i = 0; cfg.Has("emitters[" + std::to_string(i) + "].id"); ++i)
		{
			const std::string b = "emitters[" + std::to_string(i) + "].";
			const auto num = [&](const std::string& key, float fallback) {
				return static_cast<float>(cfg.GetDouble(b + key, static_cast<double>(fallback)));
			};
			ParticleEmitterDefinition d;
			d.id = cfg.GetString(b + "id", "");
			d.count = static_cast<uint32_t>(std::clamp<int64_t>(cfg.GetInt(b + "count", 0), 0, 256));
			d.durationSeconds = std::clamp(num("duration_s", 0.0f), 0.0f, 10.0f);
			d.lifetimeMin = std::clamp(num("lifetime_min_s", d.lifetimeMin), 0.02f, 10.0f);
			d.lifetimeMax = std::clamp(num("lifetime_max_s", d.lifetimeMax), d.lifetimeMin, 10.0f);
			d.startSize = std::max(0.0f, num("start_size_m", d.startSize));
			d.endSize = std::max(0.0f, num("end_size_m", d.endSize));
			d.spawnRadius = std::max(0.0f, num("spawn_radius_m", d.spawnRadius));
			d.speedMin = num("speed_min", d.speedMin);
			d.speedMax = std::max(d.speedMin, num("speed_max", d.speedMax));
			d.upSpeed = num("up_speed", d.upSpeed);
			d.gravity = num("gravity", d.gravity);
			d.drag = std::max(0.0f, num("drag", d.drag));
			d.stretch = std::max(0.0f, num("stretch_s", d.stretch));
			d.fadeIn = std::clamp(num("fade_in", d.fadeIn), 0.0f, 0.95f);
			d.glow = std::clamp(num("glow", d.glow), 0.0f, 1.0f);
			for (int c = 0; c < 4; ++c)
			{
				d.colorStart[c] = std::max(0.0f, num("color_start[" + std::to_string(c) + "]", d.colorStart[c]));
				d.colorEnd[c] = std::max(0.0f, num("color_end[" + std::to_string(c) + "]", d.colorEnd[c]));
			}
			if (d.id.empty() || d.count == 0u)
			{
				LOG_WARN(Render, "[ParticleSystem] emitters[{}] ignore (id ou count manquant)", i);
				continue;
			}
			m_definitions[d.id] = d;
		}
		return !m_definitions.empty();
	}

	void ParticleSystem::Clear()
	{
		m_pool.resize(kMaxParticles);
		m_emitters.clear();
		m_emitters.reserve(kMaxEmitters);
		m_alive = 0;
	}

	bool ParticleSystem::Spawn(std::string_view id, const engine::math::Vec3& position, float scale,
		const engine::math::Vec3& drift)
	{
		const auto it = m_definitions.find(std::string(id));
		if (it == m_definitions.end())
			return false;
		Emitter e;
		e.definition = &it->second;
		e.position = position;
		e.drift = drift;
		e.scale = std::clamp(scale, 0.1f, 10.0f);
		if (it->second.durationSeconds <= 0.0f)
			for (uint32_t i = 0; i < it->second.count; ++i)
				Emit(e);
		else if (m_emitters.size() < kMaxEmitters)
			m_emitters.push_back(e);
		return true;
	}

	void ParticleSystem::Emit(const Emitter& e)
	{
		if (m_alive >= m_pool.size())
			return; // tampon plein : l'effet est simplement moins fourni
		const ParticleEmitterDefinition& d = *e.definition;
		// Direction uniforme sur la sphère.
		const float y = Range(-1.0f, 1.0f);
		const float a = Range(0.0f, 6.28318530718f);
		const float r = std::sqrt(std::max(0.0f, 1.0f - y * y));
		const engine::math::Vec3 dir{ r * std::cos(a), y, r * std::sin(a) };
		Particle& p = m_pool[m_alive++];
		p.definition = &d;
		p.scale = e.scale;
		p.position = e.position + dir * (d.spawnRadius * e.scale * NextRandom());
		p.velocity = dir * (Range(d.speedMin, d.speedMax) * e.scale);
		p.velocity.y += d.upSpeed * e.scale;
		p.velocity = p.velocity + e.drift;
		p.age = 0.0f;
		p.lifetime = Range(d.lifetimeMin, d.lifetimeMax);
	}

	void ParticleSystem::Tick(float dt)
	{
		if (!(dt > 0.0f))
			return;
		dt = std::min(dt, 0.1f); // image longue : pas de saut
		for (uint32_t i = 0; i < m_alive;)
		{
			Particle& p = m_pool[i];
			p.age += dt;
			if (p.age >= p.lifetime)
			{
				p = m_pool[--m_alive]; // la dernière vivante prend la place
				continue;
			}
			p.velocity.y -= p.definition->gravity * dt;
			p.velocity = p.velocity * std::exp(-p.definition->drag * dt);
			p.position = p.position + p.velocity * dt;
			++i;
		}
		for (size_t i = 0; i < m_emitters.size();)
		{
			Emitter& e = m_emitters[i];
			e.age += dt;
			const float share = std::min(1.0f, e.age / e.definition->durationSeconds);
			const uint32_t due = static_cast<uint32_t>(std::ceil(share * static_cast<float>(e.definition->count)));
			for (; e.emitted < due; ++e.emitted)
				Emit(e);
			if (e.emitted >= e.definition->count)
			{
				m_emitters[i] = m_emitters.back();
				m_emitters.pop_back();
				continue;
			}
			++i;
		}
	}

	void ParticleSystem::Build(const engine::math::Vec3& eye, std::vector<ParticleInstanceGpu>& out) const
	{
		out.clear();
		out.reserve(m_alive);
		for (uint32_t i = 0; i < m_alive; ++i)
		{
			const Particle& p = m_pool[i];
			const ParticleEmitterDefinition& d = *p.definition;
			const float t = std::clamp(p.age / p.lifetime, 0.0f, 1.0f);
			ParticleInstanceGpu g{};
			g.positionSize[0] = p.position.x;
			g.positionSize[1] = p.position.y;
			g.positionSize[2] = p.position.z;
			g.positionSize[3] = (d.startSize + (d.endSize - d.startSize) * t) * p.scale;
			for (int c = 0; c < 4; ++c)
				g.color[c] = d.colorStart[c] + (d.colorEnd[c] - d.colorStart[c]) * t;
			if (d.fadeIn > 0.0f)
				g.color[3] *= std::min(1.0f, t / d.fadeIn);
			g.velocityGlow[0] = p.velocity.x * d.stretch;
			g.velocityGlow[1] = p.velocity.y * d.stretch;
			g.velocityGlow[2] = p.velocity.z * d.stretch;
			g.velocityGlow[3] = d.glow;
			out.push_back(g);
		}
		const auto dist2 = [&eye](const ParticleInstanceGpu& g) {
			const float dx = g.positionSize[0] - eye.x, dy = g.positionSize[1] - eye.y, dz = g.positionSize[2] - eye.z;
			return dx * dx + dy * dy + dz * dz;
		};
		std::sort(out.begin(), out.end(), [&](const auto& a, const auto& b) { return dist2(a) > dist2(b); });
	}

	void ParticleSystem::Translate(float dx, float dz)
	{
		for (uint32_t i = 0; i < m_alive; ++i)
		{
			m_pool[i].position.x += dx;
			m_pool[i].position.z += dz;
		}
		for (Emitter& e : m_emitters)
		{
			e.position.x += dx;
			e.position.z += dz;
		}
	}

	float ParticleSystem::NextRandom()
	{
		m_rng = m_rng * 1664525u + 1013904223u;
		return static_cast<float>(m_rng >> 8) / static_cast<float>(1u << 24);
	}
}

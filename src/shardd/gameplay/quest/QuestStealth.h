#pragma once

// Règles de l'infiltration (lot 3 bis du 09/12/2026, docs/world/QUETES.md §13).
//
// Décisions du propriétaire (09/12/2026) :
//   - un garde voit dans un CÔNE devant lui (Q4 a), pas dans un cercle ;
//   - accroupi, le joueur n'est vu qu'à la MOITIÉ de la portée (Q5 a) ;
//   - une jauge d'alerte monte tant que le joueur est vu ; pleine au bout de 3 s, le garde
//     l'a repéré et l'attaque — le joueur peut se défendre (Q6 a) ;
//   - « tant qu'il n'y a pas une alerte générale, ce n'est pas perdu » : la quête n'échoue que
//     si le garde qui a repéré le joueur est encore vivant kAlarmDelayMs plus tard (il a donné
//     l'alarme), ou si un SECOND garde repère quelqu'un pendant ce temps (C2).
//
// Module pur, sans état global ; testé par quest_stealth_tests.

#include <cstdint>

namespace engine::server
{
	/// Vrai si la cible (tx, tz) est dans le cône de vision d'un garde placé en (gx, gz) qui
	/// regarde vers \p yawRadians (convention des créatures du shard : 0 = +Z, π/2 = +X).
	/// \param visionDegrees ouverture TOTALE du cône (120 = 60° de chaque côté ; ≥ 360 : cercle)
	/// \param rangeMeters   portée de vue ; une cible à moins de 0,5 m est toujours vue
	bool InVisionCone(float gx, float gz, float yawRadians, float visionDegrees, float rangeMeters, float tx, float tz);

	/// Portée de vue effective d'un garde sur un joueur debout ou accroupi (moitié).
	float StealthRange(float rangeMeters, bool crouched);

	/// Jauge d'alerte d'UN joueur auprès d'UN garde : monte tant qu'il est vu, redescend sinon.
	class StealthGauge final
	{
	public:
		/// Durée (ms) dans le cône pour être repéré, et pour que la jauge retombe à zéro.
		static constexpr uint32_t kFillMs = 3000;
		static constexpr uint32_t kDrainMs = 3000;

		/// Fait avancer la jauge de \p dtMs. \return vrai l'unique fois où elle devient pleine
		/// (joueur repéré). Une jauge pleine le reste jusqu'à Reset().
		bool Update(uint32_t dtMs, bool seen);
		void Reset() { m_level = 0.0f; m_detected = false; }

		/// Niveau [0, 1].
		float Level() const { return m_level; }
		bool Detected() const { return m_detected; }

	private:
		float m_level = 0.0f;
		bool m_detected = false;
	};

	/// État d'alerte d'une zone gardée.
	enum class ZoneAlertState : uint8_t
	{
		Calm = 0,     ///< personne n'a été repéré
		Raised = 1,   ///< un garde a repéré quelqu'un et va donner l'alarme
		General = 2,  ///< alerte générale : les infiltrations de la zone ont échoué
	};

	/// Alerte d'UNE zone gardée (un exemplaire par zone et par carte ou exemplaire d'instance).
	class ZoneAlert final
	{
	public:
		/// Délai (ms) entre le repérage et l'alarme : le temps laissé au joueur pour faire taire
		/// le garde.
		static constexpr uint64_t kAlarmDelayMs = 8000;
		/// Durée (ms) de l'alerte générale avant le retour au calme (les gardes se rassurent).
		static constexpr uint64_t kGeneralMs = 30000;

		/// Le garde \p guardKey vient de repérer un joueur. \return vrai si cela déclenche
		/// l'alerte générale (un autre garde avait déjà repéré quelqu'un).
		bool OnDetected(uint64_t guardKey, uint64_t nowMs);

		/// À appeler régulièrement. \param raiserAlive le garde qui a repéré est encore vivant.
		/// \return vrai l'unique fois où l'alerte générale est donnée par le délai écoulé.
		/// Un garde abattu à temps ramène la zone au calme ; l'alerte générale retombe d'elle-
		/// même après kGeneralMs.
		bool Update(uint64_t nowMs, bool raiserAlive);

		ZoneAlertState State() const { return m_state; }
		/// Garde qui a repéré (État Raised), 0 sinon.
		uint64_t Raiser() const { return m_raiser; }
		/// Secondes avant l'alarme (État Raised), 0 sinon ; arrondi au-dessus.
		uint32_t SecondsToAlarm(uint64_t nowMs) const;

	private:
		ZoneAlertState m_state = ZoneAlertState::Calm;
		uint64_t m_raiser = 0;
		uint64_t m_sinceMs = 0;
	};
}

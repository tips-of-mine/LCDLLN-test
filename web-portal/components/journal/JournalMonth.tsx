// LAUNCHER.21 — Journal des versions d'un mois (page /roadmap, ancre #journal).
// Affiche chaque version publiée et TOUTES ses modifications (suivi global) ;
// les modifications internes portent le badge « interne ». Les compteurs de
// version repartent de 0 chaque mois, comme ce journal (docs/VERSIONING.md).
import Link from "next/link";
import { fetchJournalMonth, fetchJournalMonths, monthLabel } from "@/lib/releaseJournal";

export default async function JournalMonth({ month }: { month?: string }) {
  const months = await fetchJournalMonths();
  if (months.length === 0) return null;
  const current = month && months.includes(month) ? month : months[0];
  const entries = await fetchJournalMonth(current);
  return (
    <section id="journal" style={{ marginTop: "2.5rem" }}>
      <div className="wp-section-title">Journal de {monthLabel(current)}</div>
      <div className="wp-section-sub" style={{ display: "flex", gap: 12, flexWrap: "wrap" }}>
        {months.map((m) => (
          <Link key={m} href={`/roadmap?mois=${m}#journal`} style={{ fontWeight: m === current ? 700 : 400 }}>
            {monthLabel(m)}
          </Link>
        ))}
      </div>
      {entries.length === 0 && <p style={{ color: "var(--ln-muted)" }}>Aucune version publiée ce mois-ci.</p>}
      {entries.map((e) => (
        <div key={e.build} className="wp-card" style={{ marginBottom: 12 }}>
          <div style={{ display: "flex", gap: 10, alignItems: "baseline", flexWrap: "wrap" }}>
            <h3 style={{ margin: 0, fontFamily: "var(--font-display)", color: "var(--ln-accent)" }}>{e.version}</h3>
            <span style={{ fontSize: 13, color: "var(--ln-muted)" }}>
              {e.date} · build {e.build} · canal {e.channel}
            </span>
          </div>
          <ul style={{ margin: "8px 0 0", paddingLeft: 18 }}>
            {e.notes.map((n, i) => (
              <li key={i} style={{ margin: "4px 0", opacity: n.internal ? 0.7 : 1 }}>
                <strong>{n.domain}</strong> : {n.text}
                {n.important && <span className="wp-badge active" style={{ marginLeft: 8 }}>Mise à jour importante</span>}
                {n.internal && <span className="wp-badge planned" style={{ marginLeft: 8 }}>interne</span>}
              </li>
            ))}
          </ul>
        </div>
      ))}
    </section>
  );
}

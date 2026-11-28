// LAUNCHER.21 — 5 dernières modifications visibles par les joueurs (accueil du portail).
// Mêmes entrées que le panneau « Journal des versions » du launcher.
import Link from "next/link";
import { fetchLatestNotes } from "@/lib/releaseJournal";

export default async function JournalLatest() {
  const items = await fetchLatestNotes();
  if (items.length === 0) return null;
  return (
    <>
      <div className="wp-section-title">Dernières mises à jour</div>
      <div className="wp-section-sub">
        Les cinq dernières nouveautés publiées. <Link href="/roadmap#journal">Voir le journal complet</Link>
      </div>
      <div className="wp-card" style={{ marginBottom: "2rem" }}>
        {items.map((it, i) => (
          <div key={`${it.version}-${i}`} style={{ padding: "8px 0", borderTop: i ? "1px solid rgba(255,255,255,.06)" : "none" }}>
            <div style={{ fontSize: 12, color: "var(--ln-muted)" }}>
              {it.date} · {it.version} · {it.domain}
            </div>
            <div style={{ fontSize: 15 }}>{it.text}</div>
          </div>
        ))}
      </div>
    </>
  );
}

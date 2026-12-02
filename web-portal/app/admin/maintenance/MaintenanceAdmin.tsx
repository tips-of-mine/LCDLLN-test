'use client'

// Planification des maintenances : début et fin saisis en heure locale du navigateur
// (envoyés en UTC), message facultatif, actualité d'annonce créée par défaut.
import { useState, useTransition } from 'react'
import { useRouter } from 'next/navigation'
import type { MaintenanceWindow } from '@/lib/maintenance'

const MESSAGE_MAX = 300

/** Date ISO UTC → texte en heure de Paris. */
function paris(iso: string): string {
  return new Intl.DateTimeFormat('fr-FR', {
    timeZone: 'Europe/Paris', weekday: 'short', day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit',
  }).format(new Date(iso))
}

/** Valeur d'un champ datetime-local (heure locale) → ISO UTC ; null si vide ou invalide. */
function localToIso(v: string): string | null {
  if (!v) return null
  const d = new Date(v)
  return Number.isNaN(d.getTime()) ? null : d.toISOString()
}

export default function MaintenanceAdmin({ upcoming, past }: { upcoming: MaintenanceWindow[]; past: MaintenanceWindow[] }) {
  const router = useRouter()
  const [isPending, startTransition] = useTransition()
  const [starts, setStarts] = useState('')
  const [ends, setEnds] = useState('')
  const [message, setMessage] = useState('')
  const [news, setNews] = useState(true)
  const [error, setError] = useState<string | null>(null)

  async function handleCreate(e: React.FormEvent) {
    e.preventDefault()
    setError(null)
    const s = localToIso(starts)
    const f = localToIso(ends)
    if (!s || !f) { setError('Début et fin requis'); return }
    const res = await fetch('/api/admin/maintenance', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ starts_at: s, ends_at: f, message: message.trim(), news }),
    })
    if (!res.ok) {
      const data = await res.json().catch(() => ({})) as { error?: string }
      setError(data.error ?? 'Erreur serveur')
      return
    }
    setStarts(''); setEnds(''); setMessage('')
    startTransition(() => router.refresh())
  }

  async function handleDelete(w: MaintenanceWindow) {
    const extra = w.news_id ? " L'actualité d'annonce sera supprimée aussi." : ''
    if (!window.confirm(`Annuler la maintenance du ${paris(w.starts_at)} ?${extra}`)) return
    setError(null)
    const res = await fetch(`/api/admin/maintenance/${w.id}`, { method: 'DELETE' })
    if (!res.ok) {
      const data = await res.json().catch(() => ({})) as { error?: string }
      setError(data.error ?? 'Erreur serveur')
      return
    }
    startTransition(() => router.refresh())
  }

  const input: React.CSSProperties = {
    background: 'rgba(255,255,255,.06)', border: '1px solid rgba(255,255,255,.12)', borderRadius: 6,
    color: 'var(--ln-text)', padding: '6px 10px', fontSize: 13, boxSizing: 'border-box',
  }
  const label: React.CSSProperties = { fontSize: 12, color: 'var(--ln-muted)', display: 'block', marginBottom: 4 }
  const now = Date.now()

  return (
    <>
      {error && (
        <div className="wp-card" style={{ borderColor: 'rgba(220,50,50,.5)', color: '#e05050', marginBottom: '1rem', padding: '0.75rem 1rem' }}>
          {error}
        </div>
      )}

      <div className="wp-card" style={{ marginBottom: '1.5rem', borderColor: 'rgba(232,165,92,.35)' }}>
        <form onSubmit={handleCreate} style={{ display: 'flex', flexDirection: 'column', gap: 10 }}>
          <div style={{ display: 'flex', gap: 12, flexWrap: 'wrap' }}>
            <div>
              <label style={label}>Début * (heure de ton navigateur)</label>
              <input type="datetime-local" style={input} value={starts} onChange={e => setStarts(e.target.value)} required />
            </div>
            <div>
              <label style={label}>Fin *</label>
              <input type="datetime-local" style={input} value={ends} onChange={e => setEnds(e.target.value)} required />
            </div>
          </div>
          <div>
            <label style={label}>Message (facultatif, {message.length}/{MESSAGE_MAX}) — affiché dans le launcher et le bandeau</label>
            <input style={{ ...input, width: '100%' }} value={message} maxLength={MESSAGE_MAX}
              onChange={e => setMessage(e.target.value)} placeholder="Mise à jour du serveur" />
          </div>
          <label style={{ fontSize: 13, display: 'flex', gap: 8, alignItems: 'center' }}>
            <input type="checkbox" checked={news} onChange={e => setNews(e.target.checked)} />
            Publier une actualité d&apos;annonce (portail et launcher)
          </label>
          <div>
            <button type="submit" className="wp-badge done" style={{ cursor: 'pointer', border: 'none', padding: '6px 14px', fontSize: 13 }} disabled={isPending}>
              Planifier
            </button>
          </div>
        </form>
      </div>

      <div className="wp-section-title">À venir et en cours ({upcoming.length})</div>
      {upcoming.length === 0 && <div className="wp-card" style={{ color: 'var(--ln-muted)' }}>Aucune maintenance planifiée.</div>}
      {upcoming.map(w => {
        const active = Date.parse(w.starts_at) <= now
        return (
          <div key={w.id} className="wp-card" style={{ marginBottom: '0.75rem', display: 'flex', justifyContent: 'space-between', gap: 12, flexWrap: 'wrap' }}>
            <div>
              <span className={active ? 'wp-badge active' : 'wp-badge planned'}>{active ? 'En cours' : 'Prévue'}</span>
              <span style={{ marginLeft: 8 }}>{paris(w.starts_at)} → {paris(w.ends_at)}</span>
              {w.message && <div style={{ fontSize: 13, color: 'var(--ln-muted)', marginTop: 4 }}>{w.message}</div>}
              {w.news_id && <div style={{ fontSize: 12, color: 'var(--ln-muted)', marginTop: 4 }}>Actualité d&apos;annonce publiée</div>}
            </div>
            <button className="wp-badge" style={{ cursor: 'pointer', border: 'none', padding: '4px 10px', fontSize: 12, background: 'rgba(200,50,50,.2)', color: '#e05050' }}
              disabled={isPending} onClick={() => handleDelete(w)}>
              {active ? 'Terminer' : 'Annuler'}
            </button>
          </div>
        )
      })}

      {past.length > 0 && (
        <>
          <div className="wp-section-title" style={{ marginTop: '1.5rem' }}>Terminées (10 dernières)</div>
          {past.map(w => (
            <div key={w.id} className="wp-card" style={{ marginBottom: '0.5rem', fontSize: 13, color: 'var(--ln-muted)' }}>
              {paris(w.starts_at)} → {paris(w.ends_at)}{w.message ? ` — ${w.message}` : ''}
            </div>
          ))}
        </>
      )}
    </>
  )
}

'use client'

// Bandeau de maintenance en haut de toutes les pages du portail : plage en cours ou
// prochaine (14 jours), lue sur /api/server-status (rafraîchie toutes les 60 s).
// Rien n'est affiché sans maintenance annoncée ou si l'API ne répond pas.
import { useEffect, useState } from 'react'

type Window = { start: string; end: string; active: boolean; message: string }

function fmt(iso: string, withDay: boolean): string {
  return new Intl.DateTimeFormat('fr-FR', withDay
    ? { timeZone: 'Europe/Paris', weekday: 'long', day: 'numeric', month: 'long', hour: '2-digit', minute: '2-digit' }
    : { timeZone: 'Europe/Paris', hour: '2-digit', minute: '2-digit' }).format(new Date(iso))
}

export default function MaintenanceBanner() {
  const [w, setW] = useState<Window | null>(null)

  useEffect(() => {
    let stop = false
    async function load() {
      try {
        const res = await fetch('/api/server-status', { cache: 'no-store' })
        const data = await res.json() as { window?: Window }
        if (!stop) setW(data.window ?? null)
      } catch {
        if (!stop) setW(null)
      }
    }
    void load()
    const timer = setInterval(load, 60_000)
    return () => { stop = true; clearInterval(timer) }
  }, [])

  if (!w) return null
  // Jours comparés en heure de Paris, comme l'affichage (pas dans le fuseau du visiteur).
  const parisDay = (iso: string) =>
    new Intl.DateTimeFormat('fr-FR', { timeZone: 'Europe/Paris', dateStyle: 'short' }).format(new Date(iso))
  const sameDay = parisDay(w.start) === parisDay(w.end)
  const text = w.active
    ? `Maintenance en cours jusqu'${sameDay ? 'à ' + fmt(w.end, false) : 'au ' + fmt(w.end, true)}`
    : `Maintenance prévue le ${fmt(w.start, true)} jusqu'${sameDay ? 'à ' + fmt(w.end, false) : 'au ' + fmt(w.end, true)}`
  return (
    <div role="status" style={{
      background: w.active ? 'rgba(220,140,40,.22)' : 'rgba(232,165,92,.12)',
      borderBottom: '1px solid rgba(232,165,92,.35)', color: 'var(--ln-text)',
      padding: '8px 16px', textAlign: 'center', fontSize: 14,
    }}>
      <strong>{text}</strong>{w.message ? ` — ${w.message}` : ''}
    </div>
  )
}

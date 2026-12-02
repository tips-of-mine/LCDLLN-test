'use client'

// Administration des actualités : créer, modifier, publier / dépublier, supprimer.
// Les actualités publiées apparaissent sur l'accueil, sur /actualites et dans le
// launcher (5 dernières).
import { useState, useTransition } from 'react'
import { useRouter } from 'next/navigation'
import type { NewsItem } from '@/lib/news'

const TITLE_MAX = 120
const BODY_MAX = 1000
const IMAGES_MAX = 4

type FormValues = { title: string; body: string; link_url: string; published: boolean }

const emptyForm: FormValues = { title: '', body: '', link_url: '', published: false }

function itemToForm(item: NewsItem): FormValues {
  return { title: item.title, body: item.body, link_url: item.link_url ?? '', published: item.published }
}

function formToBody(f: FormValues) {
  return { title: f.title.trim(), body: f.body.trim(), link_url: f.link_url.trim(), published: f.published }
}

export default function NewsAdmin({ items: initialItems }: { items: NewsItem[] }) {
  const router = useRouter()
  const [isPending, startTransition] = useTransition()
  const [items, setItems] = useState<NewsItem[]>(initialItems)
  const [showAddForm, setShowAddForm] = useState(false)
  const [addForm, setAddForm] = useState<FormValues>(emptyForm)
  const [editingId, setEditingId] = useState<number | null>(null)
  const [editForm, setEditForm] = useState<FormValues>(emptyForm)
  const [error, setError] = useState<string | null>(null)

  async function refreshItems() {
    const res = await fetch('/api/admin/news')
    if (res.ok) setItems(await res.json() as NewsItem[])
  }

  async function send(url: string, method: string, body?: unknown): Promise<boolean> {
    setError(null)
    const res = await fetch(url, {
      method,
      headers: body ? { 'Content-Type': 'application/json' } : undefined,
      body: body ? JSON.stringify(body) : undefined,
    })
    if (!res.ok) {
      const data = await res.json().catch(() => ({})) as { error?: string }
      setError(data.error ?? 'Erreur serveur')
      return false
    }
    startTransition(() => {
      router.refresh()
      void refreshItems()
    })
    return true
  }

  async function handleAdd(e: React.FormEvent) {
    e.preventDefault()
    if (await send('/api/admin/news', 'POST', formToBody(addForm))) {
      setAddForm(emptyForm)
      setShowAddForm(false)
    }
  }

  async function handleEdit(e: React.FormEvent, id: number) {
    e.preventDefault()
    if (await send(`/api/admin/news/${id}`, 'PATCH', formToBody(editForm))) setEditingId(null)
  }

  async function togglePublished(item: NewsItem) {
    await send(`/api/admin/news/${item.id}`, 'PATCH', formToBody({ ...itemToForm(item), published: !item.published }))
  }

  // Envoi d'une image (PNG ou JPEG, 2 Mo) ; contrôles définitifs côté serveur.
  async function handleUpload(item: NewsItem, file: File | undefined) {
    if (!file) return
    const form = new FormData()
    form.append('image', file)
    setError(null)
    const res = await fetch(`/api/admin/news/${item.id}/images`, { method: 'POST', body: form })
    if (!res.ok) {
      const data = await res.json().catch(() => ({})) as { error?: string }
      setError(data.error ?? "Erreur lors de l'envoi de l'image")
      return
    }
    startTransition(() => {
      router.refresh()
      void refreshItems()
    })
  }

  async function handleDeleteImage(item: NewsItem, imageId: number) {
    if (!window.confirm('Retirer cette image ?')) return
    await send(`/api/admin/news/${item.id}/images/${imageId}`, 'DELETE')
  }

  async function handleDelete(item: NewsItem) {
    if (!window.confirm(`Supprimer « ${item.title} » ? Cette action est irréversible.`)) return
    await send(`/api/admin/news/${item.id}`, 'DELETE')
  }

  const button = (extra?: React.CSSProperties): React.CSSProperties =>
    ({ cursor: 'pointer', border: 'none', padding: '4px 10px', fontSize: 12, ...extra })

  return (
    <>
      <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: '1rem', flexWrap: 'wrap', gap: 8 }}>
        <div className="wp-section-title" style={{ margin: 0 }}>Actualités ({items.length})</div>
        <button
          className="wp-badge active"
          style={button({ padding: '6px 14px', fontSize: 13 })}
          onClick={() => { setShowAddForm(!showAddForm); setError(null) }}
        >
          {showAddForm ? 'Annuler' : '+ Nouvelle actualité'}
        </button>
      </div>

      {error && (
        <div className="wp-card" style={{ borderColor: 'rgba(220,50,50,.5)', color: '#e05050', marginBottom: '1rem', padding: '0.75rem 1rem' }}>
          {error}
        </div>
      )}

      {showAddForm && (
        <div className="wp-card" style={{ marginBottom: '1.5rem', borderColor: 'rgba(232,165,92,.35)' }}>
          <form onSubmit={handleAdd} style={{ display: 'flex', flexDirection: 'column', gap: 10 }}>
            <NewsFormFields form={addForm} onChange={setAddForm} />
            <div style={{ display: 'flex', gap: 8 }}>
              <button type="submit" className="wp-badge done" style={button({ padding: '6px 14px', fontSize: 13 })} disabled={isPending}>
                Créer
              </button>
            </div>
          </form>
        </div>
      )}

      {items.length === 0 && (
        <div className="wp-card" style={{ textAlign: 'center', color: 'var(--ln-muted)' }}>Aucune actualité.</div>
      )}

      {items.map(item => (
        <div key={item.id} className="wp-card" style={{ marginBottom: '0.75rem' }}>
          {editingId === item.id ? (
            <form onSubmit={e => handleEdit(e, item.id)} style={{ display: 'flex', flexDirection: 'column', gap: 10 }}>
              <NewsFormFields form={editForm} onChange={setEditForm} />
              <div style={{ display: 'flex', gap: 8 }}>
                <button type="submit" className="wp-badge done" style={button()} disabled={isPending}>Enregistrer</button>
                <button type="button" className="wp-badge planned" style={button()} onClick={() => { setEditingId(null); setError(null) }}>
                  Annuler
                </button>
              </div>
            </form>
          ) : (
            <div style={{ display: 'flex', justifyContent: 'space-between', gap: 12, flexWrap: 'wrap' }}>
              <div style={{ flex: '1 1 320px' }}>
                <div style={{ fontSize: 12, color: 'var(--ln-muted)' }}>
                  <span className={item.published ? 'wp-badge done' : 'wp-badge planned'}>
                    {item.published ? 'Publiée' : 'Brouillon'}
                  </span>
                  {item.published_at && <> · {item.published_at}</>}
                  {item.link_url && <> · lien : {item.link_url}</>}
                </div>
                <div style={{ fontWeight: 600, marginTop: 6 }}>{item.title}</div>
                <div style={{ fontSize: 13, color: 'var(--ln-muted)', marginTop: 4, whiteSpace: 'pre-wrap' }}>{item.body}</div>
                <div style={{ display: 'flex', gap: 8, flexWrap: 'wrap', marginTop: 8, alignItems: 'flex-end' }}>
                  {item.images.map(img => (
                    <div key={img.id} style={{ textAlign: 'center' }}>
                      {/* eslint-disable-next-line @next/next/no-img-element -- aperçu d'administration */}
                      <img src={img.url} alt="" style={{ height: 64, width: 'auto', maxWidth: 128, borderRadius: 4, display: 'block' }} />
                      <button
                        className="wp-badge"
                        style={button({ background: 'rgba(200,50,50,.2)', color: '#e05050', marginTop: 4 })}
                        disabled={isPending}
                        onClick={() => handleDeleteImage(item, img.id)}
                      >
                        Retirer
                      </button>
                    </div>
                  ))}
                  {item.images.length < IMAGES_MAX && (
                    <label className="wp-badge planned" style={button({ display: 'inline-block' })}>
                      + Image ({item.images.length}/{IMAGES_MAX})
                      <input
                        type="file"
                        accept="image/png,image/jpeg"
                        style={{ display: 'none' }}
                        disabled={isPending}
                        onChange={e => { void handleUpload(item, e.target.files?.[0]); e.target.value = '' }}
                      />
                    </label>
                  )}
                </div>
              </div>
              <div style={{ display: 'flex', gap: 6, alignItems: 'flex-start' }}>
                <button className="wp-badge active" style={button()} disabled={isPending} onClick={() => togglePublished(item)}>
                  {item.published ? 'Dépublier' : 'Publier'}
                </button>
                <button
                  className="wp-badge active"
                  style={button()}
                  onClick={() => { setEditingId(item.id); setEditForm(itemToForm(item)); setError(null) }}
                >
                  Modifier
                </button>
                <button
                  className="wp-badge"
                  style={button({ background: 'rgba(200,50,50,.2)', color: '#e05050' })}
                  onClick={() => handleDelete(item)}
                >
                  Supprimer
                </button>
              </div>
            </div>
          )}
        </div>
      ))}
    </>
  )
}

function NewsFormFields({ form, onChange }: { form: FormValues; onChange: (f: FormValues) => void }) {
  const inputStyle: React.CSSProperties = {
    background: 'rgba(255,255,255,.06)',
    border: '1px solid rgba(255,255,255,.12)',
    borderRadius: 6,
    color: 'var(--ln-text)',
    padding: '6px 10px',
    fontSize: 13,
    width: '100%',
    boxSizing: 'border-box',
  }
  const labelStyle: React.CSSProperties = { fontSize: 12, color: 'var(--ln-muted)', display: 'block', marginBottom: 4 }
  return (
    <>
      <div>
        <label style={labelStyle}>Titre * ({form.title.length}/{TITLE_MAX})</label>
        <input
          style={inputStyle}
          value={form.title}
          maxLength={TITLE_MAX}
          onChange={e => onChange({ ...form, title: e.target.value })}
          required
        />
      </div>
      <div>
        <label style={labelStyle}>Texte * ({form.body.length}/{BODY_MAX}) — affiché tel quel dans le launcher</label>
        <textarea
          style={{ ...inputStyle, minHeight: 90, resize: 'vertical' }}
          value={form.body}
          maxLength={BODY_MAX}
          onChange={e => onChange({ ...form, body: e.target.value })}
          required
        />
      </div>
      <div>
        <label style={labelStyle}>Lien (facultatif) — page du portail « /roadmap » ou adresse https://</label>
        <input
          style={inputStyle}
          value={form.link_url}
          maxLength={300}
          onChange={e => onChange({ ...form, link_url: e.target.value })}
          placeholder="/roadmap"
        />
      </div>
      <label style={{ fontSize: 13, display: 'flex', gap: 8, alignItems: 'center' }}>
        <input type="checkbox" checked={form.published} onChange={e => onChange({ ...form, published: e.target.checked })} />
        Publiée (visible sur le portail et dans le launcher)
      </label>
    </>
  )
}

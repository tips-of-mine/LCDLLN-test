// Une actualité du portail (page /actualites et accueil).
import Link from 'next/link'
import type { NewsItem } from '@/lib/news'

/** Une actualité (titre, date, texte, lien facultatif). */
export default function NewsCard({ item }: { item: NewsItem }) {
  return (
    <div className="wp-card" id={`actualite-${item.id}`} style={{ marginBottom: '1rem' }}>
      <div style={{ fontSize: 12, color: 'var(--ln-muted)' }}>{item.published_at}</div>
      <h3 style={{ margin: '4px 0 8px', fontFamily: 'var(--font-display)', color: 'var(--ln-accent)' }}>{item.title}</h3>
      <div style={{ fontSize: 15, whiteSpace: 'pre-wrap' }}>{item.body}</div>
      {item.images.length > 0 && <NewsThumbnails item={item} />}
      {item.link_url && (
        <div style={{ marginTop: 8 }}>
          {item.link_url.startsWith('/') ? (
            <Link href={item.link_url}>En savoir plus &rarr;</Link>
          ) : (
            <a href={item.link_url} rel="noopener noreferrer" target="_blank">En savoir plus &rarr;</a>
          )}
        </div>
      )}
    </div>
  )
}

/** Vignettes des images d'une actualité ; un clic ouvre l'image entière. */
export function NewsThumbnails({ item }: { item: NewsItem }) {
  return (
    <div style={{ display: 'flex', gap: 8, flexWrap: 'wrap', marginTop: 10 }}>
      {item.images.map((img, i) => (
        <a key={img.id} href={img.url} target="_blank" rel="noopener noreferrer" title="Agrandir">
          {/* eslint-disable-next-line @next/next/no-img-element -- image du volume, taille déjà bornée */}
          <img
            src={img.url}
            alt={`${item.title} — image ${i + 1}`}
            width={Math.round((96 * img.width) / Math.max(img.height, 1))}
            height={96}
            loading="lazy"
            style={{ height: 96, width: 'auto', maxWidth: 192, objectFit: 'cover', borderRadius: 4, border: '1px solid rgba(255,255,255,.12)' }}
          />
        </a>
      ))}
    </div>
  )
}

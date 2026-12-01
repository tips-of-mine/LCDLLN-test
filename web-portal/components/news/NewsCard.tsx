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

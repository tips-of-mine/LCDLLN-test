// Page publique des actualités (toutes les actualités publiées, les plus récentes d'abord).
import { fetchPublishedNews, type NewsItem } from '@/lib/news'
import NewsCard from '@/components/news/NewsCard'

export const dynamic = 'force-dynamic'

export default async function NewsPage() {
  let items: NewsItem[] = []
  let dbError = false
  try {
    items = await fetchPublishedNews()
  } catch {
    dbError = true
  }

  return (
    <div className="wp-main">
      <div className="wp-page-header">
        <h1>Actualités</h1>
        <p>Les annonces de l&apos;équipe. Les dernières s&apos;affichent aussi dans le launcher.</p>
      </div>
      {dbError && (
        <div className="wp-card" style={{ color: 'var(--ln-muted)' }}>Actualités indisponibles pour le moment.</div>
      )}
      {!dbError && items.length === 0 && (
        <div className="wp-card" style={{ color: 'var(--ln-muted)' }}>Aucune actualité pour le moment.</div>
      )}
      {items.map(n => <NewsCard key={n.id} item={n} />)}
    </div>
  )
}

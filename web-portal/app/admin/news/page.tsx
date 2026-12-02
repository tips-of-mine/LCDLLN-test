import Link from 'next/link'
import { redirect } from 'next/navigation'
import { getSession } from '@/lib/auth/session'
import { hasAtLeast } from '@/lib/auth/roles'
import { fetchAllNews, type NewsItem } from '@/lib/news'
import NewsAdmin from './NewsAdmin'

export default async function AdminNewsPage() {
  const session = await getSession()
  if (!session) redirect('/login?redirect=/admin/news')
  // Même niveau que les routes /api/admin/news (game_master et au-dessus).
  if (!hasAtLeast(session.role, 'game_master')) redirect('/admin')

  let items: NewsItem[] = []
  let dbError = false
  try {
    items = await fetchAllNews()
  } catch {
    dbError = true
  }

  return (
    <div className="wp-main">
      <div className="wp-page-header">
        <h1>Actualités — Administration</h1>
        <p>
          Les actualités publiées s&apos;affichent sur l&apos;accueil, sur la page Actualités et dans le
          launcher (les 5 dernières). Le launcher les relit à chaque ouverture (cache de 5 minutes).
          Images : jusqu&apos;à 4 par actualité (PNG ou JPEG, 2 Mo, 4096 × 4096 au plus), ajoutées
          une fois l&apos;actualité créée ; elles apparaissent en vignettes sur le portail et dans le launcher.
        </p>
      </div>

      {dbError ? (
        <div className="wp-card" style={{ borderColor: 'rgba(220,50,50,.5)', color: '#e05050' }}>
          Impossible de charger les actualités (base de données non disponible).
        </div>
      ) : (
        <NewsAdmin items={items} />
      )}

      <div style={{ marginTop: '2rem' }}>
        <Link href="/admin" style={{ textDecoration: 'none' }}>
          <span className="wp-badge planned" style={{ cursor: 'pointer' }}>&larr; Retour à l&apos;administration</span>
        </Link>
        <span style={{ margin: '0 8px', color: 'var(--ln-muted)' }}>|</span>
        <Link href="/actualites" style={{ textDecoration: 'none' }}>
          <span className="wp-badge active" style={{ cursor: 'pointer' }}>Voir la page publique &rarr;</span>
        </Link>
      </div>
    </div>
  )
}

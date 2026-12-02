import Link from 'next/link'
import { redirect } from 'next/navigation'
import { getSession } from '@/lib/auth/session'
import { hasAtLeast } from '@/lib/auth/roles'
import { fetchMaintenanceForAdmin, type MaintenanceWindow } from '@/lib/maintenance'
import MaintenanceAdmin from './MaintenanceAdmin'

export const dynamic = 'force-dynamic'

export default async function AdminMaintenancePage() {
  const session = await getSession()
  if (!session) redirect('/login?redirect=/admin/maintenance')
  // Même niveau que les routes /api/admin/maintenance (game_master et au-dessus).
  if (!hasAtLeast(session.role, 'game_master')) redirect('/admin')

  let data: { upcoming: MaintenanceWindow[]; past: MaintenanceWindow[] } = { upcoming: [], past: [] }
  let dbError = false
  try {
    data = await fetchMaintenanceForAdmin()
  } catch {
    dbError = true
  }

  return (
    <div className="wp-main">
      <div className="wp-page-header">
        <h1>Maintenances — Administration</h1>
        <p>
          Pendant une plage, le statut du serveur passe en « Maintenance » (launcher et portail). La plage en cours
          ou la prochaine (14 jours) est annoncée dans le launcher et en bandeau sur le portail. « Terminer » met
          fin à une maintenance en cours ; le launcher le voit en moins d&apos;une minute.
        </p>
      </div>
      {dbError ? (
        <div className="wp-card" style={{ borderColor: 'rgba(220,50,50,.5)', color: '#e05050' }}>
          Impossible de charger les maintenances (base de données non disponible).
        </div>
      ) : (
        <MaintenanceAdmin upcoming={data.upcoming} past={data.past} />
      )}
      <div style={{ marginTop: '2rem' }}>
        <Link href="/admin" style={{ textDecoration: 'none' }}>
          <span className="wp-badge planned" style={{ cursor: 'pointer' }}>&larr; Retour à l&apos;administration</span>
        </Link>
      </div>
    </div>
  )
}

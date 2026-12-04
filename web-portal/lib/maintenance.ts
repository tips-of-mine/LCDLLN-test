// Plages de maintenance planifiées (table maintenance_windows, migration 0119).
//
// Planifiées depuis /admin/maintenance. Pendant une plage, /api/server-status répond
// « maintenance » ; la plage en cours ou la prochaine (dans les 14 jours) est
// annoncée dans le launcher, en bandeau sur le portail, et une actualité peut être
// créée automatiquement à la planification. Heures stockées en UTC, affichées en
// heure de Paris.
import { getPool, query } from "@/lib/db/connection";
import type { RowDataPacket, ResultSetHeader } from "mysql2/promise";
import { deleteImageFiles, imageFilesOf } from "@/lib/newsImages";

export const MAINTENANCE_MESSAGE_MAX = 300;
/** Horizon d'annonce d'une maintenance à venir (jours). */
export const MAINTENANCE_ANNOUNCE_DAYS = 14;
/** Durée maximale d'une plage (heures). */
export const MAINTENANCE_MAX_HOURS = 72;

export type MaintenanceWindow = {
  id: number;
  /** ISO 8601 UTC (…Z). */
  starts_at: string;
  ends_at: string;
  message: string;
  news_id: number | null;
};

/** Plage annoncée : en cours (`active`) ou prochaine. */
export type MaintenanceAnnouncement = MaintenanceWindow & { active: boolean };

type Row = RowDataPacket & {
  id: number;
  starts_at: string;
  ends_at: string;
  message: string;
  news_id: number | null;
};

const SELECT =
  "SELECT id, DATE_FORMAT(starts_at, '%Y-%m-%dT%H:%i:%sZ') AS starts_at, " +
  "DATE_FORMAT(ends_at, '%Y-%m-%dT%H:%i:%sZ') AS ends_at, message, news_id FROM maintenance_windows";

function toWindow(r: Row): MaintenanceWindow {
  return { id: r.id, starts_at: r.starts_at, ends_at: r.ends_at, message: r.message, news_id: r.news_id };
}

/** Plage en cours, sinon la prochaine dans l'horizon d'annonce ; null s'il n'y en a pas. */
export async function fetchAnnouncedMaintenance(): Promise<MaintenanceAnnouncement | null> {
  const rows = await query<Row[]>(
    `${SELECT} WHERE ends_at > UTC_TIMESTAMP() AND starts_at <= UTC_TIMESTAMP() + INTERVAL ${MAINTENANCE_ANNOUNCE_DAYS} DAY ` +
      "ORDER BY starts_at ASC LIMIT 1"
  );
  if (rows.length === 0) return null;
  const w = toWindow(rows[0]);
  return { ...w, active: Date.parse(w.starts_at) <= Date.now() };
}

/** Plages à venir ou en cours, puis les 10 dernières terminées (administration). */
export async function fetchMaintenanceForAdmin(): Promise<{ upcoming: MaintenanceWindow[]; past: MaintenanceWindow[] }> {
  const upcoming = await query<Row[]>(`${SELECT} WHERE ends_at > UTC_TIMESTAMP() ORDER BY starts_at ASC`);
  const past = await query<Row[]>(`${SELECT} WHERE ends_at <= UTC_TIMESTAMP() ORDER BY starts_at DESC LIMIT 10`);
  return { upcoming: upcoming.map(toWindow), past: past.map(toWindow) };
}

/** Date et heure de Paris lisibles (« mercredi 3 décembre 2026 à 08:00 »). */
export function formatParis(iso: string, withDay = true): string {
  const d = new Date(iso);
  const opts: Intl.DateTimeFormatOptions = withDay
    ? { timeZone: "Europe/Paris", weekday: "long", day: "numeric", month: "long", year: "numeric", hour: "2-digit", minute: "2-digit" }
    : { timeZone: "Europe/Paris", hour: "2-digit", minute: "2-digit" };
  return new Intl.DateTimeFormat("fr-FR", opts).format(d);
}

/** Texte d'annonce d'une plage (bandeau, actualité). */
export function describeMaintenance(w: { starts_at: string; ends_at: string; message: string }, active: boolean): string {
  const sameDay =
    new Intl.DateTimeFormat("fr-FR", { timeZone: "Europe/Paris", dateStyle: "short" }).format(new Date(w.starts_at)) ===
    new Intl.DateTimeFormat("fr-FR", { timeZone: "Europe/Paris", dateStyle: "short" }).format(new Date(w.ends_at));
  const end = formatParis(w.ends_at, !sameDay);
  const head = active
    ? `Maintenance en cours jusqu'${sameDay ? "à " : "au "}${end}`
    : `Maintenance prévue le ${formatParis(w.starts_at)} jusqu'${sameDay ? "à " : "au "}${end}`;
  return w.message ? `${head} — ${w.message}` : head;
}

/**
 * Contrôle d'une plage saisie (dates ISO envoyées par le navigateur, en UTC).
 * \return message d'erreur, ou null si valide.
 */
export function validateMaintenance(starts: unknown, ends: unknown, message: unknown): string | null {
  if (typeof starts !== "string" || typeof ends !== "string") return "Début et fin requis";
  const s = Date.parse(starts);
  const e = Date.parse(ends);
  if (Number.isNaN(s) || Number.isNaN(e)) return "Date invalide";
  if (e <= s) return "La fin doit suivre le début";
  if (e <= Date.now()) return "La plage est déjà terminée";
  if (e - s > MAINTENANCE_MAX_HOURS * 3600 * 1000) return `Plage limitée à ${MAINTENANCE_MAX_HOURS} heures`;
  if (message !== undefined && message !== null && typeof message !== "string") return "Message invalide";
  if (typeof message === "string" && message.trim().length > MAINTENANCE_MESSAGE_MAX)
    return `Message limité à ${MAINTENANCE_MESSAGE_MAX} caractères`;
  return null;
}

/** ISO → DATETIME MySQL (UTC). */
function toSqlUtc(iso: string): string {
  return new Date(iso).toISOString().slice(0, 19).replace("T", " ");
}

/**
 * Planifie une plage ; avec \p withNews, publie aussi une actualité d'annonce
 * (titre « Maintenance prévue le … »), liée à la plage. Une seule transaction.
 */
export async function createMaintenance(starts: string, ends: string, message: string, withNews: boolean): Promise<void> {
  const pool = getPool();
  if (!pool) throw new Error("DATABASE_URL non configuré");
  const conn = await pool.getConnection();
  try {
    await conn.beginTransaction();
    let newsId: number | null = null;
    if (withNews) {
      const title = `Maintenance prévue le ${formatParis(starts)}`.slice(0, 120);
      const body = describeMaintenance({ starts_at: starts, ends_at: ends, message }, false).slice(0, 1000);
      const [res] = await conn.execute<ResultSetHeader>(
        "INSERT INTO news_items (title, body, link_url, published, published_at) VALUES (?, ?, NULL, 1, UTC_TIMESTAMP())",
        [title, body]
      );
      newsId = res.insertId;
    }
    await conn.execute(
      "INSERT INTO maintenance_windows (starts_at, ends_at, message, news_id) VALUES (?, ?, ?, ?)",
      [toSqlUtc(starts), toSqlUtc(ends), message, newsId]
    );
    await conn.commit();
  } catch (err) {
    await conn.rollback().catch(() => undefined);
    throw err;
  } finally {
    conn.release();
  }
}

/** Supprime une plage et l'actualité d'annonce qui lui est liée. \return false si introuvable. */
export async function deleteMaintenance(id: number): Promise<boolean> {
  const rows = await query<Row[]>(`${SELECT} WHERE id = ?`, [id]);
  if (rows.length === 0) return false;
  await query("DELETE FROM maintenance_windows WHERE id = ?", [id]);
  const newsId = rows[0].news_id;
  if (newsId) {
    // Images éventuellement ajoutées à l'actualité d'annonce : fichiers supprimés aussi.
    const files = await imageFilesOf(newsId);
    await query("DELETE FROM news_items WHERE id = ?", [newsId]);
    await deleteImageFiles(files);
  }
  return true;
}

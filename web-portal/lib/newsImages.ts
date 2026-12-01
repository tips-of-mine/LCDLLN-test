// Images des actualités (table news_images, migration 0114).
//
// Fichiers dans NEWS_IMAGES_DIR (volume Docker lcdlln-news-images), sous un nom
// aléatoire de 32 caractères hexadécimaux + .png / .jpg : le nom n'est jamais tiré
// de l'envoi, et un nom publié ne change jamais de contenu (cache immuable).
// Formats acceptés : PNG et JPEG (décodés nativement par le launcher via WIC),
// reconnus par leur signature, pas par l'extension ni le type annoncé.
import { randomBytes } from "crypto";
import { promises as fs } from "fs";
import path from "path";
import { getPool, query } from "@/lib/db/connection";
import type { RowDataPacket, ResultSetHeader } from "mysql2/promise";

export const NEWS_IMAGES_MAX = 4;
export const NEWS_IMAGE_MAX_BYTES = 2 * 1024 * 1024;
export const NEWS_IMAGE_MAX_SIDE = 4096;
export const NEWS_IMAGE_NAME = /^[0-9a-f]{32}\.(png|jpg)$/;

export type NewsImage = {
  id: number;
  news_id: number;
  file_name: string;
  width: number;
  height: number;
  /** Chemin public relatif (/api/news/images/<fichier>). */
  url: string;
};

type ImageRow = RowDataPacket & {
  id: number;
  news_id: number;
  file_name: string;
  width: number;
  height: number;
};

/** Dossier des fichiers (volume Docker en production). */
export function newsImagesDir(): string {
  return (process.env.NEWS_IMAGES_DIR ?? "").trim() || "/data/news-images";
}

export function newsImageUrl(fileName: string): string {
  return `/api/news/images/${fileName}`;
}

/** Type et dimensions lus dans l'en-tête du fichier ; null si ni PNG ni JPEG valide. */
export function probeImage(buf: Buffer): { ext: "png" | "jpg"; mime: string; width: number; height: number } | null {
  // PNG : signature 8 octets, puis bloc IHDR (largeur, hauteur en grand-boutiste).
  if (buf.length >= 24 && buf.subarray(0, 8).equals(Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]))
      && buf.subarray(12, 16).toString("ascii") === "IHDR") {
    return { ext: "png", mime: "image/png", width: buf.readUInt32BE(16), height: buf.readUInt32BE(20) };
  }
  // JPEG : SOI puis segments jusqu'à un SOFn (hors DHT C4, JPG C8, DAC CC).
  if (buf.length >= 4 && buf[0] === 0xff && buf[1] === 0xd8) {
    let i = 2;
    while (i + 9 < buf.length) {
      if (buf[i] !== 0xff) return null;
      const marker = buf[i + 1];
      if (marker === 0xff) { i += 1; continue; }
      if (marker === 0xd9 || marker === 0xda) return null; // fin ou données avant toute dimension
      const len = buf.readUInt16BE(i + 2);
      if (len < 2) return null;
      if (marker >= 0xc0 && marker <= 0xcf && marker !== 0xc4 && marker !== 0xc8 && marker !== 0xcc) {
        return { ext: "jpg", mime: "image/jpeg", width: buf.readUInt16BE(i + 7), height: buf.readUInt16BE(i + 5) };
      }
      i += 2 + len;
    }
  }
  return null;
}

/** Images de plusieurs actualités, regroupées par actualité et dans l'ordre d'affichage. */
export async function fetchImagesFor(newsIds: number[]): Promise<Map<number, NewsImage[]>> {
  const out = new Map<number, NewsImage[]>();
  const ids = newsIds.filter((n) => Number.isInteger(n) && n > 0);
  if (ids.length === 0) return out;
  const rows = await query<ImageRow[]>(
    `SELECT id, news_id, file_name, width, height FROM news_images WHERE news_id IN (${ids.map(() => "?").join(",")}) ` +
      "ORDER BY news_id, position, id",
    ids
  );
  for (const r of rows) {
    const list = out.get(r.news_id) ?? [];
    list.push({ id: r.id, news_id: r.news_id, file_name: r.file_name, width: r.width, height: r.height, url: newsImageUrl(r.file_name) });
    out.set(r.news_id, list);
  }
  return out;
}

/**
 * Enregistre une image envoyée pour une actualité.
 * \return message d'erreur pour l'administrateur, ou null si l'image est ajoutée.
 * Effet de bord : écrit un fichier dans NEWS_IMAGES_DIR (supprimé si l'insertion échoue).
 * Le comptage et l'insertion sont faits sous verrou de l'actualité (envois simultanés).
 */
export async function addNewsImage(newsId: number, buf: Buffer): Promise<string | null> {
  if (buf.length === 0) return "Fichier vide";
  if (buf.length > NEWS_IMAGE_MAX_BYTES) return "Image limitée à 2 Mo";
  const info = probeImage(buf);
  if (!info) return "Format refusé : PNG ou JPEG uniquement";
  if (info.width < 1 || info.height < 1 || info.width > NEWS_IMAGE_MAX_SIDE || info.height > NEWS_IMAGE_MAX_SIDE)
    return `Dimensions limitées à ${NEWS_IMAGE_MAX_SIDE} × ${NEWS_IMAGE_MAX_SIDE} pixels`;
  const pool = getPool();
  if (!pool) throw new Error("DATABASE_URL non configuré");
  // Transaction + verrou sur l'actualité : deux envois simultanés ne peuvent pas
  // dépasser la limite de 4 images (le second attend le premier, puis recompte).
  const conn = await pool.getConnection();
  let filePath: string | null = null;
  try {
    await conn.beginTransaction();
    const [exists] = await conn.execute<RowDataPacket[]>("SELECT id FROM news_items WHERE id = ? FOR UPDATE", [newsId]);
    if (exists.length === 0) {
      await conn.rollback();
      return "Actualité introuvable";
    }
    const [count] = await conn.execute<RowDataPacket[]>(
      "SELECT COUNT(*) AS n, COALESCE(MAX(position), -1) + 1 AS next_pos FROM news_images WHERE news_id = ?",
      [newsId]
    );
    const { n, next_pos } = count[0] as { n: number; next_pos: number };
    if (n >= NEWS_IMAGES_MAX) {
      await conn.rollback();
      return `${NEWS_IMAGES_MAX} images au plus par actualité`;
    }
    const fileName = `${randomBytes(16).toString("hex")}.${info.ext}`;
    const dir = newsImagesDir();
    await fs.mkdir(dir, { recursive: true });
    filePath = path.join(dir, fileName);
    await fs.writeFile(filePath, buf, { flag: "wx" });
    await conn.execute<ResultSetHeader>(
      "INSERT INTO news_images (news_id, position, file_name, mime, width, height, bytes) VALUES (?, ?, ?, ?, ?, ?, ?)",
      [newsId, next_pos, fileName, info.mime, info.width, info.height, buf.length]
    );
    await conn.commit();
    return null;
  } catch (err) {
    await conn.rollback().catch(() => undefined);
    if (filePath) await fs.unlink(filePath).catch(() => undefined);
    throw err;
  } finally {
    conn.release();
  }
}

/** Supprime des fichiers d'images (les absents sont ignorés). */
export async function deleteImageFiles(names: string[]): Promise<void> {
  const dir = newsImagesDir();
  await Promise.all(
    names.filter((n) => NEWS_IMAGE_NAME.test(n)).map((n) => fs.unlink(path.join(dir, n)).catch(() => undefined))
  );
}

/** Retire une image d'une actualité (ligne puis fichier). \return false si introuvable. */
export async function deleteNewsImage(newsId: number, imageId: number): Promise<boolean> {
  const rows = await query<ImageRow[]>(
    "SELECT id, news_id, file_name, width, height FROM news_images WHERE id = ? AND news_id = ?",
    [imageId, newsId]
  );
  if (rows.length === 0) return false;
  await query("DELETE FROM news_images WHERE id = ?", [imageId]);
  await deleteImageFiles([rows[0].file_name]);
  return true;
}

/** Fichiers d'une actualité, à supprimer après la suppression de l'actualité (cascade SQL). */
export async function imageFilesOf(newsId: number): Promise<string[]> {
  const rows = await query<ImageRow[]>(
    "SELECT id, news_id, file_name, width, height FROM news_images WHERE news_id = ?",
    [newsId]
  );
  return rows.map((r) => r.file_name);
}

/**
 * Image servie publiquement : seulement si elle appartient à une actualité publiée
 * (\p staff : brouillons compris, pour l'aperçu de l'administration).
 */
export async function readPublicImage(fileName: string, staff: boolean): Promise<{ data: Buffer; mime: string } | null> {
  if (!NEWS_IMAGE_NAME.test(fileName)) return null;
  const rows = await query<RowDataPacket[]>(
    "SELECT i.mime FROM news_images i JOIN news_items n ON n.id = i.news_id WHERE i.file_name = ?" +
      (staff ? "" : " AND n.published = 1"),
    [fileName]
  );
  if (rows.length === 0) return null;
  try {
    const data = await fs.readFile(path.join(newsImagesDir(), fileName));
    return { data, mime: (rows[0] as { mime: string }).mime };
  } catch {
    return null;
  }
}

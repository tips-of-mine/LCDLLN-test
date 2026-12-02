// Actualités du portail (table news_items, migration 0112).
//
// Rédigées depuis /admin/news (staff), affichées sur l'accueil, sur /actualites et
// dans le launcher (onglet « Actualités », via GET /api/news?format=tsv).
// Une actualité : titre, texte court, lien facultatif (page du portail « /… » ou
// adresse https://), publiée ou brouillon.
import { query } from "@/lib/db/connection";
import type { RowDataPacket } from "mysql2/promise";
import { fetchImagesFor, type NewsImage } from "@/lib/newsImages";

export const NEWS_TITLE_MAX = 120;
export const NEWS_BODY_MAX = 1000;
export const NEWS_LINK_MAX = 300;
/** Nombre d'actualités transmises au launcher et affichées sur l'accueil. */
export const NEWS_LATEST = 5;

export type NewsItem = {
  id: number;
  title: string;
  body: string;
  link_url: string | null;
  published: boolean;
  /** Date de publication AAAA-MM-JJ (null pour un brouillon jamais publié). */
  published_at: string | null;
  /** Images (4 au plus), dans l'ordre d'affichage. */
  images: NewsImage[];
};

type NewsRow = RowDataPacket & {
  id: number;
  title: string;
  body: string;
  link_url: string | null;
  published: number;
  published_at: string | null;
};

const SELECT =
  "SELECT id, title, body, link_url, published, DATE_FORMAT(published_at, '%Y-%m-%d') AS published_at FROM news_items";

/** Lignes SQL → actualités, avec leurs images (une seule requête pour toutes). */
async function toItems(rows: NewsRow[]): Promise<NewsItem[]> {
  const images = await fetchImagesFor(rows.map((r) => r.id));
  return rows.map((r) => ({
    id: r.id,
    title: r.title,
    body: r.body,
    link_url: r.link_url,
    published: r.published === 1,
    published_at: r.published_at,
    images: images.get(r.id) ?? [],
  }));
}

/** Actualités publiées, les plus récentes d'abord. \param limit nombre maximal (0 = toutes). */
export async function fetchPublishedNews(limit = 0): Promise<NewsItem[]> {
  // LIMIT écrit en clair (entier contrôlé) : un LIMIT paramétré échoue avec execute() sur MySQL 8.
  const n = Math.floor(limit);
  const sql = `${SELECT} WHERE published = 1 ORDER BY published_at DESC, id DESC${n > 0 ? ` LIMIT ${n}` : ""}`;
  return toItems(await query<NewsRow[]>(sql));
}

/** Toutes les actualités (administration) : brouillons d'abord, puis par date. */
export async function fetchAllNews(): Promise<NewsItem[]> {
  return toItems(await query<NewsRow[]>(`${SELECT} ORDER BY published ASC, published_at DESC, id DESC`));
}

/**
 * Lien accepté : chemin du portail (« /roadmap », pas « //hôte ») ou adresse https://.
 * Tout autre schéma (javascript:, http:, file:…) est refusé.
 */
export function isValidNewsLink(link: string): boolean {
  if (link.length > NEWS_LINK_MAX || /\s/.test(link)) return false;
  if (link.startsWith("/")) return !link.startsWith("//");
  try {
    const u = new URL(link);
    return u.protocol === "https:" && u.hostname.length > 0;
  } catch {
    return false;
  }
}

/** Lien absolu pour le launcher (un chemin du portail est préfixé par PORTAL_URL). */
export function absoluteNewsLink(link: string | null): string {
  if (!link) return "";
  if (!link.startsWith("/")) return link;
  const base = (process.env.PORTAL_URL ?? "").trim().replace(/\/+$/, "");
  return base.startsWith("https://") ? base + link : "";
}

/** Adresse absolue d'une image pour le launcher (vide si PORTAL_URL n'est pas en https://). */
export function absoluteImageUrl(img: NewsImage): string {
  return absoluteNewsLink(img.url);
}

/** Contrôle des champs saisis. \return message d'erreur, ou null si valide. */
export function validateNews(title: unknown, body: unknown, link: unknown): string | null {
  if (typeof title !== "string" || title.trim() === "") return "Le titre est requis";
  if (title.trim().length > NEWS_TITLE_MAX) return `Titre limité à ${NEWS_TITLE_MAX} caractères`;
  if (typeof body !== "string" || body.trim() === "") return "Le texte est requis";
  if (body.trim().length > NEWS_BODY_MAX) return `Texte limité à ${NEWS_BODY_MAX} caractères`;
  if (link !== undefined && link !== null && link !== "") {
    if (typeof link !== "string" || !isValidNewsLink(link.trim()))
      return "Lien invalide : chemin du portail (/…) ou adresse https:// uniquement";
  }
  return null;
}

/** Une ligne du format TSV du launcher : ni tabulation ni retour à la ligne. */
function tsvField(s: string): string {
  return s.replace(/[\t\r\n]+/g, " ").trim();
}

/**
 * Format lu par le launcher (`src/launcher/core/Formats.h`, ParseNewsFeed) :
 * `#lcdlln-news 1` puis une ligne par actualité `date  titre  lien  texte` (tabulations),
 * suivie d'une ligne `#image  adresse` par image. Ces lignes commencent par `#` : un
 * launcher antérieur aux images les ignore (format additif).
 */
export function newsToTsv(items: NewsItem[]): string {
  const lines = ["#lcdlln-news 1"];
  for (const n of items) {
    lines.push([n.published_at ?? "", n.title, absoluteNewsLink(n.link_url), n.body].map(tsvField).join("\t"));
    for (const img of n.images) {
      const url = absoluteImageUrl(img);
      if (url) lines.push(`#image\t${url}`);
    }
  }
  return lines.join("\n") + "\n";
}

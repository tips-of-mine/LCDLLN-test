// LAUNCHER.21 — Journal des versions publié par la CI (release-client.yml).
//
// La CI écrit, à chaque publication du client, des fichiers JSON dans la release
// GitHub « journal » du dépôt de distribution :
//   journal-latest.json    5 dernières modifications visibles par les joueurs
//                          (mêmes entrées que le panneau du launcher) ;
//   journal-index.json     liste des mois disponibles ("2026-11", …) ;
//   journal-AAAA-MM.json   toutes les versions du mois et TOUTES leurs
//                          modifications (y compris internes : suivi global).
//
// Lecture côté serveur avec cache de 10 min (une requête GitHub au plus toutes
// les 10 min, quel que soit le trafic). Dégradation gracieuse : liste vide si la
// release n'existe pas encore ou si GitHub est injoignable.
// Dépôt : variable RELEASE_REPO (défaut tips-of-mine/LCDLLN-test).
import { logWarn } from "@/lib/log";

/** Une modification (titre de PR structuré « [MAJ] Domaine : texte »). */
export interface JournalNote {
  domain: string;
  text: string;
  important: boolean;
  /** Modification interne (CI, outils, refactoring…) : affichée dans le suivi global, pas dans le launcher. */
  internal: boolean;
  pr?: number | null;
}

/** Une version publiée. */
export interface JournalEntry {
  version: string;
  build: number;
  date: string;
  channel: string;
  notes: JournalNote[];
}

/** Une ligne « dernières nouveautés ». */
export interface JournalLatestItem {
  version: string;
  date: string;
  domain: string;
  text: string;
}

const REPO = (process.env.RELEASE_REPO ?? "tips-of-mine/LCDLLN-test").trim();
const BASE = `https://github.com/${REPO}/releases/download/journal/`;

/** Télécharge un fichier JSON de la release « journal » (null en cas d'échec). */
async function fetchJournalFile<T>(name: string): Promise<T | null> {
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 4000);
  try {
    const res = await fetch(BASE + name, { next: { revalidate: 600 }, signal: controller.signal });
    if (!res.ok) return null;
    return (await res.json()) as T;
  } catch (err) {
    logWarn("releaseJournal", "Journal des versions indisponible.", { name, err });
    return null;
  } finally {
    clearTimeout(timeout);
  }
}

/** 5 dernières modifications visibles par les joueurs. */
export async function fetchLatestNotes(): Promise<JournalLatestItem[]> {
  const data = await fetchJournalFile<{ items?: JournalLatestItem[] }>("journal-latest.json");
  return Array.isArray(data?.items) ? data!.items.slice(0, 5) : [];
}

/** Mois disponibles, du plus récent au plus ancien. */
export async function fetchJournalMonths(): Promise<string[]> {
  const data = await fetchJournalFile<{ months?: string[] }>("journal-index.json");
  const months = Array.isArray(data?.months) ? data!.months.filter((m) => /^\d{4}-\d{2}$/.test(m)) : [];
  return months.sort().reverse();
}

/** Versions d'un mois (« AAAA-MM »), de la plus récente à la plus ancienne. */
export async function fetchJournalMonth(month: string): Promise<JournalEntry[]> {
  if (!/^\d{4}-\d{2}$/.test(month)) return [];
  const data = await fetchJournalFile<{ entries?: JournalEntry[] }>(`journal-${month}.json`);
  return Array.isArray(data?.entries) ? [...data!.entries].reverse() : [];
}

/** URL de téléchargement du launcher (canal live). */
export function launcherDownloadUrl(): string {
  return `https://github.com/${REPO}/releases/download/channel-live/lcdlln_launcher.exe`;
}

/** Libellé français d'un mois « AAAA-MM ». */
export function monthLabel(month: string): string {
  const names = ["janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"];
  const [y, m] = month.split("-").map(Number);
  return names[(m ?? 1) - 1] ? `${names[m - 1]} ${y}` : month;
}

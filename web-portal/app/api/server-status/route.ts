// LAUNCHER.20 — Statut du serveur de jeu pour le launcher (et le portail).
//
// Réponse publique minimale :
//   {"status":"online"|"offline"|"maintenance",
//    "window":{"start":"…Z","end":"…Z","active":true|false,"message":"…"}}   (facultatif)
// Aucune donnée joueur, aucun compteur.
//
//  - maintenance : plage planifiée en cours (/admin/maintenance, table
//    maintenance_windows) ou variable d'environnement LCDLLN_MAINTENANCE à 1/true ;
//  - online      : le HealthEndpoint du master (MASTER_STATUS_URL, réseau Docker
//    interne) répond 200 sur /readyz en moins de 1,5 s ;
//  - offline     : sinon (master arrêté, injoignable, ou variable absente).
//  - window      : plage en cours ou prochaine (14 jours), annoncée par le launcher
//    et le bandeau du portail. La clé ne s'appelle pas « maintenance » : un launcher
//    antérieur cherche ce mot entre guillemets pour détecter le statut.
//
// Le master n'est jamais exposé à Internet : seul le portail l'interroge. Cache de
// 30 s (le launcher relit le statut toutes les 30 s).
import { NextResponse } from "next/server";
import { logWarn } from "@/lib/log";
import { fetchAnnouncedMaintenance, type MaintenanceAnnouncement } from "@/lib/maintenance";

export const dynamic = "force-dynamic";

type ServerStatus = "online" | "offline" | "maintenance";

/** Interroge /readyz du master avec un délai court. */
async function probeMaster(): Promise<ServerStatus> {
  const base = process.env.MASTER_STATUS_URL?.trim();
  if (!base) return "offline";
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 1500);
  try {
    const res = await fetch(`${base.replace(/\/$/, "")}/readyz`, { cache: "no-store", signal: controller.signal });
    return res.ok ? "online" : "offline";
  } catch (err) {
    logWarn("serverStatus", "Master /readyz injoignable (statut public : offline).", { err });
    return "offline";
  } finally {
    clearTimeout(timeout);
  }
}

export async function GET() {
  let window: MaintenanceAnnouncement | null = null;
  try {
    window = await fetchAnnouncedMaintenance();
  } catch (err) {
    // Base indisponible : le statut du master reste servi, sans annonce.
    logWarn("serverStatus", "Plages de maintenance illisibles.", { err });
  }
  const forced = (process.env.LCDLLN_MAINTENANCE ?? "").trim().toLowerCase();
  const status: ServerStatus =
    forced === "1" || forced === "true" || window?.active ? "maintenance" : await probeMaster();
  return NextResponse.json(
    {
      status,
      ...(window
        ? { window: { start: window.starts_at, end: window.ends_at, active: window.active, message: window.message } }
        : {}),
    },
    { headers: { "Cache-Control": "public, max-age=30" } }
  );
}

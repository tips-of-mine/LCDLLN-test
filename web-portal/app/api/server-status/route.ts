// LAUNCHER.20 — Statut du serveur de jeu pour le launcher (et le portail).
//
// Réponse publique minimale : {"status":"online"|"offline"|"maintenance"}.
// Aucune donnée joueur, aucun compteur : le launcher n'affiche qu'une pastille.
//
//  - maintenance : variable d'environnement LCDLLN_MAINTENANCE à 1/true (posée par
//    l'exploitant pendant une intervention) ;
//  - online      : le HealthEndpoint du master (MASTER_STATUS_URL, réseau Docker
//    interne) répond 200 sur /readyz en moins de 1,5 s ;
//  - offline     : sinon (master arrêté, injoignable, ou variable absente).
//
// Le master n'est jamais exposé à Internet : seul le portail l'interroge (le master
// reste un relais pur, aucun nouvel opcode). Cache de 30 s pour absorber les
// lancements simultanés du launcher.
import { NextResponse } from "next/server";
import { logWarn } from "@/lib/log";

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
  const maintenance = (process.env.LCDLLN_MAINTENANCE ?? "").trim().toLowerCase();
  const status: ServerStatus =
    maintenance === "1" || maintenance === "true" ? "maintenance" : await probeMaster();
  return NextResponse.json(
    { status },
    { headers: { "Cache-Control": "public, max-age=30" } }
  );
}

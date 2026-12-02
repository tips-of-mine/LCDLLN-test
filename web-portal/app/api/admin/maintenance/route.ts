// GET /api/admin/maintenance — plages à venir / en cours et 10 dernières terminées
// POST /api/admin/maintenance — planifie une plage {starts_at, ends_at (ISO UTC), message, news}
import { NextResponse } from "next/server";
import { requireRole } from "@/lib/auth/admin";
import { createMaintenance, fetchMaintenanceForAdmin, validateMaintenance } from "@/lib/maintenance";
import { logError } from "@/lib/log";

export async function GET() {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  try {
    return NextResponse.json(await fetchMaintenanceForAdmin());
  } catch (err) {
    logError("GET /api/admin/maintenance", "Lecture des maintenances impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

export async function POST(request: Request) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  try {
    const body = (await request.json()) as { starts_at?: unknown; ends_at?: unknown; message?: unknown; news?: unknown };
    const error = validateMaintenance(body.starts_at, body.ends_at, body.message);
    if (error) return NextResponse.json({ error }, { status: 400 });
    const message = typeof body.message === "string" ? body.message.trim() : "";
    await createMaintenance(body.starts_at as string, body.ends_at as string, message, body.news !== false);
    return NextResponse.json({ ok: true }, { status: 201 });
  } catch (err) {
    logError("POST /api/admin/maintenance", "Planification de maintenance impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

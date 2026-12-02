// DELETE /api/admin/maintenance/[id] — annule / supprime une plage et son actualité d'annonce
import { NextResponse } from "next/server";
import { requireRole } from "@/lib/auth/admin";
import { deleteMaintenance } from "@/lib/maintenance";
import { logError } from "@/lib/log";

export async function DELETE(_request: Request, { params }: { params: { id: string } }) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  const id = parseInt(params.id, 10);
  if (Number.isNaN(id) || id <= 0) return NextResponse.json({ error: "ID invalide" }, { status: 400 });
  try {
    if (!(await deleteMaintenance(id))) return NextResponse.json({ error: "Plage introuvable" }, { status: 404 });
    return NextResponse.json({ ok: true });
  } catch (err) {
    logError("DELETE /api/admin/maintenance/[id]", "Suppression de maintenance impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

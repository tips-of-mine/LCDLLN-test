// DELETE /api/admin/news/[id]/images/[imageId] — retire une image (ligne et fichier)
import { NextResponse } from "next/server";
import { requireRole } from "@/lib/auth/admin";
import { deleteNewsImage } from "@/lib/newsImages";
import { logError } from "@/lib/log";

export async function DELETE(_request: Request, { params }: { params: { id: string; imageId: string } }) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  const id = parseInt(params.id, 10);
  const imageId = parseInt(params.imageId, 10);
  if (Number.isNaN(id) || id <= 0 || Number.isNaN(imageId) || imageId <= 0) {
    return NextResponse.json({ error: "ID invalide" }, { status: 400 });
  }
  try {
    if (!(await deleteNewsImage(id, imageId))) {
      return NextResponse.json({ error: "Image introuvable" }, { status: 404 });
    }
    return NextResponse.json({ ok: true });
  } catch (err) {
    logError("DELETE /api/admin/news/[id]/images/[imageId]", "Suppression d'image impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

// PATCH /api/admin/news/[id] — modifie une actualité (titre, texte, lien, publication)
// DELETE /api/admin/news/[id] — supprime une actualité et ses images
//
// Publier fixe la date de publication à la première publication seulement : une
// correction ultérieure ne fait pas remonter l'actualité en tête.
import { NextResponse } from "next/server";
import { requireRole } from "@/lib/auth/admin";
import { query } from "@/lib/db/connection";
import { validateNews } from "@/lib/news";
import { deleteImageFiles, imageFilesOf } from "@/lib/newsImages";
import { logError } from "@/lib/log";

function parseId(raw: string): number | null {
  const id = parseInt(raw, 10);
  return Number.isNaN(id) || id <= 0 ? null : id;
}

export async function PATCH(request: Request, { params }: { params: { id: string } }) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  const id = parseId(params.id);
  if (id === null) return NextResponse.json({ error: "ID invalide" }, { status: 400 });
  try {
    const body = (await request.json()) as { title?: unknown; body?: unknown; link_url?: unknown; published?: unknown };
    const error = validateNews(body.title, body.body, body.link_url);
    if (error) return NextResponse.json({ error }, { status: 400 });
    const link = typeof body.link_url === "string" && body.link_url.trim() !== "" ? body.link_url.trim() : null;
    const published = body.published === true;
    await query(
      "UPDATE news_items SET title = ?, body = ?, link_url = ?, published = ?, " +
        "published_at = CASE WHEN ? = 1 THEN COALESCE(published_at, UTC_TIMESTAMP()) ELSE published_at END " +
        "WHERE id = ?",
      [(body.title as string).trim(), (body.body as string).trim(), link, published ? 1 : 0, published ? 1 : 0, id]
    );
    return NextResponse.json({ ok: true });
  } catch (err) {
    logError("PATCH /api/admin/news/[id]", "Modification d'actualité impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

export async function DELETE(_request: Request, { params }: { params: { id: string } }) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  const id = parseId(params.id);
  if (id === null) return NextResponse.json({ error: "ID invalide" }, { status: 400 });
  try {
    // Fichiers relevés avant la suppression (les lignes partent en cascade avec l'actualité).
    const files = await imageFilesOf(id);
    await query("DELETE FROM news_items WHERE id = ?", [id]);
    await deleteImageFiles(files);
    return NextResponse.json({ ok: true });
  } catch (err) {
    logError("DELETE /api/admin/news/[id]", "Suppression d'actualité impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

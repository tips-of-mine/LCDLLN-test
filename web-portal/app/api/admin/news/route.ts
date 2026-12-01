// GET /api/admin/news — toutes les actualités (brouillons compris)
// POST /api/admin/news — crée une actualité (brouillon ou publiée)
import { NextResponse } from "next/server";
import { requireRole } from "@/lib/auth/admin";
import { query } from "@/lib/db/connection";
import { fetchAllNews, validateNews } from "@/lib/news";
import { logError } from "@/lib/log";

export async function GET() {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  try {
    return NextResponse.json(await fetchAllNews());
  } catch (err) {
    logError("GET /api/admin/news", "Lecture des actualités impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

export async function POST(request: Request) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  try {
    const body = (await request.json()) as { title?: unknown; body?: unknown; link_url?: unknown; published?: unknown };
    const error = validateNews(body.title, body.body, body.link_url);
    if (error) return NextResponse.json({ error }, { status: 400 });
    const link = typeof body.link_url === "string" && body.link_url.trim() !== "" ? body.link_url.trim() : null;
    const published = body.published === true;
    await query(
      "INSERT INTO news_items (title, body, link_url, published, published_at) VALUES (?, ?, ?, ?, " +
        (published ? "UTC_TIMESTAMP()" : "NULL") + ")",
      [(body.title as string).trim(), (body.body as string).trim(), link, published ? 1 : 0]
    );
    return NextResponse.json({ ok: true }, { status: 201 });
  } catch (err) {
    logError("POST /api/admin/news", "Création d'actualité impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

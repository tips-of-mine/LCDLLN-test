// GET /api/news/images/<fichier> — image d'une actualité publiée (public).
//
// Les comptes game_master et au-dessus voient aussi les images des brouillons
// (aperçu de /admin/news). Nom aléatoire jamais réutilisé : cache immuable d'un an.
import { NextResponse } from "next/server";
import { getSession } from "@/lib/auth/session";
import { hasAtLeast } from "@/lib/auth/roles";
import { readPublicImage, NEWS_IMAGE_NAME } from "@/lib/newsImages";
import { logError } from "@/lib/log";

export const dynamic = "force-dynamic";

export async function GET(_request: Request, { params }: { params: { file: string } }) {
  if (!NEWS_IMAGE_NAME.test(params.file)) {
    return NextResponse.json({ error: "Introuvable" }, { status: 404 });
  }
  try {
    let img = await readPublicImage(params.file, false);
    let staffOnly = false;
    if (!img) {
      const session = await getSession();
      if (session && hasAtLeast(session.role, "game_master")) {
        img = await readPublicImage(params.file, true);
        staffOnly = true;
      }
    }
    if (!img) return NextResponse.json({ error: "Introuvable" }, { status: 404 });
    return new NextResponse(new Uint8Array(img.data), {
      headers: {
        "Content-Type": img.mime,
        "Content-Length": String(img.data.length),
        "X-Content-Type-Options": "nosniff",
        // Brouillon : pas de cache partagé (l'image n'est pas encore publique).
        "Cache-Control": staffOnly ? "private, no-store" : "public, max-age=31536000, immutable",
      },
    });
  } catch (err) {
    logError("GET /api/news/images/[file]", "Lecture d'image impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

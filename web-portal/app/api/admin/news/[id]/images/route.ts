// POST /api/admin/news/[id]/images — ajoute une image (multipart, champ « image »)
// PNG ou JPEG, 2 Mo et 4096 × 4096 au plus, 4 images par actualité (lib/newsImages.ts).
import { NextResponse } from "next/server";
import { requireRole } from "@/lib/auth/admin";
import { addNewsImage } from "@/lib/newsImages";
import { logError } from "@/lib/log";

export async function POST(request: Request, { params }: { params: { id: string } }) {
  if (!(await requireRole("game_master"))) {
    return NextResponse.json({ error: "Accès refusé" }, { status: 403 });
  }
  const id = parseInt(params.id, 10);
  if (Number.isNaN(id) || id <= 0) return NextResponse.json({ error: "ID invalide" }, { status: 400 });
  try {
    const form = await request.formData();
    const file = form.get("image");
    if (!file || typeof file === "string") {
      return NextResponse.json({ error: "Aucune image reçue" }, { status: 400 });
    }
    const error = await addNewsImage(id, Buffer.from(await file.arrayBuffer()));
    if (error) return NextResponse.json({ error }, { status: 400 });
    return NextResponse.json({ ok: true }, { status: 201 });
  } catch (err) {
    logError("POST /api/admin/news/[id]/images", "Ajout d'image impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

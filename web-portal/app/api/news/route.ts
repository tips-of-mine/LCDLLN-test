// GET /api/news — 5 dernières actualités publiées (public).
//
//  - JSON par défaut : {"items":[{id,title,body,link,date,images:[{url,width,height}]}]} ;
//  - ?format=tsv : format texte lu par le launcher (lib/news.ts, newsToTsv).
// Aucune donnée joueur. Cache de 5 min : le launcher l'interroge à chaque ouverture.
import { NextResponse } from "next/server";
import { fetchPublishedNews, newsToTsv, absoluteNewsLink, absoluteImageUrl, NEWS_LATEST } from "@/lib/news";
import { logError } from "@/lib/log";

export const dynamic = "force-dynamic";

const CACHE = "public, max-age=300";

export async function GET(request: Request) {
  const tsv = new URL(request.url).searchParams.get("format") === "tsv";
  try {
    const items = await fetchPublishedNews(NEWS_LATEST);
    if (tsv) {
      return new NextResponse(newsToTsv(items), {
        headers: { "Content-Type": "text/plain; charset=utf-8", "Cache-Control": CACHE },
      });
    }
    return NextResponse.json(
      {
        items: items.map((n) => ({
          id: n.id,
          title: n.title,
          body: n.body,
          link: absoluteNewsLink(n.link_url) || null,
          date: n.published_at,
          images: n.images.map((img) => ({ url: absoluteImageUrl(img) || img.url, width: img.width, height: img.height })),
        })),
      },
      { headers: { "Cache-Control": CACHE } }
    );
  } catch (err) {
    logError("GET /api/news", "Lecture des actualités impossible", { err });
    return NextResponse.json({ error: "Erreur serveur" }, { status: 500 });
  }
}

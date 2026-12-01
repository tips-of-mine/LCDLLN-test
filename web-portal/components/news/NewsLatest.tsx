// Actualités publiées les plus récentes (accueil du portail) ; mêmes entrées que
// l'onglet « Actualités » du launcher. Rien n'est affiché sans actualité ou sans base.
import Link from "next/link";
import { fetchPublishedNews, NEWS_LATEST, type NewsItem } from "@/lib/news";
import NewsCard from "@/components/news/NewsCard";

export default async function NewsLatest() {
  let items: NewsItem[] = [];
  try {
    items = await fetchPublishedNews(NEWS_LATEST);
  } catch {
    return null;
  }
  if (items.length === 0) return null;
  return (
    <>
      <div className="wp-section-title">Actualités</div>
      <div className="wp-section-sub">
        Les annonces de l&apos;équipe. <Link href="/actualites">Toutes les actualités</Link>
      </div>
      <div style={{ marginBottom: "2rem" }}>
        {items.map((n) => (
          <NewsCard key={n.id} item={n} />
        ))}
      </div>
    </>
  );
}

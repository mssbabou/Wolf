import fs from "node:fs";
import { headers } from "next/headers";
import { db, mapFilePath, type MapRow } from "@/lib/db";
import { readMapPreview } from "@/lib/gmap";
import MapPreview from "./MapPreview";

export const dynamic = "force-dynamic";

function formatDate(sqliteDate: string) {
  return new Date(sqliteDate.replace(" ", "T") + "Z").toLocaleDateString("da-DK", {
    day: "numeric",
    month: "short",
    year: "numeric",
    timeZone: "Europe/Copenhagen",
  });
}

function loadPreview(id: number) {
  try {
    return readMapPreview(fs.readFileSync(mapFilePath(id)));
  } catch {
    return null;
  }
}

export default async function Home() {
  const maps = db.prepare("SELECT id, name, author, created_at FROM maps ORDER BY id DESC").all() as MapRow[];
  const host = (await headers()).get("host") ?? "localhost:3000";

  return (
    <div className="page">
      <header className="header">
        <h1>Ulvesteen</h1>
      </header>

      <main>
        <div className="section-title">
          <h2>Nyeste maps</h2>
          <span>{maps.length} {maps.length === 1 ? "map" : "maps"}</span>
        </div>
        {maps.length === 0 ? (
          <div className="empty">Ingen maps endnu.</div>
        ) : (
          <ul className="grid">
            {maps.map((map) => (
              <li key={map.id} className="card">
                <MapPreview preview={loadPreview(map.id)} />
                <div className="info">
                  <div className="name">{map.name}</div>
                  <div className="meta">
                    af <b>{map.author}</b> · {formatDate(map.created_at)}
                  </div>
                </div>
                <div className="actions">
                  <a className="btn play" href={`gmap://${host}/maps/${map.id}`}>
                    ▶ Åbn i spil
                  </a>
                  <a className="btn" href={`/api/maps/${map.id}/file`}>
                    Download
                  </a>
                </div>
              </li>
            ))}
          </ul>
        )}
        <p className="hint">Start Ulvesteen én gang, så virker &quot;Åbn i spil&quot;.</p>
      </main>

      <footer className="footer">
        <a href="https://github.com/mssbabou/Wolf">GitHub</a>
      </footer>
    </div>
  );
}

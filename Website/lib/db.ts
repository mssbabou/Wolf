import fs from "node:fs";
import path from "node:path";
import { DatabaseSync } from "node:sqlite";

const dataDir = process.env.DATA_DIR ?? path.join(process.cwd(), "data");
const mapsDir = path.join(dataDir, "maps");
fs.mkdirSync(mapsDir, { recursive: true });

export const db = new DatabaseSync(path.join(dataDir, "maps.db"));
db.exec(`
  CREATE TABLE IF NOT EXISTS maps (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    name       TEXT NOT NULL,
    author     TEXT NOT NULL,
    created_at TEXT NOT NULL DEFAULT (datetime('now'))
  )
`);

export type MapRow = { id: number; name: string; author: string; created_at: string };

export function mapFilePath(id: number) {
  return path.join(mapsDir, `${id}.gmap`);
}

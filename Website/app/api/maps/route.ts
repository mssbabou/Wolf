import fs from "node:fs";
import { NextRequest, NextResponse } from "next/server";
import { db, mapFilePath } from "@/lib/db";
import { readMapName } from "@/lib/gmap";

const MaxUploadBytes = 100 * 1024 * 1024;

export async function POST(req: NextRequest) {
  const author = req.nextUrl.searchParams.get("author")?.trim().slice(0, 64);
  if (!author) return NextResponse.json({ error: "author mangler" }, { status: 400 });

  const data = Buffer.from(await req.arrayBuffer());
  if (data.length > MaxUploadBytes) return NextResponse.json({ error: "filen er for stor" }, { status: 413 });

  const name = readMapName(data);
  if (name === null) return NextResponse.json({ error: "ikke en .gmap-fil" }, { status: 400 });

  const result = db
    .prepare("INSERT INTO maps (name, author) VALUES (?, ?)")
    .run(name.trim() || "Unavngivet", author);
  const id = Number(result.lastInsertRowid);
  try {
    fs.writeFileSync(mapFilePath(id), data);
  } catch (err) {
    db.prepare("DELETE FROM maps WHERE id = ?").run(id);
    throw err;
  }
  return NextResponse.json({ id }, { status: 201 });
}

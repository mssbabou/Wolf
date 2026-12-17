import fs from "node:fs";
import { db, mapFilePath } from "@/lib/db";

export async function GET(_req: Request, { params }: { params: Promise<{ id: string }> }) {
  const id = Number((await params).id);
  const row = Number.isInteger(id)
    ? (db.prepare("SELECT name FROM maps WHERE id = ?").get(id) as { name: string } | undefined)
    : undefined;
  if (!row || !fs.existsSync(mapFilePath(id))) return new Response("Map findes ikke", { status: 404 });

  const data = fs.readFileSync(mapFilePath(id));
  const asciiName = row.name.replace(/[^A-Za-z0-9 _-]/g, "_") || "map";
  return new Response(new Uint8Array(data), {
    headers: {
      "Content-Type": "application/octet-stream",
      "Content-Length": String(data.length),
      "Content-Disposition": `attachment; filename="${asciiName}.gmap"; filename*=UTF-8''${encodeURIComponent(row.name)}.gmap`,
    },
  });
}

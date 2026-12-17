export function readMapName(data: Buffer): string | null {
  if (data.length < 12 || data.toString("latin1", 0, 4) !== "GMAP") return null;
  const nameLength = data.readUInt32LE(8);
  if (nameLength > 256 || 12 + nameLength > data.length) return null;
  return data.toString("utf8", 12, 12 + nameLength);
}

export type MapPreview = {
  width: number;
  height: number;
  walls: boolean[];
  start: { x: number; y: number };
  end: { x: number; y: number };
};

export function readMapPreview(data: Buffer): MapPreview | null {
  if (readMapName(data) === null) return null;
  let pos = 12 + data.readUInt32LE(8);
  if (pos + 28 > data.length) return null;

  const start = { x: data.readFloatLE(pos), y: data.readFloatLE(pos + 4) };
  const end = { x: data.readInt32LE(pos + 12), y: data.readInt32LE(pos + 16) };
  const width = data.readUInt32LE(pos + 20);
  const height = data.readUInt32LE(pos + 24);
  pos += 28;
  if (width === 0 || height === 0 || width > 1024 || height > 1024 || pos + width * height > data.length) return null;

  const walls = Array.from(data.subarray(pos, pos + width * height), (tile) => (tile & 0x80) !== 0);
  return { width, height, walls, start, end };
}

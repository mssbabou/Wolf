import type { MapPreview as Preview } from "@/lib/gmap";

export default function MapPreview({ preview }: { preview: Preview | null }) {
  if (!preview) return <div className="preview preview-missing">?</div>;

  const { width, height, walls, start, end } = preview;
  let wallPath = "";
  walls.forEach((wall, i) => {
    if (wall) wallPath += `M${i % width} ${Math.floor(i / width)}h1v1h-1z`;
  });

  return (
    <div className="thumb">
      <svg className="preview" viewBox={`-1 -1 ${width + 2} ${height + 2}`} preserveAspectRatio="xMidYMid meet">
        <path d={wallPath} className="wall" />
        <rect x={end.x + 0.15} y={end.y + 0.15} width={0.7} height={0.7} className="goal" />
        <circle cx={start.x} cy={start.y} r={0.35} className="start" />
      </svg>
      <span className="size">
        {width}×{height}
      </span>
    </div>
  );
}

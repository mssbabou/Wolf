#include "MapFile.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <string>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_log.h>

namespace {

constexpr char Magic[4] = { 'G', 'M', 'A', 'P' };
constexpr uint32_t FormatVersion = 1;

constexpr uint32_t MaxNameLength = 256;
constexpr uint32_t MaxSprites = 256;
constexpr uint32_t MaxBillboards = 4096;

struct Writer {
    SDL_IOStream* io;
    bool ok = true;

    void bytes(const void* data, size_t n) { if (ok && n > 0) ok = SDL_WriteIO(io, data, n) == n; }
    void u8(uint8_t v)   { if (ok) ok = SDL_WriteU8(io, v); }
    void u32(uint32_t v) { if (ok) ok = SDL_WriteU32LE(io, v); }
    void s32(int32_t v)  { if (ok) ok = SDL_WriteS32LE(io, v); }
    void f32(float v)    { u32(std::bit_cast<uint32_t>(v)); }
};

struct Reader {
    SDL_IOStream* io;
    bool ok = true;

    void bytes(void* data, size_t n) { if (ok && n > 0) ok = SDL_ReadIO(io, data, n) == n; }
    uint8_t  u8()  { uint8_t v = 0;  if (ok) ok = SDL_ReadU8(io, &v);    return v; }
    uint32_t u32() { uint32_t v = 0; if (ok) ok = SDL_ReadU32LE(io, &v); return v; }
    int32_t  s32() { int32_t v = 0;  if (ok) ok = SDL_ReadS32LE(io, &v); return v; }
    float    f32() { return std::bit_cast<float>(u32()); }
};

bool isPowerOfTwo(uint32_t n) { return n != 0 && (n & (n - 1)) == 0; }

void writeTexture(Writer& w, const Texture& t) {
    w.u32(static_cast<uint32_t>(t.width));
    w.u32(static_cast<uint32_t>(t.height));
    std::vector<uint8_t> rgba(t.pixels.size() * 4);
    for (size_t i = 0; i < t.pixels.size(); i++) {
        rgba[i * 4 + 0] = t.pixels[i].r;
        rgba[i * 4 + 1] = t.pixels[i].g;
        rgba[i * 4 + 2] = t.pixels[i].b;
        rgba[i * 4 + 3] = t.pixels[i].a;
    }
    w.bytes(rgba.data(), rgba.size());
}

std::optional<Texture> readTexture(Reader& r, bool powerOfTwo) {
    uint32_t width = r.u32(), height = r.u32();
    if (!r.ok || width == 0 || height == 0)
        return std::nullopt;
    if (width > uint32_t(MaxTextureSize) || height > uint32_t(MaxTextureSize))
        return std::nullopt;
    if (powerOfTwo && (!isPowerOfTwo(width) || !isPowerOfTwo(height)))
        return std::nullopt;

    std::vector<uint8_t> rgba(size_t(width) * height * 4);
    r.bytes(rgba.data(), rgba.size());
    if (!r.ok)
        return std::nullopt;

    Texture t;
    t.width = static_cast<int>(width);
    t.height = static_cast<int>(height);
    t.maskX = t.width - 1;
    t.maskY = t.height - 1;
    t.pixels.resize(size_t(width) * height);
    for (size_t i = 0; i < t.pixels.size(); i++)
        t.pixels[i] = Color{ rgba[i * 4 + 0], rgba[i * 4 + 1], rgba[i * 4 + 2], rgba[i * 4 + 3] };
    return t;
}

const char* readMap(Reader& r, Level& level) {
    constexpr const char* truncated = "file is truncated";

    char magic[4] = {};
    r.bytes(magic, sizeof(magic));
    if (!r.ok || std::memcmp(magic, Magic, sizeof(Magic)) != 0)
        return "not a .gmap file";

    uint32_t version = r.u32();
    if (!r.ok) return truncated;
    if (version != FormatVersion) return "unsupported format version";

    uint32_t nameLength = r.u32();
    if (!r.ok) return truncated;
    if (nameLength > MaxNameLength) return "map name too long";
    level.name.resize(nameLength);
    r.bytes(level.name.data(), nameLength);

    level.player.pos.x = r.f32();
    level.player.pos.y = r.f32();
    level.player.rotation = r.f32();
    level.playerEndX = r.s32();
    level.playerEndY = r.s32();

    uint32_t gridWidth = r.u32(), gridHeight = r.u32();
    if (!r.ok) return truncated;
    if (gridWidth == 0 || gridHeight == 0 || gridWidth > uint32_t(MaxGridSize) || gridHeight > uint32_t(MaxGridSize))
        return "bad grid size";
    level.grid = Grid(static_cast<int>(gridWidth), static_cast<int>(gridHeight));
    r.bytes(level.grid.tiles.data(), level.grid.tiles.size());

    uint32_t textureCount = r.u32();
    if (!r.ok) return truncated;
    if (textureCount == 0 || textureCount > uint32_t(MaxTextures)) return "bad tile texture count";
    for (uint32_t i = 0; i < textureCount; i++) {
        auto tex = readTexture(r, true);
        if (!tex) return r.ok ? "bad tile texture" : truncated;
        level.textures.push_back(std::move(*tex));
    }

    uint32_t spriteCount = r.u32();
    if (!r.ok) return truncated;
    if (spriteCount > MaxSprites) return "too many sprites";
    for (uint32_t i = 0; i < spriteCount; i++) {
        auto tex = readTexture(r, false);
        if (!tex) return r.ok ? "bad sprite" : truncated;
        level.sprites.push_back(std::move(*tex));
    }

    uint32_t billboardCount = r.u32();
    if (!r.ok) return truncated;
    if (billboardCount > MaxBillboards) return "too many billboards";
    for (uint32_t i = 0; i < billboardCount; i++) {
        Billboard b;
        b.pos.x = r.f32();
        b.pos.y = r.f32();
        b.width = r.f32();
        b.sprite = r.s32();
        if (!r.ok) return truncated;
        if (b.sprite < 0 || uint32_t(b.sprite) >= spriteCount) return "billboard uses a missing sprite";
        level.billboards.push_back(b);
    }

    uint32_t enemyCount = r.u32();
    if (!r.ok) return truncated;
    if (enemyCount > billboardCount) return "more enemies than billboards";
    for (uint32_t i = 0; i < enemyCount; i++) {
        Enemy e;
        e.billboardIndex = r.u32();
        e.health = r.u8();
        e.walkSpeed = r.f32();
        e.targetStopRadius = r.f32();
        e.viewDistance = r.f32();
        if (!r.ok) return truncated;
        if (e.billboardIndex >= billboardCount) return "enemy uses a missing billboard";
        level.enemies.push_back(e);
    }

    level.view.fogDensity = r.f32();
    level.view.fogColor[0] = r.f32();
    level.view.fogColor[1] = r.f32();
    level.view.fogColor[2] = r.f32();
    level.view.horizontalFOV = r.f32();
    if (!r.ok) return truncated;
    // Written this way so NaN is rejected too
    if (!(level.view.horizontalFOV > 0.0f && level.view.horizontalFOV < 180.0f)) return "bad field of view";

    // The renderer indexes textures[tile] without checking, so every tile must point at a real texture
    for (uint8_t tile : level.grid.tiles)
        if (Tile::texIndex(tile) >= textureCount)
            return "grid uses a missing tile texture";

    return nullptr;
}

}

bool saveMap(const char* path, const Level& level) {
    std::string tmpPath = std::string(path) + ".tmp";
    SDL_IOStream* io = SDL_IOFromFile(tmpPath.c_str(), "wb");
    if (!io) {
        SDL_Log("Failed to save map '%s': %s", path, SDL_GetError());
        return false;
    }

    Writer w{ io };
    w.bytes(Magic, sizeof(Magic));
    w.u32(FormatVersion);

    size_t nameLength = std::min(level.name.size(), size_t(MaxNameLength));
    w.u32(static_cast<uint32_t>(nameLength));
    w.bytes(level.name.data(), nameLength);

    w.f32(level.player.pos.x);
    w.f32(level.player.pos.y);
    w.f32(level.player.rotation);
    w.s32(level.playerEndX);
    w.s32(level.playerEndY);

    w.u32(static_cast<uint32_t>(level.grid.width));
    w.u32(static_cast<uint32_t>(level.grid.height));
    w.bytes(level.grid.tiles.data(), level.grid.tiles.size());

    w.u32(static_cast<uint32_t>(level.textures.size()));
    for (const Texture& t : level.textures) writeTexture(w, t);

    w.u32(static_cast<uint32_t>(level.sprites.size()));
    for (const Texture& t : level.sprites) writeTexture(w, t);

    w.u32(static_cast<uint32_t>(level.billboards.size()));
    for (const Billboard& b : level.billboards) {
        w.f32(b.pos.x);
        w.f32(b.pos.y);
        w.f32(b.width);
        w.s32(b.sprite);
    }

    w.u32(static_cast<uint32_t>(level.enemies.size()));
    for (const Enemy& e : level.enemies) {
        w.u32(e.billboardIndex);
        w.u8(e.health);
        w.f32(e.walkSpeed);
        w.f32(e.targetStopRadius);
        w.f32(e.viewDistance);
    }

    w.f32(level.view.fogDensity);
    w.f32(level.view.fogColor[0]);
    w.f32(level.view.fogColor[1]);
    w.f32(level.view.fogColor[2]);
    w.f32(level.view.horizontalFOV);

    bool closed = SDL_CloseIO(io);
    if (!w.ok || !closed) {
        SDL_Log("Failed to write map '%s': %s", path, SDL_GetError());
        SDL_RemovePath(tmpPath.c_str());
        return false;
    }
    if (!SDL_RenamePath(tmpPath.c_str(), path)) {
        SDL_Log("Failed to replace map '%s': %s", path, SDL_GetError());
        SDL_RemovePath(tmpPath.c_str());
        return false;
    }
    return true;
}

static std::optional<Level> loadMapFrom(SDL_IOStream* io, const char* what) {
    Reader r{ io };
    Level level;
    const char* error = readMap(r, level);
    SDL_CloseIO(io);
    if (error) {
        SDL_Log("Failed to load map '%s': %s", what, error);
        return std::nullopt;
    }
    return level;
}

std::optional<Level> loadMap(const char* path) {
    SDL_IOStream* io = SDL_IOFromFile(path, "rb");
    if (!io) {
        SDL_Log("Failed to open map '%s': %s", path, SDL_GetError());
        return std::nullopt;
    }
    return loadMapFrom(io, path);
}

std::optional<Level> loadMapFromMemory(const void* data, size_t size) {
    SDL_IOStream* io = SDL_IOFromConstMem(data, size);
    if (!io) {
        SDL_Log("Failed to open map from memory: %s", SDL_GetError());
        return std::nullopt;
    }
    return loadMapFrom(io, "<memory>");
}

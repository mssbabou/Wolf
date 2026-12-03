#include "Texture.h"
#include "Assets.h"

#include <algorithm>
#include <cmath>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include <stb_image.h>

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <deprecated/stb_image_resize2.h>

static int nearestPowerOfTwo(int n) {
    int p = 1;
    while (p * 2 <= n) p *= 2;
    if (n - p >= 2 * p - n) p *= 2;
    return std::min(p, MaxTextureSize);
}

static void targetSize(int w, int h, TextureKind kind, int& outW, int& outH) {
    if (kind == TextureKind::Tile) {
        outW = nearestPowerOfTwo(w);
        outH = nearestPowerOfTwo(h);
        return;
    }

    int longest = std::max(w, h);
    if (longest <= MaxTextureSize) {
        outW = w;
        outH = h;
        return;
    }

    float scale = static_cast<float>(MaxTextureSize) / longest;
    outW = std::max(1, static_cast<int>(std::round(w * scale)));
    outH = std::max(1, static_cast<int>(std::round(h * scale)));
}

static std::optional<Texture> decode(const unsigned char* bytes, size_t size, const char* path, TextureKind kind);

std::optional<Texture> Texture::load(const char* path, TextureKind kind) {
    const Asset* asset = findAsset(path);
    if (!asset) {
        SDL_Log("Texture '%s' is not an embedded asset", path);
        return std::nullopt;
    }
    return decode(asset->data, asset->size, path, kind);
}

std::optional<Texture> Texture::loadFile(const char* path, TextureKind kind) {
    size_t size = 0;
    void* bytes = SDL_LoadFile(path, &size);
    if (!bytes) {
        SDL_Log("Failed to read '%s': %s", path, SDL_GetError());
        return std::nullopt;
    }
    auto tex = decode(static_cast<const unsigned char*>(bytes), size, path, kind);
    SDL_free(bytes);
    return tex;
}

static std::optional<Texture> decode(const unsigned char* bytes, size_t size, const char* path, TextureKind kind) {
    int w, h, channels;
    unsigned char* data = stbi_load_from_memory(bytes, static_cast<int>(size), &w, &h, &channels, 4);
    if (!data) {
        SDL_Log("Failed to load texture '%s': %s", path, stbi_failure_reason());
        return std::nullopt;
    }

    int tw, th;
    targetSize(w, h, kind, tw, th);

    std::vector<unsigned char> resized;
    const unsigned char* src = data;
    if (tw != w || th != h) {
        resized.resize(size_t(tw) * th * 4);
        if (!stbir_resize_uint8_srgb(data, w, h, 0, resized.data(), tw, th, 0, STBIR_RGBA)) {
            SDL_Log("Failed to resize texture '%s'", path);
            stbi_image_free(data);
            return std::nullopt;
        }
        SDL_Log("Resized texture '%s' %dx%d -> %dx%d", path, w, h, tw, th);
        src = resized.data();
    }

    Texture tex;
    tex.width = tw;
    tex.height = th;
    tex.maskX = tw - 1;
    tex.maskY = th - 1;
    tex.pixels.resize(size_t(tw) * th);
    for (size_t i = 0; i < tex.pixels.size(); i++) {
        const unsigned char* p = src + i * 4;
        tex.pixels[i] = Color{ p[0], p[1], p[2], p[3] };
    }

    stbi_image_free(data);
    return tex;
}

Color Texture::sampleClamped(float u, float v) const {
    int x = std::clamp(static_cast<int>(u * width), 0, width - 1);
    int y = std::clamp(static_cast<int>(v * height), 0, height - 1);
    return at(x, y);
}

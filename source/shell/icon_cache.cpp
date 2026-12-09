// icon_cache — file-based icon cache for homebrew .3dsx icons
//
// Extracts icons from .3dsx files, converts to RGBA8, and caches to SD.
// The decode mirrors smdh.cpp (hbmenu-derived, verified against the
// official tex3ds tool): sequential RGB565 reads, 3x2 PICA tile layout,
// ABGR texel bytes. Decoded icons also stay in an in-memory cache so
// per-frame callers (drawer Draw/OnFrame) never reallocate textures.

#include <3ds.h>
#include <algorithm>
#include <codecvt>
#include <cstdio>
#include <cstring>
#include <locale>
#include <string>
#include <vector>

#include "fs.h"
#include "icon_cache.h"
#include "log.h"

#define ICON_CACHE_DIR "/3ds/.iconcache"
#define ICON_MAGIC_3DSX 0x58534433 // '3DSX'
#define ICON_MAGIC_SMDH 0x48444D53 // 'SMDH'

/* SMDH header structure */
typedef struct {
    u32 magic;
    u16 version;
    u16 reserved;
} SmdhHeader;

typedef struct {
    u16 shortDescription[0x40];
    u16 longDescription[0x80];
    u16 publisher[0x40];
} SmdhTitle;

typedef struct {
    u8 gameRatings[0x10];
    u32 regionLock;
    u8 matchMakerId[0xC];
    u32 flags;
    u16 eulaVersion;
    u16 reserved;
    u32 defaultFrame;
    u32 cecId;
} SmdhSettings;

typedef struct {
    SmdhHeader header;
    SmdhTitle applicationTitles[16];
    SmdhSettings settings;
    u8 reserved[0x8];
    u8 smallIconData[0x480];
    u16 bigIconData[0x900];
} Smdh;

/* 3DSX header */
typedef struct {
    u32 magic;
    u16 headerSize, relocHdrSize;
    u32 formatVer;
    u32 flags;
    u32 codeSegSize, rodataSegSize, dataSegSize, bssSize;
    u32 smdhOffset, smdhSize;
    u32 fsOffset;
} Smdh3dsxHeader;

/* hbmenu tileOrder: 8x8 Morton offsets, the source layout of bigIconData. */
static const u8 hb_tile_order[64] = {
    0, 1, 8, 9, 2, 3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27,
    4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31,
    32, 33, 40, 41, 34, 35, 42, 43, 48, 49, 56, 57, 50, 51, 58, 59,
    36, 37, 44, 45, 38, 39, 46, 47, 52, 53, 60, 61, 54, 55, 62, 63
};

/* tex3ds "3x2" intra-tile offsets: the destination layout PICA expects. */
static u8 tex3ds_tile[64];

static void build_tile_table(void) {
    for (int ty = 0; ty < 8; ty++) {
        for (int tx = 0; tx < 8; tx++) {
            tex3ds_tile[(ty << 3) | tx] = (u8)(
                ((tx & 1) << 0) | ((ty & 1) << 1) |
                ((tx & 2) << 1) | ((ty & 2) << 2) |
                ((tx & 4) << 2) | ((ty & 4) << 3));
        }
    }
}

/* Simple hash function for file paths */
static u32 hash_path(const std::string &path) {
    u32 hash = 5381;
    for (char c : path) {
        hash = ((hash << 5) + hash) + (u8)c;
    }
    return hash;
}

/* Get cache file path for a .3dsx file */
static std::string get_cache_path(const std::string &path) {
    u32 hash = hash_path(path);
    char filename[32];
    snprintf(filename, sizeof(filename), "%08X.rgba", (unsigned)hash);
    return std::string(ICON_CACHE_DIR) + "/" + filename;
}

/* FSUSER paths carry no device prefix (HBLoader's launch_path has
 * "sdmc:") and are UTF16 so non-ASCII homebrew names survive. */
static FS_Path make_path(const std::string &path) {
    std::string fs_path = path;
    if (fs_path.compare(0, 5, "sdmc:") == 0)
        fs_path.erase(0, 5);
    std::u16string u16 = std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}.from_bytes(fs_path);
    return fsMakePath(PATH_UTF16, u16.c_str());
}

/* Read from file at offset */
static bool read_file_at(const std::string &path, u64 offset, void *dst, u32 size) {
    Handle file = 0;
    u32 bytes_read = 0;

    if (R_FAILED(FSUSER_OpenFile(&file, sdmc_archive, make_path(path), FS_OPEN_READ, 0)))
        return false;

    bool ok = R_SUCCEEDED(FSFILE_Read(file, &bytes_read, offset, dst, size)) && (bytes_read == size);

    FSFILE_Close(file);
    return ok;
}

/* Write to file at offset */
static bool write_file_at(const std::string &path, u64 offset, const void *src, u32 size) {
    Handle file = 0;
    u32 bytes_written = 0;

    if (R_FAILED(FSUSER_OpenFile(&file, sdmc_archive, make_path(path), FS_OPEN_WRITE | FS_OPEN_CREATE, 0)))
        return false;

    bool ok = R_SUCCEEDED(FSFILE_Write(file, &bytes_written, offset, src, size, FS_WRITE_FLUSH)) && (bytes_written == size);

    FSFILE_Close(file);
    return ok;
}

/* UTF16 field -> UTF8; surrogates dropped (codecvt aborts without
 * exceptions in devkitARM). */
static std::string title_to_utf8(const u16 *src, std::size_t max_chars) {
    std::u16string clean;
    for (std::size_t i = 0; (i < max_chars) && src[i]; i++) {
        u16 c = src[i];
        if ((c >= 0xD800) && (c <= 0xDFFF))
            continue;
        clean.push_back((char16_t)c);
    }

    return std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t> {}.to_bytes(clean);
}

/* Fill tex->data with the 48x48 icon in the exact PICA texture layout
 * (tex3ds "3x2") and ABGR texel bytes — same decode as smdh.cpp. */
static void fill_tex(C3D_Tex *tex, const Smdh *smdh) {
    u8 *dst = static_cast<u8 *>(tex->data);
    const u16 *data = smdh->bigIconData;

    for (int j = 0; j < 48; j += 8) {       /* src block row */
        for (int i = 0; i < 48; i += 8) {   /* src block col */
            for (int k = 0; k < 8 * 8; k++) {
                u8 ix = (u8)(i + (hb_tile_order[k] & 0x7));
                u8 iy = (u8)(j + (hb_tile_order[k] >> 3));
                u16 v = *data++;

                u32 unit = ((iy >> 3) * 512 + (ix >> 3) * 64 + tex3ds_tile[((iy & 7) << 3) | (ix & 7)]) * 4;

                dst[unit + 0] = 0xFF;                                                     /* A */
                dst[unit + 1] = (u8)(((v & 0x1F) << 3) | ((v & 0x1F) >> 2));              /* B */
                dst[unit + 2] = (u8)(((v >> 5) & 0x3F) << 2 | ((v >> 5) & 0x3F) >> 4);    /* G */
                dst[unit + 3] = (u8)(((v >> 11) & 0x1F) << 3 | ((v >> 11) & 0x1F) >> 2);  /* R */
            }
        }
    }
}

/* Allocate a 64x64 texture holding the 48x48 icon (top-left, PICA layout). */
static bool make_icon(C2D_Image *out, const Smdh *smdh) {
    C3D_Tex *tex = new C3D_Tex;
    if (!C3D_TexInit(tex, 64, 64, GPU_RGBA8)) {
        delete tex;
        return false;
    }

    build_tile_table();
    fill_tex(tex, smdh);
    C3D_TexSetFilter(tex, GPU_LINEAR, GPU_LINEAR);

    Tex3DS_SubTexture *subtex = new Tex3DS_SubTexture;
    subtex->width = 48;
    subtex->height = 48;
    subtex->left = 0.0f;
    subtex->top = 1.0f;
    subtex->right = 48.0f / 64.0f;
    subtex->bottom = 1.0f - (48.0f / 64.0f);

    out->tex = tex;
    out->subtex = subtex;
    return true;
}

namespace IconCache {

/* In-memory decoded-icon cache: Draw/OnFrame call LoadFromCache per row
 * every frame; without it each call would allocate a fresh GPU texture. */
struct MemEntry {
    std::string path;
    C2D_Image image;
    std::string name;
};

static std::vector<MemEntry> mem_cache;

static bool mem_find(const std::string &path, C2D_Image *outImage, std::string *outName) {
    for (const MemEntry &e : mem_cache) {
        if (e.path == path) {
            if (outImage)
                *outImage = e.image;
            if (outName)
                *outName = e.name;
            return true;
        }
    }
    return false;
}

static void mem_store(const std::string &path, const C2D_Image &image, const std::string &name) {
    for (MemEntry &e : mem_cache) {
        if (e.path == path) {
            e.image = image;
            e.name = name;
            return;
        }
    }
    mem_cache.push_back(MemEntry{ path, image, name });
}

static bool ensure_cache_dir(void) {
    return R_SUCCEEDED(FSUSER_CreateDirectory(sdmc_archive, make_path(ICON_CACHE_DIR), 0700));
}

static bool load_from_3dsx(const std::string &path, C2D_Image *outImage, std::string *outName) {
    /* Read the 3DSX header */
    Smdh3dsxHeader hdr;
    if (!read_file_at(path, 0, &hdr, sizeof(hdr)))
        return false;

    if ((hdr.magic != ICON_MAGIC_3DSX) || (hdr.headerSize < 44))
        return false;

    /* Read the SMDH data from the offset specified in the header */
    Smdh smdh;
    if (!read_file_at(path, hdr.smdhOffset, &smdh, sizeof(smdh)))
        return false;

    if (smdh.header.magic != ICON_MAGIC_SMDH)
        return false;

    if (!make_icon(outImage, &smdh))
        return false;

    if (outName)
        *outName = title_to_utf8(smdh.applicationTitles[1].shortDescription, 0x40);

    return true;
}

static bool load_from_cache(const std::string &path, C2D_Image *outImage, std::string *outName) {
    std::string cache_path = get_cache_path(path);

    /* Read header */
    u32 magic;
    if (!read_file_at(cache_path, 0, &magic, sizeof(magic)))
        return false;

    if (magic != 0x52474241) { /* 'RGBA' */
        return false;
    }

    /* Read name length */
    u32 name_len;
    if (!read_file_at(cache_path, 4, &name_len, sizeof(name_len)))
        return false;

    if (name_len > 256) {
        return false;
    }

    /* Read name */
    char name_buf[256];
    if (!read_file_at(cache_path, 8, name_buf, name_len))
        return false;

    if (outName)
        *outName = std::string(name_buf, name_len);

    /* Create texture and read the full 64x64 RGBA8 data (PICA layout) */
    C3D_Tex *tex = new C3D_Tex;
    if (!C3D_TexInit(tex, 64, 64, GPU_RGBA8)) {
        delete tex;
        return false;
    }

    if (!read_file_at(cache_path, 8 + name_len, tex->data, 64 * 64 * 4)) {
        C3D_TexDelete(tex);
        delete tex;
        return false;
    }

    C3D_TexSetFilter(tex, GPU_LINEAR, GPU_LINEAR);

    /* Create subtexture */
    Tex3DS_SubTexture *subtex = new Tex3DS_SubTexture;
    subtex->width = 48;
    subtex->height = 48;
    subtex->left = 0.0f;
    subtex->top = 1.0f;
    subtex->right = 48.0f / 64.0f;
    subtex->bottom = 1.0f - (48.0f / 64.0f);

    outImage->tex = tex;
    outImage->subtex = subtex;

    return true;
}

static bool save_to_cache(const std::string &path, const C2D_Image &image, const std::string &name) {
    std::string cache_path = get_cache_path(path);

    /* Prepare header */
    u32 magic = 0x52474241; /* 'RGBA' */
    u32 name_len = static_cast<u32>(name.length());

    /* Write header */
    if (!write_file_at(cache_path, 0, &magic, sizeof(magic)))
        return false;

    if (!write_file_at(cache_path, 4, &name_len, sizeof(name_len)))
        return false;

    if (!write_file_at(cache_path, 8, name.c_str(), name_len))
        return false;

    /* Write the full 64x64 RGBA8 texture data */
    return write_file_at(cache_path, 8 + name_len, image.tex->data, 64 * 64 * 4);
}

void Init(void) {
    ensure_cache_dir();
}

bool LoadFrom3DSX(const std::string &path, C2D_Image *outImage, std::string *outName) {
    if (mem_find(path, outImage, outName))
        return true;

    std::string name;
    if (!load_from_3dsx(path, outImage, &name))
        return false;

    mem_store(path, *outImage, name);
    if (outName)
        *outName = name;
    return true;
}

bool SaveToCache(const std::string &path, const C2D_Image &image, const std::string &name) {
    return save_to_cache(path, image, name);
}

bool LoadFromCache(const std::string &path, C2D_Image *outImage, std::string *outName) {
    if (mem_find(path, outImage, outName))
        return true;

    std::string name;
    if (!load_from_cache(path, outImage, &name))
        return false;

    mem_store(path, *outImage, name);
    if (outName)
        *outName = name;
    return true;
}

void Clear(void) {
    for (MemEntry &e : mem_cache) {
        C3D_TexDelete(e.image.tex);
        delete e.image.tex;
        delete e.image.subtex;
    }
    mem_cache.clear();

    FSUSER_DeleteDirectoryRecursively(sdmc_archive, make_path(ICON_CACHE_DIR));
}

} // namespace IconCache
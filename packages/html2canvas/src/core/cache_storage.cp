// Resource cache and URL handling (port of core/cache-storage.ts)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub struct ResourceOptions {
    pub allow_taint: bool = false,
    pub image_timeout: u32 = 15000,
    pub proxy: ([]const u8)? = null,
    pub use_cors: bool = false,
}

pub enum CacheEntryKind {
    Image,
    Svg,
    Raw,
}

pub struct CachedImage {
    pub width: u32,
    pub height: u32,
    pub pixels: []u8,
    pub kind: CacheEntryKind,
}

pub struct CacheItem {
    pub key: []const u8,
    pub image: CachedImage,
}

pub struct Cache {
    pub options: ResourceOptions,
    pub origin: []const u8,
    pub items: ManagedVec<CacheItem>,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, options: ResourceOptions, origin: []const u8): Cache {
        return Cache {
            options: options,
            origin: origin,
            items: ManagedVec<CacheItem>.init(alloc),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        for (item of _.items.items) {
            unsafe { _.alloc.free(item.key); }
            if (item.image.pixels.len > 0) {
                unsafe { _.alloc.free(item.image.pixels); }
            }
        }
        _.items.deinit();
    }

    pub fn has(key: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.key, key)) {
                return true;
            }
        }
        return false;
    }

    pub fn match(key: []const u8): CachedImage? {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.key, key)) {
                return item.image;
            }
        }
        return null;
    }

    pub fn put(*_, key: []const u8, width: u32, height: u32, pixels: []const u8, kind: CacheEntryKind): !void {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].key, key)) {
                if (_.items.items[i].image.pixels.len > 0) {
                    unsafe { _.alloc.free(_.items.items[i].image.pixels); }
                }
                _.items.items[i].image = CachedImage {
                    width: width,
                    height: height,
                    pixels: try unsafe { _.alloc.dupe(u8, pixels) },
                    kind: kind,
                };
                return;
            }
            i += 1;
        }
        const key_copy = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(key_copy); } }
        const pix_copy = try unsafe { _.alloc.dupe(u8, pixels) };
        errdefer { unsafe { _.alloc.free(pix_copy); } }
        try _.items.push(CacheItem {
            key: key_copy,
            image: CachedImage {
                width: width,
                height: height,
                pixels: pix_copy,
                kind: kind,
            },
        });
    }

    pub fn addImage(*_, src: []const u8): !bool {
        if (_.has(src)) {
            return true;
        }
        if (isBlobImage(src) || isInlineImage(src) || _.isSameOrigin(src) || _.options.use_cors || _.options.allow_taint || _.hasProxy()) {
            const empty: []const u8 = "";
            const kind = if (isSvg(src)) CacheEntryKind.Svg else CacheEntryKind.Image;
            try _.put(src, 0, 0, empty, kind);
            return true;
        }
        return false;
    }

    pub fn hasProxy(): bool {
        if (p := _.options.proxy) {
            return p.len > 0;
        }
        return false;
    }

    pub fn isSameOrigin(url: []const u8): bool {
        const target_origin = extractOrigin(url);
        if (target_origin.len == 0) {
            return true;
        }
        return std.mem.eql(u8, target_origin, _.origin);
    }

    pub fn buildProxyUrl(src: []const u8, alloc: std.mem.Allocator): ![]u8 {
        if (p := _.options.proxy) {
            return std.fmt.allocPrint(alloc, "{s}?url={s}&responseType=blob", .{ p, src });
        }
        return unsafe { alloc.dupe(u8, src) };
    }

    pub fn count(): usize {
        return _.items.items.len;
    }
}

pub fn isInlineImage(src: []const u8): bool {
    return std.mem.startsWith(u8, src, "data:");
}

pub fn isInlineBase64Image(src: []const u8): bool {
    return std.mem.startsWith(u8, src, "data:image/") && std.mem.indexOf(u8, src, ";base64,") != null;
}

pub fn isBlobImage(src: []const u8): bool {
    return std.mem.startsWith(u8, src, "blob:");
}

pub fn isSvg(src: []const u8): bool {
    if (std.mem.startsWith(u8, src, "data:image/svg+xml")) {
        return true;
    }
    if (std.mem.endsWith(u8, src, ".svg") || std.mem.endsWith(u8, src, ".SVG")) {
        return true;
    }
    return false;
}

pub fn extractOrigin(url: []const u8): []const u8 {
    if (scheme_end := std.mem.indexOf(u8, url, "://")) {
        const after_scheme = scheme_end + 3;
        if (after_scheme >= url.len) return url;
        let i: usize = after_scheme;
        while (i < url.len) {
            if (url[i] == '/' || url[i] == '?' || url[i] == '#') {
                return url[0..i];
            }
            i += 1;
        }
        return url;
    }
    return "";
}

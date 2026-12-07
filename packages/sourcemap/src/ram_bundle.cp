// React Native Indexed & File RAM Bundle parser and builder (mirrors sourcemap::ram_bundle).
const std = @import("std");
import { SourceMapError } from "./errors.cp";

/// Magic header for React Native Indexed RAM bundles (little-endian `0xFB0BD1E5`).
pub const RAM_BUNDLE_MAGIC: u32 = 0xFB0BD1E5;
/// Header size in bytes: `magic (u32) + module_count (u32) + startup_code_size (u32)`.
pub const RAM_BUNDLE_HEADER_SIZE: usize = 12;
/// Table-of-contents entry size in bytes: `offset (u32) + length (u32)`.
pub const RAM_BUNDLE_TOC_ENTRY_SIZE: usize = 8;

/// Kind of React Native RAM bundle.
pub enum RamBundleType {
    indexed,
    file,
}

/// A single table-of-contents entry in an Indexed RAM bundle.
pub struct RamBundleTocEntry {
    pub offset: u32,
    pub length: u32,
}

/// A single decoded JavaScript module from a RAM bundle.
pub struct RamBundleModule {
    pub id: usize,
    pub data: []const u8,
}

/// Returns true if `slice` starts with the Indexed RAM bundle magic number `0xFB0BD1E5`.
pub fn isRamBundleSlice(slice: []const u8): bool {
    if (slice.len < 4) return false;
    let b: [4]u8 = undefined;
    @memcpy(&b, slice[0..4]);
    return std.mem.readInt(u32, &b, .little) == RAM_BUNDLE_MAGIC;
}

/// Zero-copy parser for React Native Indexed RAM bundles (`index.android.bundle` / `main.jsbundle`).
pub struct RamBundle {
    pub bundle_type: RamBundleType,
    pub data: []const u8,
    pub module_count: usize,
    pub startup_code_size: usize,
    pub base_offset: usize,

    /// Parses an Indexed RAM bundle from an in-memory byte slice.
    pub static fn parseIndexed(slice: []const u8): RamBundle! {
        if (slice.len < RAM_BUNDLE_HEADER_SIZE) return error.InvalidRamBundleMagic;
        const magic = readU32Le(slice, 0);
        if (magic != RAM_BUNDLE_MAGIC) return error.InvalidRamBundleMagic;

        const mod_count: usize = @intCast(readU32Le(slice, 4));
        const startup_size: usize = @intCast(readU32Le(slice, 8));
        const toc_bytes = mod_count * RAM_BUNDLE_TOC_ENTRY_SIZE;
        const base_offset = RAM_BUNDLE_HEADER_SIZE + toc_bytes;
        if (base_offset + startup_size > slice.len) {
            return error.InvalidRamBundleIndex;
        }
        return RamBundle {
            .bundle_type = .indexed,
            .data = slice,
            .module_count = mod_count,
            .startup_code_size = startup_size,
            .base_offset = base_offset,
        };
    }

    pub fn getBundleType(): RamBundleType {
        return _.bundle_type;
    }

    pub fn getModuleCount(): usize {
        return _.module_count;
    }

    /// Returns the startup JavaScript code (stripping trailing NUL terminator if present).
    pub fn getStartupCode(): []const u8 {
        const raw = _.data[_.base_offset.._.base_offset + _.startup_code_size];
        if (raw.len > 0 and raw[raw.len - 1] == 0) {
            return raw[0..raw.len - 1];
        }
        return raw;
    }

    /// Returns the raw TOC entry for module `id`.
    pub fn getTocEntry(id: usize): RamBundleTocEntry! {
        if (id >= _.module_count) return error.InvalidRamBundleIndex;
        const pos = RAM_BUNDLE_HEADER_SIZE + id * RAM_BUNDLE_TOC_ENTRY_SIZE;
        return RamBundleTocEntry {
            .offset = readU32Le(_.data, pos),
            .length = readU32Le(_.data, pos + 4),
        };
    }

    /// Returns the JavaScript source for module `id` (stripping trailing NUL terminator).
    /// Returns `null` if the module slot is empty (length == 0).
    pub fn getModule(id: usize): (([]const u8)?)! {
        const entry = try _.getTocEntry(id);
        if (entry.length == 0) return null;
        const start = _.base_offset + @as(usize, @intCast(entry.offset));
        const end = start + @as(usize, @intCast(entry.length));
        if (end > _.data.len) return error.InvalidRamBundleEntry;
        const raw = _.data[start..end];
        if (raw.len > 0 and raw[raw.len - 1] == 0) {
            return raw[0..raw.len - 1];
        }
        return raw;
    }

    /// Collects all non-empty modules in the RAM bundle.
    pub fn listModules(allocator: std.mem.Allocator): ([]RamBundleModule)! {
        let out = std.ArrayList(RamBundleModule).empty;
        errdefer out.deinit(allocator);
        for (id of 0.._.module_count) {
            if (code := try _.getModule(id)) {
                try out.append(allocator, RamBundleModule { .id = id, .data = code });
            }
        }
        return out.toOwnedSlice(allocator);
    }

    /// Looks up a single 0-based line inside module `id` (used for stack frame symbolication).
    pub fn getModuleLine(id: usize, line_idx: u32): (([]const u8)?)! {
        const code_opt = try _.getModule(id);
        const code = code_opt orelse return null;
        let cur: u32 = 0;
        let it = std.mem.splitScalar(u8, code, '\n');
        while (line := it.next()) {
            if (cur == line_idx) {
                return std.mem.trimEnd(u8, line, "\r");
            }
            cur += 1;
        }
        return null;
    }
}

/// Builds a valid binary Indexed RAM bundle from startup code and a slice of module sources.
pub fn buildIndexedRamBundle(
    allocator: std.mem.Allocator,
    startup_code: []const u8,
    modules: []const ([]const u8)?,
): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const startup_with_nul = startup_code.len + 1;
    try appendU32Le(allocator, &out, RAM_BUNDLE_MAGIC);
    try appendU32Le(allocator, &out, @intCast(modules.len));
    try appendU32Le(allocator, &out, @intCast(startup_with_nul));

    // Write TOC entries (offsets are relative to base_offset)
    let cur_offset: usize = startup_with_nul;
    for (i of 0..modules.len) {
        if (code := modules[i]) {
            const len_with_nul = code.len + 1;
            try appendU32Le(allocator, &out, @intCast(cur_offset));
            try appendU32Le(allocator, &out, @intCast(len_with_nul));
            cur_offset += len_with_nul;
        } else {
            try appendU32Le(allocator, &out, 0);
            try appendU32Le(allocator, &out, 0);
        }
    }

    // Write startup code + NUL
    try out.appendSlice(allocator, startup_code);
    try out.append(allocator, 0);

    // Write each non-empty module + NUL
    for (i of 0..modules.len) {
        if (code := modules[i]) {
            try out.appendSlice(allocator, code);
            try out.append(allocator, 0);
        }
    }

    return out.toOwnedSlice(allocator);
}

fn readU32Le(data: []const u8, offset: usize): u32 {
    let b: [4]u8 = undefined;
    @memcpy(&b, data[offset..offset + 4]);
    return std.mem.readInt(u32, &b, .little);
}

fn appendU32Le(allocator: std.mem.Allocator, out: *std.ArrayList(u8), val: u32)! {
    let b: [4]u8 = undefined;
    std.mem.writeInt(u32, &b, val, .little);
    try out.appendSlice(allocator, &b);
}

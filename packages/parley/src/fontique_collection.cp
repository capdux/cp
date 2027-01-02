import { ManagedVec } from "cap:col";
// Copyright 2024 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/fontique/src/family.rs, /data/dev/capsurf/vendor/parley/fontique/src/family_name.rs, /data/dev/capsurf/vendor/parley/fontique/src/source.rs, /data/dev/capsurf/vendor/parley/fontique/src/source_cache.rs, /data/dev/capsurf/vendor/parley/fontique/src/fallback.rs, /data/dev/capsurf/vendor/parley/fontique/src/font.rs, /data/dev/capsurf/vendor/parley/fontique/src/generic.rs, /data/dev/capsurf/vendor/parley/fontique/src/scan.rs, /data/dev/capsurf/vendor/parley/fontique/src/collection/mod.rs, /data/dev/capsurf/vendor/parley/fontique/src/collection/query.rs
// 1:1 pure CP port of fontique core collection, source cache, font scanning, and query engine.

import { readFileSync } from "cap:fs";
import {
    findSfntTableAt,
} from "cap:gfx";

import {
    GenericFamily,
    FontStyle,
    FontWeight,
    FontWidth,
} from "./style.cp";

import {
    FontMatchCandidate,
    ScriptTag,
    matchFontCandidates,
} from "./fontique_matching.cp";

import {
    Charmap,
    CharmapIndex,
    FontAttributes,
    QueryStatus,
    Synthesis,
    UnicodeRangeSet,
} from "./fontique_charmap.cp";

/// Compile-time feature flag enabling standard library file system and shared cache support.
pub const FEATURE_STD: bool = true;
/// Compile-time feature flag enabling platform system font discovery backends.
pub const FEATURE_SYSTEM: bool = true;

// ============================================================================
// Internal Binary & ASCII Helpers
// ============================================================================

fn fcReadU16BE(data: []const u8, off: usize): u16 {
    if (off + 2 > data.len) return 0;
    return ((data[off] as u16) << 8) | (data[off + 1] as u16);
}

fn fcReadI16BE(data: []const u8, off: usize): i16 {
    return @bitCast(fcReadU16BE(data, off));
}

fn fcReadU32BE(data: []const u8, off: usize): u32 {
    if (off + 4 > data.len) return 0;
    return ((data[off] as u32) << 24)
        | ((data[off + 1] as u32) << 16)
        | ((data[off + 2] as u32) << 8)
        | (data[off + 3] as u32);
}

fn fcReadI32BE(data: []const u8, off: usize): i32 {
    return @bitCast(fcReadU32BE(data, off));
}

fn fcAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn fcEqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (fcAsciiLower(a[i]) != fcAsciiLower(b[i])) return false;
    }
    return true;
}

fn fcGenericIndex(g: GenericFamily): usize {
    return switch (g) {
        .Serif => 0,
        .SansSerif => 1,
        .Monospace => 2,
        .Cursive => 3,
        .Fantasy => 4,
        .SystemUi => 5,
        .Emoji => 6,
    };
}

pub const FONTIQUE_GENERIC_FAMILY_COUNT: usize = 7;

fn fcLoadFileBytes(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): ([]u8)? {
    if (path.len == 0 || path.len >= 4095) return null;
    const data = readFileSync(path);
    if (data.len == 0 || data.len > max_bytes) return null;
    return unsafe { alloc.dupe(u8, data) } catch return null;
}

// ============================================================================
// 1. FamilyId & FamilyName & FamilyNameMap (family.rs, family_name.rs)
// ============================================================================

let g_family_id_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(64);

/// Unique identifier for a font family.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontiqueFamilyId {
    value: u64 = 0,

    /// Creates a new unique identifier.
    /// Make sure this is larger than the largest generic family id.
    pub static fn new(): FontiqueFamilyId {
        const next_id = g_family_id_counter.fetchAdd(1, .monotonic);
        return FontiqueFamilyId{ value: next_id };
    }

    /// Creates a family identifier from a raw integer value.
    pub static fn fromU64(v: u64): FontiqueFamilyId {
        return FontiqueFamilyId{ value: v };
    }

    /// Returns the underlying integer value.
    pub fn toU64(): u64 {
        return _.value;
    }

    /// Returns `true` if two family identifiers are equal.
    pub fn eql(other: FontiqueFamilyId): bool {
        return _.value == other.value;
    }

    /// Compares two family identifiers (`-1`, `0`, or `1`).
    pub fn cmp(other: FontiqueFamilyId): i32 {
        if (_.value < other.value) return -1;
        if (_.value > other.value) return 1;
        return 0;
    }
}

/// Handle for a font family that includes both the name and a unique
/// identifier.
pub struct FontiqueFamilyName {
    id_val: FontiqueFamilyId = FontiqueFamilyId{},
    name_buf: []u8 = [],

    /// Returns the unique identifier for the font family.
    pub fn id(): FontiqueFamilyId {
        return _.id_val;
    }

    /// Returns the name of the font family.
    pub fn name(): []const u8 {
        return _.name_buf;
    }

    /// Clones this family name using the given allocator.
    pub fn clone(alloc: std.mem.Allocator): FontiqueFamilyName! {
        const dup = unsafe { alloc.dupe(u8, _.name_buf) }?;
        return FontiqueFamilyName{
            id_val: _.id_val,
            name_buf: dup,
        };
    }

    /// Frees memory owned by this family name.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name_buf.len > 0) {
            unsafe { alloc.free(_.name_buf); }
            _.name_buf = [];
        }
    }
}

/// Entry stored inside `FontiqueFamilyNameMap`.
pub struct FontiqueFamilyNameEntry {
    key_lower: []u8 = [],
    family_name: FontiqueFamilyName = FontiqueFamilyName{},
    is_alias: bool = false,
}

/// Bidirectional map that associates font family names with unique
/// identifiers.
pub struct FontiqueFamilyNameMap {
    entries: ManagedVec<FontiqueFamilyNameEntry> = ManagedVec<FontiqueFamilyNameEntry>.init(std.heap.page_allocator),

    /// Creates an empty bidirectional family name map.
    pub static fn init(): FontiqueFamilyNameMap {
        return FontiqueFamilyNameMap{ entries: ManagedVec<FontiqueFamilyNameEntry>.init(std.heap.page_allocator) };
    }

    /// Frees all owned family names and lowercase lookup keys.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            if (e.key_lower.len > 0) unsafe { alloc.free(e.key_lower); }
            e.family_name.deinit(alloc);
        }
        _.entries.deinit();
    }

    /// Clears all entries from the map.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            if (e.key_lower.len > 0) unsafe { alloc.free(e.key_lower); }
            e.family_name.deinit(alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    /// Returns the family name object for the given name (case-insensitive).
    pub fn get(name: []const u8): FontiqueFamilyName? {
        for (e of _.entries.items) {
            if (fcEqIgnoreCase(e.key_lower, name)) {
                return e.family_name;
            }
        }
        return null;
    }

    /// Returns the canonical family name object for the given identifier.
    pub fn getById(id: FontiqueFamilyId): FontiqueFamilyName? {
        for (e of _.entries.items) {
            if (!e.is_alias && e.family_name.id_val.eql(id)) {
                return e.family_name;
            }
        }
        for (e of _.entries.items) {
            if (e.family_name.id_val.eql(id)) {
                return e.family_name;
            }
        }
        return null;
    }

    /// Returns the family name object with the given name or creates
    /// a new one if it doesn't exist.
    pub fn getOrInsert(*_, alloc: std.mem.Allocator, name: []const u8): FontiqueFamilyName! {
        if (existing := _.get(name)) {
            return existing;
        }
        let key_lower = unsafe { alloc.alloc(u8, name.len) }?;
        errdefer { unsafe { alloc.free(key_lower); } }
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            key_lower[i] = fcAsciiLower(name[i]);
        }
        const name_copy = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }

        const new_name = FontiqueFamilyName{
            id_val: FontiqueFamilyId.new(),
            name_buf: name_copy,
        };
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(FontiqueFamilyNameEntry{
            key_lower: key_lower,
            family_name: new_name,
            is_alias: false,
        })?;
        return new_name;
    }

    /// Inserts a family name with a specific existing identifier if not already present.
    pub fn insertWithId(*_, alloc: std.mem.Allocator, id: FontiqueFamilyId, name: []const u8, is_alias: bool): void! {
        if (_.get(name) != null) return;
        let key_lower = unsafe { alloc.alloc(u8, name.len) }?;
        errdefer { unsafe { alloc.free(key_lower); } }
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            key_lower[i] = fcAsciiLower(name[i]);
        }
        const name_copy = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }

        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(FontiqueFamilyNameEntry{
            key_lower: key_lower,
            family_name: FontiqueFamilyName{
                id_val: id,
                name_buf: name_copy,
            },
            is_alias: is_alias,
        })?;
    }

    /// Adds `name` as an alias for the given family identifier.
    pub fn addAlias(*_, alloc: std.mem.Allocator, id: FontiqueFamilyId, name: []const u8): void! {
        if (_.getById(id) == null) return;
        if (_.get(name) != null) return;
        let key_lower = unsafe { alloc.alloc(u8, name.len) }?;
        errdefer { unsafe { alloc.free(key_lower); } }
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            key_lower[i] = fcAsciiLower(name[i]);
        }
        const name_copy = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }

        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(FontiqueFamilyNameEntry{
            key_lower: key_lower,
            family_name: FontiqueFamilyName{
                id_val: id,
                name_buf: name_copy,
            },
            is_alias: true,
        })?;
    }

    /// Returns the total number of registered names (including aliases).
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Collects all family names (including aliases) into `out`.
    pub fn collectNames(alloc: std.mem.Allocator, out: *ManagedVec<[]const u8>): void! {
        if (out.buf.len == 0) out.alloc = alloc;
        for (e of _.entries.items) {
            out.push(e.family_name.name())?;
        }
    }

    /// Collects all unique canonical family identifiers into `out`.
    pub fn collectIds(alloc: std.mem.Allocator, out: *ManagedVec<FontiqueFamilyId>): void! {
        if (out.buf.len == 0) out.alloc = alloc;
        for (e of _.entries.items) {
            if (!e.is_alias) {
                out.push(e.family_name.id_val)?;
            }
        }
    }
}

// ============================================================================
// 2. SourceId, SourceInfo, SourceKind, SourceCache (source.rs, source_cache.rs)
// ============================================================================

let g_source_id_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

/// Unique identifier for a font source.
///
/// See `FontiqueSourceInfo`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontiqueSourceId {
    value: u64 = 0,

    /// Creates a new unique identifier.
    pub static fn new(): FontiqueSourceId {
        const next_id = g_source_id_counter.fetchAdd(1, .monotonic);
        return FontiqueSourceId{ value: next_id };
    }

    /// Returns the underlying integer value.
    pub fn toU64(): u64 {
        return _.value;
    }

    /// Creates a source identifier from a raw integer value.
    pub static fn fromU64(v: u64): FontiqueSourceId {
        return FontiqueSourceId{ value: v };
    }

    /// Returns `true` if two source identifiers are equal.
    pub fn eql(other: FontiqueSourceId): bool {
        return _.value == other.value;
    }

    /// Compares two source identifiers (`-1`, `0`, or `1`).
    pub fn cmp(other: FontiqueSourceId): i32 {
        if (_.value < other.value) return -1;
        if (_.value > other.value) return 1;
        return 0;
    }
}

/// Font data that is either a path to the font file or shared data in memory.
///
/// See `FontiqueSourceInfo`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontiqueSourceKind {
    /// Shared data containing the content of the font file.
    Memory: []const u8,
    /// Path to a font file on the local file system.
    Path: []const u8,
}

/// Handle that associates font data with a unique identifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FontiqueSourceInfo {
    id_val: FontiqueSourceId = FontiqueSourceId{},
    kind_val: FontiqueSourceKind = FontiqueSourceKind{ Memory: [] },

    /// Creates a new source with the given identifier and kind.
    pub static fn new(source_id: FontiqueSourceId, source_kind: FontiqueSourceKind): FontiqueSourceInfo {
        return FontiqueSourceInfo{
            id_val: source_id,
            kind_val: source_kind,
        };
    }

    /// Creates a new memory-backed source with a fresh unique identifier.
    pub static fn fromMemory(bytes: []const u8): FontiqueSourceInfo {
        return FontiqueSourceInfo{
            id_val: FontiqueSourceId.new(),
            kind_val: FontiqueSourceKind{ Memory: bytes },
        };
    }

    /// Creates a new path-backed source with a fresh unique identifier.
    pub static fn fromPath(path: []const u8): FontiqueSourceInfo {
        return FontiqueSourceInfo{
            id_val: FontiqueSourceId.new(),
            kind_val: FontiqueSourceKind{ Path: path },
        };
    }

    /// Returns the unique identifier for the source.
    pub fn id(): FontiqueSourceId {
        return _.id_val;
    }

    /// Returns the kind of the source.
    pub fn kind(): FontiqueSourceKind {
        return _.kind_val;
    }

    /// Returns `true` if this source is backed by an in-memory byte slice.
    pub fn isMemory(): bool {
        return switch (_.kind_val) {
            .Memory => true,
            .Path => false,
        };
    }

    /// Returns `true` if this source refers to a file path on disk.
    pub fn isPath(): bool {
        return switch (_.kind_val) {
            .Memory => false,
            .Path => true,
        };
    }

    /// Returns the in-memory bytes if this is a `.Memory` source, or `null` otherwise.
    pub fn memoryBytes(): ([]const u8)? {
        return switch (_.kind_val) {
            .Memory => |bytes| bytes,
            .Path => null,
        };
    }

    /// Returns the file system path if this is a `.Path` source, or `null` otherwise.
    pub fn filePath(): ([]const u8)? {
        return switch (_.kind_val) {
            .Memory => null,
            .Path => |p| p,
        };
    }
}

/// Stored path entry for deduplicating font file paths.
@cfg(FEATURE_STD)
pub struct FontiqueSourcePathEntry {
    path_owned: []u8 = [],
    source_id: FontiqueSourceId = FontiqueSourceId{},
}

/// Map for deduplicating font data file paths.
@cfg(FEATURE_STD)
pub struct FontiqueSourcePathMap {
    entries: ManagedVec<FontiqueSourcePathEntry> = ManagedVec<FontiqueSourcePathEntry>.init(std.heap.page_allocator),

    /// Creates an empty path deduplication map.
    pub static fn init(): FontiqueSourcePathMap {
        return FontiqueSourcePathMap{ entries: ManagedVec<FontiqueSourcePathEntry>.init(std.heap.page_allocator) };
    }

    /// Frees all owned path buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            if (e.path_owned.len > 0) unsafe { alloc.free(e.path_owned); }
        }
        _.entries.deinit();
    }

    /// Converts a path string into a font source object, creating it if it
    /// doesn't already exist.
    pub fn getOrInsert(*_, alloc: std.mem.Allocator, path: []const u8): FontiqueSourceInfo! {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.path_owned, path)) {
                return FontiqueSourceInfo.new(e.source_id, FontiqueSourceKind{ Path: e.path_owned });
            }
        }
        const dup = unsafe { alloc.dupe(u8, path) }?;
        errdefer { unsafe { alloc.free(dup); } }
        const sid = FontiqueSourceId.new();
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(FontiqueSourcePathEntry{
            path_owned: dup,
            source_id: sid,
        })?;
        return FontiqueSourceInfo.new(sid, FontiqueSourceKind{ Path: dup });
    }
}

/// Options for a `FontiqueSourceCache`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontiqueSourceCacheOptions {
    /// If true, the source cache will mark itself as shared across threads
    /// guaranteeing that only one copy of font data is loaded into memory.
    ///
    /// The default value is `false`.
    @cfg(FEATURE_STD)
    shared: bool = false,
    /// Maximum allowed file size in bytes when loading fonts from disk (default 64 MiB).
    max_file_bytes: usize = 64 * 1024 * 1024,
}

/// Status of an entry in `FontiqueSourceCache`.
/// Loading status of a cached font source entry.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontiqueCacheEntryStatus: u8 {
    Loaded = 0,
    Failed = 1,
}

/// Cached entry for a loaded font file.
pub struct FontiqueSourceCacheEntry {
    source_id: FontiqueSourceId = FontiqueSourceId{},
    status: FontiqueCacheEntryStatus = .Failed,
    font_data: []u8 = [],
    serial: u64 = 0,
}

/// Cache for font data loaded lazily from the file system or referenced from memory.
pub struct FontiqueSourceCache {
    alloc: std.mem.Allocator,
    entries: ManagedVec<FontiqueSourceCacheEntry> = ManagedVec<FontiqueSourceCacheEntry>.init(std.heap.page_allocator),
    serial: u64 = 0,
    shared: bool = false,
    max_file_bytes: usize = 64 * 1024 * 1024,

    /// Creates an empty cache with the given options.
    pub static fn init(alloc: std.mem.Allocator, options: FontiqueSourceCacheOptions): FontiqueSourceCache {
        return FontiqueSourceCache{
            alloc: alloc,
            entries: ManagedVec<FontiqueSourceCacheEntry>.init(alloc),
            serial: 0,
            shared: options.shared,
            max_file_bytes: options.max_file_bytes,
        };
    }

    /// Creates an empty cache with default options.
    pub static fn initDefault(alloc: std.mem.Allocator): FontiqueSourceCache {
        return FontiqueSourceCache.init(alloc, FontiqueSourceCacheOptions{});
    }

    /// Creates an empty cache configured for shared backing semantics.
    @cfg(FEATURE_STD)
    pub static fn initShared(alloc: std.mem.Allocator): FontiqueSourceCache {
        return FontiqueSourceCache.init(alloc, FontiqueSourceCacheOptions{ shared: true });
    }

    /// Frees all cached font file buffers.
    pub fn deinit(*_) {
        for (e of _.entries.items) {
            if (e.font_data.len > 0) unsafe { _.alloc.free(e.font_data); }
        }
        _.entries.deinit();
    }

    /// Marks this cache as shared.
    @cfg(FEATURE_STD)
    pub fn makeShared(*_) {
        _.shared = true;
    }

    /// Returns the raw byte slice for the given font source, attempting to load
    /// it from the file system if not already present.
    ///
    /// Returns `null` if loading failed.
    pub fn get(*_, source: FontiqueSourceInfo): ([]const u8)? {
        return switch (source.kind_val) {
            .Memory => |mem_bytes| mem_bytes,
            .Path => |file_path| {
                for (*e of _.entries.items) {
                    if (e.source_id.eql(source.id_val)) {
                        if (e.status == .Loaded) {
                            e.serial = _.serial;
                            return e.font_data;
                        }
                        return null;
                    }
                }
                if (loaded := fcLoadFileBytes(_.alloc, file_path, _.max_file_bytes)) {
                    _.entries.push(FontiqueSourceCacheEntry{
                        source_id: source.id_val,
                        status: .Loaded,
                        font_data: loaded,
                        serial: _.serial,
                    }) catch {
                        unsafe { _.alloc.free(loaded); }
                        return null;
                    };
                    return _.entries.items[_.entries.items.len - 1].font_data;
                }
                _.entries.push(FontiqueSourceCacheEntry{
                    source_id: source.id_val,
                    status: .Failed,
                    font_data: [],
                    serial: _.serial,
                }) catch {};
                return null;
            },
        };
    }

    /// Removes all cached blobs that have not been accessed in the last
    /// `max_age` times `prune` has been called.
    pub fn prune(*_, max_age: u64, prune_failed: bool) {
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.entries.items.len) : (read_idx += 1) {
            const e = _.entries.items[read_idx];
            const keep = switch (e.status) {
                .Failed => !prune_failed,
                .Loaded => (if (_.serial >= e.serial) _.serial - e.serial else 0) < max_age,
            };
            if (keep) {
                _.entries.items[write_idx] = e;
                write_idx += 1;
            } else {
                if (e.font_data.len > 0) unsafe { _.alloc.free(e.font_data); }
            }
        }
        _.entries.truncate(write_idx);
        if (_.serial < 0xFFFFFFFFFFFFFFFF) {
            _.serial += 1;
        }
    }

    /// Returns the number of cached entries currently tracked.
    pub fn cachedCount(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if this source cache is configured as shared.
    pub fn isShared(): bool {
        return _.shared;
    }

    /// Returns the current prune generation serial number.
    pub fn currentSerial(): u64 {
        return _.serial;
    }

    /// Returns the number of successfully loaded font blobs currently cached.
    pub fn loadedCount(): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (e.status == .Loaded) count += 1;
        }
        return count;
    }

    /// Returns the number of failed font load entries currently recorded.
    pub fn failedCount(): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (e.status == .Failed) count += 1;
        }
        return count;
    }

    /// Frees all cached font blobs and resets the cache entries.
    pub fn clear(*_) {
        for (e of _.entries.items) {
            if (e.font_data.len > 0) unsafe { _.alloc.free(e.font_data); }
        }
        _.entries.clearRetainingCapacity();
    }
}

// ============================================================================
// 3. AxisInfo, FontInfoOverride, FontInfo, FamilyInfo (font.rs, family.rs)
// ============================================================================

pub const FONTIQUE_AXIS_WEIGHT: u8 = 0x01;
pub const FONTIQUE_AXIS_WIDTH: u8 = 0x02;
pub const FONTIQUE_AXIS_SLANT: u8 = 0x04;
pub const FONTIQUE_AXIS_ITALIC: u8 = 0x08;
pub const FONTIQUE_AXIS_OPTICAL_SIZE: u8 = 0x10;

pub const FONTIQUE_MAX_AXES: usize = 16;

/// An axis of variation for a variable font.
///
/// Instances of this can be obtained from `FontiqueFontInfo.axes()`.
///
/// OpenType defines some common axes:
/// * Italic (`ital`)
/// * Optical Size (`opsz`)
/// * Slant (`slnt`)
/// * Weight (`wght`)
/// * Width (`wdth`)
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontiqueAxisInfo {
    /// The 4-byte OpenType tag that identifies the axis.
    tag: [4]u8 = [0, 0, 0, 0],
    /// The inclusive minimum value of the axis.
    min: f32 = 0.0,
    /// The inclusive maximum value of the axis.
    max: f32 = 0.0,
    /// The default value of the axis.
    default_val: f32 = 0.0,

    /// Returns `true` if the axis tag matches the 4-byte ASCII tag string.
    pub fn isTag(t: []const u8): bool {
        if (t.len != 4) return false;
        return _.tag[0] == t[0] && _.tag[1] == t[1] && _.tag[2] == t[2] && _.tag[3] == t[3];
    }
}

/// Axis override value pair (`tag`, `default_value`).
/// Variation axis default value override for `FontiqueFontInfoOverride`.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontiqueAxisOverride {
    tag: [4]u8 = [0, 0, 0, 0],
    value: f32 = 0.0,
}

/// Helper for specifying aspects of a font's metadata to be overridden when the
/// font is registered. Helpful when implementing a `@font-face`-like API, which
/// allows those defining the fonts to specify certain font properties manually.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontiqueFontInfoOverride {
    /// Font family name to be used instead of the one specified in the font itself.
    family_name: ([]const u8)? = null,
    /// Font width to be used instead of the one specified in the font itself.
    width: FontWidth? = null,
    /// Font's visual style / "slope" to be used instead of the one specified in the font itself.
    style: FontStyle? = null,
    /// Font weight to be used instead of the one specified in the font itself.
    weight: FontWeight? = null,
    /// Default values for the font's variation axes. Axes not included within the font will be ignored.
    axes: ([]const FontiqueAxisOverride)? = null,
    /// The codepoints the font may be used for. The font is ignored for all other codepoints.
    unicode_range: UnicodeRangeSet? = null,
}

fn fcWidthFromClass(width_class: u16): FontWidth {
    return FontWidth.fromRatio(switch (width_class) {
        0, 1 => 0.5,
        2 => 0.625,
        3 => 0.75,
        4 => 0.875,
        5 => 1.0,
        6 => 1.125,
        7 => 1.25,
        8 => 1.5,
        else => 2.0,
    });
}

/// Extracted width, style, and weight attributes from `OS/2` + `post` or `head`.
/// Attributes parsed from a font's `OS/2` and `head` tables.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontiqueParsedAttrs {
    width: FontWidth = FontWidth.fromRatio(1.0),
    style: FontStyle = FontStyle.normal(),
    weight: FontWeight = FontWeight.NORMAL,
}

fn fcReadAttributesAt(data: []const u8, sfnt_off: usize): FontiqueParsedAttrs {
    if (os2_rec := findSfntTableAt(data, sfnt_off, "OS/2")) {
        if (tbl := os2_rec.slice(data)) {
            if (tbl.len >= 64) {
                const weight_class = fcReadU16BE(tbl, 4);
                const width_class = fcReadU16BE(tbl, 6);
                const fs_selection = fcReadU16BE(tbl, 62);
                const width = fcWidthFromClass(width_class);
                const weight = FontWeight.new(weight_class as f32);
                let style = FontStyle.normal();
                if ((fs_selection & 0x0001) != 0) {
                    style = FontStyle.italic();
                } else if ((fs_selection & 0x0200) != 0) {
                    let oblique_deg: f32 = 14.0;
                    if (post_rec := findSfntTableAt(data, sfnt_off, "post")) {
                        if (post_tbl := post_rec.slice(data)) {
                            if (post_tbl.len >= 8) {
                                const fixed_angle = fcReadI32BE(post_tbl, 4);
                                // Positive italicAngle slants counter-clockwise; CSS oblique is clockwise.
                                oblique_deg = -((fixed_angle as f32) / 65536.0);
                            }
                        }
                    }
                    style = FontStyle.oblique(oblique_deg);
                }
                return FontiqueParsedAttrs{
                    width: width,
                    style: style,
                    weight: weight,
                };
            }
        }
    }
    if (head_rec := findSfntTableAt(data, sfnt_off, "head")) {
        if (tbl := head_rec.slice(data)) {
            if (tbl.len >= 46) {
                const mac_style = fcReadU16BE(tbl, 44);
                const style = if ((mac_style & 0x0002) != 0) FontStyle.italic() else FontStyle.normal();
                const weight = if ((mac_style & 0x0001) != 0) FontWeight.BOLD else FontWeight.NORMAL;
                return FontiqueParsedAttrs{
                    width: FontWidth.fromRatio(1.0),
                    style: style,
                    weight: weight,
                };
            }
        }
    }
    return FontiqueParsedAttrs{};
}

/// Scans `cmap` table at a given SFNT face offset (supporting TTC faces).
pub fn scanCharmapAt(data: []const u8, sfnt_off: usize): CharmapIndex? {
    const cmap_rec = findSfntTableAt(data, sfnt_off, "cmap") ?? return null;
    const cmap_off = cmap_rec.offset as usize;
    if (cmap_off + 4 > data.len) return null;
    const num_subtables = fcReadU16BE(data, cmap_off + 2) as usize;
    let best_rank: i32 = -1;
    let best = CharmapIndex{};
    let i: usize = 0;
    while (i < num_subtables) : (i += 1) {
        const rec_off = cmap_off + 4 + i * 8;
        if (rec_off + 8 > data.len) break;
        const platform_id = fcReadU16BE(data, rec_off);
        const encoding_id = fcReadU16BE(data, rec_off + 2);
        const rel_off = fcReadU32BE(data, rec_off + 4) as usize;
        const sub_off = cmap_off + rel_off;
        if (sub_off + 2 > data.len) continue;
        const format = fcReadU16BE(data, sub_off);

        let is_unicode = false;
        let is_symbol = false;
        let is_mac_roman = false;
        if (platform_id == 0) {
            is_unicode = true;
        } else if (platform_id == 3) {
            if (encoding_id == 1 || encoding_id == 10) {
                is_unicode = true;
            } else if (encoding_id == 0) {
                is_symbol = true;
            }
        } else if (platform_id == 1 && encoding_id == 0) {
            is_mac_roman = true;
        }

        if (!is_unicode && !is_symbol && !is_mac_roman) continue;
        let rank: i32 = -1;
        if (format == 12 && is_unicode) {
            rank = 100;
        } else if (format == 4 && is_unicode) {
            rank = 80;
        } else if (format == 10 && is_unicode) {
            rank = 70;
        } else if (format == 6 && is_unicode) {
            rank = 60;
        } else if (format == 4 && is_symbol) {
            rank = 40;
        } else if (format == 0 && is_mac_roman) {
            rank = 20;
        } else if (format == 6 && is_mac_roman) {
            rank = 15;
        }
        if (rank > best_rank) {
            best_rank = rank;
            best = CharmapIndex{
                subtable_offset: sub_off as u32,
                format: format,
                is_symbol: is_symbol,
                is_mac_roman: is_mac_roman,
            };
        }
    }
    if (best_rank < 0) return null;
    return best;
}

/// Parses OpenType `fvar` variation axes at a given SFNT face offset.
fn fcReadFvarAxesAt(
    data: []const u8,
    sfnt_off: usize,
    out_axes: *[FONTIQUE_MAX_AXES]FontiqueAxisInfo,
    out_count: *usize,
    out_mask: *u8
) {
    out_count.* = 0;
    out_mask.* = 0;
    const fvar_rec = findSfntTableAt(data, sfnt_off, "fvar") ?? return;
    const tbl = fvar_rec.slice(data) ?? return;
    if (tbl.len < 16) return;

    const axes_offset = fcReadU16BE(tbl, 4) as usize;
    const axis_count = fcReadU16BE(tbl, 8) as usize;
    const axis_size = fcReadU16BE(tbl, 10) as usize;
    if (axis_size < 20) return;

    let i: usize = 0;
    while (i < axis_count && out_count.* < FONTIQUE_MAX_AXES) : (i += 1) {
        const off = axes_offset + i * axis_size;
        if (off + 20 > tbl.len) break;
        const tag: [4]u8 = [tbl[off], tbl[off + 1], tbl[off + 2], tbl[off + 3]];
        const min_val = (fcReadI32BE(tbl, off + 4) as f32) / 65536.0;
        const def_val = (fcReadI32BE(tbl, off + 8) as f32) / 65536.0;
        const max_val = (fcReadI32BE(tbl, off + 12) as f32) / 65536.0;
        out_axes[out_count.*] = FontiqueAxisInfo{
            tag: tag,
            min: min_val,
            max: max_val,
            default_val: def_val,
        };
        out_count.* += 1;

        if (tag[0] == 'w' && tag[1] == 'g' && tag[2] == 'h' && tag[3] == 't') {
            out_mask.* |= FONTIQUE_AXIS_WEIGHT;
        } else if (tag[0] == 'w' && tag[1] == 'd' && tag[2] == 't' && tag[3] == 'h') {
            out_mask.* |= FONTIQUE_AXIS_WIDTH;
        } else if (tag[0] == 's' && tag[1] == 'l' && tag[2] == 'n' && tag[3] == 't') {
            out_mask.* |= FONTIQUE_AXIS_SLANT;
        } else if (tag[0] == 'i' && tag[1] == 't' && tag[2] == 'a' && tag[3] == 'l') {
            out_mask.* |= FONTIQUE_AXIS_ITALIC;
        } else if (tag[0] == 'o' && tag[1] == 'p' && tag[2] == 's' && tag[3] == 'z') {
            out_mask.* |= FONTIQUE_AXIS_OPTICAL_SIZE;
        }
    }
}

/// Representation of a single font in a family.
pub struct FontiqueFontInfo {
    source_val: FontiqueSourceInfo = FontiqueSourceInfo{},
    index_val: u32 = 0,
    width_val: FontWidth = FontWidth.fromRatio(1.0),
    style_val: FontStyle = FontStyle.normal(),
    weight_val: FontWeight = FontWeight.NORMAL,
    axes_buf: [FONTIQUE_MAX_AXES]FontiqueAxisInfo = [
        FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{},
        FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{},
        FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{},
        FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{}, FontiqueAxisInfo{},
    ],
    axes_len: usize = 0,
    attr_axes: u8 = 0,
    charmap_idx: CharmapIndex = CharmapIndex{},
    unicode_range_val: UnicodeRangeSet? = null,

    /// Creates a `FontiqueFontInfo` from raw font bytes at a given SFNT offset and collection index.
    pub static fn fromFontBytesAt(
        data: []const u8,
        sfnt_off: usize,
        src: FontiqueSourceInfo,
        face_idx: u32
    ): FontiqueFontInfo? {
        // Reject hvgl fonts which cannot be rendered by standard outline rasterizers.
        if (findSfntTableAt(data, sfnt_off, "hvgl") != null) return null;

        const charmap_index = scanCharmapAt(data, sfnt_off) ?? return null;
        const attrs = fcReadAttributesAt(data, sfnt_off);
        let out = FontiqueFontInfo{
            source_val: src,
            index_val: face_idx,
            width_val: attrs.width,
            style_val: attrs.style,
            weight_val: attrs.weight,
            charmap_idx: charmap_index,
            unicode_range_val: null,
        };
        fcReadFvarAxesAt(data, sfnt_off, &out.axes_buf, &out.axes_len, &out.attr_axes);
        return out;
    }

    /// Returns an object describing how to locate the data containing this font.
    pub fn source(): FontiqueSourceInfo {
        return _.source_val;
    }

    /// Returns the index of the font in a collection (`ttc`).
    pub fn index(): u32 {
        return _.index_val;
    }

    /// Attempts to load the font bytes, using the given source cache.
    pub fn load(source_cache: *FontiqueSourceCache): ([]const u8)? {
        return source_cache.get(_.source_val);
    }

    /// Attempts to load the font bytes, using an optional source cache for `.Path` sources.
    pub fn loadOptional(source_cache: (*FontiqueSourceCache)?): ([]const u8)? {
        return switch (_.source_val.kind_val) {
            .Memory => |bytes| bytes,
            .Path => {
                if (sc := source_cache) {
                    return sc.get(_.source_val);
                }
                return null;
            },
        };
    }

    /// Returns the visual width of the font -- a relative change from the normal
    /// aspect ratio, typically in the range `0.5` to `2.0`.
    pub fn width(): FontWidth {
        return _.width_val;
    }

    /// Returns the visual style or 'slope' of the font.
    pub fn style(): FontStyle {
        return _.style_val;
    }

    /// Returns the visual weight class of the font, typically on a scale
    /// from `1.0` to `1000.0`.
    pub fn weight(): FontWeight {
        return _.weight_val;
    }

    /// Returns the variation axes for the font.
    pub fn axes(): []const FontiqueAxisInfo {
        return _.axes_buf[0.._.axes_len];
    }

    /// Returns `true` if the font has a `wght` axis.
    pub fn hasWeightAxis(): bool {
        return (_.attr_axes & FONTIQUE_AXIS_WEIGHT) != 0;
    }

    /// Returns `true` if the font has a `wdth` axis.
    pub fn hasWidthAxis(): bool {
        return (_.attr_axes & FONTIQUE_AXIS_WIDTH) != 0;
    }

    /// Returns `true` if the font has a `slnt` axis.
    pub fn hasSlantAxis(): bool {
        return (_.attr_axes & FONTIQUE_AXIS_SLANT) != 0;
    }

    /// Returns `true` if the font has an `ital` axis.
    pub fn hasItalicAxis(): bool {
        return (_.attr_axes & FONTIQUE_AXIS_ITALIC) != 0;
    }

    /// Returns `true` if the font has an `opsz` axis.
    pub fn hasOpticalSizeAxis(): bool {
        return (_.attr_axes & FONTIQUE_AXIS_OPTICAL_SIZE) != 0;
    }

    /// Returns the index used for constructing a charmap for this font.
    pub fn charmapIndex(): CharmapIndex {
        return _.charmap_idx;
    }

    /// Returns the codepoints the font may be used for.
    pub fn unicodeRange(): UnicodeRangeSet? {
        return _.unicode_range_val;
    }

    /// Returns synthesis suggestions for this font with the given attributes.
    pub fn synthesis(req_width: FontWidth, req_style: FontStyle, req_weight: FontWeight): Synthesis {
        let synth = Synthesis.default();
        if (!_.hasWeightAxis() && req_weight.value > _.weight_val.value + 200.0) {
            synth.embolden = true;
        }
        switch (req_style) {
            .Normal => {},
            .Italic => {
                if (!_.hasItalicAxis() && !_.hasSlantAxis() && _.style_val.eql(FontStyle.normal())) {
                    synth.skew = 14.0;
                }
            },
            .Oblique => |degrees| {
                if (!_.hasSlantAxis() && !(_.hasItalicAxis() && degrees > 0.0) && _.style_val.eql(FontStyle.normal())) {
                    synth.skew = degrees;
                }
            },
        }
        if (_.hasWidthAxis() && req_width.ratio != _.width_val.ratio) {
            // Width variation is handled by `wdth` axis when present.
        }
        return synth;
    }

    /// Applies optional metadata overrides (for CSS `@font-face`).
    pub fn applyOverride(*_, ov: FontiqueFontInfoOverride) {
        if (w := ov.width) {
            _.width_val = w;
        }
        if (s := ov.style) {
            _.style_val = s;
        }
        if (wt := ov.weight) {
            _.weight_val = wt;
        }
        if (ov_axes := ov.axes) {
            for (oa of ov_axes) {
                let i: usize = 0;
                while (i < _.axes_len) : (i += 1) {
                    if (_.axes_buf[i].tag[0] == oa.tag[0]
                        && _.axes_buf[i].tag[1] == oa.tag[1]
                        && _.axes_buf[i].tag[2] == oa.tag[2]
                        && _.axes_buf[i].tag[3] == oa.tag[3])
                    {
                        _.axes_buf[i].default_val = oa.value;
                        break;
                    }
                }
            }
        }
        if (ur := ov.unicode_range) {
            _.unicode_range_val = ur;
        }
    }

    /// Overrides default attributes when the font's own attributes are at defaults.
    pub fn maybeOverrideAttributes(*_, ov_width: FontWidth, ov_style: FontStyle, ov_weight: FontWeight) {
        if (_.width_val.ratio == 1.0) {
            _.width_val = ov_width;
        }
        if (_.style_val.eql(FontStyle.normal())) {
            _.style_val = ov_style;
        }
        if (_.weight_val.value == 400.0) {
            _.weight_val = ov_weight;
        }
    }
}

/// Named set of fonts that are instances of a core design.
pub struct FontiqueFamilyInfo {
    name_val: FontiqueFamilyName = FontiqueFamilyName{},
    default_font_idx: usize = 0,
    fonts_list: ManagedVec<FontiqueFontInfo> = ManagedVec<FontiqueFontInfo>.init(std.heap.page_allocator),

    /// Creates a new font family object with the given name and collection of fonts.
    pub static fn init(
        alloc: std.mem.Allocator,
        fam_name: FontiqueFamilyName,
        init_fonts: []const FontiqueFontInfo
    ): FontiqueFamilyInfo! {
        const cloned_name = fam_name.clone(alloc)?;
        errdefer {
            let tmp = cloned_name;
            tmp.deinit(alloc);
        }
        let list = ManagedVec<FontiqueFontInfo>.init(alloc);
        for (f of init_fonts) {
            list.push(f)?;
        }
        let info = FontiqueFamilyInfo{
            name_val: cloned_name,
            default_font_idx: 0,
            fonts_list: list,
        };
        info.recomputeDefaultFont(alloc);
        return info;
    }

    /// Frees memory owned by this family info.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name_val.deinit(alloc);
        _.fonts_list.deinit();
    }

    /// Recomputes `default_font_idx` using CSS Fonts 4 matching for default attributes.
    pub fn recomputeDefaultFont(*_, alloc: std.mem.Allocator) {
        _.default_font_idx = _.matchIndex(
            alloc,
            FontWidth.fromRatio(1.0),
            FontStyle.normal(),
            FontWeight.NORMAL,
            false,
        ) ?? 0;
    }

    /// Returns the unique identifier for the family.
    pub fn id(): FontiqueFamilyId {
        return _.name_val.id();
    }

    /// Returns the name of the family.
    pub fn name(): []const u8 {
        return _.name_val.name();
    }

    /// Returns the collection of fonts that are members of the family.
    pub fn fonts(): []const FontiqueFontInfo {
        return _.fonts_list.items;
    }

    /// Returns index of the default font of the family.
    pub fn defaultFontIndex(): usize {
        return _.default_font_idx;
    }

    /// Returns the default font of the family.
    pub fn defaultFont(): FontiqueFontInfo? {
        if (_.default_font_idx < _.fonts_list.items.len) {
            return _.fonts_list.items[_.default_font_idx];
        }
        return null;
    }

    /// Returns the index of the best font from the family for the given attributes.
    pub fn matchIndex(
        alloc: std.mem.Allocator,
        width: FontWidth,
        style: FontStyle,
        weight: FontWeight,
        synthesize_style: bool
    ): usize? {
        if (_.fonts_list.items.len == 0) return null;
        let cands = ManagedVec<FontMatchCandidate>.init(alloc);
        let i: usize = 0;
        while (i < _.fonts_list.items.len) : (i += 1) {
            const f = _.fonts_list.items[i];
            cands.push(FontMatchCandidate{
                index: i,
                width_pct: (f.width_val.ratio * 100.0) as i32,
                style: f.style_val,
                weight: f.weight_val.value,
                has_slnt: f.hasSlantAxis(),
            }) catch return 0;
        }
        return matchFontCandidates(cands.items, width, style, weight, synthesize_style);
    }

    /// Selects the best font from the family for the given attributes.
    pub fn matchFont(
        alloc: std.mem.Allocator,
        width: FontWidth,
        style: FontStyle,
        weight: FontWeight,
        synthesize_style: bool
    ): FontiqueFontInfo? {
        const idx = _.matchIndex(alloc, width, style, weight, synthesize_style) ?? return null;
        if (idx < _.fonts_list.items.len) {
            return _.fonts_list.items[idx];
        }
        return null;
    }
}

/// Maps generic families to family identifiers.
pub struct FontiqueGenericFamilyMap {
    buckets: [FONTIQUE_GENERIC_FAMILY_COUNT]ManagedVec<FontiqueFamilyId> = [
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
        ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
    ],

    /// Creates an empty generic family mapping.
    pub static fn init(): FontiqueGenericFamilyMap {
        return FontiqueGenericFamilyMap{};
    }

    /// Frees all bucket arrays.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        let i: usize = 0;
        while (i < FONTIQUE_GENERIC_FAMILY_COUNT) : (i += 1) {
            _.buckets[i].deinit();
        }
    }

    /// Clears all generic family mappings.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < FONTIQUE_GENERIC_FAMILY_COUNT) : (i += 1) {
            _.buckets[i].clearRetainingCapacity();
        }
    }

    /// Returns the associated family identifiers for the given generic family.
    pub fn get(generic: GenericFamily): []const FontiqueFamilyId {
        return _.buckets[fcGenericIndex(generic)].items;
    }

    /// Sets the associated family identifiers for the given generic family.
    pub fn set(*_, alloc: std.mem.Allocator, generic: GenericFamily, families: []const FontiqueFamilyId): void! {
        const idx = fcGenericIndex(generic);
        if (_.buckets[idx].buf.len == 0) _.buckets[idx].alloc = alloc;
        _.buckets[idx].clearRetainingCapacity();
        for (fid of families) {
            _.buckets[idx].push(fid)?;
        }
    }

    /// Appends the family identifiers to the list for the given generic family.
    pub fn append(*_, alloc: std.mem.Allocator, generic: GenericFamily, families: []const FontiqueFamilyId): void! {
        const idx = fcGenericIndex(generic);
        if (_.buckets[idx].buf.len == 0) _.buckets[idx].alloc = alloc;
        for (fid of families) {
            let exists = false;
            for (cur of _.buckets[idx].items) {
                if (cur.eql(fid)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                _.buckets[idx].push(fid)?;
            }
        }
    }
}

// ============================================================================
// 4. FallbackKey & FallbackMap (fallback.rs)
// ============================================================================

/// Describes a selector for fallback families.
///
/// This is a `ScriptTag` and optionally a normalized BCP-47 `locale`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FontiqueFallbackKey {
    script_val: ScriptTag = ScriptTag.fromStr("Latn"),
    locale_buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    locale_len: u8 = 0,
    is_default_val: bool = true,
    is_tracked_val: bool = true,

    /// Creates a new fallback key from the given script and optional BCP-47 locale tag.
    pub static fn new(req_script: ScriptTag, locale_str: ([]const u8)?): FontiqueFallbackKey {
        if (locale_str == null) {
            return FontiqueFallbackKey{
                script_val: req_script,
                locale_len: 0,
                is_default_val: true,
                is_tracked_val: true,
            };
        }
        const raw = locale_str.?;
        if (raw.len == 0) {
            return FontiqueFallbackKey{
                script_val: req_script,
                locale_len: 0,
                is_default_val: true,
                is_tracked_val: true,
            };
        }
        return fcCanonicalizeFallbackKey(req_script, raw);
    }

    /// Creates a default fallback key for a script with no locale constraint.
    pub static fn fromScript(req_script: ScriptTag): FontiqueFallbackKey {
        return FontiqueFallbackKey.new(req_script, null);
    }

    /// Returns the requested script.
    pub fn script(): ScriptTag {
        return _.script_val;
    }

    /// Returns the normalized locale string, if present.
    pub fn localeStr(): ([]const u8)? {
        if (_.locale_len == 0) return null;
        return _.locale_buf[0..(_.locale_len as usize)];
    }

    /// Returns `true` if the requested locale is considered the "default"
    /// language/region for the requested script.
    pub fn isDefault(): bool {
        return _.is_default_val;
    }

    /// Returns `true` if the requested script and locale pair are actually
    /// tracked for fallback.
    pub fn isTracked(): bool {
        return _.is_tracked_val;
    }

    /// Returns `true` if two fallback keys are equal.
    pub fn eql(other: FontiqueFallbackKey): bool {
        if (!_.script_val.eql(other.script_val)) return false;
        if (_.is_default_val != other.is_default_val) return false;
        if (_.is_tracked_val != other.is_tracked_val) return false;
        if (_.locale_len != other.locale_len) return false;
        let i: usize = 0;
        while (i < (_.locale_len as usize)) : (i += 1) {
            if (_.locale_buf[i] != other.locale_buf[i]) return false;
        }
        return true;
    }
}

fn fcMakeFallbackKey(script: ScriptTag, is_default: bool, token: []const u8): FontiqueFallbackKey {
    let key = FontiqueFallbackKey{
        script_val: script,
        is_default_val: is_default,
        is_tracked_val: true,
    };
    const n = if (token.len > 16) 16 else token.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        key.locale_buf[i] = token[i];
    }
    key.locale_len = n as u8;
    return key;
}

fn fcCanonicalizeFallbackKey(script: ScriptTag, raw_locale: []const u8): FontiqueFallbackKey {
    // Parse language[-Script][-REGION] from BCP-47 tag.
    let lang: []const u8 = raw_locale;
    let region: []const u8 = "";
    let script_hint: []const u8 = "";

    let sep1: usize = raw_locale.len;
    let idx: usize = 0;
    while (idx < raw_locale.len) : (idx += 1) {
        if (raw_locale[idx] == '-' || raw_locale[idx] == '_') {
            sep1 = idx;
            break;
        }
    }
    lang = raw_locale[0..sep1];
    if (sep1 + 1 < raw_locale.len) {
        const rest = raw_locale[sep1 + 1 .. raw_locale.len];
        let sep2: usize = rest.len;
        let j: usize = 0;
        while (j < rest.len) : (j += 1) {
            if (rest[j] == '-' || rest[j] == '_') {
                sep2 = j;
                break;
            }
        }
        const sub1 = rest[0..sep2];
        if (sub1.len == 4) {
            script_hint = sub1;
            if (sep2 + 1 < rest.len) {
                region = rest[sep2 + 1 .. rest.len];
            }
        } else {
            region = sub1;
        }
    }

    const s = script.bytes;
    if (s[0] == 'A' && s[1] == 'r' && s[2] == 'a' && s[3] == 'b') {
        if (fcEqIgnoreCase(lang, "ar") && region.len == 0) return fcMakeFallbackKey(script, true, "ar");
        if (fcEqIgnoreCase(lang, "ar") && fcEqIgnoreCase(region, "IR")) return fcMakeFallbackKey(script, false, "ar-IR");
        if (fcEqIgnoreCase(lang, "fa")) return fcMakeFallbackKey(script, false, "fa");
        if (fcEqIgnoreCase(lang, "ks")) return fcMakeFallbackKey(script, false, "ks");
        if (fcEqIgnoreCase(lang, "ku") && fcEqIgnoreCase(region, "IQ")) return fcMakeFallbackKey(script, false, "ku-IQ");
        if (fcEqIgnoreCase(lang, "ku") && fcEqIgnoreCase(region, "IR")) return fcMakeFallbackKey(script, false, "ku-IR");
        if (fcEqIgnoreCase(lang, "la")) return fcMakeFallbackKey(script, false, "la");
        if (fcEqIgnoreCase(lang, "ota")) return fcMakeFallbackKey(script, false, "ota");
        if (fcEqIgnoreCase(lang, "pa") && fcEqIgnoreCase(region, "PK")) return fcMakeFallbackKey(script, false, "pa-PK");
        if (fcEqIgnoreCase(lang, "ps") && fcEqIgnoreCase(region, "AF")) return fcMakeFallbackKey(script, false, "ps-AF");
        if (fcEqIgnoreCase(lang, "ps") && fcEqIgnoreCase(region, "PK")) return fcMakeFallbackKey(script, false, "ps-PK");
        if (fcEqIgnoreCase(lang, "sd")) return fcMakeFallbackKey(script, false, "sd");
        if (fcEqIgnoreCase(lang, "ug")) return fcMakeFallbackKey(script, false, "ug");
        if (fcEqIgnoreCase(lang, "ur")) return fcMakeFallbackKey(script, false, "ur");
    } else if (s[0] == 'B' && s[1] == 'e' && s[2] == 'n' && s[3] == 'g') {
        if (fcEqIgnoreCase(lang, "bn") && region.len == 0) return fcMakeFallbackKey(script, true, "bn");
        if (fcEqIgnoreCase(lang, "as")) return fcMakeFallbackKey(script, false, "as");
        if (fcEqIgnoreCase(lang, "mni")) return fcMakeFallbackKey(script, false, "mni");
    } else if (s[0] == 'D' && s[1] == 'e' && s[2] == 'v' && s[3] == 'a') {
        if (fcEqIgnoreCase(lang, "hi") && region.len == 0) return fcMakeFallbackKey(script, true, "hi");
        if (fcEqIgnoreCase(lang, "bh")) return fcMakeFallbackKey(script, false, "bh");
        if (fcEqIgnoreCase(lang, "bho")) return fcMakeFallbackKey(script, false, "bho");
        if (fcEqIgnoreCase(lang, "brx")) return fcMakeFallbackKey(script, false, "brx");
        if (fcEqIgnoreCase(lang, "doi")) return fcMakeFallbackKey(script, false, "doi");
        if (fcEqIgnoreCase(lang, "hne")) return fcMakeFallbackKey(script, false, "hne");
        if (fcEqIgnoreCase(lang, "kok")) return fcMakeFallbackKey(script, false, "kok");
        if (fcEqIgnoreCase(lang, "mai")) return fcMakeFallbackKey(script, false, "mai");
        if (fcEqIgnoreCase(lang, "mr")) return fcMakeFallbackKey(script, false, "mr");
        if (fcEqIgnoreCase(lang, "bne")) return fcMakeFallbackKey(script, false, "bne");
        if (fcEqIgnoreCase(lang, "sa")) return fcMakeFallbackKey(script, false, "sa");
        if (fcEqIgnoreCase(lang, "sat")) return fcMakeFallbackKey(script, false, "sat");
    } else if (s[0] == 'E' && s[1] == 't' && s[2] == 'h' && s[3] == 'i') {
        if (fcEqIgnoreCase(lang, "gez") && region.len == 0) return fcMakeFallbackKey(script, true, "gez");
        if (fcEqIgnoreCase(lang, "am")) return fcMakeFallbackKey(script, false, "am");
        if (fcEqIgnoreCase(lang, "byn")) return fcMakeFallbackKey(script, false, "byn");
        if (fcEqIgnoreCase(lang, "sid")) return fcMakeFallbackKey(script, false, "sid");
        if (fcEqIgnoreCase(lang, "ti") && fcEqIgnoreCase(region, "ER")) return fcMakeFallbackKey(script, false, "ti-ER");
        if (fcEqIgnoreCase(lang, "ti") && fcEqIgnoreCase(region, "ET")) return fcMakeFallbackKey(script, false, "ti-ET");
        if (fcEqIgnoreCase(lang, "tig")) return fcMakeFallbackKey(script, false, "tig");
        if (fcEqIgnoreCase(lang, "wal")) return fcMakeFallbackKey(script, false, "wal");
    } else if (s[0] == 'H' && s[1] == 'a' && s[2] == 'n' && s[3] == 'i') {
        if (fcEqIgnoreCase(lang, "ja")) return fcMakeFallbackKey(script, false, "ja");
        if (fcEqIgnoreCase(lang, "ko")) return fcMakeFallbackKey(script, false, "ko");
        if (fcEqIgnoreCase(lang, "zh")) {
            if (fcEqIgnoreCase(region, "HK")) return fcMakeFallbackKey(script, false, "zh-HK");
            if (fcEqIgnoreCase(region, "TW")) return fcMakeFallbackKey(script, false, "zh-TW");
            if (fcEqIgnoreCase(region, "MO")) return fcMakeFallbackKey(script, false, "zh-MO");
            if (fcEqIgnoreCase(region, "SG")) return fcMakeFallbackKey(script, false, "zh-SG");
            if (fcEqIgnoreCase(script_hint, "Hant")) return fcMakeFallbackKey(script, false, "zh-TW");
            // Default to simplified Chinese
            return fcMakeFallbackKey(script, true, "zh-CN");
        }
    } else if (s[0] == 'H' && s[1] == 'e' && s[2] == 'b' && s[3] == 'r') {
        if (fcEqIgnoreCase(lang, "he") && region.len == 0) return fcMakeFallbackKey(script, true, "he");
        if (fcEqIgnoreCase(lang, "yi")) return fcMakeFallbackKey(script, false, "yi");
    } else if (s[0] == 'T' && s[1] == 'i' && s[2] == 'b' && s[3] == 't') {
        if (fcEqIgnoreCase(lang, "bo") && region.len == 0) return fcMakeFallbackKey(script, true, "bo");
        if (fcEqIgnoreCase(lang, "dz")) return fcMakeFallbackKey(script, false, "dz");
    }
    return FontiqueFallbackKey{
        script_val: script,
        locale_len: 0,
        is_default_val: true,
        is_tracked_val: false,
    };
}

/// Locale-specific fallback list entry for a script.
pub struct FontiqueLocaleFallbackEntry {
    locale_buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    locale_len: u8 = 0,
    families: ManagedVec<FontiqueFamilyId> = ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),

    pub fn localeSlice(): []const u8 {
        return _.locale_buf[0..(_.locale_len as usize)];
    }
}

/// Per-script fallback chain entry storing default and locale-specific lists.
pub struct FontiquePerScriptFallback {
    script: ScriptTag = ScriptTag.fromStr("Latn"),
    has_default: bool = false,
    default_families: ManagedVec<FontiqueFamilyId> = ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
    others: ManagedVec<FontiqueLocaleFallbackEntry> = ManagedVec<FontiqueLocaleFallbackEntry>.init(std.heap.page_allocator),
}

/// Maps script and language pairs to font fallback family chains.
pub struct FontiqueFallbackMap {
    scripts: ManagedVec<FontiquePerScriptFallback> = ManagedVec<FontiquePerScriptFallback>.init(std.heap.page_allocator),

    /// Creates an empty script/language fallback map.
    pub static fn init(): FontiqueFallbackMap {
        return FontiqueFallbackMap{ scripts: ManagedVec<FontiquePerScriptFallback>.init(std.heap.page_allocator) };
    }

    /// Frees all fallback lists.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        for (*ps of _.scripts.items) {
            ps.default_families.deinit();
            for (*o of ps.others.items) {
                o.families.deinit();
            }
            ps.others.deinit();
        }
        _.scripts.deinit();
    }

    /// Clears all stored fallback mappings.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        * = alloc;
        for (*ps of _.scripts.items) {
            ps.default_families.deinit();
            for (*o of ps.others.items) {
                o.families.deinit();
            }
            ps.others.deinit();
        }
        _.scripts.clearRetainingCapacity();
    }

    /// Returns the font fallback families for the given key.
    pub fn get(key: FontiqueFallbackKey): ([]const FontiqueFamilyId)? {
        for (ps of _.scripts.items) {
            if (!ps.script.eql(key.script_val)) continue;
            if (key.is_default_val) {
                if (ps.has_default) return ps.default_families.items;
                return null;
            }
            if (loc := key.localeStr()) {
                for (o of ps.others.items) {
                    if (fcEqIgnoreCase(o.localeSlice(), loc)) {
                        return o.families.items;
                    }
                }
            }
            return null;
        }
        return null;
    }

    /// Inserts or replaces the fallback families for the given script and language.
    ///
    /// Returns `false` if we don't track that particular pair of script and language.
    pub fn set(*_, alloc: std.mem.Allocator, key: FontiqueFallbackKey, families: []const FontiqueFamilyId): bool! {
        return _.setOrAppend(alloc, key, families, true);
    }

    /// Inserts or appends the fallback families for the given script and language.
    ///
    /// Returns `false` if we don't track that particular pair of script and language.
    pub fn append(*_, alloc: std.mem.Allocator, key: FontiqueFallbackKey, families: []const FontiqueFamilyId): bool! {
        return _.setOrAppend(alloc, key, families, false);
    }

    fn setOrAppend(
        *_,
        alloc: std.mem.Allocator,
        key: FontiqueFallbackKey,
        families: []const FontiqueFamilyId,
        do_set: bool
    ): bool! {
        if (!key.is_tracked_val) return false;
        let ps_idx: usize = _.scripts.items.len;
        let i: usize = 0;
        while (i < _.scripts.items.len) : (i += 1) {
            if (_.scripts.items[i].script.eql(key.script_val)) {
                ps_idx = i;
                break;
            }
        }
        if (ps_idx == _.scripts.items.len) {
            if (_.scripts.buf.len == 0) _.scripts.alloc = alloc;
            _.scripts.push(FontiquePerScriptFallback{
                script: key.script_val,
                has_default: false,
                default_families: ManagedVec<FontiqueFamilyId>.init(alloc),
                others: ManagedVec<FontiqueLocaleFallbackEntry>.init(alloc),
            })?;
        }
        let ps = &_.scripts.items[ps_idx];
        if (key.is_default_val) {
            ps.has_default = true;
            if (do_set) {
                ps.default_families.clearRetainingCapacity();
            }
            for (fid of families) {
                ps.default_families.push(fid)?;
            }
            return true;
        }
        const loc = key.localeStr() ?? return false;
        for (*o of ps.others.items) {
            if (fcEqIgnoreCase(o.localeSlice(), loc)) {
                if (do_set) {
                    o.families.clearRetainingCapacity();
                }
                for (fid of families) {
                    o.families.push(fid)?;
                }
                return true;
            }
        }
        let entry = FontiqueLocaleFallbackEntry{
            locale_len: loc.len as u8,
            families: ManagedVec<FontiqueFamilyId>.init(alloc),
        };
        let k: usize = 0;
        while (k < loc.len && k < 16) : (k += 1) {
            entry.locale_buf[k] = loc[k];
        }
        for (fid of families) {
            entry.families.push(fid)?;
        }
        ps.others.push(entry)?;
        return true;
    }
}

// ============================================================================
// 5. FontiqueScanner (scan.rs)
// ============================================================================

/// OpenType `name` table Name IDs.
pub const FONTIQUE_NAME_ID_FAMILY: u16 = 1;
pub const FONTIQUE_NAME_ID_POSTSCRIPT: u16 = 6;
pub const FONTIQUE_NAME_ID_TYPOGRAPHIC_FAMILY: u16 = 16;

/// Decodes a single OpenType `name` record string (UTF-16BE or Mac/ASCII) into UTF-8.
fn fcDecodeNameRecord(raw: []const u8, platform_id: u16, out_buf: *[256]u8): []const u8 {
    let out_len: usize = 0;
    if (platform_id == 3 || platform_id == 0) {
        let i: usize = 0;
        while (i + 1 < raw.len && out_len + 3 < 256) : (i += 2) {
            const unit = ((raw[i] as u16) << 8) | (raw[i + 1] as u16);
            if (unit == 0) continue;
            if (unit < 0x80) {
                out_buf[out_len] = unit as u8;
                out_len += 1;
            } else if (unit < 0x800) {
                out_buf[out_len] = (0xC0 | (unit >> 6)) as u8;
                out_buf[out_len + 1] = (0x80 | (unit & 0x3F)) as u8;
                out_len += 2;
            } else {
                out_buf[out_len] = (0xE0 | (unit >> 12)) as u8;
                out_buf[out_len + 1] = (0x80 | ((unit >> 6) & 0x3F)) as u8;
                out_buf[out_len + 2] = (0x80 | (unit & 0x3F)) as u8;
                out_len += 3;
            }
        }
    } else {
        let i: usize = 0;
        while (i < raw.len && out_len < 256) : (i += 1) {
            if (raw[i] >= 0x20 && raw[i] < 0x7F) {
                out_buf[out_len] = raw[i];
                out_len += 1;
            }
        }
    }
    return out_buf[0..out_len];
}

/// Extracts the "English (0x0409) or first" name string for `target_name_id` from `name` table at `sfnt_off`.
pub fn extractEnglishOrFirstNameAt(
    data: []const u8,
    sfnt_off: usize,
    target_name_id: u16,
    out_buf: *[256]u8
): ([]const u8)? {
    const rec = findSfntTableAt(data, sfnt_off, "name") ?? return null;
    const tbl = rec.slice(data) ?? return null;
    if (tbl.len < 6) return null;

    const count = fcReadU16BE(tbl, 2) as usize;
    const str_offset = fcReadU16BE(tbl, 4) as usize;
    if (str_offset > tbl.len) return null;

    let best_rank: i32 = -1;
    let best_plat: u16 = 0;
    let best_start: usize = 0;
    let best_len: usize = 0;
    let match_idx: usize = 0;

    let i: usize = 0;
    while (i < count) : (i += 1) {
        const roff = 6 + i * 12;
        if (roff + 12 > tbl.len) break;
        const platform_id = fcReadU16BE(tbl, roff);
        const lang_id = fcReadU16BE(tbl, roff + 4);
        const name_id = fcReadU16BE(tbl, roff + 6);
        const length = fcReadU16BE(tbl, roff + 8) as usize;
        const offset = fcReadU16BE(tbl, roff + 10) as usize;
        if (name_id != target_name_id) continue;
        if (str_offset + offset + length > tbl.len) {
            match_idx += 1;
            continue;
        }
        let rank: i32 = -1;
        if (lang_id == 0x0409) {
            best_rank = 10;
            best_plat = platform_id;
            best_start = str_offset + offset;
            best_len = length;
            break;
        } else if (lang_id == 0) {
            rank = 2;
        } else if (match_idx == 0) {
            rank = 1;
        }
        match_idx += 1;
        if (rank > best_rank) {
            best_rank = rank;
            best_plat = platform_id;
            best_start = str_offset + offset;
            best_len = length;
        }
    }
    if (best_rank < 0 || best_len == 0) return null;
    const decoded = fcDecodeNameRecord(tbl[best_start .. best_start + best_len], best_plat, out_buf);
    if (decoded.len == 0) return null;
    return decoded;
}

/// Single font face discovered by `FontiqueScanner`.
pub struct FontiqueScannedFace {
    face_index: u32 = 0,
    sfnt_offset: usize = 0,
    family_name: []u8 = [],
    postscript_name: []u8 = [],
    font_info: FontiqueFontInfo = FontiqueFontInfo{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.family_name.len > 0) unsafe { alloc.free(_.family_name); }
        if (_.postscript_name.len > 0) unsafe { alloc.free(_.postscript_name); }
    }
}

/// PostScript name to family identifier mapping entry.
pub struct FontiquePostScriptEntry {
    ps_name: []u8 = [],
    family_id: FontiqueFamilyId = FontiqueFamilyId{},
}

/// Family table entry mapping `FontiqueFamilyId` to `FontiqueFamilyInfo`.
pub struct FontiqueFamilyMapEntry {
    id: FontiqueFamilyId = FontiqueFamilyId{},
    info: FontiqueFamilyInfo = FontiqueFamilyInfo{},
}

/// Font collection generated by scanning the file system or memory buffers.
pub struct FontiqueScannedCollection {
    family_names: FontiqueFamilyNameMap = FontiqueFamilyNameMap.init(),
    postscript_names: ManagedVec<FontiquePostScriptEntry> = ManagedVec<FontiquePostScriptEntry>.init(std.heap.page_allocator),
    data_paths: FontiqueSourcePathMap = FontiqueSourcePathMap.init(),
    families: ManagedVec<FontiqueFamilyMapEntry> = ManagedVec<FontiqueFamilyMapEntry>.init(std.heap.page_allocator),

    /// Creates an empty scanned collection.
    pub static fn init(): FontiqueScannedCollection {
        return FontiqueScannedCollection{};
    }

    /// Frees all resources owned by this scanned collection.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.family_names.deinit(alloc);
        for (e of _.postscript_names.items) {
            if (e.ps_name.len > 0) unsafe { alloc.free(e.ps_name); }
        }
        _.postscript_names.deinit();
        _.data_paths.deinit(alloc);
        for (*fe of _.families.items) {
            fe.info.deinit(alloc);
        }
        _.families.deinit();
    }

    /// Looks up a family identifier by PostScript name.
    pub fn familyIdByPostScript(ps_name: []const u8): FontiqueFamilyId? {
        for (e of _.postscript_names.items) {
            if (std.mem.eql(u8, e.ps_name, ps_name)) return e.family_id;
        }
        return null;
    }

    /// Looks up a `FontiqueFamilyInfo` by `FontiqueFamilyId`.
    pub fn getFamily(*_, id: FontiqueFamilyId): (*const FontiqueFamilyInfo)? {
        let i: usize = 0;
        while (i < _.families.items.len) : (i += 1) {
            if (_.families.items[i].id.eql(id)) return &_.families.items[i].info;
        }
        return null;
    }
}

/// TTF/OTF/TTC font scanner that extracts family names, PostScript names,
/// OpenType attributes (`OS/2`, `head`, `post`, `fvar`), and `cmap` indices.
pub struct FontiqueScanner {
    max_file_bytes: usize = 64 * 1024 * 1024,

    /// Creates a scanner with default settings.
    pub static fn init(): FontiqueScanner {
        return FontiqueScanner{};
    }

    /// Checks whether a filename has a recognized font file extension (`.ttf`, `.otf`, `.ttc`, `.otc`).
    pub static fn hasFontExtension(name: []const u8): bool {
        if (name.len < 4) return false;
        const ext = name[name.len - 4 .. name.len];
        return fcEqIgnoreCase(ext, ".ttf")
            || fcEqIgnoreCase(ext, ".otf")
            || fcEqIgnoreCase(ext, ".ttc")
            || fcEqIgnoreCase(ext, ".otc");
    }

    /// Scans a memory buffer containing a single TTF/OTF font or a `ttcf` TrueType Collection
    /// and appends all discovered faces to `out_faces`.
    pub fn scanMemory(
        alloc: std.mem.Allocator,
        data: []const u8,
        source: FontiqueSourceInfo,
        out_faces: *ManagedVec<FontiqueScannedFace>
    ): void! {
        if (data.len < 12) return;
        // TrueType Collection header: "ttcf"
        if (data[0] == 't' && data[1] == 't' && data[2] == 'c' && data[3] == 'f') {
            const num_fonts = fcReadU32BE(data, 8) as usize;
            let i: usize = 0;
            while (i < num_fonts && i < 256) : (i += 1) {
                const off_pos = 12 + i * 4;
                if (off_pos + 4 > data.len) break;
                const face_off = fcReadU32BE(data, off_pos) as usize;
                if (face_off + 12 > data.len) continue;
                _.scanSingleFace(alloc, data, face_off, source, i as u32, out_faces)?;
            }
            return;
        }
        // Single SFNT font
        _.scanSingleFace(alloc, data, 0, source, 0, out_faces)?;
    }

    fn scanSingleFace(
        alloc: std.mem.Allocator,
        data: []const u8,
        sfnt_off: usize,
        source: FontiqueSourceInfo,
        face_index: u32,
        out_faces: *ManagedVec<FontiqueScannedFace>
    ): void! {
        const font_info = FontiqueFontInfo.fromFontBytesAt(data, sfnt_off, source, face_index) ?? return;
        let fam_buf: [256]u8 = undefined;
        const fam_slice = extractEnglishOrFirstNameAt(data, sfnt_off, FONTIQUE_NAME_ID_TYPOGRAPHIC_FAMILY, &fam_buf)
            ?? extractEnglishOrFirstNameAt(data, sfnt_off, FONTIQUE_NAME_ID_FAMILY, &fam_buf)
            ?? return;
        if (fam_slice.len == 0) return;

        let ps_buf: [256]u8 = undefined;
        const ps_slice = extractEnglishOrFirstNameAt(data, sfnt_off, FONTIQUE_NAME_ID_POSTSCRIPT, &ps_buf) ?? "";

        const fam_owned = unsafe { alloc.dupe(u8, fam_slice) }?;
        errdefer { unsafe { alloc.free(fam_owned); } }
        const ps_owned = if (ps_slice.len > 0) unsafe { alloc.dupe(u8, ps_slice) }? else [];
        errdefer if (ps_owned.len > 0) unsafe { alloc.free(ps_owned); }

        if (out_faces.buf.len == 0) out_faces.alloc = alloc;
        out_faces.push(FontiqueScannedFace{
            face_index: face_index,
            sfnt_offset: sfnt_off,
            family_name: fam_owned,
            postscript_name: ps_owned,
            font_info: font_info,
        })?;
    }

    /// Scans a list of directory or file paths up to `max_depth` and populates a `FontiqueScannedCollection`.
    @cfg(FEATURE_STD)
    pub fn scanPaths(
        alloc: std.mem.Allocator,
        paths: []const []const u8,
        max_depth: u32,
        out_col: *FontiqueScannedCollection
    ): void! {
        for (p of paths) {
            _.scanPathRecursive(alloc, p, max_depth, 0, out_col)?;
        }
    }

    fn scanPathRecursive(
        alloc: std.mem.Allocator,
        path: []const u8,
        max_depth: u32,
        depth: u32,
        out_col: *FontiqueScannedCollection
    ): void! {
        if (path.len == 0 || path.len >= 4000) return;

        let path_z_buf: [4096]u8 = undefined;
        @memcpy(path_z_buf[0..path.len], path);
        path_z_buf[path.len] = 0;
        const path_z: [*:0]const u8 = unsafe { @ptrCast(&path_z_buf) };

        if (dir := std.c.opendir(path_z)) {
            defer * = std.c.closedir(dir);
            if (depth > max_depth) return;
            while (entry := std.c.readdir(dir)) {
                let name_len: usize = 0;
                while (name_len < 256 && entry.name[name_len] != 0) : (name_len += 1) {}
                if (name_len == 0) continue;
                const name = entry.name[0..name_len];
                if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
                if (path.len + 1 + name.len >= 4000) continue;

                let child_buf: [4096]u8 = undefined;
                @memcpy(child_buf[0..path.len], path);
                const sep: u8 = if (@import("builtin").os.tag == .windows) '\\' else '/';
                let child_len = path.len;
                if (child_len > 0 && child_buf[child_len - 1] != '/' && child_buf[child_len - 1] != '\\') {
                    child_buf[child_len] = sep;
                    child_len += 1;
                }
                @memcpy(child_buf[child_len .. child_len + name.len], name);
                child_len += name.len;
                const child_path = child_buf[0..child_len];

                if (FontiqueScanner.hasFontExtension(name)) {
                    _.scanFileIntoCollection(alloc, child_path, out_col)?;
                } else if (depth < max_depth) {
                    _.scanPathRecursive(alloc, child_path, max_depth, depth + 1, out_col)?;
                }
            }
            return;
        }
        // Not a directory: try scanning as a single font file.
        _.scanFileIntoCollection(alloc, path, out_col)?;
    }

    fn scanFileIntoCollection(
        alloc: std.mem.Allocator,
        file_path: []const u8,
        out_col: *FontiqueScannedCollection
    ): void! {
        const bytes = fcLoadFileBytes(alloc, file_path, _.max_file_bytes) ?? return;
        defer { unsafe { alloc.free(bytes); } }

        const source = out_col.data_paths.getOrInsert(alloc, file_path)?;
        let faces = ManagedVec<FontiqueScannedFace>.init(alloc);
        defer {
            for (*f of faces.items) f.deinit(alloc);
            faces.deinit();
        }
        _.scanMemory(alloc, bytes, source, &faces)?;

        for (face of faces.items) {
            const fam_name = out_col.family_names.getOrInsert(alloc, face.family_name)?;
            if (face.postscript_name.len > 0 && out_col.familyIdByPostScript(face.postscript_name) == null) {
                const ps_dup = unsafe { alloc.dupe(u8, face.postscript_name) }?;
                if (out_col.postscript_names.buf.len == 0) out_col.postscript_names.alloc = alloc;
                out_col.postscript_names.push(FontiquePostScriptEntry{
                    ps_name: ps_dup,
                    family_id: fam_name.id(),
                })?;
            }
            // Append face to existing family or create new family entry.
            let found_idx: usize = out_col.families.items.len;
            let idx: usize = 0;
            while (idx < out_col.families.items.len) : (idx += 1) {
                if (out_col.families.items[idx].id.eql(fam_name.id())) {
                    found_idx = idx;
                    break;
                }
            }
            if (found_idx < out_col.families.items.len) {
                const fam_info = &out_col.families.items[found_idx].info;
                let dup_face = false;
                for (existing of fam_info.fonts_list.items) {
                    if (existing.source_val.id_val.eql(face.font_info.source_val.id_val)
                        && existing.index_val == face.font_info.index_val)
                    {
                        dup_face = true;
                        break;
                    }
                }
                if (!dup_face) {
                    if (fam_info.fonts_list.buf.len == 0) fam_info.fonts_list.alloc = alloc;
                    fam_info.fonts_list.push(face.font_info)?;
                    fam_info.recomputeDefaultFont(alloc);
                }
            } else {
                let single: [1]FontiqueFontInfo = [face.font_info];
                const new_info = FontiqueFamilyInfo.init(alloc, fam_name, single[0..1])?;
                if (out_col.families.buf.len == 0) out_col.families.alloc = alloc;
                out_col.families.push(FontiqueFamilyMapEntry{
                    id: fam_name.id(),
                    info: new_info,
                })?;
            }
        }
    }
}

// ============================================================================
// 6. Collection & Query (collection/mod.rs, collection/query.rs)
// ============================================================================

/// Options for a `FontiqueCollection`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontiqueCollectionOptions {
    /// If true, the font collection marks itself as shared across clones.
    ///
    /// The default value is `false`.
    shared: bool = false,

    /// If true, the font collection will provide access to system fonts
    /// using platform specific discovery.
    ///
    /// The default value is `true`.
    @cfg(FEATURE_SYSTEM)
    system_fonts: bool = true,
}

/// Family descriptor for a font query.
///
/// This allows `FontiqueQuery.setFamilies` to take a variety of family types.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontiqueQueryFamily {
    /// A named font family.
    Named: []const u8,
    /// An identifier for a font family.
    Id: FontiqueFamilyId,
    /// A generic font family.
    Generic: GenericFamily,
}

/// Candidate font generated by a `FontiqueQuery`.
pub struct FontiqueQueryFont {
    /// Family identifier.
    family_id: FontiqueFamilyId = FontiqueFamilyId{},
    /// Index of the font in the family font list.
    font_index: usize = 0,
    /// Raw bytes containing the font file data (borrowed from `FontiqueSourceCache` or collection).
    data: []const u8 = [],
    /// Index of a font in a font collection (`ttc`) file.
    ttc_index: u32 = 0,
    /// Synthesis suggestions for this font based on the requested attributes.
    synthesis: Synthesis = Synthesis.default(),
    /// Data used for constructing a character map for this font.
    charmap_index: CharmapIndex = CharmapIndex{},
    /// The codepoints the font may be used for.
    unicode_range: UnicodeRangeSet? = null,

    /// Returns `true` if the font may be used for the given codepoint.
    ///
    /// This doesn't mean the font has a glyph for it.
    pub fn inUnicodeRange(codepoint: u32): bool {
        if (ur := _.unicode_range) {
            return ur.contains(codepoint);
        }
        return true;
    }

    /// Creates a `Charmap` bound to this font's data buffer, or `null` if unavailable.
    pub fn charmap(): Charmap? {
        return _.charmap_index.charmap(_.data);
    }

    /// Maps a Unicode codepoint to a Glyph ID using this font's `cmap` index.
    pub fn mapCodepoint(codepoint: u32): u16? {
        if (!_.inUnicodeRange(codepoint)) return null;
        return _.charmap_index.map(_.data, codepoint);
    }
}

/// Result pair returned when registering fonts into a `FontiqueCollection`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontiqueRegisteredFamily {
    family_id: FontiqueFamilyId = FontiqueFamilyId{},
    face_count: usize = 0,
}

/// Collection of fonts supporting registered memory fonts, disk-scanned fonts,
/// generic family mappings, and script/locale fallback chains.
pub struct FontiqueCollection {
    alloc: std.mem.Allocator,
    options: FontiqueCollectionOptions = FontiqueCollectionOptions{},
    family_names: FontiqueFamilyNameMap = FontiqueFamilyNameMap.init(),
    families: ManagedVec<FontiqueFamilyMapEntry> = ManagedVec<FontiqueFamilyMapEntry>.init(std.heap.page_allocator),
    generic_families: FontiqueGenericFamilyMap = FontiqueGenericFamilyMap.init(),
    fallbacks: FontiqueFallbackMap = FontiqueFallbackMap.init(),
    source_paths: FontiqueSourcePathMap = FontiqueSourcePathMap.init(),
    owned_blobs: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    scanner: FontiqueScanner = FontiqueScanner.init(),

    /// Creates a new collection with the given options.
    pub static fn init(alloc: std.mem.Allocator, options: FontiqueCollectionOptions): FontiqueCollection {
        return FontiqueCollection{
            alloc: alloc,
            options: options,
            family_names: FontiqueFamilyNameMap.init(),
            families: ManagedVec<FontiqueFamilyMapEntry>.init(alloc),
            generic_families: FontiqueGenericFamilyMap.init(),
            fallbacks: FontiqueFallbackMap.init(),
            source_paths: FontiqueSourcePathMap.init(),
            owned_blobs: ManagedVec<[]u8>.init(alloc),
            scanner: FontiqueScanner.init(),
        };
    }

    /// Creates a new collection with default options.
    pub static fn initDefault(alloc: std.mem.Allocator): FontiqueCollection {
        return FontiqueCollection.init(alloc, FontiqueCollectionOptions{});
    }

    /// Frees all memory owned by the collection.
    pub fn deinit(*_) {
        _.family_names.deinit(_.alloc);
        for (*fe of _.families.items) {
            fe.info.deinit(_.alloc);
        }
        _.families.deinit();
        _.generic_families.deinit(_.alloc);
        _.fallbacks.deinit(_.alloc);
        _.source_paths.deinit(_.alloc);
        for (blob of _.owned_blobs.items) {
            if (blob.len > 0) unsafe { _.alloc.free(blob); }
        }
        _.owned_blobs.deinit();
    }

    /// Converts an unshared collection into a shared collection.
    pub fn makeShared(*_) {
        _.options.shared = true;
    }

    /// Loads all fonts contained within the specified directory or file paths.
    @cfg(FEATURE_STD)
    pub fn loadFontsFromPaths(*_, paths: []const []const u8): void! {
        let scanned = FontiqueScannedCollection.init();
        defer scanned.deinit(_.alloc);
        _.scanner.scanPaths(_.alloc, paths, 16, &scanned)?;
        _.mergeScannedCollection(&scanned)?;
    }

    /// Merges a `FontiqueScannedCollection` into this collection.
    pub fn mergeScannedCollection(*_, scanned: *const FontiqueScannedCollection): void! {
        for (fe of scanned.families.items) {
            const fam_name = _.family_names.getOrInsert(_.alloc, fe.info.name())?;
            for (font of fe.info.fonts()) {
                // Re-home path sources into this collection's source_paths map so lifetime is owned here.
                let rehomed_source = font.source_val;
                switch (font.source_val.kind_val) {
                    .Path => |p| {
                        rehomed_source = _.source_paths.getOrInsert(_.alloc, p)?;
                    },
                    .Memory => {},
                }
                let updated_font = font;
                updated_font.source_val = rehomed_source;
                _.insertFontIntoFamily(fam_name, updated_font, false)?;
            }
        }
    }

    /// Registers all fonts that exist in the given byte slice.
    ///
    /// When newly registered fonts join an existing family, they are placed before
    /// previously-registered fonts (CSS Fonts 4 § 4.5.1 `@font-face` ordering).
    pub fn registerFonts(
        *_,
        data: []const u8,
        info_override: FontiqueFontInfoOverride?,
        out_registered: (*ManagedVec<FontiqueRegisteredFamily>)?
    ): usize! {
        const owned = unsafe { _.alloc.dupe(u8, data) }?;
        errdefer { unsafe { _.alloc.free(owned); } }
        _.owned_blobs.push(owned)?;

        const source = FontiqueSourceInfo.fromMemory(owned);
        let faces = ManagedVec<FontiqueScannedFace>.init(_.alloc);
        defer {
            for (*f of faces.items) f.deinit(_.alloc);
            faces.deinit();
        }
        _.scanner.scanMemory(_.alloc, owned, source, &faces)?;

        let total_added: usize = 0;
        for (face of faces.items) {
            let fam_slice: []const u8 = face.family_name;
            let fi = face.font_info;
            if (ov := info_override) {
                if (ov_name := ov.family_name) {
                    if (ov_name.len > 0) fam_slice = ov_name;
                }
                fi.applyOverride(ov);
            }
            if (fam_slice.len == 0) continue;
            const fam_name = _.family_names.getOrInsert(_.alloc, fam_slice)?;
            _.insertFontIntoFamily(fam_name, fi, true)?;
            total_added += 1;

            if (out := out_registered) {
                let bumped = false;
                for (*rf of out.items) {
                    if (rf.family_id.eql(fam_name.id())) {
                        rf.face_count += 1;
                        bumped = true;
                        break;
                    }
                }
                if (!bumped) {
                    if (out.buf.len == 0) out.alloc = _.alloc;
                    out.push(FontiqueRegisteredFamily{
                        family_id: fam_name.id(),
                        face_count: 1,
                    })?;
                }
            }
        }
        return total_added;
    }

    fn insertFontIntoFamily(
        *_,
        fam_name: FontiqueFamilyName,
        font: FontiqueFontInfo,
        prepend: bool
    ): void! {
        for (*fe of _.families.items) {
            if (fe.id.eql(fam_name.id())) {
                for (existing of fe.info.fonts_list.items) {
                    if (existing.source_val.id_val.eql(font.source_val.id_val)
                        && existing.index_val == font.index_val)
                    {
                        return;
                    }
                }
                if (prepend) {
                    if (fe.info.fonts_list.buf.len == 0) fe.info.fonts_list.alloc = _.alloc;
                    fe.info.fonts_list.insert(0, font)?;
                } else {
                    if (fe.info.fonts_list.buf.len == 0) fe.info.fonts_list.alloc = _.alloc;
                    fe.info.fonts_list.push(font)?;
                }
                fe.info.recomputeDefaultFont(_.alloc);
                return;
            }
        }
        let single: [1]FontiqueFontInfo = [font];
        const info = FontiqueFamilyInfo.init(_.alloc, fam_name, single[0..1])?;
        _.families.push(FontiqueFamilyMapEntry{
            id: fam_name.id(),
            info: info,
        })?;
    }

    /// Unregisters the font with the given attributes from the given family.
    ///
    /// Returns `true` if a font was removed from the family, `false` otherwise.
    pub fn unregisterFont(
        *_,
        family_id: FontiqueFamilyId,
        width: FontWidth,
        style: FontStyle,
        weight: FontWeight
    ): bool {
        for (*fe of _.families.items) {
            if (!fe.id.eql(family_id)) continue;
            let removed = false;
            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < fe.info.fonts_list.items.len) : (read_idx += 1) {
                const f = fe.info.fonts_list.items[read_idx];
                const matches = (f.width_val.ratio == width.ratio)
                    && f.style_val.eql(style)
                    && (f.weight_val.value == weight.value);
                if (matches) {
                    removed = true;
                } else {
                    fe.info.fonts_list.items[write_idx] = f;
                    write_idx += 1;
                }
            }
            fe.info.fonts_list.truncate(write_idx);
            if (removed) {
                fe.info.recomputeDefaultFont(_.alloc);
            }
            return removed;
        }
        return false;
    }

    /// Returns the family identifier for the given family name.
    pub fn familyId(name: []const u8): FontiqueFamilyId? {
        if (fn_obj := _.family_names.get(name)) {
            return fn_obj.id();
        }
        return null;
    }

    /// Returns the family name for the given family identifier.
    pub fn familyName(id: FontiqueFamilyId): ([]const u8)? {
        if (fn_obj := _.family_names.getById(id)) {
            return fn_obj.name();
        }
        return null;
    }

    /// Returns the family object for the given family identifier.
    pub fn family(*_, id: FontiqueFamilyId): (*const FontiqueFamilyInfo)? {
        let i: usize = 0;
        while (i < _.families.items.len) : (i += 1) {
            if (_.families.items[i].id.eql(id)) return &_.families.items[i].info;
        }
        return null;
    }

    /// Returns the family object for the given name.
    pub fn familyByName(*_, name: []const u8): (*const FontiqueFamilyInfo)? {
        const fid = _.familyId(name) ?? return null;
        return _.family(fid);
    }

    /// Collects all available family names in the collection.
    pub fn collectFamilyNames(out: *ManagedVec<[]const u8>): void! {
        _.family_names.collectNames(_.alloc, out)?;
    }

    /// Collects all available family identifiers in the collection.
    pub fn collectFamilyIds(out: *ManagedVec<FontiqueFamilyId>): void! {
        _.family_names.collectIds(_.alloc, out)?;
    }

    /// Adds `alias_name` as an alias for the given family identifier.
    pub fn addFamilyAlias(*_, id: FontiqueFamilyId, alias_name: []const u8): void! {
        _.family_names.addAlias(_.alloc, id, alias_name)?;
    }

    /// Returns the family identifiers associated with the given generic family.
    pub fn genericFamilies(generic: GenericFamily): []const FontiqueFamilyId {
        return _.generic_families.get(generic);
    }

    /// Replaces the set of family identifiers associated with the given generic family.
    pub fn setGenericFamilies(*_, generic: GenericFamily, families: []const FontiqueFamilyId): void! {
        _.generic_families.set(_.alloc, generic, families)?;
    }

    /// Appends the set of family identifiers to the given generic family.
    pub fn appendGenericFamilies(*_, generic: GenericFamily, families: []const FontiqueFamilyId): void! {
        _.generic_families.append(_.alloc, generic, families)?;
    }

    /// Returns the fallback families for the given key.
    pub fn fallbackFamilies(key: FontiqueFallbackKey): []const FontiqueFamilyId {
        return _.fallbacks.get(key) ?? [];
    }

    /// Replaces the set of family identifiers associated with the fallback key.
    pub fn setFallbacks(*_, key: FontiqueFallbackKey, families: []const FontiqueFamilyId): bool! {
        return _.fallbacks.set(_.alloc, key, families);
    }

    /// Appends the set of family identifiers to the given fallback key.
    pub fn appendFallbacks(*_, key: FontiqueFallbackKey, families: []const FontiqueFamilyId): bool! {
        return _.fallbacks.append(_.alloc, key, families);
    }

    /// Clears this collection, removing all registered fonts, generic mappings, and fallbacks.
    pub fn clear(*_) {
        _.family_names.clear(_.alloc);
        for (*fe of _.families.items) {
            fe.info.deinit(_.alloc);
        }
        _.families.clearRetainingCapacity();
        _.generic_families.clear();
        _.fallbacks.clear(_.alloc);
        for (blob of _.owned_blobs.items) {
            if (blob.len > 0) unsafe { _.alloc.free(blob); }
        }
        _.owned_blobs.clearRetainingCapacity();
    }

    /// Returns `true` if this collection is configured as shared.
    pub fn isShared(): bool {
        return _.options.shared;
    }

    /// Returns `true` if this collection is configured to include system fonts.
    @cfg(FEATURE_SYSTEM)
    pub fn hasSystemFonts(): bool {
        return _.options.system_fonts;
    }

    /// Returns the total number of registered font families in this collection.
    pub fn familyCount(): usize {
        return _.families.items.len;
    }

    /// Returns `true` if a family with the given case-insensitive name is registered.
    pub fn hasFamily(name: []const u8): bool {
        return _.familyId(name) != null;
    }

    /// Clears all script/locale fallback mappings while keeping registered families intact.
    pub fn clearFallbacks(*_) {
        _.fallbacks.clear(_.alloc);
    }

    /// Returns an object for selecting fonts from this collection.
    pub fn query(*_, source_cache: *FontiqueSourceCache): FontiqueQuery {
        return FontiqueQuery.init(_.alloc, _, source_cache);
    }
}

/// State for font selection and multi-level fallback chain iteration.
///
/// Instances of this can be obtained from `FontiqueCollection.query`.
pub struct FontiqueQuery {
    alloc: std.mem.Allocator,
    collection: *FontiqueCollection,
    source_cache: *FontiqueSourceCache,
    family_ids: ManagedVec<FontiqueFamilyId> = ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
    fallback_ids: ManagedVec<FontiqueFamilyId> = ManagedVec<FontiqueFamilyId>.init(std.heap.page_allocator),
    attributes: FontAttributes = FontAttributes.default(),
    fallback_key: FontiqueFallbackKey? = null,
    results: ManagedVec<FontiqueQueryFont> = ManagedVec<FontiqueQueryFont>.init(std.heap.page_allocator),
    cursor: usize = 0,
    dirty: bool = true,

    /// Creates a new query bound to `collection` and `source_cache`.
    pub static fn init(
        alloc: std.mem.Allocator,
        collection: *FontiqueCollection,
        source_cache: *FontiqueSourceCache
    ): FontiqueQuery {
        return FontiqueQuery{
            alloc: alloc,
            collection: collection,
            source_cache: source_cache,
            family_ids: ManagedVec<FontiqueFamilyId>.init(alloc),
            fallback_ids: ManagedVec<FontiqueFamilyId>.init(alloc),
            results: ManagedVec<FontiqueQueryFont>.init(alloc),
        };
    }

    /// Frees temporary query buffers.
    pub fn deinit(*_) {
        _.family_ids.deinit();
        _.fallback_ids.deinit();
        _.results.deinit();
    }

    /// Sets the ordered sequence of families to match against.
    pub fn setFamilies(*_, families: []const FontiqueQueryFamily): void! {
        _.family_ids.clearRetainingCapacity();
        for (fam of families) {
            switch (fam) {
                .Named => |name| {
                    if (id := _.collection.familyId(name)) {
                        _.family_ids.push(id)?;
                    }
                },
                .Id => |id| {
                    _.family_ids.push(id)?;
                },
                .Generic => |generic| {
                    const g_ids = _.collection.genericFamilies(generic);
                    for (gid of g_ids) {
                        _.family_ids.push(gid)?;
                    }
                },
            }
        }
        _.dirty = true;
        _.cursor = 0;
    }

    /// Sets the primary attributes to match against.
    pub fn setAttributes(*_, attributes: FontAttributes) {
        _.attributes = attributes;
        _.dirty = true;
        _.cursor = 0;
    }

    /// Sets the script and locale for fallback fonts.
    pub fn setFallbacks(*_, key: FontiqueFallbackKey): void! {
        let same = false;
        if (prev := _.fallback_key) {
            same = prev.eql(key);
        }
        if (same) return;

        _.fallback_ids.clearRetainingCapacity();
        const primary = _.collection.fallbackFamilies(key);
        for (fid of primary) {
            _.fallback_ids.push(fid)?;
        }
        // Always add a Han font to the fallback list to capture punctuation
        // in the common script (parley issue #597).
        const hani_key = FontiqueFallbackKey.fromScript(ScriptTag.fromStr("Hani"));
        const hani_fams = _.collection.fallbackFamilies(hani_key);
        for (fid of hani_fams) {
            _.fallback_ids.push(fid)?;
        }
        _.fallback_key = key;
        _.dirty = true;
        _.cursor = 0;
    }

    fn materializeMatches(*_): void! {
        if (!_.dirty) return;
        _.results.clearRetainingCapacity();
        _.cursor = 0;

        _.appendFamilyMatches(_.family_ids.items)?;
        _.appendFamilyMatches(_.fallback_ids.items)?;
        _.dirty = false;
    }

    fn appendFamilyMatches(*_, ids: []const FontiqueFamilyId): void! {
        for (fid of ids) {
            const fam_info = _.collection.family(fid) ?? continue;
            const fonts = fam_info.fonts();
            if (fonts.len == 0) continue;

            const best_idx = fam_info.matchIndex(
                _.alloc,
                _.attributes.width,
                _.attributes.style,
                _.attributes.weight,
                true,
            );
            const def_idx = fam_info.defaultFontIndex();

            if (bidx := best_idx) {
                const best_font = fonts[bidx];
                // Emit all coverage variants matching the winning (width, style, weight) bucket.
                let i: usize = 0;
                while (i < fonts.len) : (i += 1) {
                    const fi = fonts[i];
                    if (fi.width_val.ratio == best_font.width_val.ratio
                        && fi.style_val.eql(best_font.style_val)
                        && fi.weight_val.value == best_font.weight_val.value)
                    {
                        if (qf := _.loadQueryFont(fid, i, fi)) {
                            _.results.push(qf)?;
                        }
                    }
                }
                if (bidx != def_idx && def_idx < fonts.len) {
                    if (qf := _.loadQueryFont(fid, def_idx, fonts[def_idx])) {
                        _.results.push(qf)?;
                    }
                }
            } else if (def_idx < fonts.len) {
                if (qf := _.loadQueryFont(fid, def_idx, fonts[def_idx])) {
                    _.results.push(qf)?;
                }
            }
        }
    }

    fn loadQueryFont(*_, fid: FontiqueFamilyId, font_idx: usize, fi: FontiqueFontInfo): FontiqueQueryFont? {
        const bytes = _.source_cache.get(fi.source_val) ?? return null;
        return FontiqueQueryFont{
            family_id: fid,
            font_index: font_idx,
            data: bytes,
            ttc_index: fi.index_val,
            synthesis: fi.synthesis(_.attributes.width, _.attributes.style, _.attributes.weight),
            charmap_index: fi.charmap_idx,
            unicode_range: fi.unicode_range_val,
        };
    }

    /// Returns all matching candidate fonts for the current query settings in priority order.
    pub fn matches(*_): ([]const FontiqueQueryFont)! {
        _.materializeMatches()?;
        return _.results.items;
    }

    /// Advances the iterator and returns the next matching `FontiqueQueryFont`, or `null` when exhausted.
    pub fn nextMatch(*_): FontiqueQueryFont? {
        _.materializeMatches() catch return null;
        if (_.cursor >= _.results.items.len) return null;
        const item = _.results.items[_.cursor];
        _.cursor += 1;
        return item;
    }

    /// Resets the match iterator cursor back to the first match.
    pub fn resetCursor(*_) {
        _.cursor = 0;
    }

    /// Returns the current `FontAttributes` configured on this query.
    pub fn currentAttributes(): FontAttributes {
        return _.attributes;
    }

    /// Returns the current `FontiqueFallbackKey` configured on this query, if any.
    pub fn fallbackKey(): FontiqueFallbackKey? {
        return _.fallback_key;
    }

    /// Returns the number of explicit family IDs currently configured on this query.
    pub fn familyCount(): usize {
        return _.family_ids.items.len;
    }

    /// Returns the number of materialized matching fonts for the current query settings.
    pub fn matchCount(*_): usize {
        const all = _.matches() catch return 0;
        return all.len;
    }

    /// Returns the first available font for the current settings: the first
    /// font that `matches()` would yield whose `unicode_range` includes U+0020 SPACE.
    ///
    /// Aligned with CSS Fonts 4 § 5.2 first available font.
    pub fn firstAvailableFont(*_): FontiqueQueryFont? {
        const all = _.matches() catch return null;
        for (qf of all) {
            if (qf.inUnicodeRange(0x0020)) {
                return qf;
            }
        }
        return null;
    }
}

// Copyright 2024 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/fontique/src/lib.rs, /data/dev/capsurf/vendor/parley/fontique/src/attributes.rs, /data/dev/capsurf/vendor/parley/fontique/src/font.rs, /data/dev/capsurf/vendor/parley/fontique/src/family.rs
// Lightweight fontique-compatible font registry, system font discovery, and fallback chain.
// Reuses cap:gfx TrueType parsers (head/hhea/hmtx/OS2/cmap/name) for real metrics and glyphs.

import { ManagedVec } from "cap:col";
import { readFileSync } from "cap:fs";
import {
    findSfntTable,
    parseTtfHead,
    parseTtfHhea,
    parseTtfNumGlyphs,
    parseTtfHmtx,
    parseTtfOs2,
    lookupCmapGlyph,
    findTtfNameRecord,
} from "cap:gfx";

import {
    GenericFamily,
    FontFamily,
    FontStack,
    FontWeight,
    FontStyle,
} from "./style.cp";

/// Errors returned by font registration and parsing operations.
pub err FontError {
    /// The provided font binary buffer could not be parsed as a valid SFNT/TTF/OTF face.
    InvalidFontData,
    /// Memory allocation failed while copying font data or family metadata.
    OutOfMemory,
}

/// Vertical and decoration metrics extracted from a TrueType/OpenType font face.
///
/// Unscaled metrics are stored in font design units (`units_per_em`); call
/// `scaleForSize` to convert them into pixel metrics for a target font size.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontMetrics {
    units_per_em: u16 = 1000;
    ascent: f32 = 0.0;
    descent: f32 = 0.0;
    leading: f32 = 0.0;
    line_height: f32 = 0.0;
    x_height: f32 = 0.0;
    cap_height: f32 = 0.0;
    underline_offset: f32 = 0.0;
    underline_size: f32 = 0.0;
    strikethrough_offset: f32 = 0.0;
    strikethrough_size: f32 = 0.0;

    /// Synthetic fallback font metrics for a given `font_size` when no font file is loaded.
    pub static fn fallback(font_size: f32): FontMetrics {
        const ascent = font_size * 0.8;
        const descent = font_size * 0.2;
        const leading = font_size * 0.2;
        return FontMetrics{
            units_per_em: 1000,
            ascent: ascent,
            descent: descent,
            leading: leading,
            line_height: ascent + descent + leading,
            x_height: font_size * 0.5,
            cap_height: font_size * 0.7,
            underline_offset: -font_size * 0.1,
            underline_size: font_size * 0.06,
            strikethrough_offset: font_size * 0.3,
            strikethrough_size: font_size * 0.06,
        };
    }

    /// Scales font-unit metrics (stored at `units_per_em`) to a target pixel `font_size`.
    pub fn scaleForSize(font_size: f32): FontMetrics {
        if (_.units_per_em == 0) {
            return FontMetrics.fallback(font_size);
        }
        const scale = font_size / (_.units_per_em as f32);
        const asc = _.ascent * scale;
        const desc = _.descent * scale;
        const lead = _.leading * scale;
        return FontMetrics{
            units_per_em: _.units_per_em,
            ascent: asc,
            descent: desc,
            leading: lead,
            line_height: asc + desc + lead,
            x_height: _.x_height * scale,
            cap_height: _.cap_height * scale,
            underline_offset: _.underline_offset * scale,
            underline_size: _.underline_size * scale,
            strikethrough_offset: _.strikethrough_offset * scale,
            strikethrough_size: _.strikethrough_size * scale,
        };
    }

    /// Returns the total line height (`ascent + descent + leading`).
    pub fn totalLineHeight(): f32 {
        return _.ascent + _.descent + _.leading;
    }

    /// Returns the baseline-to-baseline distance scaled by an explicit multiplier.
    pub fn scaledLineHeight(multiplier: f32): f32 {
        return _.totalLineHeight() * multiplier;
    }

    /// Returns `true` if `units_per_em` is valid (non-zero).
    pub fn isValid(): bool {
        return _.units_per_em > 0;
    }
}

/// Registered font face metadata and owned SFNT binary buffer inside a `FontContext`.
@[Clone, Debug]
pub struct FontFaceRecord {
    id: u32 = 0;
    family_name: []u8 = [];
    generic_kind: GenericFamily? = null;
    weight: FontWeight = FontWeight.NORMAL;
    style: FontStyle = .Normal;
    ttf_bytes: []u8 = [];
    metrics: FontMetrics = FontMetrics{};
    glyph_count: u16 = 0;

    /// Returns `true` if this face contains a non-zero glyph mapping for `codepoint`.
    pub fn supportsCodepoint(codepoint: u32): bool {
        if (codepoint == 0) return true;
        const gid = lookupCmapGlyph(_.ttf_bytes, codepoint);
        return gid != null && gid.? != 0;
    }

    /// Returns the family name slice of this registered face.
    pub fn familyName(): []const u8 {
        return _.family_name;
    }
}

/// Mapping entry associating a CSS generic family with a concrete registered family name.
@[Clone, Debug]
pub struct GenericAliasEntry {
    generic: GenericFamily;
    family_name: []u8;
}

/// Result of measuring a single Unicode codepoint against a font face.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct GlyphMeasure {
    glyph_id: u16 = 0;
    advance: f32 = 0.0;
    is_fallback: bool = true;

    /// Creates a new `GlyphMeasure` with explicit glyph ID, advance width, and fallback flag.
    pub static fn new(glyph_id: u16, advance: f32, is_fallback: bool): GlyphMeasure {
        return GlyphMeasure{
            glyph_id: glyph_id,
            advance: advance,
            is_fallback: is_fallback,
        };
    }

    /// Returns `true` if the glyph was resolved from a real font face rather than fallback metrics.
    pub fn isResolved(): bool {
        return !_.is_fallback && _.glyph_id != 0;
    }
}

fn readU16BE(data: []const u8, off: usize): u16 {
    return ((data[off] as u16) << 8) | (data[off + 1] as u16);
}

fn readI16BE(data: []const u8, off: usize): i16 {
    return @bitCast(readU16BE(data, off));
}

fn readU32BE(data: []const u8, off: usize): u32 {
    return ((data[off] as u32) << 24)
        | ((data[off + 1] as u32) << 16)
        | ((data[off + 2] as u32) << 8)
        | (data[off + 3] as u32);
}

fn asciiToLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiToLower(a[i]) != asciiToLower(b[i])) return false;
    }
    return true;
}

fn containsIgnoreCaseAscii(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (eqIgnoreCaseAscii(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

/// Looks up a glyph pair in a TrueType `kern` Format 0 subtable.
pub fn lookupTtfKern(ttf_data: []const u8, left_gid: u16, right_gid: u16): i16 {
    const rec = findSfntTable(ttf_data, "kern") ?? return 0;
    const tbl = rec.slice(ttf_data) ?? return 0;
    if (tbl.len < 4) return 0;
    const n_tables = readU16BE(tbl, 2) as usize;
    let off: usize = 4;
    let ti: usize = 0;
    while (ti < n_tables) : (ti += 1) {
        if (off + 6 > tbl.len) break;
        const length = readU16BE(tbl, off + 2) as usize;
        const coverage = readU16BE(tbl, off + 4);
        const format = coverage >> 8;
        if (length < 6 || off + length > tbl.len) break;
        if (format == 0 && length >= 14) {
            const n_pairs = readU16BE(tbl, off + 6) as usize;
            const pairs_off = off + 14;
            if (pairs_off + n_pairs * 6 <= off + length) {
                const target: u32 = ((left_gid as u32) << 16) | (right_gid as u32);
                let lo: usize = 0;
                let hi: usize = n_pairs;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const p_off = pairs_off + mid * 6;
                    const key = readU32BE(tbl, p_off);
                    if (key == target) {
                        return readI16BE(tbl, p_off + 4);
                    } else if (key < target) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
            }
        }
        off += length;
    }
    return 0;
}

/// Extracts unscaled FontMetrics from a TrueType/OpenType binary buffer.
pub fn extractTtfMetrics(ttf_bytes: []const u8): FontMetrics? {
    const head = parseTtfHead(ttf_bytes) ?? return null;
    if (head.units_per_em == 0) return null;
    const upem = head.units_per_em;
    const upem_f = upem as f32;

    let ascent: f32 = upem_f * 0.8;
    let descent: f32 = upem_f * 0.2;
    let leading: f32 = upem_f * 0.2;

    if (hhea := parseTtfHhea(ttf_bytes)) {
        ascent = if (hhea.ascender > 0) (hhea.ascender as f32) else ascent;
        descent = if (hhea.descender < 0) (-(hhea.descender as f32)) else (hhea.descender as f32);
        leading = if (hhea.line_gap >= 0) (hhea.line_gap as f32) else 0.0;
    }
    if (os2 := parseTtfOs2(ttf_bytes)) {
        if (os2.typo_ascender > 0) {
            ascent = os2.typo_ascender as f32;
        }
        if (os2.typo_descender < 0) {
            descent = -(os2.typo_descender as f32);
        }
        if (os2.typo_line_gap >= 0) {
            leading = os2.typo_line_gap as f32;
        }
    }

    return FontMetrics{
        units_per_em: upem,
        ascent: ascent,
        descent: descent,
        leading: leading,
        line_height: ascent + descent + leading,
        x_height: upem_f * 0.5,
        cap_height: upem_f * 0.7,
        underline_offset: -upem_f * 0.1,
        underline_size: upem_f * 0.06,
        strikethrough_offset: upem_f * 0.3,
        strikethrough_size: upem_f * 0.06,
    };
}

/// Deterministic fallback glyph advance when no font face covers a codepoint.
pub fn fallbackAdvanceForCodepoint(cp: u32, font_size: f32, is_mono: bool): f32 {
    if (cp == 0x0A || cp == 0x0D) return 0.0;
    if (cp == 0x09) return font_size * 2.0;
    if (is_mono) {
        if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3000 && cp <= 0x30FF) || (cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0xFF00 && cp <= 0xFFEF)) {
            return font_size * 1.0;
        }
        return font_size * 0.6;
    }
    if (cp == 0x20 || cp == 0xA0) return font_size * 0.28;
    if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0x3000 && cp <= 0x30FF) || (cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0xFF00 && cp <= 0xFFEF)) {
        return font_size * 1.0;
    }
    if ((cp >= 0x1F300 && cp <= 0x1FAFF) || (cp >= 0x2600 && cp <= 0x27BF)) {
        return font_size * 1.15;
    }
    if (cp == 'i' || cp == 'l' || cp == '1' || cp == '|' || cp == '.' || cp == ',' || cp == ':' || cp == ';' || cp == '\'' || cp == '!') {
        return font_size * 0.32;
    }
    if (cp == 'f' || cp == 'j' || cp == 'r' || cp == 't' || cp == '(' || cp == ')' || cp == '[' || cp == ']') {
        return font_size * 0.4;
    }
    if (cp == 'M' || cp == 'W' || cp == '@' || cp == '%' || cp == '&' || cp == 'm' || cp == 'w') {
        return font_size * 0.78;
    }
    if (cp >= 'A' && cp <= 'Z') {
        return font_size * 0.64;
    }
    return font_size * 0.56;
}

fn inferGenericFromName(name: []const u8): GenericFamily? {
    if (containsIgnoreCaseAscii(name, "mono") || containsIgnoreCaseAscii(name, "code") || containsIgnoreCaseAscii(name, "courier") || containsIgnoreCaseAscii(name, "console")) {
        return .Monospace;
    }
    if (containsIgnoreCaseAscii(name, "emoji")) {
        return .Emoji;
    }
    if (containsIgnoreCaseAscii(name, "sans") || containsIgnoreCaseAscii(name, "arial") || containsIgnoreCaseAscii(name, "helvetica") || containsIgnoreCaseAscii(name, "inter") || containsIgnoreCaseAscii(name, "roboto")) {
        return .SansSerif;
    }
    if (containsIgnoreCaseAscii(name, "serif") || containsIgnoreCaseAscii(name, "times") || containsIgnoreCaseAscii(name, "georgia")) {
        return .Serif;
    }
    return null;
}

fn inferStyleFromName(name: []const u8): FontStyle {
    if (containsIgnoreCaseAscii(name, "italic")) return .Italic;
    if (containsIgnoreCaseAscii(name, "oblique")) return FontStyle{ Oblique: 14.0 };
    return .Normal;
}

fn inferWeightFromName(name: []const u8): FontWeight {
    if (containsIgnoreCaseAscii(name, "black") || containsIgnoreCaseAscii(name, "heavy")) return FontWeight.BLACK;
    if (containsIgnoreCaseAscii(name, "extrabold") || containsIgnoreCaseAscii(name, "ultrabold")) return FontWeight.EXTRA_BOLD;
    if (containsIgnoreCaseAscii(name, "semibold") || containsIgnoreCaseAscii(name, "demibold")) return FontWeight.SEMI_BOLD;
    if (containsIgnoreCaseAscii(name, "bold")) return FontWeight.BOLD;
    if (containsIgnoreCaseAscii(name, "medium")) return FontWeight.MEDIUM;
    if (containsIgnoreCaseAscii(name, "light")) return FontWeight.LIGHT;
    if (containsIgnoreCaseAscii(name, "thin")) return FontWeight.THIN;
    return FontWeight.NORMAL;
}

fn hasFontExtension(name: []const u8): bool {
    if (name.len < 4) return false;
    const ext = name[name.len - 4 .. name.len];
    return eqIgnoreCaseAscii(ext, ".ttf") || eqIgnoreCaseAscii(ext, ".otf");
}

fn readFileBytesC(alloc: std.mem.Allocator, path_z: [*:0]const u8, max_bytes: usize): ([]u8)? {
    const path = std.mem.span(path_z);
    const data = readFileSync(path);
    if (data.len == 0 || data.len > max_bytes) return null;
    return unsafe { alloc.dupe(u8, data) } catch return null;
}

fn extractAsciiFamilyName(ttf_bytes: []const u8, out_buf: *[128]u8): string? {
    const rec = findTtfNameRecord(ttf_bytes, 1) ?? return null;
    const raw = rec.raw;
    if (raw.len == 0) return null;
    let out_len: usize = 0;
    if (rec.platform_id == 3 || rec.platform_id == 0) {
        // UTF-16BE: pick ASCII low bytes
        let i: usize = 0;
        while (i + 1 < raw.len && out_len < 128) : (i += 2) {
            const hi = raw[i];
            const lo = raw[i + 1];
            if (hi == 0 && lo >= 0x20 && lo < 0x7F) {
                out_buf[out_len] = lo;
                out_len += 1;
            }
        }
    } else {
        let i: usize = 0;
        while (i < raw.len && out_len < 128) : (i += 1) {
            if (raw[i] >= 0x20 && raw[i] < 0x7F) {
                out_buf[out_len] = raw[i];
                out_len += 1;
            }
        }
    }
    if (out_len == 0) return null;
    return out_buf[0..out_len];
}

/// High-level font context holding registered font faces and CSS generic family aliases.
///
/// Supports registering TTF/OTF buffers, discovering system fonts, resolving `FontStack`
/// queries with cmap fallback, and measuring glyph advances and kerning.
pub struct FontContext {
    alloc: std.mem.Allocator;
    faces: ManagedVec<FontFaceRecord> = ManagedVec<FontFaceRecord>.init(std.heap.page_allocator);
    generic_aliases: ManagedVec<GenericAliasEntry> = ManagedVec<GenericAliasEntry>.init(std.heap.page_allocator);

    /// Creates an empty `FontContext` backed by the given allocator.
    pub static fn init(alloc: std.mem.Allocator): FontContext {
        return FontContext{
            alloc: alloc,
            faces: ManagedVec<FontFaceRecord>.init(alloc),
            generic_aliases: ManagedVec<GenericAliasEntry>.init(alloc),
        };
    }

    /// Releases all registered font buffers, family names, and generic aliases.
    pub fn deinit(*_) {
        for (face of _.faces.items) {
            if (face.family_name.len > 0) unsafe { _.alloc.free(face.family_name); }
            if (face.ttf_bytes.len > 0) unsafe { _.alloc.free(face.ttf_bytes); }
        }
        _.faces.deinit();

        for (entry of _.generic_aliases.items) {
            if (entry.family_name.len > 0) unsafe { _.alloc.free(entry.family_name); }
        }
        _.generic_aliases.deinit();
    }

    /// Clears all registered faces and generic aliases while retaining allocator ownership.
    pub fn clear(*_) {
        for (face of _.faces.items) {
            if (face.family_name.len > 0) unsafe { _.alloc.free(face.family_name); }
            if (face.ttf_bytes.len > 0) unsafe { _.alloc.free(face.ttf_bytes); }
        }
        _.faces.clearRetainingCapacity();

        for (entry of _.generic_aliases.items) {
            if (entry.family_name.len > 0) unsafe { _.alloc.free(entry.family_name); }
        }
        _.generic_aliases.clearRetainingCapacity();
    }

    /// Returns the total number of registered font faces.
    pub fn faceCount(): usize {
        return _.faces.items.len;
    }

    /// Returns `true` if at least one face is registered with the given case-insensitive family name.
    pub fn hasFamily(name: []const u8): bool {
        for (face of _.faces.items) {
            if (eqIgnoreCaseAscii(face.family_name, name)) return true;
        }
        return false;
    }

    /// Returns the `FontFaceRecord` for the given `font_id`, or `null` if out of bounds.
    pub fn getFace(font_id: u32): FontFaceRecord? {
        const idx = font_id as usize;
        if (idx >= _.faces.items.len) return null;
        return _.faces.items[idx];
    }

    /// Returns `true` if the face identified by `font_id` maps `codepoint` to a non-zero glyph.
    pub fn supportsCodepoint(font_id: u32, codepoint: u32): bool {
        if (face := _.getFace(font_id)) {
            return face.supportsCodepoint(codepoint);
        }
        return false;
    }

    /// Registers a TrueType/OpenType font binary buffer, inferring its generic family from `family`.
    /// Returns the newly assigned face ID.
    pub fn registerFontBytes(
        *_,
        family: string,
        weight: FontWeight,
        style: FontStyle,
        ttf_bytes: []const u8
    ): u32! {
        return _.registerFontBytesWithGeneric(family, inferGenericFromName(family), weight, style, ttf_bytes);
    }

    /// Registers a TrueType/OpenType font binary buffer with an explicit optional `GenericFamily`.
    /// Returns the newly assigned face ID.
    pub fn registerFontBytesWithGeneric(
        *_,
        family: string,
        generic_kind: GenericFamily?,
        weight: FontWeight,
        style: FontStyle,
        ttf_bytes: []const u8
    ): u32! {
        const metrics = extractTtfMetrics(ttf_bytes) ?? return FontError.InvalidFontData;
        const glyph_count = parseTtfNumGlyphs(ttf_bytes) ?? 0;

        const fam_copy = unsafe { _.alloc.dupe(u8, family) } catch return FontError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(fam_copy); } }

        const bytes_copy = unsafe { _.alloc.dupe(u8, ttf_bytes) } catch return FontError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(bytes_copy); } }

        const id = _.faces.items.len as u32;
        _.faces.push(FontFaceRecord{
            id: id,
            family_name: fam_copy,
            generic_kind: generic_kind,
            weight: weight,
            style: style,
            ttf_bytes: bytes_copy,
            metrics: metrics,
            glyph_count: glyph_count,
        }) catch return FontError.OutOfMemory;
        return id;
    }

    /// Associates a CSS `GenericFamily` (such as `SansSerif` or `Monospace`) with a concrete family name.
    pub fn registerGenericAlias(*_, generic: GenericFamily, family: string): void! {
        for (*entry of _.generic_aliases.items) {
            if (entry.generic == generic) {
                const new_name = unsafe { _.alloc.dupe(u8, family) } catch return FontError.OutOfMemory;
                if (entry.family_name.len > 0) unsafe { _.alloc.free(entry.family_name); }
                entry.family_name = new_name;
                return;
            }
        }
        const fam_copy = unsafe { _.alloc.dupe(u8, family) } catch return FontError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(fam_copy); } }
        _.generic_aliases.push(GenericAliasEntry{
            generic: generic,
            family_name: fam_copy,
        }) catch return FontError.OutOfMemory;
    }

    /// Looks up the concrete family name previously registered for a CSS `GenericFamily`.
    pub fn lookupGenericAlias(generic: GenericFamily): string? {
        for (entry of _.generic_aliases.items) {
            if (entry.generic == generic) return entry.family_name;
        }
        return null;
    }

    /// Removes any registered alias for the given `GenericFamily`. Returns `true` if removed.
    pub fn removeGenericAlias(*_, generic: GenericFamily): bool {
        let i: usize = 0;
        while (i < _.generic_aliases.items.len) : (i += 1) {
            if (_.generic_aliases.items[i].generic == generic) {
                if (removed := _.generic_aliases.orderedRemove(i)) {
                    if (removed.family_name.len > 0) unsafe { _.alloc.free(removed.family_name); }
                }
                return true;
            }
        }
        return false;
    }

    fn scanFontDir(*_, dir_path: []const u8, depth: usize, max_fonts: usize, loaded: *usize) {
        if (depth > 3 || loaded.* >= max_fonts) return;
        if (dir_path.len >= 4000) return;

        let dir_buf: [4096]u8 = undefined;
        @memcpy(dir_buf[0..dir_path.len], dir_path);
        dir_buf[dir_path.len] = 0;

        const c_dir: [*:0]const u8 = unsafe { @ptrCast(&dir_buf) };
        const dir = std.c.opendir(c_dir);
        if (dir == null) return;
        defer * = std.c.closedir(dir.?);

        while (entry := std.c.readdir(dir.?)) {
            if (loaded.* >= max_fonts) break;
            let name_len: usize = 0;
            while (name_len < 256 && entry.name[name_len] != 0) : (name_len += 1) {}
            if (name_len == 0) continue;
            const name = entry.name[0..name_len];
            if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
            if (name[0] == '.') continue;

            if (dir_path.len + 1 + name_len >= 4095) continue;
            let child_buf: [4096]u8 = undefined;
            @memcpy(child_buf[0..dir_path.len], dir_path);
            child_buf[dir_path.len] = '/';
            @memcpy(child_buf[dir_path.len + 1 .. dir_path.len + 1 + name_len], name);
            const child_len = dir_path.len + 1 + name_len;
            child_buf[child_len] = 0;
            const child_slice = child_buf[0..child_len];

            if (hasFontExtension(name)) {
                const c_file: [*:0]const u8 = unsafe { @ptrCast(&child_buf) };
                if (raw_bytes := readFileBytesC(_.alloc, c_file, 16 * 1024 * 1024)) {
                    defer { unsafe { _.alloc.free(raw_bytes); } }
                    let fam_buf: [128]u8 = undefined;
                    const fam_name = extractAsciiFamilyName(raw_bytes, &fam_buf) ?? name[0 .. name.len - 4];
                    const weight = if (os2 := parseTtfOs2(raw_bytes)) FontWeight.new(os2.weight_class as f32) else inferWeightFromName(name);
                    const style = inferStyleFromName(name);
                    const gen = inferGenericFromName(fam_name) ?? inferGenericFromName(name);
                    const reg_id: u32? = _.registerFontBytesWithGeneric(fam_name, gen, weight, style, raw_bytes) catch null;
                    if (reg_id != null) {
                        loaded.* += 1;
                    }
                }
            } else {
                const c_sub: [*:0]const u8 = unsafe { @ptrCast(&child_buf) };
                const maybe_sub = std.c.opendir(c_sub);
                if (maybe_sub != null) {
                    * = std.c.closedir(maybe_sub.?);
                    _.scanFontDir(child_slice, depth + 1, max_fonts, loaded);
                }
            }
        }
    }

    /// Scans common OS font directories fault-tolerantly and registers discovered TTF/OTF faces.
    /// Returns the number of newly registered faces.
    pub fn registerSystemFonts(*_): usize {
        const dirs: [4][]const u8 = [
            "/usr/share/fonts",
            "/usr/local/share/fonts",
            "/System/Library/Fonts",
            "/Library/Fonts",
        ];
        let loaded: usize = 0;
        for (d of dirs) {
            _.scanFontDir(d, 0, 32, &loaded);
        }
        return loaded;
    }

    fn faceScore(face: *const FontFaceRecord, target_weight: FontWeight, target_style: FontStyle, codepoint: u32): f32 {
        let score: f32 = 0.0;
        const wdiff = face.weight.value - target_weight.value;
        score += if (wdiff >= 0.0) wdiff else -wdiff;

        if (!face.style.eql(target_style)) {
            if (face.style.isSlanted() != target_style.isSlanted()) {
                score += 500.0;
            } else {
                score += 50.0;
            }
        }

        if (codepoint != 0) {
            const gid = lookupCmapGlyph(face.ttf_bytes, codepoint);
            if (gid == null || gid.? == 0) {
                score += 10000.0;
            }
        }
        return score;
    }

    fn matchByName(name: []const u8, weight: FontWeight, style: FontStyle, codepoint: u32): u32? {
        let best_id: u32? = null;
        let best_score: f32 = 1e12;
        let i: usize = 0;
        while (i < _.faces.items.len) : (i += 1) {
            const face = &_.faces.items[i];
            if (eqIgnoreCaseAscii(face.family_name, name)) {
                const sc = faceScore(face, weight, style, codepoint);
                if (sc < best_score) {
                    best_score = sc;
                    best_id = face.id;
                }
            }
        }
        return best_id;
    }

    fn matchByGeneric(generic: GenericFamily, weight: FontWeight, style: FontStyle, codepoint: u32): u32? {
        if (alias := _.lookupGenericAlias(generic)) {
            if (id := _.matchByName(alias, weight, style, codepoint)) {
                const f = &_.faces.items[id as usize];
                const gid = lookupCmapGlyph(f.ttf_bytes, codepoint);
                if (codepoint == 0 || (gid != null && gid.? != 0)) {
                    return id;
                }
            }
        }
        let best_id: u32? = null;
        let best_score: f32 = 1e12;
        let i: usize = 0;
        while (i < _.faces.items.len) : (i += 1) {
            const face = &_.faces.items[i];
            if (g := face.generic_kind) {
                if (g == generic) {
                    const sc = faceScore(face, weight, style, codepoint);
                    if (sc < best_score) {
                        best_score = sc;
                        best_id = face.id;
                    }
                }
            }
        }
        return best_id;
    }

    /// Resolves the best font face ID using FontStack priority, weight/style distance, and cmap coverage fallback.
    pub fn resolveFont(stack: FontStack, weight: FontWeight, style: FontStyle, codepoint: u32): u32? {
        if (_.faces.items.len == 0) return null;

        let first_partial: u32? = null;
        const fams = stack.slice();
        for (fam of fams) {
            const candidate: u32? = switch (fam) {
                .Named => |name| _.matchByName(name, weight, style, codepoint),
                .Generic => |g| _.matchByGeneric(g, weight, style, codepoint),
            };
            if (cid := candidate) {
                if (first_partial == null) first_partial = cid;
                const f = &_.faces.items[cid as usize];
                if (codepoint == 0) return cid;
                const gid = lookupCmapGlyph(f.ttf_bytes, codepoint);
                if (gid != null && gid.? != 0) {
                    return cid;
                }
            }
        }

        // Global cmap fallback across all registered faces
        if (codepoint != 0) {
            let best_fb: u32? = null;
            let best_score: f32 = 1e12;
            let i: usize = 0;
            while (i < _.faces.items.len) : (i += 1) {
                const face = &_.faces.items[i];
                const gid = lookupCmapGlyph(face.ttf_bytes, codepoint);
                if (gid != null && gid.? != 0) {
                    const sc = faceScore(face, weight, style, codepoint);
                    if (sc < best_score) {
                        best_score = sc;
                        best_fb = face.id;
                    }
                }
            }
            if (best_fb != null) return best_fb;
        }

        return first_partial;
    }

    /// Returns scaled pixel `FontMetrics` for `font_id` at `font_size`, or fallback metrics if unavailable.
    pub fn scaledMetrics(font_id: u32?, font_size: f32): FontMetrics {
        if (fid := font_id) {
            if (face := _.getFace(fid)) {
                return face.metrics.scaleForSize(font_size);
            }
        }
        return FontMetrics.fallback(font_size);
    }

    /// Measures a single Unicode `codepoint` using `font_id` at `font_size`, falling back to deterministic metrics.
    pub fn measureGlyph(font_id: u32?, font_size: f32, codepoint: u32, is_mono: bool): GlyphMeasure {
        if (fid := font_id) {
            if (face := _.getFace(fid)) {
                if (gid := lookupCmapGlyph(face.ttf_bytes, codepoint)) {
                    if (gid != 0) {
                        if (hmtx := parseTtfHmtx(face.ttf_bytes, gid)) {
                            const upem: f32 = if (face.metrics.units_per_em > 0) @floatFromInt(face.metrics.units_per_em) else 1000.0;
                            const adv_u: f32 = @floatFromInt(hmtx.advance_width);
                            const adv = adv_u * font_size / upem;
                            return GlyphMeasure{
                                glyph_id: gid,
                                advance: adv,
                                is_fallback: false,
                            };
                        }
                    }
                }
            }
        }
        return GlyphMeasure{
            glyph_id: (codepoint & 0xFFFF) as u16,
            advance: fallbackAdvanceForCodepoint(codepoint, font_size, is_mono),
            is_fallback: true,
        };
    }

    /// Measures the horizontal kerning adjustment (in pixels) between `left_gid` and `right_gid`.
    pub fn measureKerning(font_id: u32?, font_size: f32, left_gid: u16, right_gid: u16): f32 {
        if (left_gid == 0 || right_gid == 0) return 0.0;
        if (fid := font_id) {
            if (face := _.getFace(fid)) {
                const k = lookupTtfKern(face.ttf_bytes, left_gid, right_gid);
                if (k != 0 && face.metrics.units_per_em > 0) {
                    return (k as f32) * font_size / (face.metrics.units_per_em as f32);
                }
            }
        }
        return 0.0;
    }

    /// Measures the total horizontal advance width of an ASCII/UTF-8 text slice with kerning.
    pub fn measureTextAdvance(font_id: u32?, font_size: f32, text: []const u8, is_mono: bool): f32 {
        let total: f32 = 0.0;
        let prev_gid: u16 = 0;
        let i: usize = 0;
        while (i < text.len) {
            const b0 = text[i];
            let cp: u32 = b0 as u32;
            let step: usize = 1;
            if (b0 >= 0xC0 && b0 < 0xE0 && i + 1 < text.len) {
                cp = (((b0 & 0x1F) as u32) << 6) | ((text[i + 1] & 0x3F) as u32);
                step = 2;
            } else if (b0 >= 0xE0 && b0 < 0xF0 && i + 2 < text.len) {
                cp = (((b0 & 0x0F) as u32) << 12) | (((text[i + 1] & 0x3F) as u32) << 6) | ((text[i + 2] & 0x3F) as u32);
                step = 3;
            } else if (b0 >= 0xF0 && i + 3 < text.len) {
                cp = (((b0 & 0x07) as u32) << 18) | (((text[i + 1] & 0x3F) as u32) << 12) | (((text[i + 2] & 0x3F) as u32) << 6) | ((text[i + 3] & 0x3F) as u32);
                step = 4;
            }
            const m = _.measureGlyph(font_id, font_size, cp, is_mono);
            if (prev_gid != 0 && !m.is_fallback) {
                total += _.measureKerning(font_id, font_size, prev_gid, m.glyph_id);
            }
            total += m.advance;
            prev_gid = if (m.is_fallback) 0 else m.glyph_id;
            i += step;
        }
        return total;
    }
}

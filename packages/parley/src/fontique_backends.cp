import { ManagedVec } from "cap:col";
// Copyright 2024 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/fontique/src/backend/mod.rs, /data/dev/capsurf/vendor/parley/fontique/src/backend/fontconfig.rs, /data/dev/capsurf/vendor/parley/fontique/src/backend/coretext.rs, /data/dev/capsurf/vendor/parley/fontique/src/backend/dwrite.rs, /data/dev/capsurf/vendor/parley/fontique/src/backend/android.rs, /data/dev/capsurf/vendor/parley/fontique/src/impl_fontconfig.rs
// 1:1 pure CP port of fontique platform system font backends and Fontconfig numeric conversions.
// Uses builtin.os.tag + @cfg(os(...)) + standard C directory/file APIs for zero-dependency
// cross-platform compilation without linking external OS C libraries.

import { readFileSync } from "cap:fs";
import {
    GenericFamily,
    FontStyle,
    FontWeight,
    FontWidth,
} from "./style.cp";

import {
    ScriptTag,
} from "./fontique_matching.cp";

import {
    FontiqueCollection,
    FontiqueFallbackKey,
    FontiqueFamilyId,
    FontiqueFamilyInfo,
    FontiqueFamilyNameMap,
    FontiqueGenericFamilyMap,
    FontiqueScannedCollection,
    FontiqueScanner,
} from "./fontique_collection.cp";

/// Compile-time feature flag enabling platform system font discovery backends.
const FEATURE_SYSTEM: bool = true;

// ============================================================================
// Internal Platform, String & XML Parsing Helpers
// ============================================================================

fn bkAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn bkEqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (bkAsciiLower(a[i]) != bkAsciiLower(b[i])) return false;
    }
    return true;
}

fn bkStartsWith(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn bkTrimWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn bkReadTextFile(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): ([]u8)? {
    if (path.len == 0 || path.len >= 4095) return null;
    const data = readFileSync(path);
    if (data.len == 0 || data.len > max_bytes) return null;
    return unsafe { alloc.dupe(u8, data) } catch return null;
}

fn bkGetEnvCopy(alloc: std.mem.Allocator, name_z: [*:0]const u8): ([]u8)? {
    const raw = std.c.getenv(name_z) ?? return null;
    const slice = std.mem.span(raw);
    if (slice.len == 0) return null;
    return unsafe { alloc.dupe(u8, slice) } catch return null;
}

fn bkJoinPath(alloc: std.mem.Allocator, base: []const u8, sub: []const u8, sep: u8): ([]u8)! {
    const needs_sep = base.len > 0 && base[base.len - 1] != '/' && base[base.len - 1] != '\\';
    const sep_len: usize = if (needs_sep) 1 else 0;
    const total = base.len + sep_len + sub.len;
    let out = unsafe { alloc.alloc(u8, total) }?;
    @memcpy(out[0..base.len], base);
    let pos = base.len;
    if (needs_sep) {
        out[pos] = sep;
        pos += 1;
    }
    @memcpy(out[pos .. pos + sub.len], sub);
    return out;
}

/// Finds the first occurrence of `needle` in `haystack` starting at `start_pos`.
fn bkIndexOfFrom(haystack: []const u8, needle: []const u8, start_pos: usize): usize? {
    if (needle.len == 0) return start_pos;
    if (start_pos + needle.len > haystack.len) return null;
    let i = start_pos;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

/// Extracts an XML attribute value `attr="value"` from an opening tag slice `<tag ...>`.
fn bkExtractXmlAttr(tag_slice: []const u8, attr_name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i + attr_name.len + 2 < tag_slice.len) : (i += 1) {
        if (!std.mem.eql(u8, tag_slice[i .. i + attr_name.len], attr_name)) continue;
        // Ensure boundary before attribute name.
        if (i > 0) {
            const prev = tag_slice[i - 1];
            if (prev != ' ' && prev != '\t' && prev != '\n' && prev != '\r') continue;
        }
        let pos = i + attr_name.len;
        while (pos < tag_slice.len && (tag_slice[pos] == ' ' || tag_slice[pos] == '\t')) : (pos += 1) {}
        if (pos >= tag_slice.len || tag_slice[pos] != '=') continue;
        pos += 1;
        while (pos < tag_slice.len && (tag_slice[pos] == ' ' || tag_slice[pos] == '\t')) : (pos += 1) {}
        if (pos >= tag_slice.len) return null;
        const quote = tag_slice[pos];
        if (quote != '"' && quote != '\'') continue;
        pos += 1;
        const val_start = pos;
        while (pos < tag_slice.len && tag_slice[pos] != quote) : (pos += 1) {}
        if (pos <= tag_slice.len) {
            return tag_slice[val_start..pos];
        }
    }
    return null;
}

/// Maps a CSS generic family name (`serif`, `sans-serif`, etc.) to `GenericFamily`.
pub fn parseGenericFamilyName(name: []const u8): GenericFamily? {
    if (bkEqIgnoreCase(name, "serif")) return .Serif;
    if (bkEqIgnoreCase(name, "sans-serif") || bkEqIgnoreCase(name, "sans")) return .SansSerif;
    if (bkEqIgnoreCase(name, "monospace") || bkEqIgnoreCase(name, "mono")) return .Monospace;
    if (bkEqIgnoreCase(name, "cursive")) return .Cursive;
    if (bkEqIgnoreCase(name, "fantasy")) return .Fantasy;
    if (bkEqIgnoreCase(name, "system-ui")) return .SystemUi;
    if (bkEqIgnoreCase(name, "emoji")) return .Emoji;
    return null;
}

/// Helper to bind an ordered candidate list of family names to a `GenericFamily`.
fn bkRegisterGenericCandidates(
    alloc: std.mem.Allocator,
    name_map: *const FontiqueFamilyNameMap,
    generic_map: *FontiqueGenericFamilyMap,
    generic: GenericFamily,
    candidates: []const []const u8
): void! {
    let ids = ManagedVec<FontiqueFamilyId>.init(alloc);
    for (cand of candidates) {
        if (fn_obj := name_map.get(cand)) {
            ids.push(fn_obj.id())?;
        }
    }
    if (ids.items.len > 0) {
        generic_map.append(alloc, generic, ids.items)?;
    }
}

/// Helper to pick the first installed family ID from an ordered candidate list.
fn bkPickFirstInstalled(
    name_map: *const FontiqueFamilyNameMap,
    candidates: []const []const u8
): FontiqueFamilyId? {
    for (cand of candidates) {
        if (fn_obj := name_map.get(cand)) {
            return fn_obj.id();
        }
    }
    return null;
}

// ============================================================================
// 1. Platform Backend Selection & Fontconfig Conversions (backend/mod.rs, impl_fontconfig.rs)
// ============================================================================

/// Identifies which OS font discovery backend is active.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontiqueBackendKind: u8 {
    /// Linux / BSD Fontconfig configuration and directory backend.
    Fontconfig = 0,
    /// macOS / iOS Apple CoreText font directories and generic/fallback tables.
    CoreText = 1,
    /// Windows DirectWrite font directories and generic/fallback tables.
    DirectWrite = 2,
    /// Android `/system/etc/fonts.xml` and `/system/fonts` backend.
    Android = 3,
    /// No-op dummy backend for unsupported targets (e.g. wasm32, freestanding).
    Dummy = 4,

    /// Returns a human-readable lowercase identifier for this backend kind.
    pub fn name(): []const u8 {
        return switch (_) {
            .Fontconfig => "fontconfig",
            .CoreText => "coretext",
            .DirectWrite => "dwrite",
            .Android => "android",
            .Dummy => "dummy",
        };
    }

    /// Returns `true` if this backend matches the current host compilation target.
    pub fn isNativeOnHost(): bool {
        return _ == detectCurrentBackend();
    }
}

/// Returns the compile-time selected native backend kind on Linux hosts.
@cfg(os("linux"))
pub fn platformNativeBackendKind(): FontiqueBackendKind {
    const abi = @import("builtin").abi;
    if (abi == .android || abi == .androideabi) return .Android;
    return .Fontconfig;
}

/// Returns the compile-time selected native backend kind on macOS hosts.
@cfg(os("macos"))
pub fn platformNativeBackendKind(): FontiqueBackendKind {
    return .CoreText;
}

/// Returns the compile-time selected native backend kind on Windows hosts.
@cfg(os("windows"))
pub fn platformNativeBackendKind(): FontiqueBackendKind {
    return .DirectWrite;
}

/// Returns the primary system font directory path on Linux hosts.
@cfg(os("linux"))
pub fn platformPrimaryFontDir(): []const u8 {
    return "/usr/share/fonts";
}

/// Returns the primary system font directory path on macOS hosts.
@cfg(os("macos"))
pub fn platformPrimaryFontDir(): []const u8 {
    return "/System/Library/Fonts";
}

/// Returns the primary system font directory path on Windows hosts.
@cfg(os("windows"))
pub fn platformPrimaryFontDir(): []const u8 {
    return "C:\\Windows\\Fonts";
}

/// Detects the appropriate `FontiqueBackendKind` for the current compilation target
/// using `@import("builtin").os.tag`.
pub fn detectCurrentBackend(): FontiqueBackendKind {
    const tag = @import("builtin").os.tag;
    if (tag == .windows) return .DirectWrite;
    if (tag == .macos || tag == .ios || tag == .tvos || tag == .watchos) return .CoreText;
    if (tag == .linux) {
        const abi = @import("builtin").abi;
        if (abi == .android || abi == .androideabi) return .Android;
        return .Fontconfig;
    }
    if (tag == .freebsd || tag == .netbsd || tag == .openbsd || tag == .dragonfly) {
        return .Fontconfig;
    }
    return .Dummy;
}

/// Pair mapping an OpenType weight value to its corresponding Fontconfig numeric weight.
///
/// Based on the `fonts.conf` specification (1:1 port of `fontique/src/impl_fontconfig.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FontconfigWeightPair {
    ot_weight: i32 = 400,
    fc_weight: i32 = 80,
}

/// Sorted selection of OpenType weights and their corresponding Fontconfig numeric values.
pub const FONTCONFIG_WEIGHT_MAP: [13]FontconfigWeightPair = [
    FontconfigWeightPair{ ot_weight: 0, fc_weight: 0 },
    FontconfigWeightPair{ ot_weight: 100, fc_weight: 0 },
    FontconfigWeightPair{ ot_weight: 200, fc_weight: 40 },
    FontconfigWeightPair{ ot_weight: 300, fc_weight: 50 },
    FontconfigWeightPair{ ot_weight: 350, fc_weight: 55 },
    FontconfigWeightPair{ ot_weight: 380, fc_weight: 75 },
    FontconfigWeightPair{ ot_weight: 400, fc_weight: 80 },
    FontconfigWeightPair{ ot_weight: 500, fc_weight: 100 },
    FontconfigWeightPair{ ot_weight: 600, fc_weight: 180 },
    FontconfigWeightPair{ ot_weight: 700, fc_weight: 200 },
    FontconfigWeightPair{ ot_weight: 800, fc_weight: 205 },
    FontconfigWeightPair{ ot_weight: 900, fc_weight: 210 },
    FontconfigWeightPair{ ot_weight: 950, fc_weight: 215 },
];

/// Creates a `FontWeight` from a Fontconfig numeric weight using piecewise linear interpolation
/// (1:1 port of `fontique/src/impl_fontconfig.rs::FromFontconfig for FontWeight`).
pub fn fontWeightFromFontconfig(weight: i32): FontWeight {
    let i: usize = 1;
    while (i < FONTCONFIG_WEIGHT_MAP.len) : (i += 1) {
        const pair_b = FONTCONFIG_WEIGHT_MAP[i];
        if (weight == pair_b.fc_weight) {
            return FontWeight.new(pair_b.ot_weight as f32);
        }
        if (weight < pair_b.fc_weight) {
            const pair_a = FONTCONFIG_WEIGHT_MAP[i - 1];
            const denom = (pair_b.fc_weight - pair_a.fc_weight) as f32;
            if (denom <= 0.0) {
                return FontWeight.new(pair_b.ot_weight as f32);
            }
            const t = ((weight - pair_a.fc_weight) as f32) / denom;
            const ot_a = pair_a.ot_weight as f32;
            const ot_b = pair_b.ot_weight as f32;
            return FontWeight.new(ot_a + (ot_b - ot_a) * t);
        }
    }
    return FontWeight.new(950.0);
}

/// Creates a `FontWidth` from a Fontconfig numeric width value
/// (1:1 port of `fontique/src/impl_fontconfig.rs::FromFontconfig for FontWidth`).
pub fn fontWidthFromFontconfig(width: i32): FontWidth {
    if (width == 50) return FontWidth.fromRatio(0.5);
    if (width == 63) return FontWidth.fromRatio(0.625);
    if (width == 75) return FontWidth.fromRatio(0.75);
    if (width == 87) return FontWidth.fromRatio(0.875);
    if (width == 100) return FontWidth.fromRatio(1.0);
    if (width == 113) return FontWidth.fromRatio(1.125);
    if (width == 125) return FontWidth.fromRatio(1.25);
    if (width == 150) return FontWidth.fromRatio(1.5);
    if (width == 200) return FontWidth.fromRatio(2.0);
    return FontWidth.fromRatio((width as f32) / 100.0);
}

/// Creates a `FontStyle` from a Fontconfig numeric slant value
/// (1:1 port of `fontique/src/impl_fontconfig.rs::FromFontconfig for FontStyle`).
pub fn fontStyleFromFontconfig(slant: i32): FontStyle {
    if (slant == 100) return FontStyle.italic();
    if (slant == 110) return FontStyle{ Oblique: 14.0 };
    return FontStyle.normal();
}

// ============================================================================
// 2. Linux / BSD Fontconfig Backend (backend/fontconfig.rs)
// ============================================================================

/// Parsed `<alias><family>...</family><prefer><family>...</family></prefer></alias>` rule
/// from Fontconfig XML (`fonts.conf`).
pub struct FontconfigAliasRule {
    source_family: []u8 = [],
    preferred: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.source_family.len > 0) unsafe { alloc.free(_.source_family); }
        for (p of _.preferred.items) {
            if (p.len > 0) unsafe { alloc.free(p); }
        }
        _.preferred.deinit();
    }
}

/// Parsed Fontconfig configuration containing discovered `<dir>` font directories
/// and `<alias>` / `<prefer>` substitution rules.
pub struct FontconfigConfig {
    dirs: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    aliases: ManagedVec<FontconfigAliasRule> = ManagedVec<FontconfigAliasRule>.init(std.heap.page_allocator),

    /// Creates an empty Fontconfig configuration.
    pub static fn init(): FontconfigConfig {
        return FontconfigConfig{};
    }

    /// Frees all parsed directories and alias rules.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (d of _.dirs.items) {
            if (d.len > 0) unsafe { alloc.free(d); }
        }
        _.dirs.deinit();
        for (*a of _.aliases.items) {
            a.deinit(alloc);
        }
        _.aliases.deinit();
    }

    /// Parses a Fontconfig XML document (`fonts.conf`) and appends discovered
    /// `<dir>` paths and `<alias>`/`<prefer>` rules.
    pub fn parseXml(*_, alloc: std.mem.Allocator, xml: []const u8, home_dir: ([]const u8)?): void! {
        // 1. Parse <dir>...</dir> entries
        let pos: usize = 0;
        while (start_idx := bkIndexOfFrom(xml, "<dir", pos)) {
            const gt = bkIndexOfFrom(xml, ">", start_idx) ?? break;
            const end_idx = bkIndexOfFrom(xml, "</dir>", gt + 1) ?? break;
            const tag_open = xml[start_idx .. gt + 1];
            const raw_path = bkTrimWhitespace(xml[gt + 1 .. end_idx]);
            pos = end_idx + 6;
            if (raw_path.len == 0) continue;

            const prefix_attr = bkExtractXmlAttr(tag_open, "prefix");
            const is_xdg = if (pa := prefix_attr) bkEqIgnoreCase(pa, "xdg") else false;

            if (raw_path[0] == '~') {
                if (home := home_dir) {
                    const tail = if (raw_path.len > 1 && raw_path[1] == '/') raw_path[2..raw_path.len] else raw_path[1..raw_path.len];
                    const expanded = bkJoinPath(alloc, home, tail, '/')?;
                    _.appendDirUnique(alloc, expanded)?;
                }
            } else if (is_xdg) {
                if (home := home_dir) {
                    const xdg_base = bkJoinPath(alloc, home, ".local/share", '/')?;
                    defer { unsafe { alloc.free(xdg_base); } }
                    const expanded = bkJoinPath(alloc, xdg_base, raw_path, '/')?;
                    _.appendDirUnique(alloc, expanded)?;
                }
            } else {
                const dup = unsafe { alloc.dupe(u8, raw_path) }?;
                _.appendDirUnique(alloc, dup)?;
            }
        }

        // 2. Parse <alias>...</alias> blocks
        pos = 0;
        while (a_start := bkIndexOfFrom(xml, "<alias", pos)) {
            const a_gt = bkIndexOfFrom(xml, ">", a_start) ?? break;
            const a_end = bkIndexOfFrom(xml, "</alias>", a_gt + 1) ?? break;
            const block = xml[a_gt + 1 .. a_end];
            pos = a_end + 8;

            // Find primary <family>...</family> outside <prefer>/<accept>/<default>
            const fam_open = bkIndexOfFrom(block, "<family>", 0) ?? continue;
            const fam_close = bkIndexOfFrom(block, "</family>", fam_open + 8) ?? continue;
            const src_fam = bkTrimWhitespace(block[fam_open + 8 .. fam_close]);
            if (src_fam.len == 0) continue;

            let rule = FontconfigAliasRule{
                source_family: unsafe { alloc.dupe(u8, src_fam) }?,
                preferred: ManagedVec<[]u8>.init(alloc),
            };
            errdefer rule.deinit(alloc);

            // Collect <family> inside <prefer>, <accept>, and <default>
            _.parseAliasSection(alloc, block, "<prefer>", "</prefer>", &rule.preferred)?;
            _.parseAliasSection(alloc, block, "<accept>", "</accept>", &rule.preferred)?;
            _.parseAliasSection(alloc, block, "<default>", "</default>", &rule.preferred)?;

            if (rule.preferred.items.len > 0) {
                if (_.aliases.buf.len == 0) _.aliases.alloc = alloc;
                _.aliases.push(rule)?;
            } else {
                rule.deinit(alloc);
            }
        }
    }

    fn parseAliasSection(
        alloc: std.mem.Allocator,
        block: []const u8,
        open_tag: []const u8,
        close_tag: []const u8,
        out: *ManagedVec<[]u8>
    ): void! {
        if (out.buf.len == 0) out.alloc = alloc;
        const s_open = bkIndexOfFrom(block, open_tag, 0) ?? return;
        const s_close = bkIndexOfFrom(block, close_tag, s_open + open_tag.len) ?? return;
        const inner = block[s_open + open_tag.len .. s_close];
        let p: usize = 0;
        while (f_open := bkIndexOfFrom(inner, "<family>", p)) {
            const f_close = bkIndexOfFrom(inner, "</family>", f_open + 8) ?? break;
            const name = bkTrimWhitespace(inner[f_open + 8 .. f_close]);
            p = f_close + 9;
            if (name.len > 0) {
                const dup = unsafe { alloc.dupe(u8, name) }?;
                out.push(dup)?;
            }
        }
    }

    fn appendDirUnique(*_, alloc: std.mem.Allocator, owned_dir: []u8): void! {
        for (existing of _.dirs.items) {
            if (std.mem.eql(u8, existing, owned_dir)) {
                unsafe { alloc.free(owned_dir); }
                return;
            }
        }
        if (_.dirs.buf.len == 0) _.dirs.alloc = alloc;
        _.dirs.push(owned_dir)?;
    }
}

/// Pure CP Linux/BSD Fontconfig system font backend.
///
/// Parses `/etc/fonts/fonts.conf` and `~/.config/fontconfig/fonts.conf` for
/// `<dir>` and `<alias>`/`<prefer>` rules, scans standard Linux font directories,
/// and resolves generic families and script fallbacks without linking `libfontconfig`.
@cfg(FEATURE_SYSTEM)
pub struct FontiqueFontconfigBackend {
    scanned: FontiqueScannedCollection = FontiqueScannedCollection.init(),
    generic_families: FontiqueGenericFamilyMap = FontiqueGenericFamilyMap.init(),
    config: FontconfigConfig = FontconfigConfig.init(),

    /// Initializes the Fontconfig backend by parsing configuration files and
    /// scanning discovered system font directories.
    pub static fn init(alloc: std.mem.Allocator): FontiqueFontconfigBackend! {
        let bk = FontiqueFontconfigBackend{};
        errdefer bk.deinit(alloc);

        const home_dir = bkGetEnvCopy(alloc, "HOME");
        defer if (h := home_dir) unsafe { alloc.free(h); }

        // Parse system & user Fontconfig XML files when present.
        if (etc_xml := bkReadTextFile(alloc, "/etc/fonts/fonts.conf", 2 * 1024 * 1024)) {
            defer { unsafe { alloc.free(etc_xml); } }
            bk.config.parseXml(alloc, etc_xml, home_dir)?;
        }
        if (home := home_dir) {
            const user_cfg = bkJoinPath(alloc, home, ".config/fontconfig/fonts.conf", '/')?;
            defer { unsafe { alloc.free(user_cfg); } }
            if (user_xml := bkReadTextFile(alloc, user_cfg, 2 * 1024 * 1024)) {
                defer { unsafe { alloc.free(user_xml); } }
                bk.config.parseXml(alloc, user_xml, home_dir)?;
            }
            const legacy_cfg = bkJoinPath(alloc, home, ".fonts.conf", '/')?;
            defer { unsafe { alloc.free(legacy_cfg); } }
            if (legacy_xml := bkReadTextFile(alloc, legacy_cfg, 2 * 1024 * 1024)) {
                defer { unsafe { alloc.free(legacy_xml); } }
                bk.config.parseXml(alloc, legacy_xml, home_dir)?;
            }
        }

        // Ensure standard Linux font directories are always included.
        const std_dirs: [2][]const u8 = [
            "/usr/share/fonts",
            "/usr/local/share/fonts",
        ];
        for (d of std_dirs) {
            const dup = unsafe { alloc.dupe(u8, d) }?;
            bk.config.appendDirUnique(alloc, dup)?;
        }
        if (home := home_dir) {
            const local_fonts = bkJoinPath(alloc, home, ".local/share/fonts", '/')?;
            bk.config.appendDirUnique(alloc, local_fonts)?;
            const dot_fonts = bkJoinPath(alloc, home, ".fonts", '/')?;
            bk.config.appendDirUnique(alloc, dot_fonts)?;
        }

        // Build slice of paths and scan with FontiqueScanner.
        let path_slices = ManagedVec<[]const u8>.init(alloc);
        for (d of bk.config.dirs.items) {
            path_slices.push(d)?;
        }
        const scanner = FontiqueScanner.init();
        scanner.scanPaths(alloc, path_slices.items, 8, &bk.scanned)?;

        // Apply parsed <alias><prefer> rules first.
        for (rule of bk.config.aliases.items) {
            if (generic := parseGenericFamilyName(rule.source_family)) {
                let cands = ManagedVec<[]const u8>.init(alloc);
                for (pref of rule.preferred.items) {
                    cands.push(pref)?;
                }
                bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, generic, cands.items)?;
            } else if (target := bk.scanned.family_names.get(rule.source_family)) {
                for (pref of rule.preferred.items) {
                    bk.scanned.family_names.addAlias(alloc, target.id(), pref)?;
                }
            }
        }

        // Fill default Linux generic family mappings as fallback.
        const serif_cands: [5][]const u8 = ["DejaVu Serif", "Liberation Serif", "Noto Serif", "FreeSerif", "Times New Roman"];
        const sans_cands: [6][]const u8 = ["DejaVu Sans", "Liberation Sans", "Noto Sans", "Ubuntu", "FreeSans", "Arial"];
        const mono_cands: [6][]const u8 = ["DejaVu Sans Mono", "Liberation Mono", "Noto Sans Mono", "Ubuntu Mono", "FreeMono", "Courier New"];
        const cursive_cands: [3][]const u8 = ["URW Chancery L", "Z003", "Comic Sans MS"];
        const fantasy_cands: [3][]const u8 = ["Impact", "URW Gothic", "DejaVu Sans"];
        const ui_cands: [5][]const u8 = ["Ubuntu", "Cantarell", "Noto Sans", "DejaVu Sans", "Liberation Sans"];
        const emoji_cands: [3][]const u8 = ["Noto Color Emoji", "Twemoji", "Symbola"];

        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Serif, &serif_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SansSerif, &sans_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Monospace, &mono_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Cursive, &cursive_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Fantasy, &fantasy_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SystemUi, &ui_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Emoji, &emoji_cands)?;

        return bk;
    }

    /// Frees all resources owned by the Fontconfig backend.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scanned.deinit(alloc);
        _.generic_families.deinit(alloc);
        _.config.deinit(alloc);
    }

    /// Resolves a fallback font family identifier for the given script and locale.
    pub fn fallback(key: FontiqueFallbackKey): FontiqueFamilyId? {
        const s = key.script().bytes;
        if (s[0] == 'H' && s[1] == 'a' && s[2] == 'n' && s[3] == 'i') {
            const cjk_cands: [6][]const u8 = [
                "Noto Sans CJK SC", "Noto Sans CJK JP", "Noto Sans CJK TC",
                "WenQuanYi Zen Hei", "WenQuanYi Micro Hei", "Droid Sans Fallback",
            ];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &cjk_cands)) return fid;
        } else if (s[0] == 'A' && s[1] == 'r' && s[2] == 'a' && s[3] == 'b') {
            const arab_cands: [3][]const u8 = ["Noto Naskh Arabic", "Noto Sans Arabic", "DejaVu Sans"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &arab_cands)) return fid;
        } else if (s[0] == 'D' && s[1] == 'e' && s[2] == 'v' && s[3] == 'a') {
            const deva_cands: [3][]const u8 = ["Noto Sans Devanagari", "Lohit Devanagari", "FreeSans"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &deva_cands)) return fid;
        } else if (s[0] == 'H' && s[1] == 'e' && s[2] == 'b' && s[3] == 'r') {
            const hebr_cands: [3][]const u8 = ["Noto Sans Hebrew", "DejaVu Sans", "FreeSans"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &hebr_cands)) return fid;
        }
        const sans = _.generic_families.get(.SansSerif);
        if (sans.len > 0) return sans[0];
        return null;
    }
}

// ============================================================================
// 3. macOS / iOS CoreText Backend (backend/coretext.rs)
// ============================================================================

/// Pure CP Apple CoreText-compatible system font backend.
///
/// Scans `/System/Library/Fonts`, `/Library/Fonts`, and `~/Library/Fonts`
/// (capturing fonts omitted by `CTFontCollection` such as `SFNS.ttf`),
/// populates Apple generic families (San Francisco / New York / Menlo / Apple Color Emoji),
/// and provides CJK/script fallbacks (PingFang / Heiti SC/TC).
@cfg(FEATURE_SYSTEM)
pub struct FontiqueCoreTextBackend {
    scanned: FontiqueScannedCollection = FontiqueScannedCollection.init(),
    generic_families: FontiqueGenericFamilyMap = FontiqueGenericFamilyMap.init(),

    /// Initializes the CoreText backend by scanning Apple Library/Fonts directories.
    pub static fn init(alloc: std.mem.Allocator): FontiqueCoreTextBackend! {
        let bk = FontiqueCoreTextBackend{};
        errdefer bk.deinit(alloc);

        let dirs = ManagedVec<[]u8>.init(alloc);
        defer {
            for (d of dirs.items) unsafe { alloc.free(d); }
            dirs.deinit();
        }
        dirs.push(unsafe { alloc.dupe(u8, "/System/Library/Fonts") }?)?;
        dirs.push(unsafe { alloc.dupe(u8, "/System/Library/Fonts/Supplemental") }?)?;
        dirs.push(unsafe { alloc.dupe(u8, "/Library/Fonts") }?)?;
        if (home := bkGetEnvCopy(alloc, "HOME")) {
            defer { unsafe { alloc.free(home); } }
            dirs.push(bkJoinPath(alloc, home, "Library/Fonts", '/')?)?;
        }

        let slices = ManagedVec<[]const u8>.init(alloc);
        for (d of dirs.items) {
            slices.push(d)?;
        }
        const scanner = FontiqueScanner.init();
        scanner.scanPaths(alloc, slices.items, 8, &bk.scanned)?;

        // Apple default generic families (aligned with fontique backend/coretext.rs).
        const serif_cands: [4][]const u8 = ["New York", "Times", "Times New Roman", "Georgia"];
        const sans_cands: [4][]const u8 = ["Helvetica Neue", "Helvetica", "SF Pro", "Arial"];
        const mono_cands: [4][]const u8 = ["Menlo", "SF Mono", "Courier", "Courier New"];
        const cursive_cands: [2][]const u8 = ["Apple Chancery", "Snell Roundhand"];
        const fantasy_cands: [2][]const u8 = ["Papyrus", "Impact"];
        const ui_cands: [5][]const u8 = ["System Font", ".SF NS", "SF Pro", "San Francisco", "Helvetica Neue"];
        const emoji_cands: [1][]const u8 = ["Apple Color Emoji"];

        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Serif, &serif_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SansSerif, &sans_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Monospace, &mono_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Cursive, &cursive_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Fantasy, &fantasy_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SystemUi, &ui_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Emoji, &emoji_cands)?;

        return bk;
    }

    /// Frees all resources owned by the CoreText backend.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scanned.deinit(alloc);
        _.generic_families.deinit(alloc);
    }

    /// Resolves a fallback font family identifier for the given script and locale.
    ///
    /// Includes the upstream `Heiti SC` / `Heiti TC` fallback when `PingFangUI`
    /// uses unsupported `hvgl` outlines.
    pub fn fallback(key: FontiqueFallbackKey): FontiqueFamilyId? {
        const s = key.script().bytes;
        if (s[0] == 'H' && s[1] == 'a' && s[2] == 'n' && (s[3] == 'i' || s[3] == 's')) {
            if (loc := key.localeStr()) {
                if (bkEqIgnoreCase(loc, "ja")) {
                    const ja_cands: [3][]const u8 = ["Hiragino Sans", "Hiragino Kaku Gothic ProN", "AppleGothic"];
                    if (fid := bkPickFirstInstalled(&_.scanned.family_names, &ja_cands)) return fid;
                } else if (bkEqIgnoreCase(loc, "ko")) {
                    const ko_cands: [2][]const u8 = ["Apple SD Gothic Neo", "AppleGothic"];
                    if (fid := bkPickFirstInstalled(&_.scanned.family_names, &ko_cands)) return fid;
                } else if (bkEqIgnoreCase(loc, "zh-TW") || bkEqIgnoreCase(loc, "zh-HK")) {
                    const tc_cands: [2][]const u8 = ["PingFang TC", "Heiti TC"];
                    if (fid := bkPickFirstInstalled(&_.scanned.family_names, &tc_cands)) return fid;
                }
            }
            const sc_cands: [3][]const u8 = ["PingFang SC", "Heiti SC", "STHeiti"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &sc_cands)) return fid;
        } else if (s[0] == 'H' && s[1] == 'a' && s[2] == 'n' && s[3] == 't') {
            const tc_cands: [2][]const u8 = ["PingFang TC", "Heiti TC"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &tc_cands)) return fid;
        } else if (s[0] == 'A' && s[1] == 'r' && s[2] == 'a' && s[3] == 'b') {
            const arab_cands: [2][]const u8 = ["Geeza Pro", "Al Nile"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &arab_cands)) return fid;
        } else if (s[0] == 'D' && s[1] == 'e' && s[2] == 'v' && s[3] == 'a') {
            const deva_cands: [2][]const u8 = ["Devanagari Sangam MN", "Kohinoor Devanagari"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &deva_cands)) return fid;
        } else if (s[0] == 'H' && s[1] == 'e' && s[2] == 'b' && s[3] == 'r') {
            const hebr_cands: [2][]const u8 = ["Arial Hebrew", "Corsiva Hebrew"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &hebr_cands)) return fid;
        }
        const sans = _.generic_families.get(.SansSerif);
        if (sans.len > 0) return sans[0];
        return null;
    }
}

// ============================================================================
// 4. Windows DirectWrite Backend (backend/dwrite.rs)
// ============================================================================

/// Pure CP Windows DirectWrite-compatible system font backend.
///
/// Scans `C:\Windows\Fonts` (or `%WINDIR%\Fonts`) and
/// `%LOCALAPPDATA%\Microsoft\Windows\Fonts`, populates Windows generic family
/// mappings (Segoe UI / Cambria / Consolas / Times New Roman / Segoe UI Emoji),
/// and provides script fallback tables (Microsoft YaHei / Yu Gothic / Malgun Gothic / Nirmala UI).
@cfg(FEATURE_SYSTEM)
pub struct FontiqueDirectWriteBackend {
    scanned: FontiqueScannedCollection = FontiqueScannedCollection.init(),
    generic_families: FontiqueGenericFamilyMap = FontiqueGenericFamilyMap.init(),

    /// Initializes the DirectWrite backend by scanning Windows font directories.
    pub static fn init(alloc: std.mem.Allocator): FontiqueDirectWriteBackend! {
        let bk = FontiqueDirectWriteBackend{};
        errdefer bk.deinit(alloc);

        let dirs = ManagedVec<[]u8>.init(alloc);
        defer {
            for (d of dirs.items) unsafe { alloc.free(d); }
            dirs.deinit();
        }
        if (windir := bkGetEnvCopy(alloc, "WINDIR")) {
            defer { unsafe { alloc.free(windir); } }
            dirs.push(bkJoinPath(alloc, windir, "Fonts", '\\')?)?;
        } else {
            dirs.push(unsafe { alloc.dupe(u8, "C:\\Windows\\Fonts") }?)?;
        }
        if (local_app := bkGetEnvCopy(alloc, "LOCALAPPDATA")) {
            defer { unsafe { alloc.free(local_app); } }
            dirs.push(bkJoinPath(alloc, local_app, "Microsoft\\Windows\\Fonts", '\\')?)?;
        }

        let slices = ManagedVec<[]const u8>.init(alloc);
        for (d of dirs.items) {
            slices.push(d)?;
        }
        const scanner = FontiqueScanner.init();
        scanner.scanPaths(alloc, slices.items, 4, &bk.scanned)?;

        // Windows default generic families (aligned with fontique backend/dwrite.rs).
        const serif_cands: [3][]const u8 = ["Times New Roman", "Cambria", "Georgia"];
        const sans_cands: [3][]const u8 = ["Arial", "Segoe UI", "Calibri"];
        const mono_cands: [3][]const u8 = ["Consolas", "Cascadia Mono", "Courier New"];
        const cursive_cands: [2][]const u8 = ["Comic Sans MS", "Segoe Script"];
        const fantasy_cands: [2][]const u8 = ["Impact", "Gabriola"];
        const ui_cands: [2][]const u8 = ["Segoe UI", "Tahoma"];
        const emoji_cands: [2][]const u8 = ["Segoe UI Emoji", "Segoe UI Symbol"];

        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Serif, &serif_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SansSerif, &sans_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Monospace, &mono_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Cursive, &cursive_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Fantasy, &fantasy_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SystemUi, &ui_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Emoji, &emoji_cands)?;

        return bk;
    }

    /// Frees all resources owned by the DirectWrite backend.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scanned.deinit(alloc);
        _.generic_families.deinit(alloc);
    }

    /// Resolves a fallback font family identifier for the given script and locale.
    pub fn fallback(key: FontiqueFallbackKey): FontiqueFamilyId? {
        const s = key.script().bytes;
        if (s[0] == 'H' && s[1] == 'a' && s[2] == 'n' && (s[3] == 'i' || s[3] == 's')) {
            if (loc := key.localeStr()) {
                if (bkEqIgnoreCase(loc, "ja")) {
                    const ja_cands: [3][]const u8 = ["Yu Gothic UI", "Yu Gothic", "Meiryo"];
                    if (fid := bkPickFirstInstalled(&_.scanned.family_names, &ja_cands)) return fid;
                } else if (bkEqIgnoreCase(loc, "ko")) {
                    const ko_cands: [2][]const u8 = ["Malgun Gothic", "Gulim"];
                    if (fid := bkPickFirstInstalled(&_.scanned.family_names, &ko_cands)) return fid;
                } else if (bkEqIgnoreCase(loc, "zh-TW") || bkEqIgnoreCase(loc, "zh-HK")) {
                    const tc_cands: [2][]const u8 = ["Microsoft JhengHei UI", "Microsoft JhengHei"];
                    if (fid := bkPickFirstInstalled(&_.scanned.family_names, &tc_cands)) return fid;
                }
            }
            const sc_cands: [3][]const u8 = ["Microsoft YaHei UI", "Microsoft YaHei", "SimSun"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &sc_cands)) return fid;
        } else if (s[0] == 'H' && s[1] == 'a' && s[2] == 'n' && s[3] == 't') {
            const tc_cands: [2][]const u8 = ["Microsoft JhengHei UI", "Microsoft JhengHei"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &tc_cands)) return fid;
        } else if (s[0] == 'A' && s[1] == 'r' && s[2] == 'a' && s[3] == 'b') {
            const arab_cands: [2][]const u8 = ["Segoe UI", "Tahoma"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &arab_cands)) return fid;
        } else if (s[0] == 'D' && s[1] == 'e' && s[2] == 'v' && s[3] == 'a') {
            const deva_cands: [2][]const u8 = ["Nirmala UI", "Mangal"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &deva_cands)) return fid;
        } else if (s[0] == 'T' && s[1] == 'h' && s[2] == 'a' && s[3] == 'i') {
            const thai_cands: [2][]const u8 = ["Leelawadee UI", "Tahoma"];
            if (fid := bkPickFirstInstalled(&_.scanned.family_names, &thai_cands)) return fid;
        }
        const ui = _.generic_families.get(.SystemUi);
        if (ui.len > 0) return ui[0];
        const sans = _.generic_families.get(.SansSerif);
        if (sans.len > 0) return sans[0];
        return null;
    }
}

// ============================================================================
// 5. Android Backend (backend/android.rs)
// ============================================================================

/// Single `<font weight="..." style="...">filename.ttf</font>` entry parsed from Android `fonts.xml`.
pub struct AndroidFontXmlEntry {
    weight: u16 = 400,
    is_italic: bool = false,
    postscript_name: []u8 = [],
    filename: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.postscript_name.len > 0) unsafe { alloc.free(_.postscript_name); }
        if (_.filename.len > 0) unsafe { alloc.free(_.filename); }
    }
}

/// Locale-to-family fallback mapping entry parsed from Android `fonts.xml`.
pub struct AndroidLocaleFallback {
    locale: []u8 = [],
    family_id: FontiqueFamilyId = FontiqueFamilyId{},
}

/// Script-to-family fallback mapping entry parsed from Android `fonts.xml`.
pub struct AndroidScriptFallback {
    script: ScriptTag = ScriptTag.fromStr("Latn"),
    family_id: FontiqueFamilyId = FontiqueFamilyId{},
}

fn bkParseU16Decimal(s: []const u8): u16? {
    if (s.len == 0) return null;
    let val: u32 = 0;
    for (ch of s) {
        if (ch < '0' || ch > '9') return null;
        val = val * 10 + ((ch - '0') as u32);
        if (val > 65535) return null;
    }
    return val as u16;
}

/// Pure CP Android system font backend.
///
/// Reads `$ANDROID_ROOT` (defaulting to `/system`), scans `/system/fonts`,
/// parses `/system/etc/fonts.xml` `<alias>` and `<family>`/`<font weight style>`
/// elements, and resolves locale/script fallback chains.
@cfg(FEATURE_SYSTEM)
pub struct FontiqueAndroidBackend {
    scanned: FontiqueScannedCollection = FontiqueScannedCollection.init(),
    generic_families: FontiqueGenericFamilyMap = FontiqueGenericFamilyMap.init(),
    locale_fallback: ManagedVec<AndroidLocaleFallback> = ManagedVec<AndroidLocaleFallback>.init(std.heap.page_allocator),
    script_fallback: ManagedVec<AndroidScriptFallback> = ManagedVec<AndroidScriptFallback>.init(std.heap.page_allocator),
    parsed_fonts: ManagedVec<AndroidFontXmlEntry> = ManagedVec<AndroidFontXmlEntry>.init(std.heap.page_allocator),

    /// Initializes the Android backend by scanning `$ANDROID_ROOT/fonts` and
    /// parsing `$ANDROID_ROOT/etc/fonts.xml`.
    pub static fn init(alloc: std.mem.Allocator): FontiqueAndroidBackend! {
        let bk = FontiqueAndroidBackend{
            locale_fallback: ManagedVec<AndroidLocaleFallback>.init(alloc),
            script_fallback: ManagedVec<AndroidScriptFallback>.init(alloc),
            parsed_fonts: ManagedVec<AndroidFontXmlEntry>.init(alloc),
        };
        errdefer bk.deinit(alloc);

        const android_root = bkGetEnvCopy(alloc, "ANDROID_ROOT") ?? unsafe { alloc.dupe(u8, "/system") }?;
        defer { unsafe { alloc.free(android_root); } }

        const fonts_dir = bkJoinPath(alloc, android_root, "fonts", '/')?;
        defer { unsafe { alloc.free(fonts_dir); } }

        let paths: [1][]const u8 = [fonts_dir];
        const scanner = FontiqueScanner.init();
        scanner.scanPaths(alloc, paths[0..1], 8, &bk.scanned)?;

        // Default Android generic families (aligned with fontique backend/android.rs).
        const sans_cands: [3][]const u8 = ["Roboto Flex", "Roboto", "Noto Sans"];
        const serif_cands: [2][]const u8 = ["Noto Serif", "Droid Serif"];
        const mono_cands: [3][]const u8 = ["Droid Sans Mono", "Roboto Mono", "monospace"];
        const cursive_cands: [1][]const u8 = ["Dancing Script"];
        const fantasy_cands: [1][]const u8 = ["Noto Serif"];
        const ui_cands: [3][]const u8 = ["Roboto Flex", "Roboto", "Noto Sans"];
        const emoji_cands: [1][]const u8 = ["Noto Color Emoji"];

        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SansSerif, &sans_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Serif, &serif_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Monospace, &mono_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Cursive, &cursive_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Fantasy, &fantasy_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .SystemUi, &ui_cands)?;
        bkRegisterGenericCandidates(alloc, &bk.scanned.family_names, &bk.generic_families, .Emoji, &emoji_cands)?;

        const fonts_xml_path = bkJoinPath(alloc, android_root, "etc/fonts.xml", '/')?;
        defer { unsafe { alloc.free(fonts_xml_path); } }
        if (xml := bkReadTextFile(alloc, fonts_xml_path, 4 * 1024 * 1024)) {
            defer { unsafe { alloc.free(xml); } }
            bk.parseFontsXml(alloc, xml)?;
        }

        return bk;
    }

    /// Parses Android `/system/etc/fonts.xml` `<familyset>` entries (`<alias>` and `<family>`).
    pub fn parseFontsXml(*_, alloc: std.mem.Allocator, xml: []const u8): void! {
        // 1. Parse <alias name="..." to="..." /> (skip legacy weight aliases)
        let pos: usize = 0;
        while (a_start := bkIndexOfFrom(xml, "<alias", pos)) {
            const a_end = bkIndexOfFrom(xml, ">", a_start) ?? break;
            const tag = xml[a_start .. a_end + 1];
            pos = a_end + 1;
            if (bkExtractXmlAttr(tag, "weight") != null) continue;
            const name_attr = bkExtractXmlAttr(tag, "name") ?? continue;
            const to_attr = bkExtractXmlAttr(tag, "to") ?? continue;
            const target = _.scanned.family_names.getOrInsert(alloc, to_attr)?;
            _.scanned.family_names.addAlias(alloc, target.id(), name_attr)?;
        }

        // 2. Parse <family ...>...</family>
        pos = 0;
        while (f_start := bkIndexOfFrom(xml, "<family", pos)) {
            const f_gt = bkIndexOfFrom(xml, ">", f_start) ?? break;
            const f_end = bkIndexOfFrom(xml, "</family>", f_gt + 1) ?? break;
            const open_tag = xml[f_start .. f_gt + 1];
            const inner = xml[f_gt + 1 .. f_end];
            pos = f_end + 9;

            if (fam_name := bkExtractXmlAttr(open_tag, "name")) {
                const inserted = _.scanned.family_names.getOrInsert(alloc, fam_name)?;
                if (inserted.name().len > 0) {
                    _.parseFontChildren(alloc, inner)?;
                }
                continue;
            }

            if (langs_attr := bkExtractXmlAttr(open_tag, "lang")) {
                // Find first <font> child without fallbackFor and with postScriptName.
                let matched_fid: FontiqueFamilyId? = null;
                let cpos: usize = 0;
                while (c_start := bkIndexOfFrom(inner, "<font", cpos)) {
                    const c_gt = bkIndexOfFrom(inner, ">", c_start) ?? break;
                    const c_end = bkIndexOfFrom(inner, "</font>", c_gt + 1) ?? break;
                    const c_tag = inner[c_start .. c_gt + 1];
                    cpos = c_end + 7;
                    if (bkExtractXmlAttr(c_tag, "fallbackFor") != null) continue;
                    if (ps := bkExtractXmlAttr(c_tag, "postScriptName")) {
                        if (fid := _.scanned.familyIdByPostScript(ps)) {
                            matched_fid = fid;
                            break;
                        }
                    }
                }
                const fid = matched_fid ?? continue;

                // Split comma-separated lang list (e.g. "und-Arab,ar" or "zh-Hant,zh-Bopo").
                let lstart: usize = 0;
                let li: usize = 0;
                while (li <= langs_attr.len) : (li += 1) {
                    if (li == langs_attr.len || langs_attr[li] == ',') {
                        const tok = bkTrimWhitespace(langs_attr[lstart..li]);
                        lstart = li + 1;
                        if (tok.len == 0) continue;
                        if (bkStartsWith(tok, "und-") && tok.len >= 8) {
                            const scr = ScriptTag.fromStr(tok[4..8]);
                            _.script_fallback.push(AndroidScriptFallback{
                                script: scr,
                                family_id: fid,
                            })?;
                        } else {
                            // Check if BCP-47 tag includes a 4-char script subtag (e.g. zh-Hant)
                            if (dash := bkIndexOfFrom(tok, "-", 0)) {
                                const rest = tok[dash + 1 .. tok.len];
                                if (rest.len >= 4) {
                                    const scr = ScriptTag.fromStr(rest[0..4]);
                                    _.script_fallback.push(AndroidScriptFallback{
                                        script: scr,
                                        family_id: fid,
                                    })?;
                                    if (scr.eql(ScriptTag.fromStr("Hant"))) {
                                        _.script_fallback.push(AndroidScriptFallback{
                                            script: ScriptTag.fromStr("Hani"),
                                            family_id: fid,
                                        })?;
                                    }
                                }
                            }
                            const loc_dup = unsafe { alloc.dupe(u8, tok) }?;
                            _.locale_fallback.push(AndroidLocaleFallback{
                                locale: loc_dup,
                                family_id: fid,
                            })?;
                        }
                    }
                }
            }
        }
    }

    fn parseFontChildren(*_, alloc: std.mem.Allocator, inner: []const u8): void! {
        let p: usize = 0;
        while (start := bkIndexOfFrom(inner, "<font", p)) {
            const gt = bkIndexOfFrom(inner, ">", start) ?? break;
            const end = bkIndexOfFrom(inner, "</font>", gt + 1) ?? break;
            const tag = inner[start .. gt + 1];
            const fname = bkTrimWhitespace(inner[gt + 1 .. end]);
            p = end + 7;

            const weight = if (w := bkExtractXmlAttr(tag, "weight")) bkParseU16Decimal(w) ?? 400 else 400;
            const is_italic = if (st := bkExtractXmlAttr(tag, "style")) bkEqIgnoreCase(st, "italic") else false;
            const ps_dup = if (ps := bkExtractXmlAttr(tag, "postScriptName")) unsafe { alloc.dupe(u8, ps) }? else [];
            errdefer if (ps_dup.len > 0) unsafe { alloc.free(ps_dup); }
            const fn_dup = if (fname.len > 0) unsafe { alloc.dupe(u8, fname) }? else [];
            errdefer if (fn_dup.len > 0) unsafe { alloc.free(fn_dup); }

            _.parsed_fonts.push(AndroidFontXmlEntry{
                weight: weight,
                is_italic: is_italic,
                postscript_name: ps_dup,
                filename: fn_dup,
            })?;
        }
    }

    /// Frees all resources owned by the Android backend.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scanned.deinit(alloc);
        _.generic_families.deinit(alloc);
        for (lf of _.locale_fallback.items) {
            if (lf.locale.len > 0) unsafe { alloc.free(lf.locale); }
        }
        _.locale_fallback.deinit();
        _.script_fallback.deinit();
        for (*pf of _.parsed_fonts.items) {
            pf.deinit(alloc);
        }
        _.parsed_fonts.deinit();
    }

    /// Resolves a fallback font family identifier for the given script and locale.
    pub fn fallback(key: FontiqueFallbackKey): FontiqueFamilyId? {
        if (loc := key.localeStr()) {
            for (lf of _.locale_fallback.items) {
                if (bkEqIgnoreCase(lf.locale, loc)) return lf.family_id;
            }
        }
        const scr = key.script();
        for (sf of _.script_fallback.items) {
            if (sf.script.eql(scr)) return sf.family_id;
        }
        const sans = _.generic_families.get(.SansSerif);
        if (sans.len > 0) return sans[0];
        return null;
    }
}

// ============================================================================
// 6. Unified Cross-Platform SystemFonts Facade (backend/mod.rs)
// ============================================================================

/// Cross-platform system font discovery facade that dispatches to the native
/// OS backend (Fontconfig, CoreText, DirectWrite, Android, or Dummy) based on
/// `@import("builtin").os.tag`.
@cfg(FEATURE_SYSTEM)
pub struct FontiqueSystemFonts {
    alloc: std.mem.Allocator,
    kind: FontiqueBackendKind = .Dummy,
    fontconfig: FontiqueFontconfigBackend? = null,
    coretext: FontiqueCoreTextBackend? = null,
    dwrite: FontiqueDirectWriteBackend? = null,
    android: FontiqueAndroidBackend? = null,

    /// Initializes the system fonts backend for the current compilation target OS.
    pub static fn init(alloc: std.mem.Allocator): FontiqueSystemFonts! {
        return FontiqueSystemFonts.initWithKind(alloc, detectCurrentBackend());
    }

    /// Initializes a specific `FontiqueBackendKind` (useful for cross-platform testing).
    pub static fn initWithKind(alloc: std.mem.Allocator, backend_kind: FontiqueBackendKind): FontiqueSystemFonts! {
        let sys = FontiqueSystemFonts{
            alloc: alloc,
            kind: backend_kind,
        };
        switch (backend_kind) {
            .Fontconfig => {
                sys.fontconfig = FontiqueFontconfigBackend.init(alloc)?;
            },
            .CoreText => {
                sys.coretext = FontiqueCoreTextBackend.init(alloc)?;
            },
            .DirectWrite => {
                sys.dwrite = FontiqueDirectWriteBackend.init(alloc)?;
            },
            .Android => {
                sys.android = FontiqueAndroidBackend.init(alloc)?;
            },
            .Dummy => {},
        }
        return sys;
    }

    /// Frees all resources owned by the active OS backend.
    pub fn deinit(*_) {
        if (_.fontconfig != null) {
            _.fontconfig.?.deinit(_.alloc);
            _.fontconfig = null;
        }
        if (_.coretext != null) {
            _.coretext.?.deinit(_.alloc);
            _.coretext = null;
        }
        if (_.dwrite != null) {
            _.dwrite.?.deinit(_.alloc);
            _.dwrite = null;
        }
        if (_.android != null) {
            _.android.?.deinit(_.alloc);
            _.android = null;
        }
    }

    /// Returns which OS backend is currently active.
    pub fn backendKind(): FontiqueBackendKind {
        return _.kind;
    }

    /// Returns `true` if no platform system font backend is active (`.Dummy`).
    pub fn isDummy(): bool {
        return _.kind == .Dummy;
    }

    /// Returns the number of discovered font families in the active OS backend.
    pub fn familyCount(): usize {
        if (fc := _.fontconfig) return fc.scanned.families.items.len;
        if (ct := _.coretext) return ct.scanned.families.items.len;
        if (dw := _.dwrite) return dw.scanned.families.items.len;
        if (ad := _.android) return ad.scanned.families.items.len;
        return 0;
    }

    /// Returns `true` if the active OS backend discovered a family matching `name`.
    pub fn hasFamily(name: []const u8): bool {
        return _.familyId(name) != null;
    }

    /// Returns the `FontiqueFamilyInfo` for the given identifier from the active OS backend.
    pub fn family(*_, fid: FontiqueFamilyId): (*const FontiqueFamilyInfo)? {
        if (_.fontconfig != null) return _.fontconfig.?.scanned.getFamily(fid);
        if (_.coretext != null) return _.coretext.?.scanned.getFamily(fid);
        if (_.dwrite != null) return _.dwrite.?.scanned.getFamily(fid);
        if (_.android != null) return _.android.?.scanned.getFamily(fid);
        return null;
    }

    /// Returns the family identifier for the given family name from the active OS backend.
    pub fn familyId(name: []const u8): FontiqueFamilyId? {
        if (fc := _.fontconfig) {
            if (fn_obj := fc.scanned.family_names.get(name)) return fn_obj.id();
            return null;
        }
        if (ct := _.coretext) {
            if (fn_obj := ct.scanned.family_names.get(name)) return fn_obj.id();
            return null;
        }
        if (dw := _.dwrite) {
            if (fn_obj := dw.scanned.family_names.get(name)) return fn_obj.id();
            return null;
        }
        if (ad := _.android) {
            if (fn_obj := ad.scanned.family_names.get(name)) return fn_obj.id();
            return null;
        }
        return null;
    }

    /// Returns the generic family mappings discovered by the active OS backend.
    pub fn genericFamilies(generic: GenericFamily): []const FontiqueFamilyId {
        if (fc := _.fontconfig) return fc.generic_families.get(generic);
        if (ct := _.coretext) return ct.generic_families.get(generic);
        if (dw := _.dwrite) return dw.generic_families.get(generic);
        if (ad := _.android) return ad.generic_families.get(generic);
        return [];
    }

    /// Resolves a script/locale fallback font family identifier using the active OS backend.
    pub fn fallback(key: FontiqueFallbackKey): FontiqueFamilyId? {
        if (fc := _.fontconfig) return fc.fallback(key);
        if (ct := _.coretext) return ct.fallback(key);
        if (dw := _.dwrite) return dw.fallback(key);
        if (ad := _.android) return ad.fallback(key);
        return null;
    }

    /// Populates a `FontiqueCollection` with all discovered system fonts, generic family
    /// mappings, and common script fallback chains from the active OS backend.
    pub fn applyToCollection(*_, col: *FontiqueCollection): void! {
        if (_.fontconfig != null) {
            col.mergeScannedCollection(&_.fontconfig.?.scanned)?;
        } else if (_.coretext != null) {
            col.mergeScannedCollection(&_.coretext.?.scanned)?;
        } else if (_.dwrite != null) {
            col.mergeScannedCollection(&_.dwrite.?.scanned)?;
        } else if (_.android != null) {
            col.mergeScannedCollection(&_.android.?.scanned)?;
        }

        const all_generics: [7]GenericFamily = [
            .Serif, .SansSerif, .Monospace, .Cursive, .Fantasy, .SystemUi, .Emoji,
        ];
        for (g of all_generics) {
            const ids = _.genericFamilies(g);
            let mapped = ManagedVec<FontiqueFamilyId>.init(_.alloc);
            for (sys_id of ids) {
                if (sys_fam := _.family(sys_id)) {
                    if (col_id := col.familyId(sys_fam.name())) {
                        mapped.push(col_id)?;
                    }
                }
            }
            if (mapped.items.len > 0) {
                col.appendGenericFamilies(g, mapped.items)?;
            }
        }

        // Seed common script fallbacks into the collection.
        const common_scripts: [5][]const u8 = ["Latn", "Hani", "Arab", "Deva", "Hebr"];
        for (tag_str of common_scripts) {
            const key = FontiqueFallbackKey.fromScript(ScriptTag.fromStr(tag_str));
            if (sys_fid := _.fallback(key)) {
                if (sys_fam := _.family(sys_fid)) {
                    if (col_fid := col.familyId(sys_fam.name())) {
                        let single: [1]FontiqueFamilyId = [col_fid];
                        const added = col.appendFallbacks(key, single[0..1])?;
                        if (!added) {}
                    }
                }
            }
        }
    }
}

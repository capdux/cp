// Core fontdb types (ID, Family, Weight, Stretch, Style, Source, FaceInfo, Query)
// and CSS Fonts Module Level 4 matching algorithm (`findBestMatch`).
// Mirrors `src/lib.rs` lines 95-145 and 810-1383.

const std = @import("std");
import { Language } from "./language.cp";
import { Os2Width } from "./os2.cp";

/// Unique font face identifier within a `Database`.
pub struct ID {
    pub value: u64,

    pub static fn init(val: u64): ID {
        return ID { value: val };
    }

    pub static fn dummy(): ID {
        return ID { value: 0 };
    }

    pub fn eql(other: ID): bool {
        return _.value == other.value;
    }

    pub fn hash(): u64 {
        return _.value;
    }
}

/// A font family descriptor (mirrors `fontdb::Family<'a>`).
pub const Family = union(enum) {
    /// A named font family (e.g. `"Inter"`, `"DejaVu Sans"`).
    name: []const u8,
    /// Generic CSS `serif` family.
    serif: void,
    /// Generic CSS `sans-serif` family.
    sans_serif: void,
    /// Generic CSS `cursive` family.
    cursive: void,
    /// Generic CSS `fantasy` family.
    fantasy: void,
    /// Generic CSS `monospace` family.
    monospace: void,

    pub static fn named(s: []const u8): Family {
        return Family { .name = s };
    }
};

/// Font weight (1..=1000, CSS Fonts Level 4).
pub struct Weight {
    pub value: u16,

    pub const THIN: Weight = Weight { value: 100 };
    pub const EXTRA_LIGHT: Weight = Weight { value: 200 };
    pub const LIGHT: Weight = Weight { value: 300 };
    pub const NORMAL: Weight = Weight { value: 400 };
    pub const MEDIUM: Weight = Weight { value: 500 };
    pub const SEMIBOLD: Weight = Weight { value: 600 };
    pub const BOLD: Weight = Weight { value: 700 };
    pub const EXTRA_BOLD: Weight = Weight { value: 800 };
    pub const BLACK: Weight = Weight { value: 900 };

    pub static fn init(v: u16): Weight {
        return Weight { value: v };
    }

    pub static fn default(): Weight {
        return Weight.NORMAL;
    }

    pub fn eql(other: Weight): bool {
        return _.value == other.value;
    }
}

/// Font stretch / width class (mirrors `fontdb::Stretch`).
pub enum Stretch {
    UltraCondensed,
    ExtraCondensed,
    Condensed,
    SemiCondensed,
    Normal,
    SemiExpanded,
    Expanded,
    ExtraExpanded,
    UltraExpanded,

    pub static fn default(): Stretch {
        return .Normal;
    }

    pub static fn fromOs2Width(w: Os2Width): Stretch {
        return switch (w) {
            .UltraCondensed => .UltraCondensed,
            .ExtraCondensed => .ExtraCondensed,
            .Condensed => .Condensed,
            .SemiCondensed => .SemiCondensed,
            .Normal => .Normal,
            .SemiExpanded => .SemiExpanded,
            .Expanded => .Expanded,
            .ExtraExpanded => .ExtraExpanded,
            .UltraExpanded => .UltraExpanded,
        };
    }

    pub static fn fromNumber(n: u16): Stretch {
        return switch (n) {
            1 => .UltraCondensed,
            2 => .ExtraCondensed,
            3 => .Condensed,
            4 => .SemiCondensed,
            5 => .Normal,
            6 => .SemiExpanded,
            7 => .Expanded,
            8 => .ExtraExpanded,
            9 => .UltraExpanded,
            else => .Normal,
        };
    }

    pub fn toNumber(): u16 {
        return switch (_) {
            .UltraCondensed => 1,
            .ExtraCondensed => 2,
            .Condensed => 3,
            .SemiCondensed => 4,
            .Normal => 5,
            .SemiExpanded => 6,
            .Expanded => 7,
            .ExtraExpanded => 8,
            .UltraExpanded => 9,
        };
    }
}

/// Font slant style (mirrors `fontdb::Style`).
pub enum Style {
    Normal,
    Italic,
    Oblique,

    pub static fn default(): Style {
        return .Normal;
    }
}

/// Backing storage source of a font face (mirrors `fontdb::Source`).
pub const Source = union(enum) {
    /// Owned binary font bytes in memory.
    binary: []u8,
    /// Path to a font file on disk.
    file: []u8,
    /// Shared file path + cached binary bytes.
    shared_file: SharedFileSource,
};

pub struct SharedFileSource {
    pub path: []u8,
    pub data: []u8,
}

/// A localized family name pair `(name, language)`.
pub struct FamilyEntry {
    pub name: []u8,
    pub language: Language,
}

/// Complete metadata describing a single loaded font face (mirrors `fontdb::FaceInfo`).
pub struct FaceInfo {
    /// Unique face ID assigned by `Database`.
    pub id: ID,
    /// Backing font source.
    pub source: Source,
    /// Face index inside the font file (0 for single TTF/OTF, 0..N-1 for TTC).
    pub index: u32,
    /// All localized family names extracted from the `name` table.
    pub families: std.ArrayList(FamilyEntry),
    /// PostScript name (name ID 6).
    pub post_script_name: []u8,
    /// Font slant style.
    pub style: Style,
    /// Font weight (1..=1000).
    pub weight: Weight,
    /// Font stretch / width class.
    pub stretch: Stretch,
    /// Whether the font is monospaced (`post.isFixedPitch != 0`).
    pub monospaced: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.families.items.len) {
            alloc.free(_.families.items[i].name);
        }
        _.families.deinit(alloc);
        if (_.post_script_name.len > 0) {
            alloc.free(_.post_script_name);
            _.post_script_name = _.post_script_name[0..0];
        }
        switch (_.source) {
            .binary => |b| {
                if (b.len > 0) alloc.free(b);
            },
            .file => |p| {
                if (p.len > 0) alloc.free(p);
            },
            .shared_file => |sf| {
                if (sf.path.len > 0) alloc.free(sf.path);
                if (sf.data.len > 0) alloc.free(sf.data);
            },
        }
    }

    /// Return true if any family entry matches `target` (ASCII case-insensitive).
    pub fn matchesFamilyName(target: []const u8): bool {
        for (i of 0.._.families.items.len) {
            if (std.ascii.eqlIgnoreCase(_.families.items[i].name, target)) {
                return true;
            }
        }
        return false;
    }
}

/// Query parameters for `Database.query()` (mirrors `fontdb::Query<'a>`).
pub struct Query {
    /// Prioritized list of candidate font families.
    pub families: []const Family,
    /// Desired font weight (default: `Weight.NORMAL` = 400).
    pub weight: Weight = Weight.NORMAL,
    /// Desired font stretch (default: `Stretch.Normal`).
    pub stretch: Stretch = .Normal,
    /// Desired font style (default: `Style.Normal`).
    pub style: Style = .Normal,
}

/// Errors returned while loading fonts into `Database`.
pub const LoadError = error{
    /// Font data could not be parsed as TTF/OTF/TTC.
    InvalidFontData,
    /// Font face has no valid family name.
    UnnamedFont,
    /// Failed to read font file from disk.
    IoError,
    /// Out of memory.
    OutOfMemory,
};

// ============================================================================
// CSS Fonts Module Level 4 Matching Algorithm (mirrors `find_best_match`)
// ============================================================================

/// Select the best matching face index among `candidates` according to
/// CSS Fonts Module Level 4 §5.2 Font Matching Algorithm:
/// 1. Stretch matching
/// 2. Style matching
/// 3. Weight matching
pub fn findBestMatch(
    alloc: std.mem.Allocator,
    candidates: []const *const FaceInfo,
    q: Query,
): usize? {
    if (candidates.len == 0) {
        return null;
    }
    if (candidates.len == 1) {
        return 0;
    }

    // Track surviving candidate indices
    let active: std.ArrayList(usize) = .empty;
    defer active.deinit(alloc);
    for (i of 0..candidates.len) {
        active.append(alloc, i) catch return 0;
    }

    // Step 1: Font Stretch Matching (CSS Fonts Level 4 §5.2.4a)
    const target_stretch = q.stretch.toNumber();
    let best_stretch = candidates[active.items[0]].stretch.toNumber();
    let found_exact_stretch = false;
    for (i of 0..active.items.len) {
        if (candidates[active.items[i]].stretch.toNumber() == target_stretch) {
            best_stretch = target_stretch;
            found_exact_stretch = true;
            break;
        }
    }
    if (!found_exact_stretch) {
        if (target_stretch <= 5) {
            // Prefer narrower (<= target), largest first; else wider (> target), smallest first
            let best_le: u16 = 0;
            let has_le = false;
            let best_gt: u16 = 100;
            let has_gt = false;
            for (i of 0..active.items.len) {
                const st = candidates[active.items[i]].stretch.toNumber();
                if (st <= target_stretch) {
                    if (!has_le || st > best_le) {
                        best_le = st;
                        has_le = true;
                    }
                } else {
                    if (!has_gt || st < best_gt) {
                        best_gt = st;
                        has_gt = true;
                    }
                }
            }
            best_stretch = if (has_le) best_le else best_gt;
        } else {
            // Prefer wider (>= target), smallest first; else narrower (< target), largest first
            let best_ge: u16 = 100;
            let has_ge = false;
            let best_lt: u16 = 0;
            let has_lt = false;
            for (i of 0..active.items.len) {
                const st = candidates[active.items[i]].stretch.toNumber();
                if (st >= target_stretch) {
                    if (!has_ge || st < best_ge) {
                        best_ge = st;
                        has_ge = true;
                    }
                } else {
                    if (!has_lt || st > best_lt) {
                        best_lt = st;
                        has_lt = true;
                    }
                }
            }
            best_stretch = if (has_ge) best_ge else best_lt;
        }
    }

    let after_stretch: std.ArrayList(usize) = .empty;
    defer after_stretch.deinit(alloc);
    for (i of 0..active.items.len) {
        const idx = active.items[i];
        if (candidates[idx].stretch.toNumber() == best_stretch) {
            after_stretch.append(alloc, idx) catch break;
        }
    }
    if (after_stretch.items.len == 1) {
        return after_stretch.items[0];
    }

    // Step 2: Font Style Matching (CSS Fonts Level 4 §5.2.4b)
    const style_order: [3]Style = switch (q.style) {
        .Italic => [ .Italic, .Oblique, .Normal ],
        .Oblique => [ .Oblique, .Italic, .Normal ],
        .Normal => [ .Normal, .Oblique, .Italic ],
    };

    let after_style: std.ArrayList(usize) = .empty;
    defer after_style.deinit(alloc);
    for (s_idx of 0..3) {
        const wanted = style_order[s_idx];
        for (i of 0..after_stretch.items.len) {
            const idx = after_stretch.items[i];
            if (candidates[idx].style == wanted) {
                after_style.append(alloc, idx) catch break;
            }
        }
        if (after_style.items.len > 0) {
            break;
        }
    }
    if (after_style.items.len == 1) {
        return after_style.items[0];
    }
    const weight_pool = if (after_style.items.len > 0) after_style.items else after_stretch.items;

    // Step 3: Font Weight Matching (CSS Fonts Level 4 §5.2.4c)
    const target_w = q.weight.value;

    // 3a. Exact match
    for (i of 0..weight_pool.len) {
        const idx = weight_pool[i];
        if (candidates[idx].weight.value == target_w) {
            return idx;
        }
    }

    // 3b. If target is in [400, 500], check ascending within [target, 500], then descending < target, then ascending > 500
    if (target_w >= 400 && target_w <= 500) {
        if (best := findClosestInRange(candidates, weight_pool, target_w, 500, true)) {
            return best;
        }
        if (best := findClosestBelow(candidates, weight_pool, target_w)) {
            return best;
        }
        if (best := findClosestAbove(candidates, weight_pool, 500)) {
            return best;
        }
    } else if (target_w < 400) {
        // 3c. Target < 400: descending <= target first, then ascending > target
        if (best := findClosestBelow(candidates, weight_pool, target_w)) {
            return best;
        }
        if (best := findClosestAbove(candidates, weight_pool, target_w)) {
            return best;
        }
    } else {
        // 3d. Target > 500: ascending >= target first, then descending < target
        if (best := findClosestAbove(candidates, weight_pool, target_w)) {
            return best;
        }
        if (best := findClosestBelow(candidates, weight_pool, target_w)) {
            return best;
        }
    }

    return weight_pool[0];
}

fn findClosestInRange(
    candidates: []const *const FaceInfo,
    pool: []const usize,
    lo: u16,
    hi: u16,
    prefer_lowest: bool,
): usize? {
    let best_idx: usize? = null;
    let best_w: u16 = 0;
    for (i of 0..pool.len) {
        const idx = pool[i];
        const w = candidates[idx].weight.value;
        if (w >= lo && w <= hi) {
            if (best_idx == null || (prefer_lowest && w < best_w) || (!prefer_lowest && w > best_w)) {
                best_idx = idx;
                best_w = w;
            }
        }
    }
    return best_idx;
}

fn findClosestBelow(
    candidates: []const *const FaceInfo,
    pool: []const usize,
    limit: u16,
): usize? {
    let best_idx: usize? = null;
    let best_w: u16 = 0;
    for (i of 0..pool.len) {
        const idx = pool[i];
        const w = candidates[idx].weight.value;
        if (w < limit) {
            if (best_idx == null || w > best_w) {
                best_idx = idx;
                best_w = w;
            }
        }
    }
    return best_idx;
}

fn findClosestAbove(
    candidates: []const *const FaceInfo,
    pool: []const usize,
    limit: u16,
): usize? {
    let best_idx: usize? = null;
    let best_w: u16 = 65535;
    for (i of 0..pool.len) {
        const idx = pool[i];
        const w = candidates[idx].weight.value;
        if (w > limit) {
            if (best_idx == null || w < best_w) {
                best_idx = idx;
                best_w = w;
            }
        }
    }
    return best_idx;
}

// Pure CP port of jsPDF 4.2.1 CSS @font-face matching algorithm (FontStretch, FontStyle, FontWeight, parseFontFamily, resolveFontFace).
const std = @import("std");

/// CSS font-stretch keyword values ordered from narrowest to widest (matching jsPDF `fontStretchOrder`).
pub enum FontStretch {
    UltraCondensed,
    ExtraCondensed,
    Condensed,
    SemiCondensed,
    Normal,
    SemiExpanded,
    Expanded,
    ExtraExpanded,
    UltraExpanded,

    pub fn index(): usize {
        return switch (_) {
            .UltraCondensed => 0,
            .ExtraCondensed => 1,
            .Condensed => 2,
            .SemiCondensed => 3,
            .Normal => 4,
            .SemiExpanded => 5,
            .Expanded => 6,
            .ExtraExpanded => 7,
            .UltraExpanded => 8,
        };
    }

    pub fn asString(): []const u8 {
        return switch (_) {
            .UltraCondensed => "ultra-condensed",
            .ExtraCondensed => "extra-condensed",
            .Condensed => "condensed",
            .SemiCondensed => "semi-condensed",
            .Normal => "normal",
            .SemiExpanded => "semi-expanded",
            .Expanded => "expanded",
            .ExtraExpanded => "extra-expanded",
            .UltraExpanded => "ultra-expanded",
        };
    }

    pub static fn fromString(s: []const u8): FontStretch {
        if (std.ascii.eqlIgnoreCase(s, "ultra-condensed")) return .UltraCondensed;
        if (std.ascii.eqlIgnoreCase(s, "extra-condensed")) return .ExtraCondensed;
        if (std.ascii.eqlIgnoreCase(s, "condensed")) return .Condensed;
        if (std.ascii.eqlIgnoreCase(s, "semi-condensed")) return .SemiCondensed;
        if (std.ascii.eqlIgnoreCase(s, "semi-expanded")) return .SemiExpanded;
        if (std.ascii.eqlIgnoreCase(s, "expanded")) return .Expanded;
        if (std.ascii.eqlIgnoreCase(s, "extra-expanded")) return .ExtraExpanded;
        if (std.ascii.eqlIgnoreCase(s, "ultra-expanded")) return .UltraExpanded;
        return .Normal;
    }
}

/// CSS font-style values.
pub enum CssFontStyle {
    Normal,
    Italic,
    Oblique,

    pub fn asString(): []const u8 {
        return switch (_) {
            .Normal => "normal",
            .Italic => "italic",
            .Oblique => "oblique",
        };
    }

    pub static fn fromString(s: []const u8): CssFontStyle {
        if (std.ascii.eqlIgnoreCase(s, "italic")) return .Italic;
        if (std.ascii.eqlIgnoreCase(s, "oblique")) return .Oblique;
        return .Normal;
    }
}

/// Normalized CSS `@font-face` descriptor matching jsPDF `normalizeFontFace`.
pub struct CssFontFace {
    family: []const u8,
    style: CssFontStyle = CssFontStyle.Normal,
    weight: u16 = 400,
    stretch: FontStretch = FontStretch.Normal,
    ref_name: []const u8 = "",
    ref_style: []const u8 = "normal",
}

/// CSS font-face matching query rule.
pub struct FontMatchRule {
    family: []const u8,
    style: CssFontStyle = CssFontStyle.Normal,
    weight: u16 = 400,
    stretch: FontStretch = FontStretch.Normal,
}

/// Normalize CSS font-weight value to 100..900 step 100 (matching jsPDF `normalizeFontWeight`).
pub fn cssNormalizeFontWeight(weight_in: u16): u16 {
    if (weight_in <= 100) return 100;
    if (weight_in >= 900) return 900;
    return ((weight_in + 50) / 100) * 100;
}

/// Parse a CSS `font-family` comma-separated list (handling quoted and unquoted names, matching jsPDF `parseFontFamily`).
pub fn parseFontFamilyList(alloc: std.mem.Allocator, input: []const u8): ![][]u8 {
    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { alloc.free(s); }
        out.deinit(alloc);
    }

    let pos: usize = 0;
    while (pos < input.len) {
        while (pos < input.len and (input[pos] == ' ' or input[pos] == '\t' or input[pos] == ',')) {
            pos += 1;
        }
        if (pos >= input.len) break;

        if (input[pos] == '"' or input[pos] == '\'') {
            const quote = input[pos];
            pos += 1;
            const start = pos;
            while (pos < input.len and input[pos] != quote) {
                pos += 1;
            }
            const name = std.mem.trim(u8, input[start..pos], " \t");
            if (name.len > 0) {
                try out.append(alloc, try unsafe { alloc.dupe(u8, name) });
            }
            if (pos < input.len) pos += 1;
        } else {
            const start = pos;
            while (pos < input.len and input[pos] != ',') {
                pos += 1;
            }
            const name = std.mem.trim(u8, input[start..pos], " \t");
            if (name.len > 0) {
                try out.append(alloc, try unsafe { alloc.dupe(u8, name) });
            }
        }
    }

    if (out.items.len == 0) {
        try out.append(alloc, try unsafe { alloc.dupe(u8, "times") });
    }
    return out.toOwnedSlice(alloc);
}

/// Map CSS generic font families to standard PDF font families (matching jsPDF `defaultGenericFontFamilies`).
pub fn resolveGenericFamily(family: []const u8): []const u8 {
    if (std.ascii.eqlIgnoreCase(family, "sans-serif")) return "helvetica";
    if (std.ascii.eqlIgnoreCase(family, "serif")) return "times";
    if (std.ascii.eqlIgnoreCase(family, "monospace")) return "courier";
    if (std.ascii.eqlIgnoreCase(family, "fixed")) return "courier";
    if (std.ascii.eqlIgnoreCase(family, "cursive")) return "times";
    if (std.ascii.eqlIgnoreCase(family, "fantasy")) return "times";
    if (std.ascii.eqlIgnoreCase(family, "arial")) return "helvetica";
    if (std.ascii.eqlIgnoreCase(family, "times new roman")) return "times";
    if (std.ascii.eqlIgnoreCase(family, "courier new")) return "courier";
    return family;
}

/// Compute style distance score for CSS Fonts Module Level 3 §5.2 style matching.
fn styleMatchScore(desired: CssFontStyle, candidate: CssFontStyle): u8 {
    if (desired == candidate) return 0;
    return switch (desired) {
        .Italic => if (candidate == .Oblique) 1 else 2,
        .Oblique => if (candidate == .Italic) 1 else 2,
        .Normal => if (candidate == .Oblique) 1 else 2,
    };
}

/// Compute weight distance score for CSS Fonts Module Level 3 §5.2 weight matching.
fn weightMatchScore(desired_in: u16, candidate_in: u16): u32 {
    const desired = cssNormalizeFontWeight(desired_in);
    const candidate = cssNormalizeFontWeight(candidate_in);
    if (desired == candidate) return 0;

    if (desired == 400) {
        if (candidate == 500) return 1;
        if (candidate < 400) return 10 + (400 - candidate);
        return 1000 + (candidate - 400);
    }
    if (desired == 500) {
        if (candidate == 400) return 1;
        if (candidate < 400) return 10 + (500 - candidate);
        return 1000 + (candidate - 500);
    }
    if (desired < 400) {
        if (candidate < desired) return 10 + (desired - candidate);
        return 1000 + (candidate - desired);
    }
    // desired > 500
    if (candidate > desired) return 10 + (candidate - desired);
    return 1000 + (desired - candidate);
}

/// Compute stretch distance score for CSS Fonts Module Level 3 §5.2 stretch matching.
fn stretchMatchScore(desired: FontStretch, candidate: FontStretch): u32 {
    const di: i32 = @intCast(desired.index());
    const ci: i32 = @intCast(candidate.index());
    if (di == ci) return 0;
    if (di <= 4) {
        // Normal or narrower: prefer narrower first, then wider
        if (ci < di) return @intCast(di - ci);
        return @intCast(100 + (ci - di));
    }
    // Wider than normal: prefer wider first, then narrower
    if (ci > di) return @intCast(ci - di);
    return @intCast(100 + (di - ci));
}

/// Resolve the best matching `CssFontFace` from a candidate list using CSS Fonts Level 3 §5.2 matching rules.
pub fn resolveFontFace(faces: []const CssFontFace, rule: FontMatchRule): CssFontFace? {
    const target_family = resolveGenericFamily(rule.family);
    let best_idx: usize? = null;
    let best_stretch: u32 = 0xFFFFFFFF;
    let best_style: u8 = 255;
    let best_weight: u32 = 0xFFFFFFFF;

    let i: usize = 0;
    while (i < faces.len) {
        const f = faces[i];
        if (std.ascii.eqlIgnoreCase(resolveGenericFamily(f.family), target_family)) {
            const sc = stretchMatchScore(rule.stretch, f.stretch);
            const st = styleMatchScore(rule.style, f.style);
            const wt = weightMatchScore(rule.weight, f.weight);
            const is_better = (sc < best_stretch) or
                (sc == best_stretch and st < best_style) or
                (sc == best_stretch and st == best_style and wt < best_weight);
            if (is_better) {
                best_idx = i;
                best_stretch = sc;
                best_style = st;
                best_weight = wt;
            }
        }
        i += 1;
    }

    if (idx := best_idx) {
        return faces[idx];
    }
    return null;
}

/// Built-in default standard PDF font-face table for CSS font resolution.
pub const DEFAULT_SYSTEM_FONT_FACES: []const CssFontFace = &.{
    .{ .family = "helvetica", .style = .Normal, .weight = 400, .ref_name = "helvetica", .ref_style = "normal" },
    .{ .family = "helvetica", .style = .Normal, .weight = 700, .ref_name = "helvetica", .ref_style = "bold" },
    .{ .family = "helvetica", .style = .Italic, .weight = 400, .ref_name = "helvetica", .ref_style = "italic" },
    .{ .family = "helvetica", .style = .Oblique, .weight = 400, .ref_name = "helvetica", .ref_style = "italic" },
    .{ .family = "helvetica", .style = .Italic, .weight = 700, .ref_name = "helvetica", .ref_style = "bolditalic" },
    .{ .family = "times", .style = .Normal, .weight = 400, .ref_name = "times", .ref_style = "normal" },
    .{ .family = "times", .style = .Normal, .weight = 700, .ref_name = "times", .ref_style = "bold" },
    .{ .family = "times", .style = .Italic, .weight = 400, .ref_name = "times", .ref_style = "italic" },
    .{ .family = "times", .style = .Italic, .weight = 700, .ref_name = "times", .ref_style = "bolditalic" },
    .{ .family = "courier", .style = .Normal, .weight = 400, .ref_name = "courier", .ref_style = "normal" },
    .{ .family = "courier", .style = .Normal, .weight = 700, .ref_name = "courier", .ref_style = "bold" },
    .{ .family = "courier", .style = .Italic, .weight = 400, .ref_name = "courier", .ref_style = "italic" },
    .{ .family = "courier", .style = .Italic, .weight = 700, .ref_name = "courier", .ref_style = "bolditalic" },
};

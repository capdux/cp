import { isSpace, isDigit, isAlpha, isAlnum, trim, strEq, eqIgnoreCase, startsWith, toLowerByte, hexVal } from "cap:ascii";
import { Declaration, CssNode, NodeKind, toLowerAlloc } from "./ast.cp";
import { shortestRepresentationForHex, shortestRepresentationForName, compressHslFunction } from "./colors.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub struct NamedColor {
    pub name: []const u8,
    pub hex: []const u8,
}

const SHORT_NAMED_COLORS: [36]NamedColor = .{
    NamedColor{ .name = "red", .hex = "#f00" },
    NamedColor{ .name = "tan", .hex = "#d2b48c" },
    NamedColor{ .name = "aqua", .hex = "#0ff" },
    NamedColor{ .name = "blue", .hex = "#00f" },
    NamedColor{ .name = "cyan", .hex = "#0ff" },
    NamedColor{ .name = "gold", .hex = "#ffd700" },
    NamedColor{ .name = "gray", .hex = "#808080" },
    NamedColor{ .name = "grey", .hex = "#808080" },
    NamedColor{ .name = "lime", .hex = "#0f0" },
    NamedColor{ .name = "navy", .hex = "#000080" },
    NamedColor{ .name = "peru", .hex = "#cd853f" },
    NamedColor{ .name = "pink", .hex = "#ffc0cb" },
    NamedColor{ .name = "plum", .hex = "#dda0dd" },
    NamedColor{ .name = "snow", .hex = "#fffafa" },
    NamedColor{ .name = "teal", .hex = "#008080" },
    NamedColor{ .name = "azure", .hex = "#f0ffff" },
    NamedColor{ .name = "beige", .hex = "#f5f5dc" },
    NamedColor{ .name = "black", .hex = "#000" },
    NamedColor{ .name = "brown", .hex = "#a52a2a" },
    NamedColor{ .name = "coral", .hex = "#ff7f50" },
    NamedColor{ .name = "green", .hex = "#008000" },
    NamedColor{ .name = "ivory", .hex = "#fffff0" },
    NamedColor{ .name = "khaki", .hex = "#f0e68c" },
    NamedColor{ .name = "linen", .hex = "#faf0e6" },
    NamedColor{ .name = "olive", .hex = "#808000" },
    NamedColor{ .name = "wheat", .hex = "#f5deb3" },
    NamedColor{ .name = "white", .hex = "#fff" },
    NamedColor{ .name = "bisque", .hex = "#ffe4c4" },
    NamedColor{ .name = "indigo", .hex = "#4b0082" },
    NamedColor{ .name = "maroon", .hex = "#800000" },
    NamedColor{ .name = "orange", .hex = "#ffa500" },
    NamedColor{ .name = "orchid", .hex = "#da70d6" },
    NamedColor{ .name = "purple", .hex = "#800080" },
    NamedColor{ .name = "salmon", .hex = "#fa8072" },
    NamedColor{ .name = "sienna", .hex = "#a0522d" },
    NamedColor{ .name = "silver", .hex = "#c0c0c0" },
};

const EXTRA_NAMED_COLORS: [28]NamedColor = .{
    NamedColor{ .name = "tomato", .hex = "#ff6347" },
    NamedColor{ .name = "violet", .hex = "#ee82ee" },
    NamedColor{ .name = "yellow", .hex = "#ff0" },
    NamedColor{ .name = "crimson", .hex = "#dc143c" },
    NamedColor{ .name = "darkred", .hex = "#8b0000" },
    NamedColor{ .name = "dimgray", .hex = "#696969" },
    NamedColor{ .name = "fuchsia", .hex = "#f0f" },
    NamedColor{ .name = "hotpink", .hex = "#ff69b4" },
    NamedColor{ .name = "magenta", .hex = "#f0f" },
    NamedColor{ .name = "oldlace", .hex = "#fdf5e6" },
    NamedColor{ .name = "skyblue", .hex = "#87ceeb" },
    NamedColor{ .name = "thistle", .hex = "#d8bfd8" },
    NamedColor{ .name = "cornsilk", .hex = "#fff8dc" },
    NamedColor{ .name = "darkblue", .hex = "#00008b" },
    NamedColor{ .name = "darkcyan", .hex = "#008b8b" },
    NamedColor{ .name = "darkgray", .hex = "#a9a9a9" },
    NamedColor{ .name = "deeppink", .hex = "#ff1493" },
    NamedColor{ .name = "honeydew", .hex = "#f0fff0" },
    NamedColor{ .name = "lavender", .hex = "#e6e6fa" },
    NamedColor{ .name = "moccasin", .hex = "#ffe4b5" },
    NamedColor{ .name = "seagreen", .hex = "#2e8b57" },
    NamedColor{ .name = "seashell", .hex = "#fff5ee" },
    NamedColor{ .name = "aliceblue", .hex = "#f0f8ff" },
    NamedColor{ .name = "cadetblue", .hex = "#5f9ea0" },
    NamedColor{ .name = "chocolate", .hex = "#d2691e" },
    NamedColor{ .name = "firebrick", .hex = "#b22222" },
    NamedColor{ .name = "goldenrod", .hex = "#daa520" },
    NamedColor{ .name = "turquoise", .hex = "#40e0d0" },
};

pub fn compressHexColor(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (raw.len == 0 or raw[0] != '#') return unsafe { alloc.dupe(u8, raw) };
    const lc = try toLowerAlloc(alloc, raw);
    if (lc.len == 7) {
        if (lc[1] == lc[2] and lc[3] == lc[4] and lc[5] == lc[6]) {
            let short = try unsafe { alloc.alloc(u8, 4) };
            short[0] = '#';
            short[1] = lc[1];
            short[2] = lc[3];
            short[3] = lc[5];
            unsafe { alloc.free(lc); }
            if (strEq(short, "#f00")) {
                unsafe { alloc.free(short); }
                return unsafe { alloc.dupe(u8, "red") };
            }
            return short;
        }
        for (nc of SHORT_NAMED_COLORS) {
            if (strEq(lc, nc.hex) and nc.name.len < lc.len) {
                unsafe { alloc.free(lc); }
                return unsafe { alloc.dupe(u8, nc.name) };
            }
        }
        for (nc of EXTRA_NAMED_COLORS) {
            if (strEq(lc, nc.hex) and nc.name.len < lc.len) {
                unsafe { alloc.free(lc); }
                return unsafe { alloc.dupe(u8, nc.name) };
            }
        }
        return lc;
    }
    if (lc.len == 4 and strEq(lc, "#f00")) {
        unsafe { alloc.free(lc); }
        return unsafe { alloc.dupe(u8, "red") };
    }
    if (lc.len == 9 and lc[7] == 'f' and lc[8] == 'f') {
        const rgb6 = try unsafe { alloc.dupe(u8, lc[0..7]) };
        unsafe { alloc.free(lc); }
        defer { unsafe { alloc.free(rgb6); } }
        return compressHexColor(alloc, rgb6);
    }
    return lc;
}

pub fn compressNamedColor(alloc: std.mem.Allocator, word: []const u8): !([]u8)? {
    for (nc of SHORT_NAMED_COLORS) {
        if (eqIgnoreCase(word, nc.name)) {
            if (nc.hex.len < nc.name.len) return try unsafe { alloc.dupe(u8, nc.hex) };
            return try unsafe { alloc.dupe(u8, nc.name) };
        }
    }
    for (nc of EXTRA_NAMED_COLORS) {
        if (eqIgnoreCase(word, nc.name)) {
            if (nc.hex.len < nc.name.len) return try unsafe { alloc.dupe(u8, nc.hex) };
            return try unsafe { alloc.dupe(u8, nc.name) };
        }
    }
    return null;
}

fn clampByte(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(@round(v));
}

fn parseColorChannel(tok: []const u8): f64? {
    const t = trim(tok);
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        const pct = std.fmt.parseFloat(f64, t[0 .. t.len - 1]) catch return null;
        return pct * 2.55;
    }
    return std.fmt.parseFloat(f64, t) catch null;
}

pub fn compressRgbFunction(alloc: std.mem.Allocator, fn_name: []const u8, args_str: []const u8): !([]u8)? {
    let parts: [4][]const u8 = .{ "", "", "", "" };
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, args_str, ',');
    while (seg := it.next()) {
        if (count >= 4) return null;
        parts[count] = trim(seg);
        count += 1;
    }
    if (eqIgnoreCase(fn_name, "rgb") and count == 3) {
        const r = parseColorChannel(parts[0]) orelse return null;
        const g = parseColorChannel(parts[1]) orelse return null;
        const b = parseColorChannel(parts[2]) orelse return null;
        const hex = try std.fmt.allocPrint(alloc, "#{x:0>2}{x:0>2}{x:0>2}", .{ clampByte(r), clampByte(g), clampByte(b) });
        defer { unsafe { alloc.free(hex); } }
        return try compressHexColor(alloc, hex);
    }
    if (eqIgnoreCase(fn_name, "rgba") and count == 4) {
        const r = parseColorChannel(parts[0]) orelse return null;
        const g = parseColorChannel(parts[1]) orelse return null;
        const b = parseColorChannel(parts[2]) orelse return null;
        const a = std.fmt.parseFloat(f64, parts[3]) catch return null;
        if (a <= 0.0 and r == 0.0 and g == 0.0 and b == 0.0) {
            return try unsafe { alloc.dupe(u8, "transparent") };
        }
        if (a >= 1.0) {
            const hex = try std.fmt.allocPrint(alloc, "#{x:0>2}{x:0>2}{x:0>2}", .{ clampByte(r), clampByte(g), clampByte(b) });
            defer { unsafe { alloc.free(hex); } }
            return try compressHexColor(alloc, hex);
        }
        const a_str = try compressNumber(alloc, parts[3]);
        defer { unsafe { alloc.free(a_str); } }
        return try std.fmt.allocPrint(alloc, "rgba({d},{d},{d},{s})", .{ clampByte(r), clampByte(g), clampByte(b), a_str });
    }
    return null;
}

pub fn compressNumber(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let s = raw;
    let neg = false;
    if (s.len > 0 and s[0] == '+') {
        s = s[1..];
    } else if (s.len > 0 and s[0] == '-') {
        neg = true;
        s = s[1..];
    }
    let int_part = s;
    let frac_part: []const u8 = "";
    const dot = std.mem.indexOfScalar(u8, s, '.');
    if (dot != null) {
        int_part = s[0..dot.?];
        frac_part = s[dot.? + 1 ..];
    }
    while (int_part.len > 1 and int_part[0] == '0') int_part = int_part[1..];
    while (frac_part.len > 0 and frac_part[frac_part.len - 1] == '0') frac_part = frac_part[0 .. frac_part.len - 1];

    const is_zero = (int_part.len == 0 or strEq(int_part, "0")) and frac_part.len == 0;
    if (is_zero) return unsafe { alloc.dupe(u8, "0") };

    let out = OwnedBytes.init(alloc);
    if (neg) try out.appendByte('-');
    if (frac_part.len > 0) {
        if (int_part.len > 0 and !strEq(int_part, "0")) {
            try out.appendSlice(int_part);
        }
        try out.appendByte('.');
        try out.appendSlice(frac_part);
    } else {
        try out.appendSlice(int_part);
    }
    return out.toOwnedSlice();
}

fn isRemovableZeroUnit(unit: []const u8): bool {
    return eqIgnoreCase(unit, "px") or
        eqIgnoreCase(unit, "em") or
        eqIgnoreCase(unit, "rem") or
        eqIgnoreCase(unit, "ex") or
        eqIgnoreCase(unit, "ch") or
        eqIgnoreCase(unit, "pt") or
        eqIgnoreCase(unit, "pc") or
        eqIgnoreCase(unit, "cm") or
        eqIgnoreCase(unit, "mm") or
        eqIgnoreCase(unit, "in") or
        eqIgnoreCase(unit, "vw") or
        eqIgnoreCase(unit, "vh") or
        eqIgnoreCase(unit, "vmin") or
        eqIgnoreCase(unit, "vmax");
}

pub fn compressDimensionToken(alloc: std.mem.Allocator, tok: []const u8): ![]u8 {
    let i: usize = 0;
    if (i < tok.len and (tok[i] == '+' or tok[i] == '-')) i += 1;
    let saw_digit = false;
    while (i < tok.len and isDigit(tok[i])) { i += 1; saw_digit = true; }
    if (i < tok.len and tok[i] == '.') {
        i += 1;
        while (i < tok.len and isDigit(tok[i])) { i += 1; saw_digit = true; }
    }
    if (!saw_digit) return unsafe { alloc.dupe(u8, tok) };
    const num_part = tok[0..i];
    const unit_part = tok[i..];
    const cnum = try compressNumber(alloc, num_part);
    if (unit_part.len == 0) return cnum;
    if (strEq(cnum, "0") and isRemovableZeroUnit(unit_part)) {
        return cnum;
    }
    const unit_lc = try toLowerAlloc(alloc, unit_part);
    defer { unsafe { alloc.free(unit_lc); } }
    defer { unsafe { alloc.free(cnum); } }
    return std.mem.concat(alloc, u8, &.{ cnum, unit_lc });
}

fn isSafeUnquotedUrl(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (isSpace(c) or c == '"' or c == '\'' or c == '(' or c == ')' or c == '\\') return false;
    }
    return true;
}

pub fn compressUrlFunction(alloc: std.mem.Allocator, args_str: []const u8): ![]u8 {
    const t = trim(args_str);
    if (t.len >= 2 and ((t[0] == '"' and t[t.len - 1] == '"') or (t[0] == '\'' and t[t.len - 1] == '\''))) {
        const inner = t[1 .. t.len - 1];
        if (isSafeUnquotedUrl(inner)) {
            return std.fmt.allocPrint(alloc, "url({s})", .{inner});
        }
    }
    return std.fmt.allocPrint(alloc, "url({s})", .{t});
}

fn splitValueTokens(alloc: std.mem.Allocator, val: []const u8): ![][]const u8 {
    let toks = ManagedVec<[]const u8>.init(alloc);
    let i: usize = 0;
    while (i < val.len) {
        while (i < val.len and isSpace(val[i])) i += 1;
        if (i >= val.len) break;
        const start = i;
        let paren: usize = 0;
        let quote: u8 = 0;
        while (i < val.len) {
            const c = val[i];
            if (quote != 0) {
                if (c == '\\' and i + 1 < val.len) { i += 2; continue; }
                if (c == quote) quote = 0;
                i += 1;
                continue;
            }
            if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
            if (c == '(') { paren += 1; i += 1; continue; }
            if (c == ')') { if (paren > 0) paren -= 1; i += 1; continue; }
            if (paren == 0 and isSpace(c)) break;
            if (paren == 0 and (c == ',' or c == '/')) {
                if (i == start) i += 1;
                break;
            }
            i += 1;
        }
        try toks.push(val[start..i]);
    }
    return toks.toOwnedSlice(alloc);
}

fn compressSingleToken(alloc: std.mem.Allocator, tok: []const u8, prop: []const u8): ![]u8 {
    if (tok.len == 0) return unsafe { alloc.dupe(u8, "") };
    if (tok[0] == '#') return shortestRepresentationForHex(alloc, tok);

    const lp = std.mem.indexOfScalar(u8, tok, '(');
    if (lp != null and tok[tok.len - 1] == ')') {
        const fname = tok[0..lp.?];
        const fargs = tok[lp.? + 1 .. tok.len - 1];
        if (eqIgnoreCase(fname, "url")) return compressUrlFunction(alloc, fargs);
        if (eqIgnoreCase(fname, "rgb") or eqIgnoreCase(fname, "rgba")) {
            const c = try compressRgbFunction(alloc, fname, fargs);
            if (c != null) return c.?;
        }
        if (eqIgnoreCase(fname, "hsl") or eqIgnoreCase(fname, "hsla")) {
            const c = try compressHslFunction(alloc, fname, fargs);
            if (c != null) return c.?;
        }
        return unsafe { alloc.dupe(u8, tok) };
    }

    if (isDigit(tok[0]) or ((tok[0] == '.' or tok[0] == '-' or tok[0] == '+') and tok.len > 1 and (isDigit(tok[1]) or tok[1] == '.'))) {
        if (!strEq(prop, "z-index") and !strEq(prop, "flex") and !strEq(prop, "line-height")) {
            return compressDimensionToken(alloc, tok);
        }
        return compressNumber(alloc, tok);
    }

    if (isAlpha(tok[0])) {
        const is_color_prop = strEq(prop, "color") or
            strEq(prop, "background") or
            strEq(prop, "background-color") or
            startsWith(prop, "border") or
            strEq(prop, "outline") or
            strEq(prop, "outline-color") or
            strEq(prop, "fill") or
            strEq(prop, "stroke") or
            strEq(prop, "box-shadow") or
            strEq(prop, "text-shadow");
        if (is_color_prop) {
            const nc = try shortestRepresentationForName(alloc, tok);
            if (nc != null) return nc.?;
        }
    }
    return unsafe { alloc.dupe(u8, tok) };
}

pub fn compressFourSided(alloc: std.mem.Allocator, toks: []const []const u8): !([]u8)? {
    if (toks.len < 2 or toks.len > 4) return null;
    for (t of toks) {
        if (strEq(t, ",") or strEq(t, "/")) return null;
    }
    let a = toks[0];
    let b = toks[1];
    let c = if (toks.len >= 3) toks[2] else a;
    let d = if (toks.len == 4) toks[3] else b;

    if (strEq(a, b) and strEq(b, c) and strEq(c, d)) {
        return try unsafe { alloc.dupe(u8, a) };
    }
    if (strEq(a, c) and strEq(b, d)) {
        return try std.fmt.allocPrint(alloc, "{s} {s}", .{ a, b });
    }
    if (strEq(b, d)) {
        return try std.fmt.allocPrint(alloc, "{s} {s} {s}", .{ a, b, c });
    }
    return try std.fmt.allocPrint(alloc, "{s} {s} {s} {s}", .{ a, b, c, d });
}

pub fn compressDeclarationValue(alloc: std.mem.Allocator, prop: []const u8, val: []const u8): ![]u8 {
    if (startsWith(prop, "--")) return unsafe { alloc.dupe(u8, val) };

    if (strEq(prop, "font-weight")) {
        if (eqIgnoreCase(val, "normal")) return unsafe { alloc.dupe(u8, "400") };
        if (eqIgnoreCase(val, "bold")) return unsafe { alloc.dupe(u8, "700") };
    }
    if (strEq(prop, "border") or strEq(prop, "border-top") or strEq(prop, "border-right") or strEq(prop, "border-bottom") or strEq(prop, "border-left") or strEq(prop, "outline")) {
        if (eqIgnoreCase(val, "none")) return unsafe { alloc.dupe(u8, "0") };
    }
    if (strEq(prop, "background")) {
        if (eqIgnoreCase(val, "none") or eqIgnoreCase(val, "transparent")) return unsafe { alloc.dupe(u8, "0 0") };
    }

    const raw_toks = try splitValueTokens(alloc, val);
    defer { unsafe { alloc.free(raw_toks); } }
    if (raw_toks.len == 0) return unsafe { alloc.dupe(u8, val) };

    let comp_toks = try unsafe { alloc.alloc([]const u8, raw_toks.len) };
    for (i of 0..raw_toks.len) {
        comp_toks[i] = try compressSingleToken(alloc, raw_toks[i], prop);
    }

    if (strEq(prop, "margin") or strEq(prop, "padding") or strEq(prop, "border-width") or strEq(prop, "border-style")) {
        const collapsed = try compressFourSided(alloc, comp_toks);
        if (collapsed != null) {
            unsafe { alloc.free(comp_toks); }
            return collapsed.?;
        }
    }

    let out = OwnedBytes.init(alloc);
    for (i of 0..comp_toks.len) {
        const tok = comp_toks[i];
        if (i > 0) {
            const prev = comp_toks[i - 1];
            if (!strEq(tok, ",") and !strEq(prev, ",") and !strEq(tok, "/") and !strEq(prev, "/")) {
                try out.appendByte(' ');
            }
        }
        try out.appendSlice(tok);
    }
    unsafe { alloc.free(comp_toks); }
    return out.toOwnedSlice();
}

pub fn compressAttributeSelector(alloc: std.mem.Allocator, sel: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < sel.len) {
        if (sel[i] == '[') {
            const close = std.mem.indexOfScalarPos(u8, sel, i + 1, ']');
            if (close != null) {
                const inside = sel[i + 1 .. close.?];
                const eq_pos = std.mem.indexOfScalar(u8, inside, '=');
                if (eq_pos != null) {
                    const lhs = trim(inside[0 .. eq_pos.? + 1]);
                    const rhs = trim(inside[eq_pos.? + 1 ..]);
                    if (rhs.len >= 2 and ((rhs[0] == '"' and rhs[rhs.len - 1] == '"') or (rhs[0] == '\'' and rhs[rhs.len - 1] == '\''))) {
                        const inner = rhs[1 .. rhs.len - 1];
                        let safe = inner.len > 0 and !isDigit(inner[0]);
                        for (c of inner) {
                            if (!isAlnum(c) and c != '-' and c != '_') { safe = false; break; }
                        }
                        if (safe) {
                            try out.appendByte('[');
                            try out.appendSlice(lhs);
                            try out.appendSlice(inner);
                            try out.appendByte(']');
                            i = close.? + 1;
                            continue;
                        }
                    }
                }
            }
        }
        try out.appendByte(sel[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}

pub fn replacePassNodes(alloc: std.mem.Allocator, nodes: *[]CssNode, in_keyframes: bool): !void {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        switch (nodes[i].kind) {
            .comment => {},
            .rule => {
                for (si of 0..nodes[i].selectors.len) {
                    if (nodes[i].selectors[si].removed) continue;
                    if (in_keyframes) {
                        if (eqIgnoreCase(nodes[i].selectors[si].raw, "from")) {
                            nodes[i].selectors[si].raw = "0%";
                        } else if (strEq(nodes[i].selectors[si].raw, "100%")) {
                            nodes[i].selectors[si].raw = "to";
                        }
                    } else {
                        nodes[i].selectors[si].raw = try compressAttributeSelector(alloc, nodes[i].selectors[si].raw);
                    }
                }
                for (di of 0..nodes[i].declarations.len) {
                    if (nodes[i].declarations[di].removed) continue;
                    nodes[i].declarations[di].value = try compressDeclarationValue(
                        alloc,
                        nodes[i].declarations[di].property,
                        nodes[i].declarations[di].value,
                    );
                }
            },
            .atrule => {
                const is_kf = eqIgnoreCase(nodes[i].at_name, "keyframes") or
                    eqIgnoreCase(nodes[i].at_name, "-webkit-keyframes") or
                    eqIgnoreCase(nodes[i].at_name, "-moz-keyframes");
                if (nodes[i].children.len > 0) {
                    try replacePassNodes(alloc, nodes[i].children, is_kf);
                }
                for (di of 0..nodes[i].declarations.len) {
                    if (nodes[i].declarations[di].removed) continue;
                    nodes[i].declarations[di].value = try compressDeclarationValue(
                        alloc,
                        nodes[i].declarations[di].property,
                        nodes[i].declarations[di].value,
                    );
                }
            },
        }
    }
}

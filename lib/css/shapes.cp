// lib/css/shapes.cp
// Pure Safe CP Strict-RAII CSS Basic Shapes Level 1 & Level 2 Parser, Validator & Normalizer.
// Zero FFI, Zero unsafe, Zero raw allocator calls, 0-leak RAII ownership.
//
// Supported shapes (CSS Shapes 1/2 & CSS Motion Path):
//   inset(), circle(), ellipse(), polygon(), path(), rect(), xywh(), shape(), ray()
//   plus optional <geometry-box> reference box (border-box, padding-box, content-box,
//   margin-box, fill-box, stroke-box, view-box).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

// ============================================================================
// 1. Public Error, Enums & RAII Structs
// ============================================================================

pub err BasicShapeError {
    EmptyInput,
    InvalidSyntax,
    UnclosedParen,
    UnclosedQuote,
    InvalidFunction,
    InvalidArgumentCount,
    InvalidLengthPercentage,
    NegativeRadius,
    InvalidKeyword,
    InvalidPosition,
    InvalidFillRule,
    InvalidPolygonPoints,
    InvalidPathData,
    InvalidShapeCommand,
    InvalidRaySyntax,
    InvalidReferenceBox,
    TrailingTokens,
    OutOfMemory,
}

pub enum BasicShapeKind: u8 {
    Inset = 0,
    Circle = 1,
    Ellipse = 2,
    Polygon = 3,
    Path = 4,
    Rect = 5,
    Xywh = 6,
    Shape = 7,
    Ray = 8,
}

pub enum ShapeFillRule: u8 {
    NonZero = 0,
    EvenOdd = 1,
}

/// Owned 2D coordinate pair for `polygon()` vertices.
pub struct BasicShapePoint {
    pub x: OwnedBytes,
    pub y: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, x: []const u8, y: []const u8): BasicShapePoint! {
        let bx = OwnedBytes.fromSlice(alloc, x)?;
        let by = OwnedBytes.fromSlice(alloc, y)?;
        return BasicShapePoint{
            x: move bx,
            y: move by,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.x.deinit();
        _.y.deinit();
    }
}

/// Complete parsed representation of a CSS `<basic-shape>` (plus optional `<geometry-box>`).
pub struct ParsedBasicShape {
    pub kind: BasicShapeKind = .Inset,
    pub fill_rule: ShapeFillRule = .NonZero,
    pub has_explicit_fill_rule: bool = false,
    pub trbl: [4]OwnedBytes,
    pub round_radii: OwnedBytes,
    pub radius_x: OwnedBytes,
    pub radius_y: OwnedBytes,
    pub center_x: OwnedBytes,
    pub center_y: OwnedBytes,
    pub has_position: bool = false,
    pub points: ManagedVec<BasicShapePoint>,
    pub path_data: OwnedBytes,
    pub ray_angle: OwnedBytes,
    pub ray_size: OwnedBytes,
    pub ray_contain: bool = false,
    pub reference_box: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ParsedBasicShape {
        return ParsedBasicShape{
            kind: .Inset,
            fill_rule: .NonZero,
            has_explicit_fill_rule: false,
            trbl: [
                OwnedBytes.init(alloc),
                OwnedBytes.init(alloc),
                OwnedBytes.init(alloc),
                OwnedBytes.init(alloc),
            ],
            round_radii: OwnedBytes.init(alloc),
            radius_x: OwnedBytes.init(alloc),
            radius_y: OwnedBytes.init(alloc),
            center_x: OwnedBytes.init(alloc),
            center_y: OwnedBytes.init(alloc),
            has_position: false,
            points: ManagedVec<BasicShapePoint>.init(alloc),
            path_data: OwnedBytes.init(alloc),
            ray_angle: OwnedBytes.init(alloc),
            ray_size: OwnedBytes.init(alloc),
            ray_contain: false,
            reference_box: OwnedBytes.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.trbl[0].deinit();
        _.trbl[1].deinit();
        _.trbl[2].deinit();
        _.trbl[3].deinit();
        _.round_radii.deinit();
        _.radius_x.deinit();
        _.radius_y.deinit();
        _.center_x.deinit();
        _.center_y.deinit();
        let i: usize = 0;
        while (i < _.points.len) : (i += 1) {
            _.points.items[i].deinit();
        }
        _.points.deinit();
        _.path_data.deinit();
        _.ray_angle.deinit();
        _.ray_size.deinit();
        _.reference_box.deinit();
    }
}

// ============================================================================
// 2. Pure-Slice Lexical, Unit & Syntax Helpers
// ============================================================================

fn bsIsWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn bsToLowerByte(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') c + 32 else c;
}

fn bsTrimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && bsIsWs(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && bsIsWs(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn bsEqlCI(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (bsToLowerByte(a[i]) != bsToLowerByte(b[i])) return false;
    }
    return true;
}

fn bsStartsWithCI(s: []const u8, pfx: []const u8): bool {
    if (s.len < pfx.len) return false;
    return bsEqlCI(s[0..pfx.len], pfx);
}

fn bsAppendLower(out: *OwnedBytes, s: []const u8)! {
    out.reserve(s.len)?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out.appendByte(bsToLowerByte(s[i]))?;
    }
}

fn findMatchingParen(s: []const u8, open_idx: usize): usize? {
    if (open_idx >= s.len || s[open_idx] != '(') return null;
    let depth: i32 = 1;
    let q: u8 = 0;
    let i = open_idx + 1;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (q != 0) {
            if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (ch == q) q = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { q = ch; continue; }
        if (ch == '(') {
            depth += 1;
        } else if (ch == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn hasBalancedParensAndQuotes(s: []const u8): bool {
    let depth: i32 = 0;
    let q: u8 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (q != 0) {
            if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (ch == q) q = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { q = ch; continue; }
        if (ch == '(') depth += 1
        else if (ch == ')') { depth -= 1; if (depth < 0) return false; }
    }
    return q == 0 && depth == 0;
}

/// Zero-alloc iterator for top-level whitespace-separated tokens (isolating `/`).
struct TokenCursor {
    src: []const u8,
    pos: usize = 0,
    isolate_slash: bool = true,

    pub fn next(*_): ([]const u8)? {
        while (_.pos < _.src.len && bsIsWs(_.src[_.pos])) : (_.pos += 1) {}
        if (_.pos >= _.src.len) return null;
        if (_.isolate_slash && _.src[_.pos] == '/') {
            const p = _.pos;
            _.pos += 1;
            return _.src[p .. p + 1];
        }
        const start = _.pos;
        let depth: i32 = 0;
        let q: u8 = 0;
        while (_.pos < _.src.len) : (_.pos += 1) {
            const ch = _.src[_.pos];
            if (q != 0) {
                if (ch == '\\' && _.pos + 1 < _.src.len) { _.pos += 1; continue; }
                if (ch == q) {
                    q = 0;
                    if (depth == 0 && _.src[start] == ch && _.pos > start) {
                        _.pos += 1;
                        break;
                    }
                }
                continue;
            }
            if (ch == '"' || ch == '\'') {
                if (depth == 0 && _.pos > start) break;
                q = ch;
                continue;
            }
            if (ch == '(') { depth += 1; continue; }
            if (ch == ')') {
                if (depth > 0) depth -= 1;
                if (depth == 0) { _.pos += 1; break; }
                continue;
            }
            if (depth == 0) {
                if (bsIsWs(ch)) break;
                if (_.isolate_slash && ch == '/') break;
            }
        }
        return _.src[start.._.pos];
    }
}

/// Zero-alloc iterator for top-level comma-separated segments.
struct CommaCursor {
    src: []const u8,
    pos: usize = 0,
    done: bool = false,

    pub fn next(*_): ([]const u8)? {
        if (_.done) return null;
        const start = _.pos;
        let depth: i32 = 0;
        let q: u8 = 0;
        while (_.pos < _.src.len) : (_.pos += 1) {
            const ch = _.src[_.pos];
            if (q != 0) {
                if (ch == '\\' && _.pos + 1 < _.src.len) { _.pos += 1; continue; }
                if (ch == q) q = 0;
                continue;
            }
            if (ch == '"' || ch == '\'') { q = ch; continue; }
            if (ch == '(') depth += 1
            else if (ch == ')') { if (depth > 0) depth -= 1; }
            else if (ch == ',' && depth == 0) {
                const seg = bsTrimWs(_.src[start.._.pos]);
                _.pos += 1;
                return seg;
            }
        }
        _.done = true;
        return bsTrimWs(_.src[start..]);
    }
}

fn bsParseNumberPrefixEnd(s: []const u8): usize? {
    if (s.len == 0) return null;
    let i: usize = 0;
    if (s[i] == '+' || s[i] == '-') i += 1;
    let seen_digit = false;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) seen_digit = true;
    if (i < s.len && s[i] == '.') {
        i += 1;
        while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) seen_digit = true;
    }
    if (!seen_digit) return null;
    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        let j = i + 1;
        if (j < s.len && (s[j] == '+' || s[j] == '-')) j += 1;
        let exp_d = false;
        while (j < s.len && s[j] >= '0' && s[j] <= '9') : (j += 1) exp_d = true;
        if (exp_d) i = j;
    }
    return i;
}

fn bsIsZeroNumberStr(tok: []const u8): bool {
    const end = bsParseNumberPrefixEnd(tok) ?? return false;
    if (end != tok.len) return false;
    const v = std.fmt.parseFloat(f64, tok) catch return false;
    return v == 0.0;
}

fn bsIsMathFuncTok(tok: []const u8): bool {
    if (tok.len < 6 || tok[tok.len - 1] != ')') return false;
    const ok_pfx = bsStartsWithCI(tok, "calc(") || bsStartsWithCI(tok, "min(") ||
        bsStartsWithCI(tok, "max(") || bsStartsWithCI(tok, "clamp(");
    if (!ok_pfx) return false;
    const open = std.mem.indexOfScalar(u8, tok, '(') ?? return false;
    const close = findMatchingParen(tok, open) ?? return false;
    if (close + 1 != tok.len) return false;
    return bsTrimWs(tok[open + 1 .. close]).len > 0;
}

fn bsIsLengthUnit(u: []const u8): bool {
    return bsEqlCI(u, "px") || bsEqlCI(u, "em") || bsEqlCI(u, "rem") || bsEqlCI(u, "ex") ||
        bsEqlCI(u, "ch") || bsEqlCI(u, "vw") || bsEqlCI(u, "vh") || bsEqlCI(u, "vmin") ||
        bsEqlCI(u, "vmax") || bsEqlCI(u, "vi") || bsEqlCI(u, "vb") || bsEqlCI(u, "svw") ||
        bsEqlCI(u, "svh") || bsEqlCI(u, "lvw") || bsEqlCI(u, "lvh") || bsEqlCI(u, "dvw") ||
        bsEqlCI(u, "dvh") || bsEqlCI(u, "cm") || bsEqlCI(u, "mm") || bsEqlCI(u, "in") ||
        bsEqlCI(u, "pt") || bsEqlCI(u, "pc") || bsEqlCI(u, "q") || bsEqlCI(u, "lh") ||
        bsEqlCI(u, "rlh") || bsEqlCI(u, "cqw") || bsEqlCI(u, "cqh") || bsEqlCI(u, "cqi") ||
        bsEqlCI(u, "cqb") || bsEqlCI(u, "cqmin") || bsEqlCI(u, "cqmax");
}

fn isAngleUnit(u: []const u8): bool {
    return bsEqlCI(u, "deg") || bsEqlCI(u, "rad") || bsEqlCI(u, "grad") || bsEqlCI(u, "turn");
}

fn isValidLengthPct(tok: []const u8, allow_neg: bool): bool {
    if (bsIsMathFuncTok(tok)) return true;
    const end = bsParseNumberPrefixEnd(tok) ?? return false;
    const v = std.fmt.parseFloat(f64, tok[0..end]) catch return false;
    if (!std.math.isFinite(v)) return false;
    if (!allow_neg && v < 0.0) return false;
    const unit = tok[end..];
    if (unit.len == 0) return v == 0.0;
    return std.mem.eql(u8, unit, "%") || bsIsLengthUnit(unit);
}

fn isValidAngle(tok: []const u8): bool {
    if (bsIsMathFuncTok(tok)) return true;
    const end = bsParseNumberPrefixEnd(tok) ?? return false;
    const v = std.fmt.parseFloat(f64, tok[0..end]) catch return false;
    if (!std.math.isFinite(v)) return false;
    return isAngleUnit(tok[end..]);
}

fn isZeroAngleTok(tok: []const u8): bool {
    const end = bsParseNumberPrefixEnd(tok) ?? return false;
    if (!isAngleUnit(tok[end..])) return false;
    const v = std.fmt.parseFloat(f64, tok[0..end]) catch return false;
    return v == 0.0;
}

fn isValidGeometryBox(tok: []const u8): bool {
    return bsEqlCI(tok, "border-box") || bsEqlCI(tok, "padding-box") ||
        bsEqlCI(tok, "content-box") || bsEqlCI(tok, "margin-box") ||
        bsEqlCI(tok, "fill-box") || bsEqlCI(tok, "stroke-box") || bsEqlCI(tok, "view-box");
}

fn isShapeRadiusKw(tok: []const u8): bool {
    return bsEqlCI(tok, "closest-side") || bsEqlCI(tok, "farthest-side");
}

fn isValidShapeRadius(tok: []const u8): bool {
    return isShapeRadiusKw(tok) || isValidLengthPct(tok, false);
}

fn isRaySizeKw(tok: []const u8): bool {
    return bsEqlCI(tok, "closest-side") || bsEqlCI(tok, "closest-corner") ||
        bsEqlCI(tok, "farthest-side") || bsEqlCI(tok, "farthest-corner") || bsEqlCI(tok, "sides");
}

fn isHorizPosKw(tok: []const u8): bool {
    return bsEqlCI(tok, "left") || bsEqlCI(tok, "right");
}

fn isVertPosKw(tok: []const u8): bool {
    return bsEqlCI(tok, "top") || bsEqlCI(tok, "bottom");
}

fn isPosKeyword(tok: []const u8): bool {
    return isHorizPosKw(tok) || isVertPosKw(tok) || bsEqlCI(tok, "center");
}

fn appendNormLengthPct(out: *OwnedBytes, tok: []const u8)! {
    if (bsIsMathFuncTok(tok)) {
        out.appendSlice(tok)?;
        return;
    }
    if (bsIsZeroNumberStr(tok)) {
        out.appendSlice("0px")?;
        return;
    }
    bsAppendLower(out, tok)?;
}

fn appendCollapsed4Slices(out: *OwnedBytes, vals: [4][]const u8)! {
    const t = vals[0];
    const r = vals[1];
    const b = vals[2];
    const l = vals[3];
    if (std.mem.eql(u8, t, r) && std.mem.eql(u8, t, b) && std.mem.eql(u8, t, l)) {
        out.appendSlice(t)?;
    } else if (std.mem.eql(u8, t, b) && std.mem.eql(u8, r, l)) {
        out.appendSlice(t)?; out.appendByte(' ')?; out.appendSlice(r)?;
    } else if (std.mem.eql(u8, r, l)) {
        out.appendSlice(t)?; out.appendByte(' ')?; out.appendSlice(r)?; out.appendByte(' ')?; out.appendSlice(b)?;
    } else {
        out.appendSlice(t)?; out.appendByte(' ')?; out.appendSlice(r)?;
        out.appendByte(' ')?; out.appendSlice(b)?; out.appendByte(' ')?; out.appendSlice(l)?;
    }
}

fn isZeroRadiusStr(s: []const u8): bool {
    return std.mem.eql(u8, s, "0px") || std.mem.eql(u8, s, "0%");
}

// ============================================================================
// 3. Position Validation & Normalization (1~4 token CSS <position>)
// ============================================================================

fn validatePositionTokens(toks: []const []const u8): bool {
    if (toks.len == 0 || toks.len > 4) return false;
    if (toks.len == 1) {
        return isPosKeyword(toks[0]) || isValidLengthPct(toks[0], true);
    }
    if (toks.len == 2) {
        const t0 = toks[0];
        const t1 = toks[1];
        const k0 = isPosKeyword(t0);
        const k1 = isPosKeyword(t1);
        if (k0 && k1) {
            if (isHorizPosKw(t0) && isHorizPosKw(t1)) return false;
            if (isVertPosKw(t0) && isVertPosKw(t1)) return false;
            return true;
        }
        if (k0 && !k1) {
            if (isVertPosKw(t0)) return false;
            return isValidLengthPct(t1, true);
        }
        if (!k0 && k1) {
            if (isHorizPosKw(t1)) return false;
            return isValidLengthPct(t0, true);
        }
        return isValidLengthPct(t0, true) && isValidLengthPct(t1, true);
    }
    if (toks.len == 3) {
        // Forms: [edge offset edge] or [edge edge offset] or [center edge offset] or [edge offset center]
        const t0 = toks[0];
        const t1 = toks[1];
        const t2 = toks[2];
        if (bsEqlCI(t0, "center") && (isHorizPosKw(t1) || isVertPosKw(t1)) && isValidLengthPct(t2, true)) return true;
        if ((isHorizPosKw(t0) || isVertPosKw(t0)) && isValidLengthPct(t1, true) && bsEqlCI(t2, "center")) return true;
        if (isHorizPosKw(t0) && isValidLengthPct(t1, true) && isVertPosKw(t2)) return true;
        if (isVertPosKw(t0) && isValidLengthPct(t1, true) && isHorizPosKw(t2)) return true;
        if (isHorizPosKw(t0) && isVertPosKw(t1) && isValidLengthPct(t2, true)) return true;
        if (isVertPosKw(t0) && isHorizPosKw(t1) && isValidLengthPct(t2, true)) return true;
        return false;
    }
    // 4 tokens: [h-edge h-off v-edge v-off] or [v-edge v-off h-edge h-off]
    const h_first = isHorizPosKw(toks[0]) && isValidLengthPct(toks[1], true) &&
        isVertPosKw(toks[2]) && isValidLengthPct(toks[3], true);
    const v_first = isVertPosKw(toks[0]) && isValidLengthPct(toks[1], true) &&
        isHorizPosKw(toks[2]) && isValidLengthPct(toks[3], true);
    return h_first || v_first;
}

fn keywordToPct(tok: []const u8): []const u8 {
    if (bsEqlCI(tok, "left") || bsEqlCI(tok, "top")) return "0%";
    if (bsEqlCI(tok, "right") || bsEqlCI(tok, "bottom")) return "100%";
    return "50%";
}

fn writeEdgeOffset(out: *OwnedBytes, edge: []const u8, off: []const u8)! {
    out.clear();
    if (bsEqlCI(edge, "left") || bsEqlCI(edge, "top")) {
        appendNormLengthPct(out, off)?;
        return;
    }
    if (bsIsZeroNumberStr(off) || bsEqlCI(off, "0px") || bsEqlCI(off, "0%")) {
        out.appendSlice("100%")?;
        return;
    }
    bsAppendLower(out, edge)?;
    out.appendByte(' ')?;
    appendNormLengthPct(out, off)?;
}

fn parseAndNormalizePosition(toks: []const []const u8, out_x: *OwnedBytes, out_y: *OwnedBytes): bool! {
    if (!validatePositionTokens(toks)) return false;
    out_x.clear();
    out_y.clear();
    if (toks.len == 1) {
        const t0 = toks[0];
        if (isVertPosKw(t0)) {
            out_x.appendSlice("50%")?;
            out_y.appendSlice(keywordToPct(t0))?;
        } else if (isPosKeyword(t0)) {
            out_x.appendSlice(keywordToPct(t0))?;
            out_y.appendSlice("50%")?;
        } else {
            appendNormLengthPct(out_x, t0)?;
            out_y.appendSlice("50%")?;
        }
        return true;
    }
    if (toks.len == 2) {
        const t0 = toks[0];
        const t1 = toks[1];
        if (isVertPosKw(t0) || isHorizPosKw(t1)) {
            // swapped vertical first / horizontal second
            if (isPosKeyword(t1)) out_x.appendSlice(keywordToPct(t1))? else appendNormLengthPct(out_x, t1)?;
            if (isPosKeyword(t0)) out_y.appendSlice(keywordToPct(t0))? else appendNormLengthPct(out_y, t0)?;
        } else {
            if (isPosKeyword(t0)) out_x.appendSlice(keywordToPct(t0))? else appendNormLengthPct(out_x, t0)?;
            if (isPosKeyword(t1)) out_y.appendSlice(keywordToPct(t1))? else appendNormLengthPct(out_y, t1)?;
        }
        return true;
    }
    if (toks.len == 3) {
        const t0 = toks[0];
        const t1 = toks[1];
        const t2 = toks[2];
        if (bsEqlCI(t0, "center")) {
            if (isHorizPosKw(t1)) {
                writeEdgeOffset(out_x, t1, t2)?;
                out_y.appendSlice("50%")?;
            } else {
                out_x.appendSlice("50%")?;
                writeEdgeOffset(out_y, t1, t2)?;
            }
            return true;
        }
        if (bsEqlCI(t2, "center")) {
            if (isHorizPosKw(t0)) {
                writeEdgeOffset(out_x, t0, t1)?;
                out_y.appendSlice("50%")?;
            } else {
                out_x.appendSlice("50%")?;
                writeEdgeOffset(out_y, t0, t1)?;
            }
            return true;
        }
        if (isHorizPosKw(t0) && isVertPosKw(t2)) {
            writeEdgeOffset(out_x, t0, t1)?;
            out_y.appendSlice(keywordToPct(t2))?;
            return true;
        }
        if (isVertPosKw(t0) && isHorizPosKw(t2)) {
            out_x.appendSlice(keywordToPct(t2))?;
            writeEdgeOffset(out_y, t0, t1)?;
            return true;
        }
        if (isHorizPosKw(t0) && isVertPosKw(t1)) {
            out_x.appendSlice(keywordToPct(t0))?;
            writeEdgeOffset(out_y, t1, t2)?;
            return true;
        }
        // isVertPosKw(t0) && isHorizPosKw(t1)
        writeEdgeOffset(out_x, t1, t2)?;
        out_y.appendSlice(keywordToPct(t0))?;
        return true;
    }
    // 4 tokens
    if (isHorizPosKw(toks[0])) {
        writeEdgeOffset(out_x, toks[0], toks[1])?;
        writeEdgeOffset(out_y, toks[2], toks[3])?;
    } else {
        writeEdgeOffset(out_x, toks[2], toks[3])?;
        writeEdgeOffset(out_y, toks[0], toks[1])?;
    }
    return true;
}

// ============================================================================
// 4. `round <border-radius>` Validation & Normalization
// ============================================================================

fn validateRoundTokens(toks: []const []const u8): bool {
    if (toks.len == 0) return false;
    let slash_idx: usize? = null;
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        if (std.mem.eql(u8, toks[i], "/")) {
            if (slash_idx != null) return false;
            slash_idx = i;
        }
    }
    const h = toks[0 .. slash_idx ?? toks.len];
    if (h.len < 1 || h.len > 4) return false;
    let k: usize = 0;
    while (k < h.len) : (k += 1) {
        if (!isValidLengthPct(h[k], false)) return false;
    }
    if (si := slash_idx) {
        const v = toks[si + 1 ..];
        if (v.len < 1 || v.len > 4) return false;
        let m: usize = 0;
        while (m < v.len) : (m += 1) {
            if (!isValidLengthPct(v[m], false)) return false;
        }
    }
    return true;
}

fn expand4Bufs(alloc: std.mem.Allocator, toks: []const []const u8, dst: *[4]OwnedBytes)! {
    let n: usize = 0;
    while (n < toks.len) : (n += 1) {
        dst.*[n].clear();
        appendNormLengthPct(&dst.*[n], toks[n])?;
    }
    if (toks.len == 1) {
        dst.*[1].clear(); dst.*[1].appendSlice(dst.*[0].asSlice())?;
        dst.*[2].clear(); dst.*[2].appendSlice(dst.*[0].asSlice())?;
        dst.*[3].clear(); dst.*[3].appendSlice(dst.*[0].asSlice())?;
    } else if (toks.len == 2) {
        dst.*[2].clear(); dst.*[2].appendSlice(dst.*[0].asSlice())?;
        dst.*[3].clear(); dst.*[3].appendSlice(dst.*[1].asSlice())?;
    } else if (toks.len == 3) {
        dst.*[3].clear(); dst.*[3].appendSlice(dst.*[1].asSlice())?;
    }
    * = alloc;
}

fn normalizeRoundInto(alloc: std.mem.Allocator, toks: []const []const u8, out: *OwnedBytes): bool! {
    if (!validateRoundTokens(toks)) return false;
    let slash_idx: usize? = null;
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        if (std.mem.eql(u8, toks[i], "/")) { slash_idx = i; break; }
    }
    const h_toks = toks[0 .. slash_idx ?? toks.len];
    let h_bufs: [4]OwnedBytes = [
        OwnedBytes.init(alloc), OwnedBytes.init(alloc),
        OwnedBytes.init(alloc), OwnedBytes.init(alloc),
    ];
    defer { h_bufs[0].deinit(); h_bufs[1].deinit(); h_bufs[2].deinit(); h_bufs[3].deinit(); }
    expand4Bufs(alloc, h_toks, &h_bufs)?;

    let v_bufs: [4]OwnedBytes = [
        OwnedBytes.init(alloc), OwnedBytes.init(alloc),
        OwnedBytes.init(alloc), OwnedBytes.init(alloc),
    ];
    defer { v_bufs[0].deinit(); v_bufs[1].deinit(); v_bufs[2].deinit(); v_bufs[3].deinit(); }
    if (si := slash_idx) {
        expand4Bufs(alloc, toks[si + 1 ..], &v_bufs)?;
    } else {
        let k: usize = 0;
        while (k < 4) : (k += 1) v_bufs[k].appendSlice(h_bufs[k].asSlice())?;
    }

    // Omit round entirely when all radii are zero
    let all_zero = true;
    let k: usize = 0;
    while (k < 4) : (k += 1) {
        if (!isZeroRadiusStr(h_bufs[k].asSlice()) || !isZeroRadiusStr(v_bufs[k].asSlice())) {
            all_zero = false;
            break;
        }
    }
    out.clear();
    if (all_zero) return true;

    let hs = OwnedBytes.init(alloc);
    let vs = OwnedBytes.init(alloc);
    const h_arr: [4][]const u8 = [ h_bufs[0].asSlice(), h_bufs[1].asSlice(), h_bufs[2].asSlice(), h_bufs[3].asSlice() ];
    const v_arr: [4][]const u8 = [ v_bufs[0].asSlice(), v_bufs[1].asSlice(), v_bufs[2].asSlice(), v_bufs[3].asSlice() ];
    appendCollapsed4Slices(&hs, h_arr)?;
    appendCollapsed4Slices(&vs, v_arr)?;

    out.appendSlice(hs.asSlice())?;
    if (!std.mem.eql(u8, hs.asSlice(), vs.asSlice())) {
        out.appendSlice(" / ")?;
        out.appendSlice(vs.asSlice())?;
    }
    return true;
}

// ============================================================================
// 5. SVG Path Data Validation & Normalization (`path()`)
// ============================================================================

fn svgCmdArity(ch: u8): usize? {
    return switch (ch) {
        'Z', 'z' => 0,
        'H', 'h', 'V', 'v' => 1,
        'M', 'm', 'L', 'l', 'T', 't' => 2,
        'S', 's', 'Q', 'q' => 4,
        'C', 'c' => 6,
        'A', 'a' => 7,
        else => null,
    };
}

fn parseAndMaybeEmitSvgPath(raw_path: []const u8, out_opt: (*OwnedBytes)?): bool! {
    const trimmed = bsTrimWs(raw_path);
    if (trimmed.len == 0) return true;
    let i: usize = 0;
    let current_cmd: u8 = 0;
    let current_arity: usize = 0;
    let param_count: usize = 0;
    let saw_cmd = false;

    while (i < trimmed.len) {
        const ch = trimmed[i];
        if (bsIsWs(ch) || ch == ',') {
            i += 1;
            continue;
        }
        if (arity := svgCmdArity(ch)) {
            if (saw_cmd) {
                if (current_arity > 0 && (param_count == 0 || (param_count % current_arity) != 0)) {
                    return false;
                }
            } else {
                // First command in non-empty SVG path must be MoveTo (M/m)
                if (ch != 'M' && ch != 'm') return false;
            }
            saw_cmd = true;
            current_cmd = ch;
            current_arity = arity;
            param_count = 0;
            if (out := out_opt) {
                if (out.len > 0) out.appendByte(' ')?;
                out.appendByte(if (ch == 'z') 'Z' else ch)?;
            }
            i += 1;
            continue;
        }
        if (!saw_cmd || current_arity == 0) return false;
        // Arc flag handling (positions 3 and 4 within each 7-arg group of A/a)
        if ((current_cmd == 'A' || current_cmd == 'a') && ((param_count % 7) == 3 || (param_count % 7) == 4)) {
            if (ch == '0' || ch == '1') {
                if (out := out_opt) {
                    if (out.len > 0) out.appendByte(' ')?;
                    out.appendByte(ch)?;
                }
                param_count += 1;
                i += 1;
                continue;
            }
            return false;
        }
        const n_end = bsParseNumberPrefixEnd(trimmed[i..]) ?? return false;
        if (out := out_opt) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(trimmed[i .. i + n_end])?;
        }
        param_count += 1;
        i += n_end;
    }
    if (!saw_cmd) return false;
    if (current_arity > 0 && (param_count == 0 || (param_count % current_arity) != 0)) {
        return false;
    }
    return true;
}

fn unquoteCssString(tok: []const u8): ([]const u8)? {
    if (tok.len < 2) return null;
    const q = tok[0];
    if ((q != '"' && q != '\'') || tok[tok.len - 1] != q) return null;
    // Ensure no unescaped matching quote inside
    let i: usize = 1;
    while (i + 1 < tok.len) : (i += 1) {
        if (tok[i] == '\\' && i + 2 < tok.len) { i += 1; continue; }
        if (tok[i] == q) return null;
    }
    return tok[1 .. tok.len - 1];
}

// ============================================================================
// 6. `shape()` Command Validation & Normalization (CSS Shapes Level 2)
// ============================================================================

fn isHlineToKw(tok: []const u8): bool {
    return bsEqlCI(tok, "left") || bsEqlCI(tok, "right") || bsEqlCI(tok, "center") ||
        bsEqlCI(tok, "x-start") || bsEqlCI(tok, "x-end");
}

fn isVlineToKw(tok: []const u8): bool {
    return bsEqlCI(tok, "top") || bsEqlCI(tok, "bottom") || bsEqlCI(tok, "center") ||
        bsEqlCI(tok, "y-start") || bsEqlCI(tok, "y-end");
}

fn validateAndNormShapeCoord(alloc: std.mem.Allocator, toks: []const []const u8, is_by: bool, out_opt: (*OwnedBytes)?): bool! {
    if (is_by) {
        if (toks.len != 2) return false;
        if (!isValidLengthPct(toks[0], true) || !isValidLengthPct(toks[1], true)) return false;
        if (out := out_opt) {
            appendNormLengthPct(out, toks[0])?;
            out.appendByte(' ')?;
            appendNormLengthPct(out, toks[1])?;
        }
        return true;
    }
    if (!validatePositionTokens(toks)) return false;
    if (out := out_opt) {
        let px = OwnedBytes.init(alloc);
        let py = OwnedBytes.init(alloc);
        if (!parseAndNormalizePosition(toks, &px, &py)?) return false;
        out.appendSlice(px.asSlice())?;
        out.appendByte(' ')?;
        out.appendSlice(py.asSlice())?;
    }
    return true;
}

fn validateAndNormControlPoint(alloc: std.mem.Allocator, toks: []const []const u8, is_by: bool, out_opt: (*OwnedBytes)?): bool! {
    if (toks.len == 0) return false;
    // Optional trailing `from start|end|origin`
    let coord_end = toks.len;
    let has_from = false;
    let from_kw: []const u8 = "";
    if (toks.len >= 3 && bsEqlCI(toks[toks.len - 2], "from")) {
        const ref_k = toks[toks.len - 1];
        if (!bsEqlCI(ref_k, "start") && !bsEqlCI(ref_k, "end") && !bsEqlCI(ref_k, "origin")) return false;
        has_from = true;
        from_kw = ref_k;
        coord_end = toks.len - 2;
    }
    if (!validateAndNormShapeCoord(alloc, toks[0..coord_end], is_by, out_opt)?) return false;
    if (has_from) {
        if (out := out_opt) {
            // Omit default `from start` for relative (`by`) or `from origin` for absolute (`to`)
            const is_def = (is_by && bsEqlCI(from_kw, "start")) || (!is_by && bsEqlCI(from_kw, "origin"));
            if (!is_def) {
                out.appendSlice(" from ")?;
                bsAppendLower(out, from_kw)?;
            }
        }
    }
    return true;
}

fn validateOrNormShapeCmdSeg(alloc: std.mem.Allocator, seg: []const u8, out_opt: (*OwnedBytes)?): bool! {
    if (seg.len == 0) return false;
    let cur = TokenCursor{ src: seg, isolate_slash: true };
    let toks_buf: [24][]const u8 = undefined;
    let cnt: usize = 0;
    while (tk := cur.next()) {
        if (cnt >= 24) return false;
        toks_buf[cnt] = tk;
        cnt += 1;
    }
    if (cnt == 0) return false;
    const toks = toks_buf[0..cnt];
    const cmd = toks[0];

    if (bsEqlCI(cmd, "close")) {
        if (cnt != 1) return false;
        if (out := out_opt) out.appendSlice("close")?;
        return true;
    }

    if (cnt < 3) return false;
    const mode = toks[1];
    if (!bsEqlCI(mode, "to") && !bsEqlCI(mode, "by")) return false;
    const is_by = bsEqlCI(mode, "by");

    if (bsEqlCI(cmd, "move") || bsEqlCI(cmd, "line")) {
        if (out := out_opt) {
            bsAppendLower(out, cmd)?;
            out.appendByte(' ')?;
            bsAppendLower(out, mode)?;
            out.appendByte(' ')?;
        }
        return validateAndNormShapeCoord(alloc, toks[2..], is_by, out_opt)?;
    }

    if (bsEqlCI(cmd, "hline") || bsEqlCI(cmd, "vline")) {
        if (cnt != 3) return false;
        const val = toks[2];
        const valid = if (is_by)
            isValidLengthPct(val, true)
        else if (bsEqlCI(cmd, "hline"))
            (isValidLengthPct(val, true) || isHlineToKw(val))
        else
            (isValidLengthPct(val, true) || isVlineToKw(val));
        if (!valid) return false;
        if (out := out_opt) {
            bsAppendLower(out, cmd)?;
            out.appendByte(' ')?;
            bsAppendLower(out, mode)?;
            out.appendByte(' ')?;
            if (isValidLengthPct(val, true)) appendNormLengthPct(out, val)?
            else bsAppendLower(out, val)?;
        }
        return true;
    }

    if (bsEqlCI(cmd, "curve") || bsEqlCI(cmd, "smooth")) {
        let with_idx: usize? = null;
        let i: usize = 2;
        while (i < cnt) : (i += 1) {
            if (bsEqlCI(toks[i], "with")) {
                if (with_idx != null) return false;
                with_idx = i;
            }
        }
        if (bsEqlCI(cmd, "curve") && with_idx == null) return false;
        const end_toks = toks[2 .. with_idx ?? cnt];
        if (out := out_opt) {
            bsAppendLower(out, cmd)?;
            out.appendByte(' ')?;
            bsAppendLower(out, mode)?;
            out.appendByte(' ')?;
        }
        if (!validateAndNormShapeCoord(alloc, end_toks, is_by, out_opt)?) return false;
        if (wi := with_idx) {
            const w_toks = toks[wi + 1 ..];
            if (w_toks.len == 0) return false;
            let sl_idx: usize? = null;
            let k: usize = 0;
            while (k < w_toks.len) : (k += 1) {
                if (std.mem.eql(u8, w_toks[k], "/")) {
                    if (sl_idx != null) return false;
                    sl_idx = k;
                }
            }
            if (bsEqlCI(cmd, "smooth") && sl_idx != null) return false;
            if (out := out_opt) out.appendSlice(" with ")?;
            if (si := sl_idx) {
                if (!validateAndNormControlPoint(alloc, w_toks[0..si], is_by, out_opt)?) return false;
                if (out := out_opt) out.appendSlice(" / ")?;
                if (!validateAndNormControlPoint(alloc, w_toks[si + 1 ..], is_by, out_opt)?) return false;
            } else {
                if (!validateAndNormControlPoint(alloc, w_toks, is_by, out_opt)?) return false;
            }
        }
        return true;
    }

    if (bsEqlCI(cmd, "arc")) {
        let of_idx: usize? = null;
        let i: usize = 2;
        while (i < cnt) : (i += 1) {
            if (bsEqlCI(toks[i], "of")) {
                if (of_idx != null) return false;
                of_idx = i;
            }
        }
        const oi = of_idx ?? return false;
        if (oi + 1 >= cnt) return false;
        const end_toks = toks[2..oi];
        let end_buf = OwnedBytes.init(alloc);
        if (!validateAndNormShapeCoord(alloc, end_toks, is_by, if (out_opt != null) &end_buf else null)?) return false;

        let radii: [2][]const u8 = [ "", "" ];
        let r_cnt: usize = 0;
        let has_sweep = false;
        let is_cw = false;
        let has_size = false;
        let is_large = false;
        let has_rot = false;
        let rot_tok: []const u8 = "";

        let ai = oi + 1;
        while (ai < cnt) : (ai += 1) {
            const tk = toks[ai];
            if (bsEqlCI(tk, "cw") || bsEqlCI(tk, "ccw")) {
                if (has_sweep) return false;
                has_sweep = true;
                is_cw = bsEqlCI(tk, "cw");
            } else if (bsEqlCI(tk, "large") || bsEqlCI(tk, "small")) {
                if (has_size) return false;
                has_size = true;
                is_large = bsEqlCI(tk, "large");
            } else if (bsEqlCI(tk, "rotate")) {
                if (has_rot || ai + 1 >= cnt) return false;
                has_rot = true;
                ai += 1;
                if (!isValidAngle(toks[ai])) return false;
                rot_tok = toks[ai];
            } else if (isValidLengthPct(tk, true)) {
                if (r_cnt >= 2) return false;
                radii[r_cnt] = tk;
                r_cnt += 1;
            } else {
                return false;
            }
        }
        if (r_cnt == 0) return false;
        if (out := out_opt) {
            out.appendSlice("arc ")?;
            bsAppendLower(out, mode)?;
            out.appendByte(' ')?;
            out.appendSlice(end_buf.asSlice())?;
            out.appendSlice(" of ")?;
            appendNormLengthPct(out, radii[0])?;
            if (r_cnt == 2) {
                out.appendByte(' ')?;
                appendNormLengthPct(out, radii[1])?;
            }
            if (is_cw) out.appendSlice(" cw")?;
            if (is_large) out.appendSlice(" large")?;
            if (has_rot && !isZeroAngleTok(rot_tok)) {
                out.appendSlice(" rotate ")?;
                bsAppendLower(out, rot_tok)?;
            }
        }
        return true;
    }

    return false;
}

// ============================================================================
// 7. Top-Level Split: `<basic-shape>` + Optional `<geometry-box>`
// ============================================================================

struct ShapeInvocation {
    kind: BasicShapeKind,
    inner: []const u8,
    ref_box: []const u8,
}

fn matchShapeKind(name: []const u8): BasicShapeKind? {
    if (bsEqlCI(name, "inset")) return .Inset;
    if (bsEqlCI(name, "circle")) return .Circle;
    if (bsEqlCI(name, "ellipse")) return .Ellipse;
    if (bsEqlCI(name, "polygon")) return .Polygon;
    if (bsEqlCI(name, "path")) return .Path;
    if (bsEqlCI(name, "rect")) return .Rect;
    if (bsEqlCI(name, "xywh")) return .Xywh;
    if (bsEqlCI(name, "shape")) return .Shape;
    if (bsEqlCI(name, "ray")) return .Ray;
    return null;
}

fn splitShapeAndRefBox(raw: []const u8): ShapeInvocation ! BasicShapeError {
    const trimmed = bsTrimWs(raw);
    if (trimmed.len == 0) return BasicShapeError.EmptyInput;
    if (!hasBalancedParensAndQuotes(trimmed)) return BasicShapeError.UnclosedParen;

    let cur = TokenCursor{ src: trimmed, isolate_slash: false };
    let tok0 = cur.next() ?? return BasicShapeError.EmptyInput;
    let tok1_opt = cur.next();
    if (cur.next() != null) return BasicShapeError.TrailingTokens;

    let fn_tok: []const u8 = "";
    let ref_box: []const u8 = "";

    if (tok1 := tok1_opt) {
        if (std.mem.indexOfScalar(u8, tok0, '(') != null) {
            fn_tok = tok0;
            if (!isValidGeometryBox(tok1)) return BasicShapeError.InvalidReferenceBox;
            ref_box = tok1;
        } else if (std.mem.indexOfScalar(u8, tok1, '(') != null) {
            if (!isValidGeometryBox(tok0)) return BasicShapeError.InvalidReferenceBox;
            ref_box = tok0;
            fn_tok = tok1;
        } else {
            return BasicShapeError.InvalidFunction;
        }
    } else {
        fn_tok = tok0;
    }

    const open = std.mem.indexOfScalar(u8, fn_tok, '(') ?? return BasicShapeError.InvalidFunction;
    const close = findMatchingParen(fn_tok, open) ?? return BasicShapeError.UnclosedParen;
    if (close + 1 != fn_tok.len) return BasicShapeError.TrailingTokens;

    const fn_name = fn_tok[0..open];
    const kind = matchShapeKind(fn_name) ?? return BasicShapeError.InvalidFunction;
    return ShapeInvocation{
        kind: kind,
        inner: bsTrimWs(fn_tok[open + 1 .. close]),
        ref_box: ref_box,
    };
}

// ============================================================================
// 8. Public `parseBasicShape`
// ============================================================================

/// Strictly parses and validates a CSS `<basic-shape>` (with optional `<geometry-box>`).
pub fn parseBasicShape(alloc: std.mem.Allocator, raw: []const u8): ParsedBasicShape! {
    const inv = splitShapeAndRefBox(raw)?;
    let res = ParsedBasicShape.init(alloc);
    res.kind = inv.kind;
    if (inv.ref_box.len > 0) {
        bsAppendLower(&res.reference_box, inv.ref_box)?;
    }

    if (inv.kind == .Inset || inv.kind == .Rect || inv.kind == .Xywh) {
        let cur = TokenCursor{ src: inv.inner, isolate_slash: true };
        let all_toks = ManagedVec<[]const u8>.init(alloc);
        while (tk := cur.next()) all_toks.push(tk)?;
        if (all_toks.len == 0) return BasicShapeError.InvalidArgumentCount;

        let round_idx: usize? = null;
        let i: usize = 0;
        while (i < all_toks.len) : (i += 1) {
            if (bsEqlCI(all_toks.items[i], "round")) {
                if (round_idx != null) return BasicShapeError.InvalidSyntax;
                round_idx = i;
            }
        }
        const head = all_toks.items[0 .. round_idx ?? all_toks.len];
        if (inv.kind == .Inset) {
            if (head.len < 1 || head.len > 4) return BasicShapeError.InvalidArgumentCount;
            let k: usize = 0;
            while (k < head.len) : (k += 1) {
                if (!isValidLengthPct(head[k], true)) return BasicShapeError.InvalidLengthPercentage;
            }
            expand4Bufs(alloc, head, &res.trbl)?;
        } else if (inv.kind == .Rect) {
            if (head.len != 4) return BasicShapeError.InvalidArgumentCount;
            let k: usize = 0;
            while (k < 4) : (k += 1) {
                if (bsEqlCI(head[k], "auto")) {
                    res.trbl[k].appendSlice("auto")?;
                } else if (isValidLengthPct(head[k], true)) {
                    appendNormLengthPct(&res.trbl[k], head[k])?;
                } else {
                    return BasicShapeError.InvalidLengthPercentage;
                }
            }
        } else {
            // xywh(x y w h): w and h must be non-negative
            if (head.len != 4) return BasicShapeError.InvalidArgumentCount;
            if (!isValidLengthPct(head[0], true) || !isValidLengthPct(head[1], true)) {
                return BasicShapeError.InvalidLengthPercentage;
            }
            if (!isValidLengthPct(head[2], false) || !isValidLengthPct(head[3], false)) {
                return BasicShapeError.NegativeRadius;
            }
            let k: usize = 0;
            while (k < 4) : (k += 1) appendNormLengthPct(&res.trbl[k], head[k])?;
        }

        if (ri := round_idx) {
            const r_toks = all_toks.items[ri + 1 ..];
            if (!normalizeRoundInto(alloc, r_toks, &res.round_radii)?) {
                return BasicShapeError.InvalidSyntax;
            }
        }
        return res;
    }

    if (inv.kind == .Circle || inv.kind == .Ellipse) {
        let cur = TokenCursor{ src: inv.inner, isolate_slash: false };
        let toks = ManagedVec<[]const u8>.init(alloc);
        while (tk := cur.next()) toks.push(tk)?;

        let at_idx: usize? = null;
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            if (bsEqlCI(toks.items[i], "at")) {
                if (at_idx != null) return BasicShapeError.InvalidPosition;
                at_idx = i;
            }
        }
        const pre = toks.items[0 .. at_idx ?? toks.len];
        if (inv.kind == .Circle) {
            if (pre.len > 1) return BasicShapeError.InvalidArgumentCount;
            if (pre.len == 0) {
                res.radius_x.appendSlice("closest-side")?;
            } else {
                if (!isValidShapeRadius(pre[0])) {
                    return if (isValidLengthPct(pre[0], true)) BasicShapeError.NegativeRadius else BasicShapeError.InvalidLengthPercentage;
                }
                if (isShapeRadiusKw(pre[0])) bsAppendLower(&res.radius_x, pre[0])?
                else appendNormLengthPct(&res.radius_x, pre[0])?;
            }
        } else {
            if (pre.len != 0 && pre.len != 2) return BasicShapeError.InvalidArgumentCount;
            if (pre.len == 0) {
                res.radius_x.appendSlice("closest-side")?;
                res.radius_y.appendSlice("closest-side")?;
            } else {
                if (!isValidShapeRadius(pre[0]) || !isValidShapeRadius(pre[1])) {
                    return if (isValidLengthPct(pre[0], true) && isValidLengthPct(pre[1], true))
                        BasicShapeError.NegativeRadius
                    else
                        BasicShapeError.InvalidLengthPercentage;
                }
                if (isShapeRadiusKw(pre[0])) bsAppendLower(&res.radius_x, pre[0])?
                else appendNormLengthPct(&res.radius_x, pre[0])?;
                if (isShapeRadiusKw(pre[1])) bsAppendLower(&res.radius_y, pre[1])?
                else appendNormLengthPct(&res.radius_y, pre[1])?;
            }
        }

        if (ai := at_idx) {
            const pos_toks = toks.items[ai + 1 ..];
            if (!parseAndNormalizePosition(pos_toks, &res.center_x, &res.center_y)?) {
                return BasicShapeError.InvalidPosition;
            }
            res.has_position = true;
        }
        return res;
    }

    if (inv.kind == .Polygon) {
        if (inv.inner.len == 0) return BasicShapeError.InvalidPolygonPoints;
        let cc = CommaCursor{ src: inv.inner };
        let seg_idx: usize = 0;
        while (seg := cc.next()) {
            if (seg.len == 0) return BasicShapeError.InvalidPolygonPoints;
            let tc = TokenCursor{ src: seg, isolate_slash: false };
            let t0 = tc.next() ?? return BasicShapeError.InvalidPolygonPoints;
            let t1_opt = tc.next();
            if (tc.next() != null) return BasicShapeError.InvalidPolygonPoints;

            if (seg_idx == 0 && t1_opt == null) {
                if (bsEqlCI(t0, "nonzero")) {
                    res.fill_rule = .NonZero;
                    res.has_explicit_fill_rule = true;
                    seg_idx += 1;
                    continue;
                } else if (bsEqlCI(t0, "evenodd")) {
                    res.fill_rule = .EvenOdd;
                    res.has_explicit_fill_rule = true;
                    seg_idx += 1;
                    continue;
                } else {
                    return BasicShapeError.InvalidFillRule;
                }
            }
            const t1 = t1_opt ?? return BasicShapeError.InvalidPolygonPoints;
            if (!isValidLengthPct(t0, true) || !isValidLengthPct(t1, true)) {
                return BasicShapeError.InvalidLengthPercentage;
            }
            let bx = OwnedBytes.init(alloc);
            let by = OwnedBytes.init(alloc);
            appendNormLengthPct(&bx, t0)?;
            appendNormLengthPct(&by, t1)?;
            let pt = BasicShapePoint{ x: move bx, y: move by };
            res.points.reserve(1)?;
            res.points.appendAssumeCapacity(move pt);
            seg_idx += 1;
        }
        if (res.points.len == 0) return BasicShapeError.InvalidPolygonPoints;
        return res;
    }

    if (inv.kind == .Path) {
        if (inv.inner.len == 0) return BasicShapeError.InvalidPathData;
        let cc = CommaCursor{ src: inv.inner };
        let seg0 = cc.next() ?? return BasicShapeError.InvalidPathData;
        let seg1_opt = cc.next();
        if (cc.next() != null) return BasicShapeError.InvalidArgumentCount;

        let str_tok = seg0;
        if (seg1 := seg1_opt) {
            if (bsEqlCI(seg0, "nonzero")) {
                res.fill_rule = .NonZero;
                res.has_explicit_fill_rule = true;
            } else if (bsEqlCI(seg0, "evenodd")) {
                res.fill_rule = .EvenOdd;
                res.has_explicit_fill_rule = true;
            } else {
                return BasicShapeError.InvalidFillRule;
            }
            str_tok = seg1;
        }
        const raw_d = unquoteCssString(str_tok) ?? return BasicShapeError.UnclosedQuote;
        if (!parseAndMaybeEmitSvgPath(raw_d, &res.path_data)?) {
            return BasicShapeError.InvalidPathData;
        }
        return res;
    }

    if (inv.kind == .Shape) {
        if (inv.inner.len == 0) return BasicShapeError.InvalidShapeCommand;
        let cc = CommaCursor{ src: inv.inner };
        const seg0 = cc.next() ?? return BasicShapeError.InvalidShapeCommand;
        if (seg0.len == 0) return BasicShapeError.InvalidShapeCommand;

        // Parse first segment: `[nonzero | evenodd]? from <position>`
        let tc = TokenCursor{ src: seg0, isolate_slash: false };
        let s0_toks = ManagedVec<[]const u8>.init(alloc);
        while (tk := tc.next()) s0_toks.push(tk)?;
        if (s0_toks.len < 2) return BasicShapeError.InvalidShapeCommand;

        let from_idx: usize = 0;
        if (bsEqlCI(s0_toks.items[0], "nonzero")) {
            res.fill_rule = .NonZero;
            res.has_explicit_fill_rule = true;
            from_idx = 1;
        } else if (bsEqlCI(s0_toks.items[0], "evenodd")) {
            res.fill_rule = .EvenOdd;
            res.has_explicit_fill_rule = true;
            from_idx = 1;
        }
        if (from_idx >= s0_toks.len || !bsEqlCI(s0_toks.items[from_idx], "from")) {
            return BasicShapeError.InvalidShapeCommand;
        }
        const pos_toks = s0_toks.items[from_idx + 1 ..];
        if (!parseAndNormalizePosition(pos_toks, &res.center_x, &res.center_y)?) {
            return BasicShapeError.InvalidPosition;
        }
        res.has_position = true;

        let cmd_cnt: usize = 0;
        while (seg := cc.next()) {
            let cmd_buf = OwnedBytes.init(alloc);
            if (!validateOrNormShapeCmdSeg(alloc, seg, &cmd_buf)?) {
                return BasicShapeError.InvalidShapeCommand;
            }
            if (res.path_data.len > 0) res.path_data.appendSlice(", ")?;
            res.path_data.appendSlice(cmd_buf.asSlice())?;
            cmd_cnt += 1;
        }
        if (cmd_cnt == 0) return BasicShapeError.InvalidShapeCommand;
        return res;
    }

    // Ray: ray(<angle> [<ray-size>]? [contain]? [at <position>]?)
    let cur = TokenCursor{ src: inv.inner, isolate_slash: false };
    let toks = ManagedVec<[]const u8>.init(alloc);
    while (tk := cur.next()) toks.push(tk)?;
    if (toks.len == 0) return BasicShapeError.InvalidRaySyntax;

    let at_idx: usize? = null;
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        if (bsEqlCI(toks.items[i], "at")) {
            if (at_idx != null) return BasicShapeError.InvalidPosition;
            at_idx = i;
        }
    }
    const pre = toks.items[0 .. at_idx ?? toks.len];
    if (pre.len == 0 || pre.len > 3) return BasicShapeError.InvalidRaySyntax;

    let has_angle = false;
    let has_size = false;
    let has_contain = false;
    res.ray_size.appendSlice("closest-side")?;

    let k: usize = 0;
    while (k < pre.len) : (k += 1) {
        const tk = pre[k];
        if (bsEqlCI(tk, "contain")) {
            if (has_contain) return BasicShapeError.InvalidRaySyntax;
            has_contain = true;
            res.ray_contain = true;
        } else if (isRaySizeKw(tk)) {
            if (has_size) return BasicShapeError.InvalidRaySyntax;
            has_size = true;
            res.ray_size.clear();
            bsAppendLower(&res.ray_size, tk)?;
        } else if (isValidAngle(tk)) {
            if (has_angle) return BasicShapeError.InvalidRaySyntax;
            has_angle = true;
            bsAppendLower(&res.ray_angle, tk)?;
        } else {
            return BasicShapeError.InvalidRaySyntax;
        }
    }
    if (!has_angle) return BasicShapeError.InvalidRaySyntax;

    if (ai := at_idx) {
        const pos_toks = toks.items[ai + 1 ..];
        if (!parseAndNormalizePosition(pos_toks, &res.center_x, &res.center_y)?) {
            return BasicShapeError.InvalidPosition;
        }
        res.has_position = true;
    }
    return res;
}

// ============================================================================
// 9. Public Zero-Heap `isValidBasicShape`
// ============================================================================

/// Zero-heap-allocation validator for CSS `<basic-shape>` (with optional `<geometry-box>`).
pub fn isValidBasicShape(raw: []const u8): bool {
    const inv = splitShapeAndRefBox(raw) catch return false;

    if (inv.kind == .Inset || inv.kind == .Rect || inv.kind == .Xywh) {
        let cur = TokenCursor{ src: inv.inner, isolate_slash: true };
        let head_buf: [5][]const u8 = undefined;
        let head_cnt: usize = 0;
        let round_buf: [10][]const u8 = undefined;
        let round_cnt: usize = 0;
        let in_round = false;
        while (tk := cur.next()) {
            if (bsEqlCI(tk, "round")) {
                if (in_round) return false;
                in_round = true;
                continue;
            }
            if (!in_round) {
                if (head_cnt >= 5) return false;
                head_buf[head_cnt] = tk;
                head_cnt += 1;
            } else {
                if (round_cnt >= 10) return false;
                round_buf[round_cnt] = tk;
                round_cnt += 1;
            }
        }
        if (inv.kind == .Inset) {
            if (head_cnt < 1 || head_cnt > 4) return false;
            let k: usize = 0;
            while (k < head_cnt) : (k += 1) if (!isValidLengthPct(head_buf[k], true)) return false;
        } else if (inv.kind == .Rect) {
            if (head_cnt != 4) return false;
            let k: usize = 0;
            while (k < 4) : (k += 1) {
                if (!bsEqlCI(head_buf[k], "auto") && !isValidLengthPct(head_buf[k], true)) return false;
            }
        } else {
            if (head_cnt != 4) return false;
            if (!isValidLengthPct(head_buf[0], true) || !isValidLengthPct(head_buf[1], true)) return false;
            if (!isValidLengthPct(head_buf[2], false) || !isValidLengthPct(head_buf[3], false)) return false;
        }
        if (in_round && !validateRoundTokens(round_buf[0..round_cnt])) return false;
        return true;
    }

    if (inv.kind == .Circle || inv.kind == .Ellipse) {
        let cur = TokenCursor{ src: inv.inner, isolate_slash: false };
        let pre_buf: [3][]const u8 = undefined;
        let pre_cnt: usize = 0;
        let pos_buf: [5][]const u8 = undefined;
        let pos_cnt: usize = 0;
        let seen_at = false;
        while (tk := cur.next()) {
            if (bsEqlCI(tk, "at")) {
                if (seen_at) return false;
                seen_at = true;
                continue;
            }
            if (!seen_at) {
                if (pre_cnt >= 3) return false;
                pre_buf[pre_cnt] = tk;
                pre_cnt += 1;
            } else {
                if (pos_cnt >= 5) return false;
                pos_buf[pos_cnt] = tk;
                pos_cnt += 1;
            }
        }
        if (inv.kind == .Circle) {
            if (pre_cnt > 1) return false;
            if (pre_cnt == 1 && !isValidShapeRadius(pre_buf[0])) return false;
        } else {
            if (pre_cnt != 0 && pre_cnt != 2) return false;
            if (pre_cnt == 2 && (!isValidShapeRadius(pre_buf[0]) || !isValidShapeRadius(pre_buf[1]))) return false;
        }
        if (seen_at && !validatePositionTokens(pos_buf[0..pos_cnt])) return false;
        return true;
    }

    if (inv.kind == .Polygon) {
        if (inv.inner.len == 0) return false;
        let cc = CommaCursor{ src: inv.inner };
        let seg_idx: usize = 0;
        let pt_cnt: usize = 0;
        while (seg := cc.next()) {
            if (seg.len == 0) return false;
            let tc = TokenCursor{ src: seg, isolate_slash: false };
            const t0 = tc.next() ?? return false;
            const t1_opt = tc.next();
            if (tc.next() != null) return false;
            if (seg_idx == 0 && t1_opt == null) {
                if (!bsEqlCI(t0, "nonzero") && !bsEqlCI(t0, "evenodd")) return false;
                seg_idx += 1;
                continue;
            }
            const t1 = t1_opt ?? return false;
            if (!isValidLengthPct(t0, true) || !isValidLengthPct(t1, true)) return false;
            pt_cnt += 1;
            seg_idx += 1;
        }
        return pt_cnt > 0;
    }

    if (inv.kind == .Path) {
        if (inv.inner.len == 0) return false;
        let cc = CommaCursor{ src: inv.inner };
        const seg0 = cc.next() ?? return false;
        const seg1_opt = cc.next();
        if (cc.next() != null) return false;
        let str_tok = seg0;
        if (seg1 := seg1_opt) {
            if (!bsEqlCI(seg0, "nonzero") && !bsEqlCI(seg0, "evenodd")) return false;
            str_tok = seg1;
        }
        const raw_d = unquoteCssString(str_tok) ?? return false;
        return parseAndMaybeEmitSvgPath(raw_d, null) catch false;
    }

    if (inv.kind == .Shape) {
        if (inv.inner.len == 0) return false;
        let cc = CommaCursor{ src: inv.inner };
        const seg0 = cc.next() ?? return false;
        let tc = TokenCursor{ src: seg0, isolate_slash: false };
        let s0_buf: [7][]const u8 = undefined;
        let s0_cnt: usize = 0;
        while (tk := tc.next()) {
            if (s0_cnt >= 7) return false;
            s0_buf[s0_cnt] = tk;
            s0_cnt += 1;
        }
        if (s0_cnt < 2) return false;
        let from_idx: usize = 0;
        if (bsEqlCI(s0_buf[0], "nonzero") || bsEqlCI(s0_buf[0], "evenodd")) from_idx = 1;
        if (from_idx >= s0_cnt || !bsEqlCI(s0_buf[from_idx], "from")) return false;
        if (!validatePositionTokens(s0_buf[from_idx + 1 .. s0_cnt])) return false;

        let cmd_cnt: usize = 0;
        let dummy_buf: [1]u8 = [ 0 ];
        let fba = std.heap.FixedBufferAllocator.init(&dummy_buf);
        while (seg := cc.next()) {
            const ok = validateOrNormShapeCmdSeg(fba.allocator(), seg, null) catch false;
            if (!ok) return false;
            cmd_cnt += 1;
        }
        return cmd_cnt > 0;
    }

    // Ray
    let cur = TokenCursor{ src: inv.inner, isolate_slash: false };
    let pre_buf: [4][]const u8 = undefined;
    let pre_cnt: usize = 0;
    let pos_buf: [5][]const u8 = undefined;
    let pos_cnt: usize = 0;
    let seen_at = false;
    while (tk := cur.next()) {
        if (bsEqlCI(tk, "at")) {
            if (seen_at) return false;
            seen_at = true;
            continue;
        }
        if (!seen_at) {
            if (pre_cnt >= 4) return false;
            pre_buf[pre_cnt] = tk;
            pre_cnt += 1;
        } else {
            if (pos_cnt >= 5) return false;
            pos_buf[pos_cnt] = tk;
            pos_cnt += 1;
        }
    }
    if (pre_cnt == 0 || pre_cnt > 3) return false;
    let has_angle = false;
    let has_size = false;
    let has_contain = false;
    let k: usize = 0;
    while (k < pre_cnt) : (k += 1) {
        const tk = pre_buf[k];
        if (bsEqlCI(tk, "contain")) {
            if (has_contain) return false;
            has_contain = true;
        } else if (isRaySizeKw(tk)) {
            if (has_size) return false;
            has_size = true;
        } else if (isValidAngle(tk)) {
            if (has_angle) return false;
            has_angle = true;
        } else {
            return false;
        }
    }
    if (!has_angle) return false;
    if (seen_at && !validatePositionTokens(pos_buf[0..pos_cnt])) return false;
    return true;
}

// ============================================================================
// 10. Public `normalizeBasicShape` (CSS Shapes 1/2 WPT Canonical Serialization)
// ============================================================================

/// Parses and serializes a CSS `<basic-shape>` into its canonical CSS Shapes 1/2 WPT form.
pub fn normalizeBasicShape(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes! {
    let parsed = parseBasicShape(alloc, raw)?;
    let out = OwnedBytes.init(alloc);

    if (parsed.kind == .Inset) {
        out.appendSlice("inset(")?;
        const arr: [4][]const u8 = [
            parsed.trbl[0].asSlice(), parsed.trbl[1].asSlice(),
            parsed.trbl[2].asSlice(), parsed.trbl[3].asSlice(),
        ];
        appendCollapsed4Slices(&out, arr)?;
        if (parsed.round_radii.len > 0) {
            out.appendSlice(" round ")?;
            out.appendSlice(parsed.round_radii.asSlice())?;
        }
        out.appendByte(')')?;
    } else if (parsed.kind == .Rect || parsed.kind == .Xywh) {
        out.appendSlice(if (parsed.kind == .Rect) "rect(" else "xywh(")?;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (i > 0) out.appendByte(' ')?;
            out.appendSlice(parsed.trbl[i].asSlice())?;
        }
        if (parsed.round_radii.len > 0) {
            out.appendSlice(" round ")?;
            out.appendSlice(parsed.round_radii.asSlice())?;
        }
        out.appendByte(')')?;
    } else if (parsed.kind == .Circle) {
        out.appendSlice("circle(")?;
        const omit_r = std.mem.eql(u8, parsed.radius_x.asSlice(), "closest-side");
        if (!omit_r) {
            out.appendSlice(parsed.radius_x.asSlice())?;
        }
        if (parsed.has_position) {
            if (!omit_r) out.appendByte(' ')?;
            out.appendSlice("at ")?;
            out.appendSlice(parsed.center_x.asSlice())?;
            out.appendByte(' ')?;
            out.appendSlice(parsed.center_y.asSlice())?;
        }
        out.appendByte(')')?;
    } else if (parsed.kind == .Ellipse) {
        out.appendSlice("ellipse(")?;
        const omit_r = std.mem.eql(u8, parsed.radius_x.asSlice(), "closest-side") &&
            std.mem.eql(u8, parsed.radius_y.asSlice(), "closest-side");
        if (!omit_r) {
            out.appendSlice(parsed.radius_x.asSlice())?;
            out.appendByte(' ')?;
            out.appendSlice(parsed.radius_y.asSlice())?;
        }
        if (parsed.has_position) {
            if (!omit_r) out.appendByte(' ')?;
            out.appendSlice("at ")?;
            out.appendSlice(parsed.center_x.asSlice())?;
            out.appendByte(' ')?;
            out.appendSlice(parsed.center_y.asSlice())?;
        }
        out.appendByte(')')?;
    } else if (parsed.kind == .Polygon) {
        out.appendSlice("polygon(")?;
        if (parsed.fill_rule == .EvenOdd) {
            out.appendSlice("evenodd, ")?;
        }
        let i: usize = 0;
        while (i < parsed.points.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendSlice(parsed.points.items[i].x.asSlice())?;
            out.appendByte(' ')?;
            out.appendSlice(parsed.points.items[i].y.asSlice())?;
        }
        out.appendByte(')')?;
    } else if (parsed.kind == .Path) {
        out.appendSlice("path(")?;
        if (parsed.fill_rule == .EvenOdd) {
            out.appendSlice("evenodd, ")?;
        }
        out.appendByte('"')?;
        out.appendSlice(parsed.path_data.asSlice())?;
        out.appendSlice("\")")?;
    } else if (parsed.kind == .Shape) {
        out.appendSlice("shape(")?;
        if (parsed.fill_rule == .EvenOdd) {
            out.appendSlice("evenodd ")?;
        }
        out.appendSlice("from ")?;
        out.appendSlice(parsed.center_x.asSlice())?;
        out.appendByte(' ')?;
        out.appendSlice(parsed.center_y.asSlice())?;
        out.appendSlice(", ")?;
        out.appendSlice(parsed.path_data.asSlice())?;
        out.appendByte(')')?;
    } else {
        // Ray
        out.appendSlice("ray(")?;
        out.appendSlice(parsed.ray_angle.asSlice())?;
        if (parsed.ray_size.len > 0 && !std.mem.eql(u8, parsed.ray_size.asSlice(), "closest-side")) {
            out.appendByte(' ')?;
            out.appendSlice(parsed.ray_size.asSlice())?;
        }
        if (parsed.ray_contain) {
            out.appendSlice(" contain")?;
        }
        if (parsed.has_position) {
            out.appendSlice(" at ")?;
            out.appendSlice(parsed.center_x.asSlice())?;
            out.appendByte(' ')?;
            out.appendSlice(parsed.center_y.asSlice())?;
        }
        out.appendByte(')')?;
    }

    if (parsed.reference_box.len > 0) {
        out.appendByte(' ')?;
        out.appendSlice(parsed.reference_box.asSlice())?;
    }
    return out;
}

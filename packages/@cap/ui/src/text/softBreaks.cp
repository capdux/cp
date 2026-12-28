// Origin: Ported from _ref/blood/pkg/ui/text/soft_breaks.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Soft break opportunity scanner (URLs, emails, paths, numeric slashes) and UTF-8 / CJK soft wrapper.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { codepointWidth, isWhitespace, isWideChar } from "cap:unicode";
import { nextUtf8Cluster, utf8Scalar } from "./editCore.cp";

/// Scans additional soft break opportunities inside a word token (URLs, emails, paths).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SoftBreaks {
    end: usize = 0,
    link: bool = false,

    pub static fn init(): SoftBreaks { return SoftBreaks{}; }
    pub fn reset(*_) { _.end = 0; _.link = false; }

    pub fn at(*_, bytes: []const u8, lo: usize, pos: usize, hi: usize): bool {
        if (pos <= lo || pos >= hi || hi > bytes.len) return false;
        const left = bytes[pos - 1];
        const right = bytes[pos];
        if (right <= 32 || left <= 32) return false;
        if (left >= 'a' && left <= 'z' && right >= 'a' && right <= 'z') return false;
        if (pos >= _.end) {
            _.link = false;
            let i = pos - 1;
            while (i > lo && bytes[i - 1] > 32) { i -= 1; }
            while (i < hi && bytes[i] > 32) {
                if (bytes[i] == '@' || (bytes[i] == ':' && i + 2 < hi && bytes[i + 1] == '/' && bytes[i + 2] == '/')) {
                    _.link = true;
                }
                i += 1;
            }
            _.end = i;
        }
        if (_.link) {
            if (left == ':' || left == '=' || left == '&') return true;
            if (left == '/' && pos - lo >= 2 && bytes[pos - 2] == '/') return true;
            if (left == '-') return false;
            if (right == '/') return left != '/' && (pos + 1 == hi || bytes[pos + 1] != '/');
            return right == '?' || right == '&' || right == '=' || right == '#' || right == '%' ||
                right == '.' || right == ',' || right == '-' || right == '_' || right == '~';
        }
        if (left == '?') return true;
        if (left != '/') return false;
        // Keep numeric separators together (12/345), but allow dir/123.
        if (right >= '0' && right <= '9' && pos - lo >= 2 && bytes[pos - 2] >= '0' && bytes[pos - 2] <= '9') return false;
        return right != '/' && right != '.' && right != ',' && right != '?' && right != '!' && right != ')' && right != ']';
    }
}

@[Copy, Clone, PartialEq, Debug]
pub struct WrappedLine {
    pub start: usize = 0,
    pub end: usize = 0,
    pub width: f32 = 0.0,
    pub hard_break: bool = false,
}

pub type WrapMeasureFn = fn (user_data: usize, bytes: []const u8, lo: usize, hi: usize): f32;

fn isCjkNoBreakBefore(cp: u32): bool {
    return cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF0E ||
        cp == 0xFF01 || cp == 0xFF1F || cp == 0xFF1A || cp == 0xFF1B ||
        cp == 0x3009 || cp == 0x300B || cp == 0x300D || cp == 0x300F ||
        cp == 0x3011 || cp == 0xFF09 || cp == 0xFF3D || cp == 0xFF5D;
}

fn isCjkNoBreakAfter(cp: u32): bool {
    return cp == 0x3008 || cp == 0x300A || cp == 0x300C || cp == 0x300E ||
        cp == 0x3010 || cp == 0xFF08 || cp == 0xFF3B || cp == 0xFF5B;
}

pub fn isCjkBreakBetween(left_cp: u32, right_cp: u32): bool {
    if (isCjkNoBreakAfter(left_cp) || isCjkNoBreakBefore(right_cp)) return false;
    return isWideChar(left_cp) || isWideChar(right_cp);
}

pub fn clusterDisplayWidth(bytes: []const u8, lo: usize, hi: usize, cell_width: f32): f32 {
    if (hi <= lo || !(cell_width > 0.0)) return 0.0;
    let max_cells: u8 = 0;
    let p = lo;
    while (p < hi) {
        const sc = utf8Scalar(bytes, p, hi);
        if (sc.step == 0) break;
        const w = codepointWidth(sc.codepoint);
        if (w > max_cells) max_cells = w;
        p += sc.step;
    }
    return (max_cells as f32) * cell_width;
}

/// Soft-wraps UTF-8 `bytes` into visual lines fitting `max_width` (hard breaks, whitespace, URLs/paths, CJK, grapheme fallback).
pub fn wrapLines(
    alloc: std.mem.Allocator,
    bytes: []const u8,
    max_width: f32,
    measure_fn: WrapMeasureFn,
    user_data: usize,
): ManagedVec<WrappedLine> ! RaiiColError {
    let out = ManagedVec<WrappedLine>.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    if (bytes.len == 0) {
        out.push(WrappedLine{})?;
        ok = true;
        return out;
    }
    const limit_w: f32 = if (std.math.isFinite(max_width) && max_width > 0.0) max_width else std.math.inf(f32);
    let para_start: usize = 0;
    while (para_start <= bytes.len) {
        let para_end = para_start;
        while (para_end < bytes.len && bytes[para_end] != 0x0A && bytes[para_end] != 0x0D) { para_end += 1; }
        const had_nl = para_end < bytes.len;
        let next_para = para_end;
        if (had_nl) {
            next_para = if (bytes[para_end] == 0x0D && para_end + 1 < bytes.len && bytes[para_end + 1] == 0x0A) (para_end + 2) else (para_end + 1);
        }
        wrapParagraph(*out, bytes, para_start, para_end, limit_w, had_nl, measure_fn, user_data)?;
        if (!had_nl) break;
        para_start = next_para;
        if (para_start == bytes.len) {
            out.push(WrappedLine{ start: para_start, end: para_start })?;
            break;
        }
    }
    ok = true;
    return out;
}

fn wrapParagraph(
    out: *ManagedVec<WrappedLine>,
    bytes: []const u8,
    lo: usize,
    hi: usize,
    max_width: f32,
    hard_end: bool,
    measure_fn: WrapMeasureFn,
    user_data: usize,
): void ! RaiiColError {
    if (lo >= hi) { out.push(WrappedLine{ start: lo, end: lo, width: 0.0, hard_break: hard_end })?; return; }
    let sb = SoftBreaks.init();
    let line_start = lo;
    let pos = lo;
    let last_break_end: usize = 0;
    let last_break_next: usize = 0;
    let has_break = false;
    let prev_cp: u32 = 0;
    let has_prev = false;

    while (pos < hi) {
        const next_pos = nextUtf8Cluster(bytes, pos, hi);
        const cur_cp = utf8Scalar(bytes, pos, next_pos).codepoint;
        const cur_is_ws = isWhitespace(cur_cp);
        if (has_prev && pos > line_start) {
            if (isWhitespace(prev_cp) && !cur_is_ws) {
                let trim = pos;
                while (trim > line_start && bytes[trim - 1] == 0x20) { trim -= 1; }
                last_break_end = trim;
                last_break_next = pos;
                has_break = true;
            } else if (!cur_is_ws && (sb.at(bytes, lo, pos, hi) || isCjkBreakBetween(prev_cp, cur_cp))) {
                last_break_end = pos;
                last_break_next = pos;
                has_break = true;
            }
        }
        if (measure_fn(user_data, bytes, line_start, next_pos) > max_width && pos > line_start && !cur_is_ws) {
            if (has_break && last_break_next > line_start) {
                out.push(WrappedLine{ start: line_start, end: last_break_end, width: measure_fn(user_data, bytes, line_start, last_break_end) })?;
                line_start = last_break_next;
                pos = line_start;
            } else {
                out.push(WrappedLine{ start: line_start, end: pos, width: measure_fn(user_data, bytes, line_start, pos) })?;
                line_start = pos;
            }
            has_break = false;
            has_prev = false;
            continue;
        }
        prev_cp = cur_cp;
        has_prev = true;
        pos = next_pos;
    }
    out.push(WrappedLine{ start: line_start, end: hi, width: measure_fn(user_data, bytes, line_start, hi), hard_break: hard_end })?;
}

fn monospaceMeasure(user_data: usize, bytes: []const u8, lo: usize, hi: usize): f32 {
    const cell_w: f32 = @bitCast(user_data as u32);
    let total: f32 = 0.0;
    let p = lo;
    while (p < hi) {
        const next_p = nextUtf8Cluster(bytes, p, hi);
        total += clusterDisplayWidth(bytes, p, next_p, cell_w);
        p = next_p;
    }
    return total;
}

pub fn wrapLinesMonospace(alloc: std.mem.Allocator, bytes: []const u8, max_width: f32, cell_width: f32): ManagedVec<WrappedLine> ! RaiiColError {
    const safe_cell: f32 = if (std.math.isFinite(cell_width) && cell_width > 0.0) cell_width else 1.0;
    const bits: u32 = @bitCast(safe_cell);
    return wrapLines(alloc, bytes, max_width, monospaceMeasure, bits as usize);
}

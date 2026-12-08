// Standard `filmgrn1` AV1 film grain table parser mirroring `crates.io/av1-grain@0.5.0/src/parse.rs`.
// Strictly validates headers, E/p/sY/sCb/sCr/cY/cCb/cCr records, field counts, and AV1 spec ranges.

const std = @import("std");
import {
    NUM_Y_POINTS,
    NUM_UV_POINTS,
    NUM_Y_COEFFS,
    NUM_UV_COEFFS,
    ScalingPoint,
    ScalingPointsY,
    ScalingPointsUv,
    ArCoeffsY,
    ArCoeffsUv,
    GrainTableSegment,
} from "./types.cp";

pub enum ParseErrorKind {
    None,
    InvalidHeader,
    UnexpectedEof,
    UnexpectedTag,
    InvalidFieldCount,
    InvalidInteger,
    OutOfRange,
    InvalidOrder,
    AllocationFailed,
}

pub struct ParseError {
    pub kind: ParseErrorKind,
    pub line_number: usize,
    pub msg: []const u8,

    pub static fn ok(): ParseError {
        return ParseError { kind: ParseErrorKind.None, line_number: 0, msg: "" };
    }
    pub static fn fail(kind: ParseErrorKind, line_no: usize, msg: []const u8): ParseError {
        return ParseError { kind: kind, line_number: line_no, msg: msg };
    }
    pub fn isOk(): bool {
        return _.kind == ParseErrorKind.None;
    }
}

pub struct ParseGrainTableResult {
    pub ok: bool,
    pub segments: std.ArrayList(GrainTableSegment),
    pub err: ParseError,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.segments.deinit(alloc);
    }
}

struct LineRecord {
    number: usize,
    fields: std.ArrayList([]const u8),
}

fn splitNonEmptyLines(alloc: std.mem.Allocator, input: []const u8): !std.ArrayList(LineRecord) {
    let lines = std.ArrayList(LineRecord).empty;
    errdefer {
        for (lr of lines.items) {
            let mut_f = lr.fields;
            mut_f.deinit(alloc);
        }
        lines.deinit(alloc);
    }

    let line_no: usize = 1;
    let start: usize = 0;
    while (start <= input.len) {
        let end = start;
        while (end < input.len and input[end] != '\n') end += 1;
        const raw_line = input[start..end];
        let fields = std.ArrayList([]const u8).empty;
        let i: usize = 0;
        while (i < raw_line.len) {
            while (i < raw_line.len and (raw_line[i] == ' ' or raw_line[i] == '\t' or raw_line[i] == '\r')) i += 1;
            if (i >= raw_line.len) break;
            const tok_start = i;
            while (i < raw_line.len and raw_line[i] != ' ' and raw_line[i] != '\t' and raw_line[i] != '\r') i += 1;
            try fields.append(alloc, raw_line[tok_start..i]);
        }
        if (fields.items.len > 0) {
            try lines.append(alloc, LineRecord { number: line_no, fields: fields });
        } else {
            fields.deinit(alloc);
        }
        if (end >= input.len) break;
        start = end + 1;
        line_no += 1;
    }
    return lines;
}

fn freeLineRecords(alloc: std.mem.Allocator, lines: *std.ArrayList(LineRecord)) {
    for (lr of lines.items) {
        let mut_f = lr.fields;
        mut_f.deinit(alloc);
    }
    lines.deinit(alloc);
}

fn parseU64Field(tok: []const u8): u64? {
    return std.fmt.parseInt(u64, tok, 10) catch null;
}

fn parseU16Field(tok: []const u8): u16? {
    return std.fmt.parseInt(u16, tok, 10) catch null;
}

fn parseU8Field(tok: []const u8): u8? {
    return std.fmt.parseInt(u8, tok, 10) catch null;
}

fn parseI8Field(tok: []const u8): i8? {
    return std.fmt.parseInt(i8, tok, 10) catch null;
}

fn failResult(kind: ParseErrorKind, line_no: usize, msg: []const u8): ParseGrainTableResult {
    return ParseGrainTableResult {
        ok: false,
        segments: .empty,
        err: ParseError.fail(kind, line_no, msg),
    };
}

/// Parse a `filmgrn1` AV1 film grain table string into a list of `GrainTableSegment`s.
pub fn parseGrainTable(alloc: std.mem.Allocator, input: []const u8): ParseGrainTableResult {
    let lines = splitNonEmptyLines(alloc, input) catch {
        return failResult(ParseErrorKind.AllocationFailed, 0, "out of memory");
    };
    defer freeLineRecords(alloc, &lines);

    if (lines.items.len == 0) {
        return failResult(ParseErrorKind.InvalidHeader, 0, "empty film grain table");
    }
    const hdr = lines.items[0];
    if (hdr.fields.items.len != 1 or !std.mem.eql(u8, hdr.fields.items[0], "filmgrn1")) {
        return failResult(ParseErrorKind.InvalidHeader, hdr.number, "expected 'filmgrn1' header");
    }

    let segments = std.ArrayList(GrainTableSegment).empty;
    let idx: usize = 1;
    while (idx < lines.items.len) {
        // 1. E <start_time> <end_time> <apply_grain> <random_seed> <update_grain>
        const e_line = lines.items[idx];
        idx += 1;
        if (!std.mem.eql(u8, e_line.fields.items[0], "E")) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.UnexpectedTag, e_line.number, "expected 'E' segment header");
        }
        if (e_line.fields.items.len != 6) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, e_line.number, "E line requires 5 parameters");
        }
        const start_time = parseU64Field(e_line.fields.items[1]) orelse {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidInteger, e_line.number, "invalid start_time");
        };
        const end_time = parseU64Field(e_line.fields.items[2]) orelse {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidInteger, e_line.number, "invalid end_time");
        };
        const apply_grain = parseU8Field(e_line.fields.items[3]) orelse {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidInteger, e_line.number, "invalid apply_grain");
        };
        const random_seed = parseU16Field(e_line.fields.items[4]) orelse {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidInteger, e_line.number, "invalid random_seed");
        };
        const update_grain = parseU8Field(e_line.fields.items[5]) orelse {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidInteger, e_line.number, "invalid update_grain");
        };
        if (apply_grain > 1 or update_grain > 1) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.OutOfRange, e_line.number, "apply_grain/update_grain must be 0 or 1");
        }
        if (start_time >= end_time) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidOrder, e_line.number, "start_time must be < end_time");
        }

        // 2. p <ar_coeff_lag> <ar_coeff_shift> <grain_scale_shift> <scaling_shift> <chroma_from_luma> <overlap> <cb_mult> <cb_luma_mult> <cb_offset> <cr_mult> <cr_luma_mult> <cr_offset>
        if (idx >= lines.items.len) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.UnexpectedEof, e_line.number, "missing 'p' line");
        }
        const p_line = lines.items[idx];
        idx += 1;
        if (!std.mem.eql(u8, p_line.fields.items[0], "p") or p_line.fields.items.len != 13) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, p_line.number, "p line requires 12 parameters");
        }
        const ar_coeff_lag = parseU8Field(p_line.fields.items[1]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid ar_coeff_lag"); };
        const ar_coeff_shift = parseU8Field(p_line.fields.items[2]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid ar_coeff_shift"); };
        const grain_scale_shift = parseU8Field(p_line.fields.items[3]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid grain_scale_shift"); };
        const scaling_shift = parseU8Field(p_line.fields.items[4]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid scaling_shift"); };
        const chroma_fl = parseU8Field(p_line.fields.items[5]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid chroma_scaling_from_luma"); };
        const overlap = parseU8Field(p_line.fields.items[6]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid overlap_flag"); };
        const cb_mult = parseU8Field(p_line.fields.items[7]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid cb_mult"); };
        const cb_luma_mult = parseU8Field(p_line.fields.items[8]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid cb_luma_mult"); };
        const cb_offset = parseU16Field(p_line.fields.items[9]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid cb_offset"); };
        const cr_mult = parseU8Field(p_line.fields.items[10]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid cr_mult"); };
        const cr_luma_mult = parseU8Field(p_line.fields.items[11]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid cr_luma_mult"); };
        const cr_offset = parseU16Field(p_line.fields.items[12]) orelse { segments.deinit(alloc); return failResult(ParseErrorKind.InvalidInteger, p_line.number, "invalid cr_offset"); };

        if (ar_coeff_lag > 3 or ar_coeff_shift < 6 or ar_coeff_shift > 9 or grain_scale_shift > 3 or scaling_shift < 8 or scaling_shift > 11 or chroma_fl > 1 or overlap > 1 or cb_offset > 511 or cr_offset > 511) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.OutOfRange, p_line.number, "p line parameter out of AV1 range");
        }

        // 3. sY, sCb, sCr
        if (idx + 6 > lines.items.len) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.UnexpectedEof, p_line.number, "incomplete segment lines");
        }

        let sy = ScalingPointsY.empty();
        const sy_line = lines.items[idx];
        idx += 1;
        if (!parseScalingLineY(sy_line, &sy)) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, sy_line.number, "invalid sY line");
        }

        let scb = ScalingPointsUv.empty();
        const scb_line = lines.items[idx];
        idx += 1;
        if (!parseScalingLineUv(scb_line, "sCb", &scb)) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, scb_line.number, "invalid sCb line");
        }

        let scr = ScalingPointsUv.empty();
        const scr_line = lines.items[idx];
        idx += 1;
        if (!parseScalingLineUv(scr_line, "sCr", &scr)) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, scr_line.number, "invalid sCr line");
        }

        // 4. cY, cCb, cCr
        const expected_y_coeffs: usize = 2 * @as(usize, ar_coeff_lag) * (@as(usize, ar_coeff_lag) + 1);
        const expected_uv_coeffs: usize = expected_y_coeffs + 1;

        let cy = ArCoeffsY.empty();
        const cy_line = lines.items[idx];
        idx += 1;
        if (!parseCoeffsLineY(cy_line, expected_y_coeffs, &cy)) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, cy_line.number, "invalid cY line");
        }

        let ccb = ArCoeffsUv.empty();
        const ccb_line = lines.items[idx];
        idx += 1;
        if (!parseCoeffsLineUv(ccb_line, "cCb", expected_uv_coeffs, &ccb)) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, ccb_line.number, "invalid cCb line");
        }

        let ccr = ArCoeffsUv.empty();
        const ccr_line = lines.items[idx];
        idx += 1;
        if (!parseCoeffsLineUv(ccr_line, "cCr", expected_uv_coeffs, &ccr)) {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.InvalidFieldCount, ccr_line.number, "invalid cCr line");
        }

        segments.append(alloc, GrainTableSegment {
            start_time: start_time,
            end_time: end_time,
            scaling_points_y: sy,
            scaling_points_cb: scb,
            scaling_points_cr: scr,
            scaling_shift: scaling_shift,
            ar_coeff_lag: ar_coeff_lag,
            ar_coeffs_y: cy,
            ar_coeffs_cb: ccb,
            ar_coeffs_cr: ccr,
            ar_coeff_shift: ar_coeff_shift,
            cb_mult: cb_mult,
            cb_luma_mult: cb_luma_mult,
            cb_offset: cb_offset,
            cr_mult: cr_mult,
            cr_luma_mult: cr_luma_mult,
            cr_offset: cr_offset,
            overlap_flag: overlap == 1,
            chroma_scaling_from_luma: chroma_fl == 1,
            grain_scale_shift: grain_scale_shift,
            random_seed: random_seed,
        }) catch {
            segments.deinit(alloc);
            return failResult(ParseErrorKind.AllocationFailed, e_line.number, "oom");
        };
    }

    return ParseGrainTableResult {
        ok: true,
        segments: segments,
        err: ParseError.ok(),
    };
}

fn parseScalingLineY(line: LineRecord, out: *ScalingPointsY): bool {
    if (line.fields.items.len < 2 or !std.mem.eql(u8, line.fields.items[0], "sY")) return false;
    const count = parseU8Field(line.fields.items[1]) orelse return false;
    if (@as(usize, count) > NUM_Y_POINTS or line.fields.items.len != 2 + @as(usize, count) * 2) return false;
    let i: usize = 0;
    while (i < @as(usize, count)) {
        const x = parseU8Field(line.fields.items[2 + i * 2]) orelse return false;
        const y = parseU8Field(line.fields.items[3 + i * 2]) orelse return false;
        * = out.push(ScalingPoint.new(x, y));
        i += 1;
    }
    return true;
}

fn parseScalingLineUv(line: LineRecord, tag: []const u8, out: *ScalingPointsUv): bool {
    if (line.fields.items.len < 2 or !std.mem.eql(u8, line.fields.items[0], tag)) return false;
    const count = parseU8Field(line.fields.items[1]) orelse return false;
    if (@as(usize, count) > NUM_UV_POINTS or line.fields.items.len != 2 + @as(usize, count) * 2) return false;
    let i: usize = 0;
    while (i < @as(usize, count)) {
        const x = parseU8Field(line.fields.items[2 + i * 2]) orelse return false;
        const y = parseU8Field(line.fields.items[3 + i * 2]) orelse return false;
        * = out.push(ScalingPoint.new(x, y));
        i += 1;
    }
    return true;
}

fn parseCoeffsLineY(line: LineRecord, expected: usize, out: *ArCoeffsY): bool {
    if (line.fields.items.len < 1 or !std.mem.eql(u8, line.fields.items[0], "cY")) return false;
    const count = line.fields.items.len - 1;
    if (count > NUM_Y_COEFFS or (count != 0 and count != expected)) return false;
    let i: usize = 0;
    while (i < count) {
        const v = parseI8Field(line.fields.items[1 + i]) orelse return false;
        * = out.push(v);
        i += 1;
    }
    return true;
}

fn parseCoeffsLineUv(line: LineRecord, tag: []const u8, expected: usize, out: *ArCoeffsUv): bool {
    if (line.fields.items.len < 1 or !std.mem.eql(u8, line.fields.items[0], tag)) return false;
    const count = line.fields.items.len - 1;
    if (count > NUM_UV_COEFFS or (count != 0 and count != expected)) return false;
    let i: usize = 0;
    while (i < count) {
        const v = parseI8Field(line.fields.items[1 + i]) orelse return false;
        * = out.push(v);
        i += 1;
    }
    return true;
}

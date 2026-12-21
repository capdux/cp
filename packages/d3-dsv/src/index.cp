// Source: npm/d3-dsv@3.0.2 (https://github.com/d3/d3-dsv, ISC) | Upstream LOC: 208 -> CP LOC: 244 (117.3%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

const QUOTE: u8 = '"';
const NL: u8 = '\n';
const CR: u8 = '\r';

pub struct DsvField { pub key: []const u8, pub value: []u8 }
pub struct DsvRow {
    pub allocator: std.mem.Allocator,
    pub fields: []DsvField,
    pub fn get(col: []const u8): ([]const u8)? { for (f of _.fields) { if (std.mem.eql(u8, f.key, col)) return f.value; } return null; }
    pub fn deinit(*_) { for (f of _.fields) unsafe { _.allocator.free(f.value); } unsafe { _.allocator.free(_.fields); } }
}
pub struct DsvTable {
    pub allocator: std.mem.Allocator,
    pub columns: [][]u8,
    pub rows: []DsvRow,
    pub fn deinit(*_) {
        for (i of 0.._.rows.len) _.rows[i].deinit(); unsafe { _.allocator.free(_.rows); }
        for (c of _.columns) unsafe { _.allocator.free(c); } unsafe { _.allocator.free(_.columns); }
    }
}
pub struct DsvRows {
    pub allocator: std.mem.Allocator,
    pub rows: [][][]u8,
    pub fn deinit(*_) { for (row of _.rows) { for (cell of row) unsafe { _.allocator.free(cell); } unsafe { _.allocator.free(row); } } unsafe { _.allocator.free(_.rows); } }
}
pub struct IsoDate { pub year: i32, pub month: u8, pub day: u8, pub hours: u8 = 0, pub minutes: u8 = 0, pub seconds: u8 = 0, pub milliseconds: u16 = 0, pub valid: bool = true }
pub const AutoValue = union(enum) { null_val: void, boolean: bool, number: f64, nan_val: void, date: IsoDate, str: []const u8 };
pub struct AutoField { pub key: []const u8, pub value: AutoValue }

pub fn formatYear(a: std.mem.Allocator, year: i32): ![]u8 {
    if (year < 0) return std.fmt.allocPrint(a, "-{d:0>6}", .{@as(u64, @intCast(-@as(i64, year)))});
    if (year > 9999) return std.fmt.allocPrint(a, "+{d:0>6}", .{@as(u64, @intCast(year))});
    return std.fmt.allocPrint(a, "{d:0>4}", .{@as(u64, @intCast(year))});
}
pub fn formatDate(a: std.mem.Allocator, d: IsoDate): ![]u8 {
    if (!d.valid) return a.dupe(u8, "Invalid Date");
    const y = try formatYear(a, d.year); defer a.free(y);
    if (d.milliseconds != 0) return std.fmt.allocPrint(a, "{s}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z", .{ y, d.month, d.day, d.hours, d.minutes, d.seconds, d.milliseconds });
    if (d.seconds != 0) return std.fmt.allocPrint(a, "{s}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z", .{ y, d.month, d.day, d.hours, d.minutes, d.seconds });
    if (d.minutes != 0 || d.hours != 0) return std.fmt.allocPrint(a, "{s}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}Z", .{ y, d.month, d.day, d.hours, d.minutes });
    return std.fmt.allocPrint(a, "{s}-{d:0>2}-{d:0>2}", .{ y, d.month, d.day });
}
pub fn inferColumns(a: std.mem.Allocator, rows: []const DsvRow): ![][]const u8 {
    let cols = std.ArrayList([]const u8).empty; errdefer cols.deinit(a);
    for (row of rows) {
        for (f of row.fields) {
            let ex = false;
            for (c of cols.items) { if (std.mem.eql(u8, c, f.key)) { ex = true; break; } }
            if (!ex) try cols.append(a, f.key);
        }
    }
    return cols.toOwnedSlice(a);
}

const Tok = struct { kind: enum { val, eol, eof }, text: ([]u8)? = null };
fn unescapeQuotes(a: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(a); errdefer out.deinit();
    let i: usize = 0;
    while (i < s.len) { try out.appendByte(s[i]); i += if (s[i] == QUOTE && i + 1 < s.len && s[i + 1] == QUOTE) 2 else 1; }
    return out.toOwnedSlice();
}

pub struct DsvFormat {
    pub delimiter: u8,
    pub static fn init(delimiter: u8): DsvFormat { return DsvFormat{ .delimiter = delimiter }; }

    pub fn parseRows(a: std.mem.Allocator, text: []const u8): !DsvRows {
        let rows = std.ArrayList([][]u8).empty;
        errdefer { for (r of rows.items) { for (c of r) a.free(c); a.free(r); } rows.deinit(a); }
        let n = text.len;
        if (n > 0 && text[n - 1] == NL) n -= 1;
        if (n > 0 && text[n - 1] == CR) n -= 1;
        let idx: usize = 0; let eof = n == 0; let eol = false;
        while (true) {
            let tok = try _.nextTok(a, text, n, &idx, &eof, &eol);
            if (tok.kind == .eof) break;
            let row = std.ArrayList([]u8).empty;
            errdefer { for (c of row.items) a.free(c); row.deinit(a); }
            while (tok.kind == .val) { if (t := tok.text) try row.append(a, t); tok = try _.nextTok(a, text, n, &idx, &eof, &eol); }
            try rows.append(a, try row.toOwnedSlice(a));
        }
        return DsvRows{ .allocator = a, .rows = try rows.toOwnedSlice(a) };
    }

    fn nextTok(a: std.mem.Allocator, text: []const u8, n: usize, idx: *usize, eof: *bool, eol: *bool): !Tok {
        if (eof.*) return Tok{ .kind = .eof };
        if (eol.*) { eol.* = false; return Tok{ .kind = .eol }; }
        const j = idx.*;
        if (j < n && text[j] == QUOTE) {
            while (true) {
                idx.* += 1; if (idx.* >= n) break;
                if (text[idx.*] == QUOTE) { idx.* += 1; if (idx.* < n && text[idx.*] == QUOTE) continue; break; }
            }
            const i = idx.*;
            if (i >= n) eof.* = true else {
                const c = text[idx.*]; idx.* += 1;
                if (c == NL) eol.* = true else if (c == CR) { eol.* = true; if (idx.* < n && text[idx.*] == NL) idx.* += 1; }
            }
            return Tok{ .kind = .val, .text = try unescapeQuotes(a, text[j + 1 .. if (i > j + 1) i - 1 else j + 1]) };
        }
        while (idx.* < n) {
            const i = idx.*; const c = text[i]; idx.* += 1;
            if (c == NL) { eol.* = true; return Tok{ .kind = .val, .text = try a.dupe(u8, text[j..i]) }; }
            if (c == CR) { eol.* = true; if (idx.* < n && text[idx.*] == NL) idx.* += 1; return Tok{ .kind = .val, .text = try a.dupe(u8, text[j..i]) }; }
            if (c == _.delimiter) return Tok{ .kind = .val, .text = try a.dupe(u8, text[j..i]) };
        }
        eof.* = true;
        return Tok{ .kind = .val, .text = try a.dupe(u8, text[j..n]) };
    }

    pub fn parse(a: std.mem.Allocator, text: []const u8): !DsvTable {
        let raw = try _.parseRows(a, text); defer raw.deinit();
        if (raw.rows.len == 0) return DsvTable{ .allocator = a, .columns = try a.alloc([]u8, 0), .rows = try a.alloc(DsvRow, 0) };
        let cols = try a.alloc([]u8, raw.rows[0].len);
        for (i of 0..cols.len) cols[i] = try a.dupe(u8, raw.rows[0][i]);
        let rows = try a.alloc(DsvRow, raw.rows.len - 1);
        for (r of 0..rows.len) {
            let fields = try a.alloc(DsvField, cols.len);
            for (c of 0..cols.len) fields[c] = DsvField{ .key = cols[c], .value = try a.dupe(u8, if (c < raw.rows[r + 1].len) raw.rows[r + 1][c] else "") };
            rows[r] = DsvRow{ .allocator = a, .fields = fields };
        }
        return DsvTable{ .allocator = a, .columns = cols, .rows = rows };
    }

    pub fn formatValue(a: std.mem.Allocator, value: ([]const u8)?): ![]u8 {
        const s = value orelse return a.dupe(u8, "");
        let q = false;
        for (ch of s) { if (ch == QUOTE || ch == _.delimiter || ch == NL || ch == CR) { q = true; break; } }
        if (!q) return a.dupe(u8, s);
        let out = OwnedBytes.init(a); errdefer out.deinit();
        try out.appendByte(QUOTE);
        for (ch of s) { if (ch == QUOTE) try out.appendByte(QUOTE); try out.appendByte(ch); }
        try out.appendByte(QUOTE);
        return out.toOwnedSlice();
    }

    pub fn formatRow(a: std.mem.Allocator, row: []const []const u8): ![]u8 {
        let out = OwnedBytes.init(a); errdefer out.deinit();
        for (i of 0..row.len) { if (i > 0) try out.appendByte(_.delimiter); const c = try _.formatValue(a, row[i]); defer a.free(c); try out.appendSlice(c); }
        return out.toOwnedSlice();
    }

    pub fn formatRows(a: std.mem.Allocator, rows: []const []const []const u8): ![]u8 {
        let out = OwnedBytes.init(a); errdefer out.deinit();
        for (i of 0..rows.len) { if (i > 0) try out.appendByte(NL); const l = try _.formatRow(a, rows[i]); defer a.free(l); try out.appendSlice(l); }
        return out.toOwnedSlice();
    }

    pub fn formatBody(a: std.mem.Allocator, rows: []const DsvRow, columns: ([]const []const u8)?): ![]u8 {
        let inf: ([][]const u8)? = null; defer if (v := inf) a.free(v);
        const cols: []const []const u8 = columns orelse blk: { const v = try inferColumns(a, rows); inf = v; break :blk v; };
        let out = OwnedBytes.init(a); errdefer out.deinit();
        for (r of 0..rows.len) {
            if (r > 0) try out.appendByte(NL);
            for (c of 0..cols.len) { if (c > 0) try out.appendByte(_.delimiter); const v = try _.formatValue(a, rows[r].get(cols[c])); defer a.free(v); try out.appendSlice(v); }
        }
        return out.toOwnedSlice();
    }

    pub fn format(a: std.mem.Allocator, rows: []const DsvRow, columns: ([]const []const u8)?): ![]u8 {
        let inf: ([][]const u8)? = null; defer if (v := inf) a.free(v);
        const cols: []const []const u8 = columns orelse blk: { const v = try inferColumns(a, rows); inf = v; break :blk v; };
        const hdr = try _.formatRow(a, cols); defer a.free(hdr);
        if (rows.len == 0) return a.dupe(u8, hdr);
        const body = try _.formatBody(a, rows, cols); defer a.free(body);
        return std.fmt.allocPrint(a, "{s}\n{s}", .{ hdr, body });
    }
}

pub fn dsvFormat(delimiter: u8): DsvFormat { return DsvFormat.init(delimiter); }
pub const csv = DsvFormat.init(',');
pub const tsv = DsvFormat.init('\t');
pub fn csvParse(a: std.mem.Allocator, text: []const u8): !DsvTable { return csv.parse(a, text); }
pub fn csvParseRows(a: std.mem.Allocator, text: []const u8): !DsvRows { return csv.parseRows(a, text); }
pub fn csvFormat(a: std.mem.Allocator, rows: []const DsvRow, cols: ([]const []const u8)?): ![]u8 { return csv.format(a, rows, cols); }
pub fn csvFormatBody(a: std.mem.Allocator, rows: []const DsvRow, cols: ([]const []const u8)?): ![]u8 { return csv.formatBody(a, rows, cols); }
pub fn csvFormatRows(a: std.mem.Allocator, rows: []const []const []const u8): ![]u8 { return csv.formatRows(a, rows); }
pub fn csvFormatRow(a: std.mem.Allocator, row: []const []const u8): ![]u8 { return csv.formatRow(a, row); }
pub fn csvFormatValue(a: std.mem.Allocator, val: ([]const u8)?): ![]u8 { return csv.formatValue(a, val); }
pub fn tsvParse(a: std.mem.Allocator, text: []const u8): !DsvTable { return tsv.parse(a, text); }
pub fn tsvParseRows(a: std.mem.Allocator, text: []const u8): !DsvRows { return tsv.parseRows(a, text); }
pub fn tsvFormat(a: std.mem.Allocator, rows: []const DsvRow, cols: ([]const []const u8)?): ![]u8 { return tsv.format(a, rows, cols); }
pub fn tsvFormatBody(a: std.mem.Allocator, rows: []const DsvRow, cols: ([]const []const u8)?): ![]u8 { return tsv.formatBody(a, rows, cols); }
pub fn tsvFormatRows(a: std.mem.Allocator, rows: []const []const []const u8): ![]u8 { return tsv.formatRows(a, rows); }
pub fn tsvFormatRow(a: std.mem.Allocator, row: []const []const u8): ![]u8 { return tsv.formatRow(a, row); }
pub fn tsvFormatValue(a: std.mem.Allocator, val: ([]const u8)?): ![]u8 { return tsv.formatValue(a, val); }

fn parseDigits(s: []const u8): i32? {
    if (s.len == 0) return null;
    for (ch of s) { if (ch < '0' || ch > '9') return null; }
    return std.fmt.parseInt(i32, s, 10) catch null;
}
fn dig2(s: []const u8, p: usize, lo: i32, hi: i32): u8? {
    if (p + 2 > s.len) return null;
    const v = parseDigits(s[p .. p + 2]) orelse return null;
    return if (v >= lo && v <= hi) @as(u8, @intCast(v)) else null;
}
fn parseIsoDate(s: []const u8): IsoDate? {
    if (s.len < 4) return null;
    const signed = s[0] == '+' || s[0] == '-';
    const ylen: usize = if (signed) 6 else 4;
    let pos: usize = if (signed) 1 else 0;
    if (pos + ylen > s.len) return null;
    let d = IsoDate{ .year = (if (s[0] == '-') @as(i32, -1) else @as(i32, 1)) * (parseDigits(s[pos .. pos + ylen]) orelse return null), .month = 1, .day = 1 };
    pos += ylen;
    if (pos < s.len && s[pos] == '-') {
        d.month = dig2(s, pos + 1, 1, 12) orelse return null; pos += 3;
        if (pos < s.len && s[pos] == '-') { d.day = dig2(s, pos + 1, 1, 31) orelse return null; pos += 3; }
    }
    if (pos < s.len) {
        if (s[pos] != 'T' || pos + 6 > s.len || s[pos + 3] != ':') return null;
        d.hours = dig2(s, pos + 1, 0, 23) orelse return null;
        d.minutes = dig2(s, pos + 4, 0, 59) orelse return null; pos += 6;
        if (pos < s.len && s[pos] == ':') {
            d.seconds = dig2(s, pos + 1, 0, 59) orelse return null; pos += 3;
            if (pos < s.len && s[pos] == '.') { if (pos + 4 > s.len) return null; d.milliseconds = @intCast(parseDigits(s[pos + 1 .. pos + 4]) orelse return null); pos += 4; }
        }
        if (pos < s.len) {
            if (s[pos] == 'Z') pos += 1
            else if ((s[pos] == '+' || s[pos] == '-') && pos + 6 == s.len && s[pos + 3] == ':') {
                * = dig2(s, pos + 1, 0, 99) orelse return null; * = dig2(s, pos + 4, 0, 99) orelse return null; pos += 6;
            } else return null;
        }
    }
    return if (pos == s.len) d else null;
}

pub fn autoTypeValue(raw: []const u8): AutoValue {
    const v = std.mem.trim(u8, raw, " \t\r\n");
    if (v.len == 0) return AutoValue.null_val;
    if (std.mem.eql(u8, v, "true")) return AutoValue{ .boolean = true };
    if (std.mem.eql(u8, v, "false")) return AutoValue{ .boolean = false };
    if (std.mem.eql(u8, v, "NaN")) return AutoValue.nan_val;
    if (num := std.fmt.parseFloat(f64, v) catch null) { if (!std.math.isNan(num)) return AutoValue{ .number = num }; }
    if (dt := parseIsoDate(v)) return AutoValue{ .date = dt };
    return AutoValue{ .str = raw };
}
pub fn autoType(a: std.mem.Allocator, row: DsvRow): ![]AutoField {
    let out = try a.alloc(AutoField, row.fields.len);
    for (i of 0..row.fields.len) out[i] = AutoField{ .key = row.fields[i].key, .value = autoTypeValue(row.fields[i].value) };
    return out;
}

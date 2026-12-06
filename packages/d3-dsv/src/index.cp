// Source: npm/d3-dsv@3.0.2 (https://github.com/d3/d3-dsv, ISC) | Upstream LOC: 208 -> CP LOC: 733 (352.4%)

const std = @import("std");

const QUOTE: u8 = 34;
const NEWLINE: u8 = 10;
const RETURN: u8 = 13;

/// A single key-value field in a parsed DSV row object.
pub struct DsvField {
    pub key: []const u8,
    pub value: []u8,
}

/// A parsed DSV row object (ordered column-value pairs mirroring a JS object row).
pub struct DsvRow {
    pub allocator: std.mem.Allocator,
    pub fields: []DsvField,

    /// Looks up a column value by name, returning `null` if absent.
    pub fn get(column: []const u8): ([]const u8)? {
        for (f of _.fields) {
            if (std.mem.eql(u8, f.key, column)) return f.value;
        }
        return null;
    }

    /// Frees all owned field value strings and the field slice.
    pub fn deinit(*_) {
        for (f of _.fields) {
            _.allocator.free(f.value);
        }
        _.allocator.free(_.fields);
    }
}

/// Result returned by `dsv.parse` (rows plus `.columns` header array, 1:1 mirror of `d3-dsv`).
pub struct DsvTable {
    pub allocator: std.mem.Allocator,
    pub columns: [][]u8,
    pub rows: []DsvRow,

    /// Frees all rows, field values, and column header strings.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.rows.len) {
            _.rows[i].deinit();
            i += 1;
        }
        _.allocator.free(_.rows);
        for (c of _.columns) {
            _.allocator.free(c);
        }
        _.allocator.free(_.columns);
    }
}

/// Result returned by `dsv.parseRows` (2D array of owned strings).
pub struct DsvRows {
    pub allocator: std.mem.Allocator,
    pub rows: [][][]u8,

    /// Frees every cell string, every row slice, and the outer rows slice.
    pub fn deinit(*_) {
        for (row of _.rows) {
            for (cell of row) {
                _.allocator.free(cell);
            }
            _.allocator.free(row);
        }
        _.allocator.free(_.rows);
    }
}

/// UTC calendar date representation for `formatDate` and `autoType` (1:1 mirror of JS `Date` fields).
pub struct IsoDate {
    pub year: i32,
    pub month: u8, // 1..12
    pub day: u8, // 1..31
    pub hours: u8 = 0,
    pub minutes: u8 = 0,
    pub seconds: u8 = 0,
    pub milliseconds: u16 = 0,
    pub valid: bool = true,
}

/// Strongly-typed value produced by `autoType` (1:1 mirror of `d3.autoType`).
pub const AutoValue = union(enum) {
    null_val: void,
    boolean: bool,
    number: f64,
    nan_val: void,
    date: IsoDate,
    str: []const u8,
};

/// Pads a non-negative integer `value` with leading `'0'`s up to `width` characters (mirror of `pad`).
/// Caller owns the returned slice.
pub fn pad(allocator: std.mem.Allocator, value: i64, width: usize): ![]u8 {
    let raw = try std.fmt.allocPrint(allocator, "{d}", .{value});
    if (raw.len >= width) return raw;
    defer allocator.free(raw);
    let out = try allocator.alloc(u8, width);
    let pad_len = width - raw.len;
    @memset(out[0..pad_len], '0');
    @memcpy(out[pad_len..], raw);
    return out;
}

/// Formats a calendar year per ISO-8601 extended year rules (mirror of `formatYear`).
/// Caller owns the returned slice.
pub fn formatYear(allocator: std.mem.Allocator, year: i32): ![]u8 {
    if (year < 0) {
        let p = try pad(allocator, -@as(i64, year), 6);
        defer allocator.free(p);
        return std.fmt.allocPrint(allocator, "-{s}", .{p});
    }
    if (year > 9999) {
        let p = try pad(allocator, @as(i64, year), 6);
        defer allocator.free(p);
        return std.fmt.allocPrint(allocator, "+{s}", .{p});
    }
    return pad(allocator, @as(i64, year), 4);
}

/// Formats an `IsoDate` using minimal ISO-8601 precision (1:1 mirror of `formatDate` in `d3-dsv`).
/// Caller owns the returned slice.
pub fn formatDate(allocator: std.mem.Allocator, date: IsoDate): ![]u8 {
    if (!date.valid) {
        return allocator.dupe(u8, "Invalid Date");
    }
    let y = try formatYear(allocator, date.year);
    defer allocator.free(y);
    let mo = try pad(allocator, @as(i64, date.month), 2);
    defer allocator.free(mo);
    let d = try pad(allocator, @as(i64, date.day), 2);
    defer allocator.free(d);

    if (date.milliseconds != 0) {
        let h = try pad(allocator, @as(i64, date.hours), 2);
        defer allocator.free(h);
        let mi = try pad(allocator, @as(i64, date.minutes), 2);
        defer allocator.free(mi);
        let s = try pad(allocator, @as(i64, date.seconds), 2);
        defer allocator.free(s);
        let ms = try pad(allocator, @as(i64, date.milliseconds), 3);
        defer allocator.free(ms);
        return std.fmt.allocPrint(allocator, "{s}-{s}-{s}T{s}:{s}:{s}.{s}Z", .{ y, mo, d, h, mi, s, ms });
    }
    if (date.seconds != 0) {
        let h = try pad(allocator, @as(i64, date.hours), 2);
        defer allocator.free(h);
        let mi = try pad(allocator, @as(i64, date.minutes), 2);
        defer allocator.free(mi);
        let s = try pad(allocator, @as(i64, date.seconds), 2);
        defer allocator.free(s);
        return std.fmt.allocPrint(allocator, "{s}-{s}-{s}T{s}:{s}:{s}Z", .{ y, mo, d, h, mi, s });
    }
    if (date.minutes != 0 || date.hours != 0) {
        let h = try pad(allocator, @as(i64, date.hours), 2);
        defer allocator.free(h);
        let mi = try pad(allocator, @as(i64, date.minutes), 2);
        defer allocator.free(mi);
        return std.fmt.allocPrint(allocator, "{s}-{s}-{s}T{s}:{s}Z", .{ y, mo, d, h, mi });
    }
    return std.fmt.allocPrint(allocator, "{s}-{s}-{s}", .{ y, mo, d });
}

/// Computes unique column names in order of discovery across `rows` (1:1 mirror of `inferColumns`).
/// Caller owns the returned slice of borrowed column-name slices (`allocator.free`).
pub fn inferColumns(allocator: std.mem.Allocator, rows: []const DsvRow): ![][]const u8 {
    let cols = std.ArrayList([]const u8).empty;
    errdefer cols.deinit(allocator);

    for (row of rows) {
        for (f of row.fields) {
            let exists = false;
            for (existing of cols.items) {
                if (std.mem.eql(u8, existing, f.key)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                try cols.append(allocator, f.key);
            }
        }
    }
    return cols.toOwnedSlice(allocator);
}

const TokenKind = enum {
    value,
    eol,
    eof,
};

const Token = struct {
    kind: TokenKind,
    text: ([]u8)? = null,
};

fn unescapeQuotes(allocator: std.mem.Allocator, slice: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == QUOTE && i + 1 < slice.len && slice[i + 1] == QUOTE) {
            try out.append(allocator, QUOTE);
            i += 2;
        } else {
            try out.append(allocator, slice[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Delimiter-separated value parser and formatter (1:1 mirror of `dsvFormat(delimiter)`).
pub struct DsvFormat {
    pub delimiter: u8,

    /// Constructs a `DsvFormat` for the given single-byte ASCII delimiter.
    pub static fn init(delimiter: u8): DsvFormat {
        return DsvFormat{ .delimiter = delimiter };
    }

    /// Parses `text` into a 2D array of unescaped string cells (1:1 mirror of `parseRows`).
    pub fn parseRows(allocator: std.mem.Allocator, text: []const u8): !DsvRows {
        let rows_list = std.ArrayList([][]u8).empty;
        errdefer {
            for (row of rows_list.items) {
                for (cell of row) allocator.free(cell);
                allocator.free(row);
            }
            rows_list.deinit(allocator);
        }

        let n: usize = text.len;
        // Strip the trailing newline (\r\n or \n or \r).
        if (n > 0 && text[n - 1] == NEWLINE) n -= 1;
        if (n > 0 && text[n - 1] == RETURN) n -= 1;

        let idx: usize = 0;
        let eof: bool = n == 0;
        let eol: bool = false;

        while (true) {
            let tok = try _.nextToken(allocator, text, n, &idx, &eof, &eol);
            if (tok.kind == .eof) break;

            let row_list = std.ArrayList([]u8).empty;
            errdefer {
                for (cell of row_list.items) allocator.free(cell);
                row_list.deinit(allocator);
            }

            let cur = tok;
            while (cur.kind != .eol && cur.kind != .eof) {
                if (txt := cur.text) {
                    try row_list.append(allocator, txt);
                }
                cur = try _.nextToken(allocator, text, n, &idx, &eof, &eol);
            }
            try rows_list.append(allocator, try row_list.toOwnedSlice(allocator));
        }

        return DsvRows{
            .allocator = allocator,
            .rows = try rows_list.toOwnedSlice(allocator),
        };
    }

    fn nextToken(
        allocator: std.mem.Allocator,
        text: []const u8,
        n: usize,
        idx: *usize,
        eof: *bool,
        eol: *bool,
    ): !Token {
        if (eof.*) return Token{ .kind = .eof };
        if (eol.*) {
            eol.* = false;
            return Token{ .kind = .eol };
        }

        let j = idx.*;
        // Quoted field: unescape "" -> "
        if (j < n && text[j] == QUOTE) {
            while (true) {
                idx.* += 1;
                if (idx.* >= n) break;
                if (text[idx.*] == QUOTE) {
                    idx.* += 1;
                    if (idx.* < n && text[idx.*] == QUOTE) {
                        continue;
                    }
                    break;
                }
            }
            let i = idx.*;
            if (i >= n) {
                eof.* = true;
            } else {
                let c = text[idx.*];
                idx.* += 1;
                if (c == NEWLINE) {
                    eol.* = true;
                } else if (c == RETURN) {
                    eol.* = true;
                    if (idx.* < n && text[idx.*] == NEWLINE) idx.* += 1;
                }
            }
            let inner_end = if (i > j + 1) i - 1 else j + 1;
            let unescaped = try unescapeQuotes(allocator, text[j + 1 .. inner_end]);
            return Token{ .kind = .value, .text = unescaped };
        }

        // Unquoted field: scan until delimiter or newline
        while (idx.* < n) {
            let i = idx.*;
            let c = text[i];
            idx.* += 1;
            if (c == NEWLINE) {
                eol.* = true;
                return Token{ .kind = .value, .text = try allocator.dupe(u8, text[j..i]) };
            }
            if (c == RETURN) {
                eol.* = true;
                if (idx.* < n && text[idx.*] == NEWLINE) idx.* += 1;
                return Token{ .kind = .value, .text = try allocator.dupe(u8, text[j..i]) };
            }
            if (c == _.delimiter) {
                return Token{ .kind = .value, .text = try allocator.dupe(u8, text[j..i]) };
            }
        }

        eof.* = true;
        return Token{ .kind = .value, .text = try allocator.dupe(u8, text[j..n]) };
    }

    /// Parses `text` with the first row as column headers, returning a `DsvTable`
    /// (1:1 mirror of `dsv.parse(text)`).
    pub fn parse(allocator: std.mem.Allocator, text: []const u8): !DsvTable {
        let raw = try _.parseRows(allocator, text);
        defer raw.deinit();

        if (raw.rows.len == 0) {
            return DsvTable{
                .allocator = allocator,
                .columns = try allocator.alloc([]u8, 0),
                .rows = try allocator.alloc(DsvRow, 0),
            };
        }

        let header = raw.rows[0];
        let columns = try allocator.alloc([]u8, header.len);
        let col_idx: usize = 0;
        while (col_idx < header.len) {
            columns[col_idx] = try allocator.dupe(u8, header[col_idx]);
            col_idx += 1;
        }

        let row_count = raw.rows.len - 1;
        let out_rows = try allocator.alloc(DsvRow, row_count);
        let r: usize = 0;
        while (r < row_count) {
            let src_row = raw.rows[r + 1];
            let fields = try allocator.alloc(DsvField, columns.len);
            let c: usize = 0;
            while (c < columns.len) {
                let val_src: []const u8 = if (c < src_row.len) src_row[c] else "";
                fields[c] = DsvField{
                    .key = columns[c],
                    .value = try allocator.dupe(u8, val_src),
                };
                c += 1;
            }
            out_rows[r] = DsvRow{
                .allocator = allocator,
                .fields = fields,
            };
            r += 1;
        }

        return DsvTable{
            .allocator = allocator,
            .columns = columns,
            .rows = out_rows,
        };
    }

    fn needsQuoting(value: []const u8): bool {
        for (ch of value) {
            if (ch == QUOTE || ch == _.delimiter || ch == NEWLINE || ch == RETURN) {
                return true;
            }
        }
        return false;
    }

    /// Formats a single optional string value, quoting and escaping `"` if needed
    /// (1:1 mirror of `formatValue`). Caller owns the returned slice.
    pub fn formatValue(allocator: std.mem.Allocator, value: ([]const u8)?): ![]u8 {
        let s = value orelse return allocator.dupe(u8, "");
        if (!_.needsQuoting(s)) {
            return allocator.dupe(u8, s);
        }
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.append(allocator, QUOTE);
        for (ch of s) {
            if (ch == QUOTE) {
                try out.append(allocator, QUOTE);
                try out.append(allocator, QUOTE);
            } else {
                try out.append(allocator, ch);
            }
        }
        try out.append(allocator, QUOTE);
        return out.toOwnedSlice(allocator);
    }

    /// Formats an `IsoDate` value for DSV output (1:1 mirror of `formatValue(date)`).
    pub fn formatDateValue(allocator: std.mem.Allocator, date: IsoDate): ![]u8 {
        return formatDate(allocator, date);
    }

    /// Formats a single row of string values joined by `delimiter` (1:1 mirror of `formatRow`).
    /// Caller owns the returned slice.
    pub fn formatRow(allocator: std.mem.Allocator, row: []const []const u8): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < row.len) {
            if (i > 0) try out.append(allocator, _.delimiter);
            let cell = try _.formatValue(allocator, row[i]);
            defer allocator.free(cell);
            try out.appendSlice(allocator, cell);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    /// Formats a 2D array of string rows joined by `"\n"` (1:1 mirror of `formatRows`).
    /// Caller owns the returned slice.
    pub fn formatRows(allocator: std.mem.Allocator, rows: []const []const []const u8): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < rows.len) {
            if (i > 0) try out.append(allocator, NEWLINE);
            let line = try _.formatRow(allocator, rows[i]);
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    /// Formats row objects without a header line (1:1 mirror of `formatBody`).
    /// Caller owns the returned slice.
    pub fn formatBody(
        allocator: std.mem.Allocator,
        rows: []const DsvRow,
        columns: ([]const []const u8)?,
    ): ![]u8 {
        let inferred: ([][]const u8)? = null;
        defer if (inf := inferred) allocator.free(inf);

        let cols: []const []const u8 = undefined;
        if (c := columns) {
            cols = c;
        } else {
            let inf = try inferColumns(allocator, rows);
            inferred = inf;
            cols = inf;
        }

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let r: usize = 0;
        while (r < rows.len) {
            if (r > 0) try out.append(allocator, NEWLINE);
            let c: usize = 0;
            while (c < cols.len) {
                if (c > 0) try out.append(allocator, _.delimiter);
                let cell = try _.formatValue(allocator, rows[r].get(cols[c]));
                defer allocator.free(cell);
                try out.appendSlice(allocator, cell);
                c += 1;
            }
            r += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    /// Formats row objects with a header line followed by body lines (1:1 mirror of `format`).
    /// Caller owns the returned slice.
    pub fn format(
        allocator: std.mem.Allocator,
        rows: []const DsvRow,
        columns: ([]const []const u8)?,
    ): ![]u8 {
        let inferred: ([][]const u8)? = null;
        defer if (inf := inferred) allocator.free(inf);

        let cols: []const []const u8 = undefined;
        if (c := columns) {
            cols = c;
        } else {
            let inf = try inferColumns(allocator, rows);
            inferred = inf;
            cols = inf;
        }

        let header = try _.formatRow(allocator, cols);
        defer allocator.free(header);
        if (rows.len == 0) {
            return allocator.dupe(u8, header);
        }
        let body = try _.formatBody(allocator, rows, cols);
        defer allocator.free(body);
        return std.fmt.allocPrint(allocator, "{s}\n{s}", .{ header, body });
    }
}

/// Constructs a DSV parser/formatter for a custom single-byte delimiter (1:1 mirror of `dsvFormat`).
pub fn dsvFormat(delimiter: u8): DsvFormat {
    return DsvFormat.init(delimiter);
}

pub const csv = DsvFormat.init(',');
pub const tsv = DsvFormat.init('\t');

pub fn csvParse(allocator: std.mem.Allocator, text: []const u8): !DsvTable {
    return csv.parse(allocator, text);
}

pub fn csvParseRows(allocator: std.mem.Allocator, text: []const u8): !DsvRows {
    return csv.parseRows(allocator, text);
}

pub fn csvFormat(allocator: std.mem.Allocator, rows: []const DsvRow, columns: ([]const []const u8)?): ![]u8 {
    return csv.format(allocator, rows, columns);
}

pub fn csvFormatBody(allocator: std.mem.Allocator, rows: []const DsvRow, columns: ([]const []const u8)?): ![]u8 {
    return csv.formatBody(allocator, rows, columns);
}

pub fn csvFormatRows(allocator: std.mem.Allocator, rows: []const []const []const u8): ![]u8 {
    return csv.formatRows(allocator, rows);
}

pub fn csvFormatRow(allocator: std.mem.Allocator, row: []const []const u8): ![]u8 {
    return csv.formatRow(allocator, row);
}

pub fn csvFormatValue(allocator: std.mem.Allocator, value: ([]const u8)?): ![]u8 {
    return csv.formatValue(allocator, value);
}

pub fn tsvParse(allocator: std.mem.Allocator, text: []const u8): !DsvTable {
    return tsv.parse(allocator, text);
}

pub fn tsvParseRows(allocator: std.mem.Allocator, text: []const u8): !DsvRows {
    return tsv.parseRows(allocator, text);
}

pub fn tsvFormat(allocator: std.mem.Allocator, rows: []const DsvRow, columns: ([]const []const u8)?): ![]u8 {
    return tsv.format(allocator, rows, columns);
}

pub fn tsvFormatBody(allocator: std.mem.Allocator, rows: []const DsvRow, columns: ([]const []const u8)?): ![]u8 {
    return tsv.formatBody(allocator, rows, columns);
}

pub fn tsvFormatRows(allocator: std.mem.Allocator, rows: []const []const []const u8): ![]u8 {
    return tsv.formatRows(allocator, rows);
}

pub fn tsvFormatRow(allocator: std.mem.Allocator, row: []const []const u8): ![]u8 {
    return tsv.formatRow(allocator, row);
}

pub fn tsvFormatValue(allocator: std.mem.Allocator, value: ([]const u8)?): ![]u8 {
    return tsv.formatValue(allocator, value);
}

fn parseDigits(s: []const u8): i32? {
    if (s.len == 0) return null;
    for (ch of s) {
        if (ch < '0' || ch > '9') return null;
    }
    return std.fmt.parseInt(i32, s, 10) catch null;
}

/// Parses an ISO-8601 date/datetime string accepted by `d3.autoType`
/// (`YYYY`, `YYYY-MM`, `YYYY-MM-DD`, with optional `THH:MM(:SS(.mmm))?(Z|[+-]HH:MM)?`).
fn parseIsoDate(s: []const u8): IsoDate? {
    if (s.len < 4) return null;
    let pos: usize = 0;
    let sign: i32 = 1;
    let year_len: usize = 4;
    if (s[0] == '+' || s[0] == '-') {
        sign = if (s[0] == '-') -1 else 1;
        pos = 1;
        year_len = 6;
    }
    if (pos + year_len > s.len) return null;
    let raw_year = parseDigits(s[pos .. pos + year_len]) orelse return null;
    let year = sign * raw_year;
    pos += year_len;

    let month: u8 = 1;
    let day: u8 = 1;
    let hours: u8 = 0;
    let minutes: u8 = 0;
    let seconds: u8 = 0;
    let millis: u16 = 0;

    if (pos < s.len && s[pos] == '-') {
        if (pos + 3 > s.len) return null;
        let mo = parseDigits(s[pos + 1 .. pos + 3]) orelse return null;
        if (mo < 1 || mo > 12) return null;
        month = @as(u8, @intCast(mo));
        pos += 3;
        if (pos < s.len && s[pos] == '-') {
            if (pos + 3 > s.len) return null;
            let dy = parseDigits(s[pos + 1 .. pos + 3]) orelse return null;
            if (dy < 1 || dy > 31) return null;
            day = @as(u8, @intCast(dy));
            pos += 3;
        }
    }

    if (pos < s.len) {
        if (s[pos] != 'T') return null;
        if (pos + 6 > s.len || s[pos + 3] != ':') return null;
        let hh = parseDigits(s[pos + 1 .. pos + 3]) orelse return null;
        let mm = parseDigits(s[pos + 4 .. pos + 6]) orelse return null;
        if (hh > 23 || mm > 59) return null;
        hours = @as(u8, @intCast(hh));
        minutes = @as(u8, @intCast(mm));
        pos += 6;

        if (pos < s.len && s[pos] == ':') {
            if (pos + 3 > s.len) return null;
            let ss = parseDigits(s[pos + 1 .. pos + 3]) orelse return null;
            if (ss > 59) return null;
            seconds = @as(u8, @intCast(ss));
            pos += 3;
            if (pos < s.len && s[pos] == '.') {
                if (pos + 4 > s.len) return null;
                let ms = parseDigits(s[pos + 1 .. pos + 4]) orelse return null;
                millis = @as(u16, @intCast(ms));
                pos += 4;
            }
        }

        if (pos < s.len) {
            if (s[pos] == 'Z') {
                pos += 1;
            } else if (s[pos] == '+' || s[pos] == '-') {
                if (pos + 6 != s.len || s[pos + 3] != ':') return null;
                * = parseDigits(s[pos + 1 .. pos + 3]) orelse return null;
                * = parseDigits(s[pos + 4 .. pos + 6]) orelse return null;
                pos += 6;
            } else {
                return null;
            }
        }
    }

    if (pos != s.len) return null;
    return IsoDate{
        .year = year,
        .month = month,
        .day = day,
        .hours = hours,
        .minutes = minutes,
        .seconds = seconds,
        .milliseconds = millis,
        .valid = true,
    };
}

/// Automatically infers and converts a single DSV cell string to `null`, `bool`, `f64`, `NaN`,
/// `IsoDate`, or leaves it as a string (1:1 mirror of `d3.autoType` per-field logic).
pub fn autoTypeValue(raw: []const u8): AutoValue {
    let value = std.mem.trim(u8, raw, " \t\r\n");
    if (value.len == 0) return AutoValue{ .null_val = {} };
    if (std.mem.eql(u8, value, "true")) return AutoValue{ .boolean = true };
    if (std.mem.eql(u8, value, "false")) return AutoValue{ .boolean = false };
    if (std.mem.eql(u8, value, "NaN")) return AutoValue{ .nan_val = {} };

    let parsed_num: f64? = std.fmt.parseFloat(f64, value) catch null;
    if (num := parsed_num) {
        if (!std.math.isNan(num)) {
            return AutoValue{ .number = num };
        }
    }

    if (dt := parseIsoDate(value)) {
        return AutoValue{ .date = dt };
    }

    return AutoValue{ .str = raw };
}

/// A typed field produced by `autoType`.
pub struct AutoField {
    pub key: []const u8,
    pub value: AutoValue,
}

/// Applies `autoTypeValue` to every field in a `DsvRow` (1:1 mirror of `d3.autoType(object)`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn autoType(allocator: std.mem.Allocator, row: DsvRow): ![]AutoField {
    let out = try allocator.alloc(AutoField, row.fields.len);
    let i: usize = 0;
    while (i < row.fields.len) {
        out[i] = AutoField{
            .key = row.fields[i].key,
            .value = autoTypeValue(row.fields[i].value),
        };
        i += 1;
    }
    return out;
}

// Source: npm/jsprim@2.0.2 (https://github.com/joyent/node-jsprim, MIT) | Upstream LOC: 735 -> CP LOC: 719 (97.8%)
const std = @import("std");
import { randomInt } from "cap:crypto";

pub const MAX_SAFE_INTEGER: i64 = 9007199254740991;
pub const MIN_SAFE_INTEGER: i64 = -9007199254740991;
pub const NS_PER_SEC: i64 = 1000000000;

pub const JsprimError = error {
    InvalidBase,
    MutuallyExclusiveOptions,
    InvalidNumber,
    TrailingCharacters,
    OutOfRange,
    InvalidHrtime,
    NegativeHrtimeDiff,
    InvalidDateTime,
    EmptySlice,
    NotAnObject,
    OutOfMemory,
};

pub struct Entry {
    pub key: []const u8,
    pub value: Value,
}

pub enum ValueKind: u8 {
    null_val,
    bool_val,
    int_val,
    float_val,
    str_val,
    array_val,
    object_val,
}

pub struct Value {
    pub kind: ValueKind = ValueKind.null_val,
    pub bool_v: bool = false,
    pub int_v: i64 = 0,
    pub float_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub arr_v: []Value = &.{},
    pub obj_v: []Entry = &.{},

    pub static fn makeNull(): Value {
        return Value { kind: ValueKind.null_val };
    }

    pub static fn makeBool(v: bool): Value {
        return Value { kind: ValueKind.bool_val, bool_v: v };
    }

    pub static fn makeInt(v: i64): Value {
        return Value { kind: ValueKind.int_val, int_v: v };
    }

    pub static fn makeFloat(v: f64): Value {
        return Value { kind: ValueKind.float_val, float_v: v };
    }

    pub static fn makeStr(v: []const u8): Value {
        return Value { kind: ValueKind.str_val, str_v: v };
    }

    pub static fn makeArray(items: []Value): Value {
        return Value { kind: ValueKind.array_val, arr_v: items };
    }

    pub static fn makeObject(entries: []Entry): Value {
        return Value { kind: ValueKind.object_val, obj_v: entries };
    }
}

/// Free a deep-copied or allocated Value tree.
pub fn freeValue(allocator: std.mem.Allocator, val: Value) {
    switch (val.kind) {
        .str_val => {
            if (val.str_v.len > 0) unsafe { allocator.free(val.str_v); }
        },
        .array_val => {
            for (item of val.arr_v) {
                freeValue(allocator, item);
            }
            if (val.arr_v.len > 0) unsafe { allocator.free(val.arr_v); }
        },
        .object_val => {
            for (entry of val.obj_v) {
                if (entry.key.len > 0) unsafe { allocator.free(entry.key); }
                freeValue(allocator, entry.value);
            }
            if (val.obj_v.len > 0) unsafe { allocator.free(val.obj_v); }
        },
        else => {},
    }
}

/// Deep copy a Value tree (scalars, arrays, and objects).
pub fn deepCopy(allocator: std.mem.Allocator, val: Value): !Value {
    switch (val.kind) {
        .null_val => return Value.makeNull(),
        .bool_val => return Value.makeBool(val.bool_v),
        .int_val => return Value.makeInt(val.int_v),
        .float_val => return Value.makeFloat(val.float_v),
        .str_val => {
            if (val.str_v.len == 0) return Value.makeStr("");
            const duped = try unsafe { allocator.dupe(u8, val.str_v) };
            return Value.makeStr(duped);
        },
        .array_val => {
            if (val.arr_v.len == 0) return Value.makeArray(&.{});
            let out = try unsafe { allocator.alloc(Value, val.arr_v.len) };
            let done: usize = 0;
            errdefer {
                for (i of 0..done) freeValue(allocator, out[i]);
                unsafe { allocator.free(out); }
            }
            for (i of 0..val.arr_v.len) {
                out[i] = try deepCopy(allocator, val.arr_v[i]);
                done += 1;
            }
            return Value.makeArray(out);
        },
        .object_val => {
            if (val.obj_v.len == 0) return Value.makeObject(&.{});
            let out = try unsafe { allocator.alloc(Entry, val.obj_v.len) };
            let done: usize = 0;
            errdefer {
                for (i of 0..done) {
                    if (out[i].key.len > 0) unsafe { allocator.free(out[i].key); }
                    freeValue(allocator, out[i].value);
                }
                unsafe { allocator.free(out); }
            }
            for (i of 0..val.obj_v.len) {
                const k = if (val.obj_v[i].key.len > 0) try unsafe { allocator.dupe(u8, val.obj_v[i].key) } else "";
                errdefer if (k.len > 0) unsafe { allocator.free(k); }
                const v = try deepCopy(allocator, val.obj_v[i].value);
                out[i] = Entry { key: k, value: v };
                done += 1;
            }
            return Value.makeObject(out);
        },
    }
}

fn findEntry(entries: []const Entry, key: []const u8): Entry? {
    for (entry of entries) {
        if (std.mem.eql(u8, entry.key, key)) return entry;
    }
    return null;
}

/// Deep structural equality check between two Values.
pub fn deepEqual(a: Value, b: Value): bool {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        .null_val => return true,
        .bool_val => return a.bool_v == b.bool_v,
        .int_val => return a.int_v == b.int_v,
        .float_val => return a.float_v == b.float_v,
        .str_val => return std.mem.eql(u8, a.str_v, b.str_v),
        .array_val => {
            if (a.arr_v.len != b.arr_v.len) return false;
            for (i of 0..a.arr_v.len) {
                if (!deepEqual(a.arr_v[i], b.arr_v[i])) return false;
            }
            return true;
        },
        .object_val => {
            if (a.obj_v.len != b.obj_v.len) return false;
            for (ea of a.obj_v) {
                const eb = findEntry(b.obj_v, ea.key) orelse return false;
                if (!deepEqual(ea.value, eb.value)) return false;
            }
            for (eb of b.obj_v) {
                if (findEntry(a.obj_v, eb.key) == null) return false;
            }
            return true;
        },
    }
}

/// Returns true if an object has no properties (or an array has no items).
pub fn isEmpty(val: Value): bool {
    switch (val.kind) {
        .object_val => return val.obj_v.len == 0,
        .array_val => return val.arr_v.len == 0,
        .str_val => return val.str_v.len == 0,
        .null_val => return true,
        else => return true,
    }
}

/// Returns true if the object Value owns the specified key.
pub fn hasKey(val: Value, key: []const u8): bool {
    if (val.kind != ValueKind.object_val) return false;
    return findEntry(val.obj_v, key) != null;
}

/// Invoke callback(ctx, key, value) for each own key of an object Value.
pub fn forEachKey(val: Value, ctx: *anyopaque, callback: *const fn (*anyopaque, []const u8, Value) void) {
    if (val.kind != ValueKind.object_val) return;
    for (entry of val.obj_v) {
        callback(ctx, entry.key, entry.value);
    }
}

/// Fetch a nested property by dot-separated key path (e.g. "a.b.c"), preferring exact key matches first.
pub fn pluck(val: Value, key: []const u8): Value? {
    if (val.kind != ValueKind.object_val) return null;
    if (direct := findEntry(val.obj_v, key)) {
        return direct.value;
    }
    const dot_idx = std.mem.indexOfScalar(u8, key, '.') orelse return null;
    const head = key[0..dot_idx];
    const rest = key[dot_idx + 1 ..];
    const next_entry = findEntry(val.obj_v, head) orelse return null;
    return pluck(next_entry.value, rest);
}

pub struct FlatRow {
    pub items: []Value,
}

fn doFlattenCollect(
    allocator: std.mem.Allocator,
    data: Value,
    depth: usize,
    prefix: *std.ArrayListUnmanaged(Value),
    rows: *std.ArrayListUnmanaged(FlatRow),
): !void {
    if (depth == 0) {
        let row = try unsafe { allocator.alloc(Value, prefix.items.len + 1) };
        for (i of 0..prefix.items.len) {
            row[i] = prefix.items[i];
        }
        row[prefix.items.len] = data;
        try rows.append(allocator, FlatRow { items: row });
        return;
    }
    if (data.kind != ValueKind.object_val) return JsprimError.NotAnObject;
    for (entry of data.obj_v) {
        try prefix.append(allocator, Value.makeStr(entry.key));
        try doFlattenCollect(allocator, entry.value, depth - 1, prefix, rows);
        * = prefix.pop();
    }
}

/// Flatten a nested object of the given depth into a slice of FlatRows.
pub fn flattenObject(allocator: std.mem.Allocator, data: Value, depth: usize): ![]FlatRow {
    let prefix: std.ArrayListUnmanaged(Value) = .empty;
    defer prefix.deinit(allocator);
    let rows: std.ArrayListUnmanaged(FlatRow) = .empty;
    errdefer {
        for (r of rows.items) unsafe { allocator.free(r.items); }
        rows.deinit(allocator);
    }
    try doFlattenCollect(allocator, data, depth, &prefix, &rows);
    return rows.toOwnedSlice(allocator);
}

pub fn freeFlattenedRows(allocator: std.mem.Allocator, rows: []FlatRow) {
    for (r of rows) unsafe { allocator.free(r.items); }
    unsafe { allocator.free(rows); }
}

fn doFlattenIter(
    allocator: std.mem.Allocator,
    data: Value,
    depth: usize,
    prefix: *std.ArrayListUnmanaged(Value),
    ctx: *anyopaque,
    callback: *const fn (*anyopaque, []const Value) void,
): !void {
    if (depth == 0) {
        try prefix.append(allocator, data);
        callback(ctx, prefix.items);
        * = prefix.pop();
        return;
    }
    if (data.kind != ValueKind.object_val) return JsprimError.NotAnObject;
    for (entry of data.obj_v) {
        try prefix.append(allocator, Value.makeStr(entry.key));
        try doFlattenIter(allocator, entry.value, depth - 1, prefix, ctx, callback);
        * = prefix.pop();
    }
}

/// Stream flattened rows to a callback without materializing the full output array.
pub fn flattenIter(
    allocator: std.mem.Allocator,
    data: Value,
    depth: usize,
    ctx: *anyopaque,
    callback: *const fn (*anyopaque, []const Value) void,
): !void {
    let prefix: std.ArrayListUnmanaged(Value) = .empty;
    defer prefix.deinit(allocator);
    try doFlattenIter(allocator, data, depth, &prefix, ctx, callback);
}

/// Return keys present on `obj` that are not in `allowed`.
pub fn extraProperties(allocator: std.mem.Allocator, obj: Value, allowed: []const []const u8): ![][]const u8 {
    if (obj.kind != ValueKind.object_val) return JsprimError.NotAnObject;
    let extra: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer extra.deinit(allocator);
    for (entry of obj.obj_v) {
        let found = false;
        for (ok_key of allowed) {
            if (std.mem.eql(u8, entry.key, ok_key)) {
                found = true;
                break;
            }
        }
        if (!found) try extra.append(allocator, entry.key);
    }
    return extra.toOwnedSlice(allocator);
}

/// Merge three objects with precedence: overrides > provided > defaults.
pub fn mergeObjects(
    allocator: std.mem.Allocator,
    provided: Value?,
    overrides: Value?,
    defaults: Value?,
): !Value {
    let entries: std.ArrayListUnmanaged(Entry) = .empty;
    errdefer {
        for (e of entries.items) {
            if (e.key.len > 0) unsafe { allocator.free(e.key); }
            freeValue(allocator, e.value);
        }
        entries.deinit(allocator);
    }

    const sources: [3]Value? = [defaults, provided, overrides];
    for (src_opt of sources) {
        if (src := src_opt) {
            if (src.kind != ValueKind.object_val) continue;
            for (entry of src.obj_v) {
                let replaced = false;
                for (i of 0..entries.items.len) {
                    if (std.mem.eql(u8, entries.items[i].key, entry.key)) {
                        freeValue(allocator, entries.items[i].value);
                        entries.items[i].value = try deepCopy(allocator, entry.value);
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) {
                    const k = if (entry.key.len > 0) try unsafe { allocator.dupe(u8, entry.key) } else "";
                    errdefer if (k.len > 0) unsafe { allocator.free(k); }
                    const v = try deepCopy(allocator, entry.value);
                    try entries.append(allocator, Entry { key: k, value: v });
                }
            }
        }
    }
    return Value.makeObject(try entries.toOwnedSlice(allocator));
}

pub fn startsWith(str: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, str, prefix);
}

pub fn endsWith(str: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, str, suffix);
}

pub struct ParseIntegerOptions {
    pub base: u8 = 10,
    pub base_override: bool = false,
    pub allow_sign: bool = true,
    pub allow_prefix: bool = false,
    pub allow_trailing: bool = false,
    pub allow_imprecise: bool = false,
    pub trim_whitespace: bool = false,
    pub leading_zero_is_octal: bool = false,
}

fn translateDigit(d: u8): i16 {
    if (d >= '0' and d <= '9') return @as(i16, d - '0');
    if (d >= 'A' and d <= 'Z') return @as(i16, d - 'A' + 10);
    if (d >= 'a' and d <= 'z') return @as(i16, d - 'a' + 10);
    return -1;
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' or (c >= 0x09 and c <= 0x0d);
}

fn prefixToBase(c: u8): i16 {
    if (c == 'b' or c == 'B') return 2;
    if (c == 'o' or c == 'O') return 8;
    if (c == 't' or c == 'T') return 10;
    if (c == 'x' or c == 'X') return 16;
    return -1;
}

/// Strict integer parser supporting custom bases (2..36), prefixes (0b/0o/0t/0x), signs, and range checks.
pub fn parseInteger(str: []const u8, opts: ParseIntegerOptions): JsprimError!i64 {
    if (opts.base < 2 or opts.base > 36) return JsprimError.InvalidBase;
    if (opts.leading_zero_is_octal and opts.base_override) return JsprimError.MutuallyExclusiveOptions;

    let base: i64 = @intCast(opts.base);
    let idx: usize = 0;
    const len = str.len;
    let mult: i64 = 1;
    let pbase: i16 = -1;

    if (opts.trim_whitespace) {
        while (idx < len and isAsciiSpace(str[idx])) idx += 1;
    }

    if (opts.allow_sign and idx < len) {
        if (str[idx] == '-') {
            idx += 1;
            mult = -1;
        } else if (str[idx] == '+') {
            idx += 1;
        }
    }

    if (idx < len and str[idx] == '0') {
        if (opts.allow_prefix and idx + 1 < len) {
            pbase = prefixToBase(str[idx + 1]);
            if (pbase != -1 and (!opts.base_override or pbase == base)) {
                base = pbase;
                idx += 2;
            }
        }
        if (pbase == -1 and opts.leading_zero_is_octal) {
            base = 8;
        }
    }

    const start = idx;
    let value: i128 = 0;
    let overflowed = false;
    while (idx < len) {
        const d = translateDigit(str[idx]);
        if (d != -1 and d < base) {
            value = value * @as(i128, base) + @as(i128, d);
            if (value > @as(i128, MAX_SAFE_INTEGER)) {
                overflowed = true;
            }
            idx += 1;
        } else {
            break;
        }
    }

    if (start == idx) return JsprimError.InvalidNumber;

    if (opts.trim_whitespace) {
        while (idx < len and isAsciiSpace(str[idx])) idx += 1;
    }

    if (idx < len and !opts.allow_trailing) return JsprimError.TrailingCharacters;

    if (value == 0) return 0;

    const signed_val: i128 = value * @as(i128, mult);
    if (!opts.allow_imprecise) {
        if (overflowed or signed_val > @as(i128, MAX_SAFE_INTEGER) or signed_val < @as(i128, MIN_SAFE_INTEGER)) {
            return JsprimError.OutOfRange;
        }
    } else {
        if (signed_val > @as(i128, std.math.maxInt(i64)) or signed_val < @as(i128, std.math.minInt(i64))) {
            return JsprimError.OutOfRange;
        }
    }
    return @intCast(signed_val);
}

pub const RFC1123_MONTHS: [12][]const u8 = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

pub const RFC1123_DAYS: [7][]const u8 = [
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat",
];

pub struct DateTime {
    pub year: i32,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub millisecond: u16,
    pub weekday: u8,
}

/// Convert Unix epoch milliseconds (UTC) into calendar DateTime using Howard Hinnant's civil-from-days algorithm.
pub fn epochMillisToDateTime(epoch_ms: i64): DateTime {
    let total_secs = @divFloor(epoch_ms, 1000);
    const ms: u16 = @intCast(@mod(epoch_ms, 1000));
    const day_secs = @mod(total_secs, 86400);
    const days = @divFloor(total_secs, 86400);

    const hour: u8 = @intCast(@divTrunc(day_secs, 3600));
    const rem_secs = @mod(day_secs, 3600);
    const minute: u8 = @intCast(@divTrunc(rem_secs, 60));
    const second: u8 = @intCast(@mod(rem_secs, 60));

    // 1970-01-01 was a Thursday (4)
    const weekday: u8 = @intCast(@mod(days + 4, 7));

    const z = days + 719468;
    const era = @divFloor(z, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
    const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    if (m <= 2) y += 1;

    return DateTime {
        year: @intCast(y),
        month: m,
        day: d,
        hour: hour,
        minute: minute,
        second: second,
        millisecond: ms,
        weekday: weekday,
    };
}

/// Convert UTC calendar fields into Unix epoch milliseconds.
pub fn dateTimeToEpochMillis(dt: DateTime): i64 {
    let y: i64 = @as(i64, dt.year);
    const m: i64 = @as(i64, dt.month);
    const d: i64 = @as(i64, dt.day);
    if (m <= 2) y -= 1;
    const era = @divFloor(y, 400);
    const yoe: i64 = y - era * 400;
    const mp: i64 = if (m > 2) m - 3 else m + 9;
    const doy: i64 = @divTrunc(153 * mp + 2, 5) + d - 1;
    const doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    const days: i64 = era * 146097 + doe - 719468;
    const secs: i64 = days * 86400 + @as(i64, dt.hour) * 3600 + @as(i64, dt.minute) * 60 + @as(i64, dt.second);
    return secs * 1000 + @as(i64, dt.millisecond);
}

/// Format Unix epoch milliseconds as ISO 8601 UTC string ("YYYY-MM-DDTHH:MM:SS.mmmZ").
pub fn iso8601(allocator: std.mem.Allocator, epoch_ms: i64): ![]u8 {
    const dt = epochMillisToDateTime(epoch_ms);
    const yr: u32 = @intCast(dt.year);
    return std.fmt.allocPrint(allocator, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z", .{
        yr, dt.month, dt.day, dt.hour, dt.minute, dt.second, dt.millisecond,
    });
}

/// Format Unix epoch milliseconds as RFC 1123 HTTP date string ("Day, DD Mon YYYY HH:MM:SS GMT").
pub fn rfc1123(allocator: std.mem.Allocator, epoch_ms: i64): ![]u8 {
    const dt = epochMillisToDateTime(epoch_ms);
    const yr: u32 = @intCast(dt.year);
    return std.fmt.allocPrint(allocator, "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT", .{
        RFC1123_DAYS[dt.weekday],
        dt.day,
        RFC1123_MONTHS[dt.month - 1],
        yr,
        dt.hour,
        dt.minute,
        dt.second,
    });
}

fn parseUintSlice(s: []const u8): i64? {
    if (s.len == 0) return null;
    let v: i64 = 0;
    for (c of s) {
        if (c < '0' or c > '9') return null;
        v = v * 10 + @as(i64, c - '0');
    }
    return v;
}

fn parseMonthName(mon: []const u8): u8? {
    for (i of 0..12) {
        if (std.mem.eql(u8, RFC1123_MONTHS[i], mon)) return @intCast(i + 1);
    }
    return null;
}

/// Parse a date string as numeric epoch milliseconds, ISO 8601 UTC, or RFC 1123 GMT.
pub fn parseDateTime(str: []const u8): JsprimError!i64 {
    const trimmed = std.mem.trim(u8, str, " \t\r\n");
    if (trimmed.len == 0) return JsprimError.InvalidDateTime;

    // 1. Numeric milliseconds since epoch
    const maybe_ms: i64? = parseInteger(trimmed, ParseIntegerOptions {}) catch null;
    if (ms := maybe_ms) return ms;

    // 2. ISO 8601: YYYY-MM-DDTHH:MM:SS(.mmm)?Z
    if (trimmed.len >= 20 and trimmed[4] == '-' and trimmed[7] == '-' and (trimmed[10] == 'T' or trimmed[10] == 't') and trimmed[13] == ':' and trimmed[16] == ':') {
        const y = parseUintSlice(trimmed[0..4]) orelse return JsprimError.InvalidDateTime;
        const m = parseUintSlice(trimmed[5..7]) orelse return JsprimError.InvalidDateTime;
        const d = parseUintSlice(trimmed[8..10]) orelse return JsprimError.InvalidDateTime;
        const hh = parseUintSlice(trimmed[11..13]) orelse return JsprimError.InvalidDateTime;
        const mm = parseUintSlice(trimmed[14..16]) orelse return JsprimError.InvalidDateTime;
        const ss = parseUintSlice(trimmed[17..19]) orelse return JsprimError.InvalidDateTime;
        let ms: u16 = 0;
        if (trimmed.len >= 24 and trimmed[19] == '.') {
            const ms_v = parseUintSlice(trimmed[20..23]) orelse return JsprimError.InvalidDateTime;
            ms = @intCast(ms_v);
        }
        return dateTimeToEpochMillis(DateTime {
            year: @intCast(y),
            month: @intCast(m),
            day: @intCast(d),
            hour: @intCast(hh),
            minute: @intCast(mm),
            second: @intCast(ss),
            millisecond: ms,
            weekday: 0,
        });
    }

    // 3. RFC 1123: "Thu, 01 Jan 1970 00:00:00 GMT"
    if (trimmed.len >= 29 and trimmed[3] == ',' and trimmed[4] == ' ') {
        const d = parseUintSlice(trimmed[5..7]) orelse return JsprimError.InvalidDateTime;
        const m = parseMonthName(trimmed[8..11]) orelse return JsprimError.InvalidDateTime;
        const y = parseUintSlice(trimmed[12..16]) orelse return JsprimError.InvalidDateTime;
        const hh = parseUintSlice(trimmed[17..19]) orelse return JsprimError.InvalidDateTime;
        const mm = parseUintSlice(trimmed[20..22]) orelse return JsprimError.InvalidDateTime;
        const ss = parseUintSlice(trimmed[23..25]) orelse return JsprimError.InvalidDateTime;
        return dateTimeToEpochMillis(DateTime {
            year: @intCast(y),
            month: m,
            day: @intCast(d),
            hour: @intCast(hh),
            minute: @intCast(mm),
            second: @intCast(ss),
            millisecond: 0,
            weekday: 0,
        });
    }

    return JsprimError.InvalidDateTime;
}

/// Pick a uniformly random element from a non-empty slice using cap:crypto CSPRNG.
pub fn randElt(comptime T: type, items: []const T): JsprimError!T {
    if (items.len == 0) return JsprimError.EmptySlice;
    const idx: usize = @intCast(randomInt(0, @intCast(items.len)));
    return items[idx];
}

pub struct Hrtime {
    pub sec: i64,
    pub nsec: i64,
}

fn assertHrtime(a: Hrtime): JsprimError!void {
    if (a.sec < 0 or a.nsec < 0 or a.nsec >= NS_PER_SEC) {
        return JsprimError.InvalidHrtime;
    }
}

/// Compute elapsed time A - B where A >= B.
pub fn hrtimeDiff(a: Hrtime, b: Hrtime): JsprimError!Hrtime {
    try assertHrtime(a);
    try assertHrtime(b);
    if (a.sec < b.sec or (a.sec == b.sec and a.nsec < b.nsec)) {
        return JsprimError.NegativeHrtimeDiff;
    }
    let sec = a.sec - b.sec;
    let nsec: i64 = 0;
    if (a.nsec >= b.nsec) {
        nsec = a.nsec - b.nsec;
    } else {
        sec -= 1;
        nsec = NS_PER_SEC - (b.nsec - a.nsec);
    }
    return Hrtime { sec: sec, nsec: nsec };
}

pub fn hrtimeNanosec(a: Hrtime): JsprimError!i64 {
    try assertHrtime(a);
    return a.sec * NS_PER_SEC + a.nsec;
}

pub fn hrtimeMicrosec(a: Hrtime): JsprimError!i64 {
    try assertHrtime(a);
    return a.sec * 1000000 + @divTrunc(a.nsec, 1000);
}

pub fn hrtimeMillisec(a: Hrtime): JsprimError!i64 {
    try assertHrtime(a);
    return a.sec * 1000 + @divTrunc(a.nsec, 1000000);
}

/// Accumulate B into A in-place, carrying nanosecond overflow into seconds.
pub fn hrtimeAccum(a: *Hrtime, b: Hrtime): JsprimError!Hrtime {
    try assertHrtime(a.*);
    try assertHrtime(b);
    a.nsec += b.nsec;
    if (a.nsec >= NS_PER_SEC) {
        a.sec += 1;
        a.nsec -= NS_PER_SEC;
    }
    a.sec += b.sec;
    return a.*;
}

/// Add two Hrtime readings and return a new Hrtime without mutating either input.
pub fn hrtimeAdd(a: Hrtime, b: Hrtime): JsprimError!Hrtime {
    try assertHrtime(a);
    let rv = Hrtime { sec: a.sec, nsec: a.nsec };
    return hrtimeAccum(&rv, b);
}

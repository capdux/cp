// Serializers for slog: KeyValueTextSerializer (logfmt), JsonSerializer (RFC 8259),
// CountingSerializer, and CollectingSerializer.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Key, LogValue, LogValueTag, BytesKind, appendJsonEscapedString } from "./key.cp";
import { SingleKV, BorrowedKV, OwnedKVList } from "./kv.cp";
import { Record } from "./record.cp";

/// Returns `true` if a logfmt value needs surrounding double quotes.
fn needsLogfmtQuoting(s: []const u8): bool {
    if (s.len == 0) {
        return true;
    }
    for (c of s) {
        if (c <= 0x20 || c == '=' || c == '"' || c == '\\') {
            return true;
        }
    }
    return false;
}

/// Append a logfmt-formatted string value (quoting and escaping if necessary).
fn appendLogfmtValue(
    alloc: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    val: []const u8,
): !void {
    if (!needsLogfmtQuoting(val)) {
        try buf.appendSlice(alloc, val);
        return;
    }
    try appendJsonEscapedString(alloc, buf, val);
}

/// Key-value text serializer emitting `key=value` logfmt pairs (mirrors `slog::Serializer`).
pub struct TextSerializer {
    buf: std.ArrayListUnmanaged(u8),
    count: usize,
    separator: []const u8,

    pub static fn init(): TextSerializer {
        return TextSerializer {
            buf: std.ArrayListUnmanaged(u8).empty,
            count: 0,
            separator: ", ",
        };
    }

    pub static fn withSeparator(sep: []const u8): TextSerializer {
        return TextSerializer {
            buf: std.ArrayListUnmanaged(u8).empty,
            count: 0,
            separator: sep,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
        _.count = 0;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn emittedCount(): usize {
        return _.count;
    }

    pub fn emitValue(*_, alloc: std.mem.Allocator, k: Key, v: LogValue): !void {
        if (_.count > 0) {
            try _.buf.appendSlice(alloc, _.separator);
        }
        try _.buf.appendSlice(alloc, k.asStr());
        try _.buf.append(alloc, '=');
        const txt = try v.formatText(alloc);
        defer { unsafe { alloc.free(txt); } }
        if (v.tag == LogValueTag.str_val || v.tag == LogValueTag.err_val) {
            try appendLogfmtValue(alloc, &_.buf, txt);
        } else {
            try _.buf.appendSlice(alloc, txt);
        }
        _.count += 1;
    }

    pub fn emitBool(*_, alloc: std.mem.Allocator, k: []const u8, v: bool): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromBool(v));
    }

    pub fn emitChar(*_, alloc: std.mem.Allocator, k: []const u8, v: u21): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromChar(v));
    }

    pub fn emitI8(*_, alloc: std.mem.Allocator, k: []const u8, v: i8): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromI8(v));
    }

    pub fn emitU8(*_, alloc: std.mem.Allocator, k: []const u8, v: u8): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromU8(v));
    }

    pub fn emitI16(*_, alloc: std.mem.Allocator, k: []const u8, v: i16): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromI16(v));
    }

    pub fn emitU16(*_, alloc: std.mem.Allocator, k: []const u8, v: u16): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromU16(v));
    }

    pub fn emitI32(*_, alloc: std.mem.Allocator, k: []const u8, v: i32): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromI32(v));
    }

    pub fn emitU32(*_, alloc: std.mem.Allocator, k: []const u8, v: u32): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromU32(v));
    }

    pub fn emitI64(*_, alloc: std.mem.Allocator, k: []const u8, v: i64): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromI64(v));
    }

    pub fn emitU64(*_, alloc: std.mem.Allocator, k: []const u8, v: u64): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromU64(v));
    }

    pub fn emitI128(*_, alloc: std.mem.Allocator, k: []const u8, v: i128): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromI128(v));
    }

    pub fn emitU128(*_, alloc: std.mem.Allocator, k: []const u8, v: u128): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromU128(v));
    }

    pub fn emitIsize(*_, alloc: std.mem.Allocator, k: []const u8, v: isize): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromIsize(v));
    }

    pub fn emitUsize(*_, alloc: std.mem.Allocator, k: []const u8, v: usize): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromUsize(v));
    }

    pub fn emitF32(*_, alloc: std.mem.Allocator, k: []const u8, v: f32): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromF32(v));
    }

    pub fn emitF64(*_, alloc: std.mem.Allocator, k: []const u8, v: f64): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromF64(v));
    }

    pub fn emitStr(*_, alloc: std.mem.Allocator, k: []const u8, v: []const u8): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromStr(v));
    }

    pub fn emitUnit(*_, alloc: std.mem.Allocator, k: []const u8): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.unit());
    }

    pub fn emitNone(*_, alloc: std.mem.Allocator, k: []const u8): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.none());
    }

    pub fn emitBytes(*_, alloc: std.mem.Allocator, k: []const u8, data: []const u8, kind: BytesKind): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromBytes(data, kind));
    }

    pub fn emitSingleKv(*_, alloc: std.mem.Allocator, kv: SingleKV): !void {
        try _.emitValue(alloc, kv.key, kv.value);
    }

    pub fn emitBorrowedKv(*_, alloc: std.mem.Allocator, kvs: BorrowedKV): !void {
        for (kv of kvs.items) {
            try _.emitSingleKv(alloc, kv);
        }
    }

    pub fn emitOwnedKvList(*_, alloc: std.mem.Allocator, kvs: OwnedKVList): !void {
        for (kv of kvs.asSlice()) {
            try _.emitSingleKv(alloc, kv);
        }
    }

    /// Format a full log line: `LEVEL msg, k1=v1, k2=v2\n`.
    pub fn formatRecord(
        *_,
        alloc: std.mem.Allocator,
        rec: Record,
        logger_kvs: OwnedKVList,
    ): ![]u8 {
        _.reset();
        let line = OwnedBytes.init(alloc);

        try line.appendSlice(rec.level().asShortStr());
        try line.appendByte(' ');
        if (rec.tag().len > 0) {
            try line.appendByte('[');
            try line.appendSlice(rec.tag());
            try line.appendSlice("] ");
        }
        try line.appendSlice(rec.msg());

        try _.emitOwnedKvList(alloc, logger_kvs);
        try _.emitBorrowedKv(alloc, rec.kv());

        if (_.buf.items.len > 0) {
            try line.appendSlice(", ");
            try line.appendSlice(_.buf.items);
        }
        try line.appendByte('\n');
        return try line.toOwnedSlice();
    }
}

/// JSON object serializer emitting structured NDJSON lines (`{"level":"INFO","msg":"...",...}\n`).
pub struct JsonSerializer {
    buf: std.ArrayListUnmanaged(u8),
    count: usize,

    pub static fn init(): JsonSerializer {
        return JsonSerializer {
            buf: std.ArrayListUnmanaged(u8).empty,
            count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
        _.count = 0;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn emittedCount(): usize {
        return _.count;
    }

    pub fn emitValue(*_, alloc: std.mem.Allocator, k: Key, v: LogValue): !void {
        if (_.count > 0) {
            try _.buf.append(alloc, ',');
        }
        try appendJsonEscapedString(alloc, &_.buf, k.asStr());
        try _.buf.append(alloc, ':');
        try v.appendJson(alloc, &_.buf);
        _.count += 1;
    }

    pub fn emitStr(*_, alloc: std.mem.Allocator, k: []const u8, v: []const u8): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromStr(v));
    }

    pub fn emitI64(*_, alloc: std.mem.Allocator, k: []const u8, v: i64): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromI64(v));
    }

    pub fn emitU64(*_, alloc: std.mem.Allocator, k: []const u8, v: u64): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromU64(v));
    }

    pub fn emitBool(*_, alloc: std.mem.Allocator, k: []const u8, v: bool): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromBool(v));
    }

    pub fn emitF64(*_, alloc: std.mem.Allocator, k: []const u8, v: f64): !void {
        try _.emitValue(alloc, Key.fromStatic(k), LogValue.fromF64(v));
    }

    /// Format a full structured JSON line for `rec` + `logger_kvs`.
    pub fn formatRecord(
        *_,
        alloc: std.mem.Allocator,
        rec: Record,
        logger_kvs: OwnedKVList,
    ): ![]u8 {
        _.reset();
        try _.buf.append(alloc, '{');
        try _.emitStr(alloc, "level", rec.level().asStr());
        try _.emitStr(alloc, "msg", rec.msg());
        if (rec.tag().len > 0) {
            try _.emitStr(alloc, "tag", rec.tag());
        }
        if (rec.file().len > 0) {
            try _.emitStr(alloc, "file", rec.file());
            try _.emitU64(alloc, "line", @intCast(rec.line()));
        }
        for (kv of logger_kvs.asSlice()) {
            try _.emitValue(alloc, kv.key, kv.value);
        }
        for (kv of rec.kv().items) {
            try _.emitValue(alloc, kv.key, kv.value);
        }
        try _.buf.appendSlice(alloc, "}\n");
        return try unsafe { alloc.dupe(u8, _.buf.items) };
    }
}

/// Lightweight serializer that counts emitted key-value pairs without allocating output.
pub struct CountingSerializer {
    field_count: usize,
    key_bytes: usize,

    pub static fn init(): CountingSerializer {
        return CountingSerializer { field_count: 0, key_bytes: 0 };
    }

    pub fn emitKv(*_, kv: SingleKV) {
        _.field_count += 1;
        _.key_bytes += kv.key.len();
    }

    pub fn emitAll(*_, logger_kvs: OwnedKVList, rec_kvs: BorrowedKV) {
        for (kv of logger_kvs.asSlice()) {
            _.emitKv(kv);
        }
        for (kv of rec_kvs.items) {
            _.emitKv(kv);
        }
    }

    pub fn reset(*_) {
        _.field_count = 0;
        _.key_bytes = 0;
    }
}

/// Collected `(key, formatted_value)` pair emitted by `CollectingSerializer`.
pub struct CollectedField {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// Serializer that collects every emitted field into an inspectable list (great for testing).
pub struct CollectingSerializer {
    fields: std.ArrayListUnmanaged(CollectedField),

    pub static fn init(): CollectingSerializer {
        return CollectingSerializer {
            fields: std.ArrayListUnmanaged(CollectedField).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.fields.items.len) {
            _.fields.items[i].deinit(alloc);
        }
        _.fields.deinit(alloc);
    }

    pub fn emitValue(*_, alloc: std.mem.Allocator, k: Key, v: LogValue): !void {
        const k_dup = try unsafe { alloc.dupe(u8, k.asStr()) };
        errdefer { unsafe { alloc.free(k_dup); } }
        const v_txt = try v.formatText(alloc);
        try _.fields.append(alloc, CollectedField { key: k_dup, value: v_txt });
    }

    pub fn emitAll(*_, alloc: std.mem.Allocator, logger_kvs: OwnedKVList, rec_kvs: BorrowedKV): !void {
        for (kv of logger_kvs.asSlice()) {
            try _.emitValue(alloc, kv.key, kv.value);
        }
        for (kv of rec_kvs.items) {
            try _.emitValue(alloc, kv.key, kv.value);
        }
    }

    pub fn len(): usize {
        return _.fields.items.len;
    }

    /// Find the last collected value for `key_name`, or `null`.
    pub fn findLast(key_name: []const u8): ([]const u8)? {
        let i: usize = _.fields.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.fields.items[i].key, key_name)) {
                return _.fields.items[i].value;
            }
        }
        return null;
    }
}

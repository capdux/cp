// Safetensors JSON header parser and serializer.
// Reuses `cap:json` string escaping / unescaping primitives.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { quoteJsonString, unescapeJsonContent } from "cap:json";
import { Dtype, SafeTensorError, dtypeName, parseDtype } from "./dtype.cp";

pub struct MetadataEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct HeaderTensorRef {
    pub name: []const u8,
    pub dtype: Dtype,
    pub shape: []const usize,
    pub offset_start: usize,
    pub offset_end: usize,
}

pub struct ParsedTensor {
    pub name: []u8,
    pub dtype: Dtype,
    pub shape: []usize,
    pub offset_start: usize,
    pub offset_end: usize,
}

pub struct ParsedHeader {
    pub entries: []MetadataEntry,
    pub tensors: []ParsedTensor,
}

struct JsonCursor {
    src: []const u8,
    pos: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn expectChar(*_, ch: u8): SafeTensorError!void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != ch) {
            return SafeTensorError.InvalidHeaderDeserialization;
        }
        _.pos += 1;
    }

    fn parseString(*_, allocator: std.mem.Allocator): SafeTensorError![]u8 {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return SafeTensorError.InvalidHeaderDeserialization;
        }
        _.pos += 1;
        const start: usize = _.pos;
        let has_escape: bool = false;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\') {
                has_escape = true;
                _.pos += 2;
                if (_.pos > _.src.len) return SafeTensorError.InvalidHeaderDeserialization;
            } else if (c == '"') {
                const raw = _.src[start.._.pos];
                _.pos += 1;
                if (!has_escape) {
                    const dup = unsafe { allocator.dupe(u8, raw) } catch return SafeTensorError.OutOfMemory;
                    return dup;
                }
                let tmp = unsafe { allocator.alloc(u8, raw.len) } catch return SafeTensorError.OutOfMemory;
                defer { unsafe { allocator.free(tmp); } }
                const unesc = unescapeJsonContent(raw, tmp) orelse return SafeTensorError.InvalidHeaderDeserialization;
                return unsafe { allocator.dupe(u8, unesc) } catch return SafeTensorError.OutOfMemory;
            } else {
                _.pos += 1;
            }
        }
        return SafeTensorError.InvalidHeaderDeserialization;
    }

    fn parseUsize(*_): SafeTensorError!usize {
        _.skipWs();
        if (_.pos >= _.src.len) return SafeTensorError.InvalidHeaderDeserialization;
        const start: usize = _.pos;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == start) return SafeTensorError.InvalidHeaderDeserialization;
        const val = std.fmt.parseInt(usize, _.src[start.._.pos], 10) catch return SafeTensorError.InvalidHeaderDeserialization;
        return val;
    }

    fn parseUsizeArray(*_, allocator: std.mem.Allocator): SafeTensorError![]usize {
        try _.expectChar('[');
        let list: std.ArrayListUnmanaged(usize) = .empty;
        errdefer list.deinit(allocator);
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return list.toOwnedSlice(allocator) catch return SafeTensorError.OutOfMemory;
        }
        while (true) {
            const v = try _.parseUsize();
            list.append(allocator, v) catch return SafeTensorError.OutOfMemory;
            _.skipWs();
            if (_.pos >= _.src.len) return SafeTensorError.InvalidHeaderDeserialization;
            if (_.src[_.pos] == ',') {
                _.pos += 1;
            } else if (_.src[_.pos] == ']') {
                _.pos += 1;
                break;
            } else {
                return SafeTensorError.InvalidHeaderDeserialization;
            }
        }
        return list.toOwnedSlice(allocator) catch return SafeTensorError.OutOfMemory;
    }
}

fn parseMetadataMap(cur: *JsonCursor, allocator: std.mem.Allocator): SafeTensorError![]MetadataEntry {
    try cur.expectChar('{');
    let entries: std.ArrayListUnmanaged(MetadataEntry) = .empty;
    errdefer {
        for (i of 0..entries.items.len) {
            unsafe { allocator.free(entries.items[i].key); }
            unsafe { allocator.free(entries.items[i].value); }
        }
        entries.deinit(allocator);
    }
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return entries.toOwnedSlice(allocator) catch return SafeTensorError.OutOfMemory;
    }
    while (true) {
        const k = try cur.parseString(allocator);
        errdefer { unsafe { allocator.free(k); } }
        try cur.expectChar(':');
        const v = try cur.parseString(allocator);
        errdefer { unsafe { allocator.free(v); } }
        entries.append(allocator, MetadataEntry { key: k, value: v }) catch return SafeTensorError.OutOfMemory;
        cur.skipWs();
        if (cur.pos >= cur.src.len) return SafeTensorError.InvalidHeaderDeserialization;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
        } else if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        } else {
            return SafeTensorError.InvalidHeaderDeserialization;
        }
    }
    return entries.toOwnedSlice(allocator) catch return SafeTensorError.OutOfMemory;
}

fn parseTensorObject(cur: *JsonCursor, allocator: std.mem.Allocator, name: []u8): SafeTensorError!ParsedTensor {
    try cur.expectChar('{');
    let has_dtype: bool = false;
    let has_shape: bool = false;
    let has_offsets: bool = false;
    let dtype_val: Dtype = Dtype.U8;
    let shape_val: []usize = @as([]usize, &.{});
    errdefer if (has_shape) unsafe { allocator.free(shape_val); }
    let off_start: usize = 0;
    let off_end: usize = 0;

    cur.skipWs();
    while (true) {
        const field = try cur.parseString(allocator);
        defer { unsafe { allocator.free(field); } }
        try cur.expectChar(':');
        if (std.mem.eql(u8, field, "dtype")) {
            const ds = try cur.parseString(allocator);
            defer { unsafe { allocator.free(ds); } }
            if (dt := parseDtype(ds)) {
                dtype_val = dt;
                has_dtype = true;
            } else {
                return SafeTensorError.InvalidHeaderDeserialization;
            }
        } else if (std.mem.eql(u8, field, "shape")) {
            if (has_shape) unsafe { allocator.free(shape_val); }
            shape_val = try cur.parseUsizeArray(allocator);
            has_shape = true;
        } else if (std.mem.eql(u8, field, "data_offsets")) {
            const offs = try cur.parseUsizeArray(allocator);
            defer { unsafe { allocator.free(offs); } }
            if (offs.len != 2) return SafeTensorError.InvalidHeaderDeserialization;
            off_start = offs[0];
            off_end = offs[1];
            has_offsets = true;
        } else {
            return SafeTensorError.InvalidHeaderDeserialization;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) return SafeTensorError.InvalidHeaderDeserialization;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
        } else if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        } else {
            return SafeTensorError.InvalidHeaderDeserialization;
        }
    }

    if (!has_dtype || !has_shape || !has_offsets) {
        return SafeTensorError.InvalidHeaderDeserialization;
    }
    return ParsedTensor {
        name: name,
        dtype: dtype_val,
        shape: shape_val,
        offset_start: off_start,
        offset_end: off_end,
    };
}

/// Parse a UTF-8 safetensors JSON header into metadata entries and tensor infos.
pub fn parseHeaderJson(allocator: std.mem.Allocator, header_bytes: []const u8): SafeTensorError!ParsedHeader {
    if (!std.unicode.utf8ValidateSlice(header_bytes)) {
        return SafeTensorError.InvalidHeader;
    }
    let cur = JsonCursor { src: header_bytes, pos: 0 };
    try cur.expectChar('{');

    let entries: []MetadataEntry = @as([]MetadataEntry, &.{});
    let has_meta: bool = false;
    errdefer if (has_meta) {
        for (i of 0..entries.len) {
            unsafe { allocator.free(entries[i].key); }
            unsafe { allocator.free(entries[i].value); }
        }
        unsafe { allocator.free(entries); }
    }

    let tensors = ManagedVec<ParsedTensor>.init(allocator);
    errdefer {
        for (i of 0..tensors.items.len) {
            unsafe { allocator.free(tensors.items[i].name); }
            unsafe { allocator.free(tensors.items[i].shape); }
        }
        tensors.deinit();
    }

    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
    } else {
        while (true) {
            const key = try cur.parseString(allocator);
            try cur.expectChar(':');
            if (std.mem.eql(u8, key, "__metadata__")) {
                unsafe { allocator.free(key); }
                cur.skipWs();
                if (cur.pos + 4 <= cur.src.len && std.mem.eql(u8, cur.src[cur.pos..(cur.pos + 4)], "null")) {
                    cur.pos += 4;
                } else {
                    if (has_meta) {
                        for (i of 0..entries.len) {
                            unsafe { allocator.free(entries[i].key); }
                            unsafe { allocator.free(entries[i].value); }
                        }
                        unsafe { allocator.free(entries); }
                    }
                    entries = try parseMetadataMap(&cur, allocator);
                    has_meta = true;
                }
            } else {
                const pt = parseTensorObject(&cur, allocator, key) catch |e| {
                    unsafe { allocator.free(key); }
                    return e;
                };
                tensors.push(pt) catch return SafeTensorError.OutOfMemory;
            }
            cur.skipWs();
            if (cur.pos >= cur.src.len) return SafeTensorError.InvalidHeaderDeserialization;
            if (cur.src[cur.pos] == ',') {
                cur.pos += 1;
            } else if (cur.src[cur.pos] == '}') {
                cur.pos += 1;
                break;
            } else {
                return SafeTensorError.InvalidHeaderDeserialization;
            }
        }
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) {
        return SafeTensorError.InvalidHeaderDeserialization;
    }

    return ParsedHeader {
        entries: entries,
        tensors: tensors.toOwnedSlice(allocator) catch return SafeTensorError.OutOfMemory,
    };
}

fn appendQuoted(buf: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, s: []const u8): SafeTensorError!void {
    let tmp = unsafe { allocator.alloc(u8, s.len * 6 + 2) } catch return SafeTensorError.OutOfMemory;
    defer { unsafe { allocator.free(tmp); } }
    const q = quoteJsonString(s, tmp) orelse return SafeTensorError.OutOfMemory;
    buf.appendSlice(allocator, q) catch return SafeTensorError.OutOfMemory;
}

fn appendUsize(buf: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, val: usize): SafeTensorError!void {
    let tmp: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return SafeTensorError.JsonError;
    buf.appendSlice(allocator, s) catch return SafeTensorError.OutOfMemory;
}

/// Serialize metadata entries and ordered tensor infos into an 8-byte aligned JSON header.
pub fn serializeHeaderJson(
    allocator: std.mem.Allocator,
    meta_entries: []const MetadataEntry,
    tensors: []const HeaderTensorRef,
): SafeTensorError![]u8 {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    buf.append(allocator, '{') catch return SafeTensorError.OutOfMemory;
    let first: bool = true;

    if (meta_entries.len > 0) {
        first = false;
        buf.appendSlice(allocator, "\"__metadata__\":{") catch return SafeTensorError.OutOfMemory;
        for (i of 0..meta_entries.len) {
            if (i > 0) buf.append(allocator, ',') catch return SafeTensorError.OutOfMemory;
            try appendQuoted(&buf, allocator, meta_entries[i].key);
            buf.append(allocator, ':') catch return SafeTensorError.OutOfMemory;
            try appendQuoted(&buf, allocator, meta_entries[i].value);
        }
        buf.append(allocator, '}') catch return SafeTensorError.OutOfMemory;
    }

    for (i of 0..tensors.len) {
        if (!first) buf.append(allocator, ',') catch return SafeTensorError.OutOfMemory;
        first = false;
        const t = tensors[i];
        try appendQuoted(&buf, allocator, t.name);
        buf.appendSlice(allocator, ":{\"dtype\":\"") catch return SafeTensorError.OutOfMemory;
        buf.appendSlice(allocator, dtypeName(t.dtype)) catch return SafeTensorError.OutOfMemory;
        buf.appendSlice(allocator, "\",\"shape\":[") catch return SafeTensorError.OutOfMemory;
        for (j of 0..t.shape.len) {
            if (j > 0) buf.append(allocator, ',') catch return SafeTensorError.OutOfMemory;
            try appendUsize(&buf, allocator, t.shape[j]);
        }
        buf.appendSlice(allocator, "],\"data_offsets\":[") catch return SafeTensorError.OutOfMemory;
        try appendUsize(&buf, allocator, t.offset_start);
        buf.append(allocator, ',') catch return SafeTensorError.OutOfMemory;
        try appendUsize(&buf, allocator, t.offset_end);
        buf.appendSlice(allocator, "]}") catch return SafeTensorError.OutOfMemory;
    }

    buf.append(allocator, '}') catch return SafeTensorError.OutOfMemory;

    // Force alignment to 8 bytes by padding with ASCII spaces.
    const rem: usize = buf.items.len % 8;
    if (rem != 0) {
        const pad: usize = 8 - rem;
        for (_p of 0..pad) {
            buf.append(allocator, ' ') catch return SafeTensorError.OutOfMemory;
        }
    }

    return buf.toOwnedSlice(allocator) catch return SafeTensorError.OutOfMemory;
}

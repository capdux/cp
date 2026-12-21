// Source: cp/lib/msgpack_rpc/codec.cp (Pure CP MessagePack-RPC Wire Codec & Stream Decoder)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const MAX_RPC_DEPTH: usize = 32;
pub const DEFAULT_MAX_MSG_BYTES: usize = 16 * 1024 * 1024;

pub const RpcError = error{
    Incomplete,
    UnexpectedEof,
    InvalidFormat,
    InvalidMsgType,
    InvalidFrame,
    MaxDepthExceeded,
    MessageTooLarge,
    OutOfMemory,
};

pub const RpcMapEntry = struct {
    key: RpcValue,
    value: RpcValue,
};

pub const RpcValue = union(enum) {
    nil: void,
    bool_val: bool,
    int_val: i64,
    uint_val: u64,
    float_val: f64,
    str_val: []const u8,
    bin_val: []const u8,
    array_val: []RpcValue,
    map_val: []RpcMapEntry,

    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .nil, .bool_val, .int_val, .uint_val, .float_val => {},
            .str_val, .bin_val => |s| {
                unsafe { alloc.free(s); }
            },
            .array_val => |arr| {
                for (item of arr) {
                    item.deinit(alloc);
                }
                unsafe { alloc.free(arr); }
            },
            .map_val => |entries| {
                for (e of entries) {
                    e.key.deinit(alloc);
                    e.value.deinit(alloc);
                }
                unsafe { alloc.free(entries); }
            },
        }
    }

    pub fn equals(other: RpcValue): bool {
        if (@intFromEnum(_) != @intFromEnum(other)) { return false; }
        switch (_) {
            .nil => return true,
            .bool_val => |v| return v == other.bool_val,
            .int_val => |v| return v == other.int_val,
            .uint_val => |v| return v == other.uint_val,
            .float_val => |v| return v == other.float_val,
            .str_val => |v| return std.mem.eql(u8, v, other.str_val),
            .bin_val => |v| return std.mem.eql(u8, v, other.bin_val),
            .array_val => |arr| {
                if (arr.len != other.array_val.len) { return false; }
                let i: usize = 0;
                while (i < arr.len) : (i += 1) {
                    if (!arr[i].equals(other.array_val[i])) { return false; }
                }
                return true;
            },
            .map_val => |entries| {
                if (entries.len != other.map_val.len) { return false; }
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    if (!entries[i].key.equals(other.map_val[i].key) or !entries[i].value.equals(other.map_val[i].value)) {
                        return false;
                    }
                }
                return true;
            },
        }
    }
};

pub const RpcRequest = struct {
    msgid: u32,
    method: []const u8,
    params: []RpcValue,
};

pub const RpcResponse = struct {
    msgid: u32,
    err: RpcValue,
    result: RpcValue,
};

pub const RpcNotification = struct {
    method: []const u8,
    params: []RpcValue,
};

pub const RpcMessage = union(enum) {
    request: RpcRequest,
    response: RpcResponse,
    notification: RpcNotification,

    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .request => |r| {
                unsafe { alloc.free(r.method); }
                for (p of r.params) { p.deinit(alloc); }
                unsafe { alloc.free(r.params); }
            },
            .response => |r| {
                r.err.deinit(alloc);
                r.result.deinit(alloc);
            },
            .notification => |n| {
                unsafe { alloc.free(n.method); }
                for (p of n.params) { p.deinit(alloc); }
                unsafe { alloc.free(n.params); }
            },
        }
    }
};

fn appendInt(buf: *OwnedBytes, comptime T: type, v: T): RpcError!void {
    let tmp: [@sizeOf(T)]u8 = undefined;
    std.mem.writeInt(T, &tmp, v, .big);
    buf.appendSlice(&tmp) catch return RpcError.OutOfMemory;
}

pub fn encodeRpcValue(buf: *OwnedBytes, alloc: std.mem.Allocator, val: RpcValue): RpcError!void {
    * = alloc;
    switch (val) {
        .nil => buf.appendByte(0xC0) catch return RpcError.OutOfMemory,
        .bool_val => |b| buf.appendByte(if (b) 0xC3 else 0xC2) catch return RpcError.OutOfMemory,
        .uint_val => |u| {
            if (u <= 0x7F) {
                buf.appendByte(@intCast(u)) catch return RpcError.OutOfMemory;
            } else if (u <= 0xFF) {
                buf.appendByte(0xCC) catch return RpcError.OutOfMemory;
                buf.appendByte(@intCast(u)) catch return RpcError.OutOfMemory;
            } else if (u <= 0xFFFF) {
                buf.appendByte(0xCD) catch return RpcError.OutOfMemory;
                try appendInt(buf, u16, @intCast(u));
            } else if (u <= 0xFFFF_FFFF) {
                buf.appendByte(0xCE) catch return RpcError.OutOfMemory;
                try appendInt(buf, u32, @intCast(u));
            } else {
                buf.appendByte(0xCF) catch return RpcError.OutOfMemory;
                try appendInt(buf, u64, u);
            }
        },
        .int_val => |iv| {
            if (iv >= 0) {
                try encodeRpcValue(buf, alloc, RpcValue{ .uint_val = @intCast(iv) });
            } else if (iv >= -32) {
                const b: i8 = @intCast(iv);
                buf.appendByte(@bitCast(b)) catch return RpcError.OutOfMemory;
            } else if (iv >= -128) {
                buf.appendByte(0xD0) catch return RpcError.OutOfMemory;
                const b: i8 = @intCast(iv);
                buf.appendByte(@bitCast(b)) catch return RpcError.OutOfMemory;
            } else if (iv >= -32768) {
                buf.appendByte(0xD1) catch return RpcError.OutOfMemory;
                try appendInt(buf, i16, @intCast(iv));
            } else if (iv >= -2147483648) {
                buf.appendByte(0xD2) catch return RpcError.OutOfMemory;
                try appendInt(buf, i32, @intCast(iv));
            } else {
                buf.appendByte(0xD3) catch return RpcError.OutOfMemory;
                try appendInt(buf, i64, iv);
            }
        },
        .float_val => |fv| {
            buf.appendByte(0xCB) catch return RpcError.OutOfMemory;
            try appendInt(buf, u64, @bitCast(fv));
        },
        .str_val => |s| {
            if (s.len <= 31) {
                buf.appendByte(@as(u8, 0xA0) | @as(u8, @intCast(s.len))) catch return RpcError.OutOfMemory;
            } else if (s.len <= 0xFF) {
                buf.appendByte(0xD9) catch return RpcError.OutOfMemory;
                buf.appendByte(@intCast(s.len)) catch return RpcError.OutOfMemory;
            } else if (s.len <= 0xFFFF) {
                buf.appendByte(0xDA) catch return RpcError.OutOfMemory;
                try appendInt(buf, u16, @intCast(s.len));
            } else {
                buf.appendByte(0xDB) catch return RpcError.OutOfMemory;
                try appendInt(buf, u32, @intCast(s.len));
            }
            buf.appendSlice(s) catch return RpcError.OutOfMemory;
        },
        .bin_val => |b| {
            if (b.len <= 0xFF) {
                buf.appendByte(0xC4) catch return RpcError.OutOfMemory;
                buf.appendByte(@intCast(b.len)) catch return RpcError.OutOfMemory;
            } else if (b.len <= 0xFFFF) {
                buf.appendByte(0xC5) catch return RpcError.OutOfMemory;
                try appendInt(buf, u16, @intCast(b.len));
            } else {
                buf.appendByte(0xC6) catch return RpcError.OutOfMemory;
                try appendInt(buf, u32, @intCast(b.len));
            }
            buf.appendSlice(b) catch return RpcError.OutOfMemory;
        },
        .array_val => |arr| {
            if (arr.len <= 15) {
                buf.appendByte(@as(u8, 0x90) | @as(u8, @intCast(arr.len))) catch return RpcError.OutOfMemory;
            } else if (arr.len <= 0xFFFF) {
                buf.appendByte(0xDC) catch return RpcError.OutOfMemory;
                try appendInt(buf, u16, @intCast(arr.len));
            } else {
                buf.appendByte(0xDD) catch return RpcError.OutOfMemory;
                try appendInt(buf, u32, @intCast(arr.len));
            }
            for (item of arr) {
                try encodeRpcValue(buf, alloc, item);
            }
        },
        .map_val => |entries| {
            if (entries.len <= 15) {
                buf.appendByte(@as(u8, 0x80) | @as(u8, @intCast(entries.len))) catch return RpcError.OutOfMemory;
            } else if (entries.len <= 0xFFFF) {
                buf.appendByte(0xDE) catch return RpcError.OutOfMemory;
                try appendInt(buf, u16, @intCast(entries.len));
            } else {
                buf.appendByte(0xDF) catch return RpcError.OutOfMemory;
                try appendInt(buf, u32, @intCast(entries.len));
            }
            for (e of entries) {
                try encodeRpcValue(buf, alloc, e.key);
                try encodeRpcValue(buf, alloc, e.value);
            }
        },
    }
}

pub fn encodeRpcMessage(alloc: std.mem.Allocator, msg: RpcMessage): RpcError![]u8 {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    switch (msg) {
        .request => |r| {
            out.appendByte(0x94) catch return RpcError.OutOfMemory; // 4-element fixarray
            try encodeRpcValue(&out, alloc, RpcValue{ .uint_val = 0 });
            try encodeRpcValue(&out, alloc, RpcValue{ .uint_val = r.msgid });
            try encodeRpcValue(&out, alloc, RpcValue{ .str_val = r.method });
            try encodeRpcValue(&out, alloc, RpcValue{ .array_val = r.params });
        },
        .response => |r| {
            out.appendByte(0x94) catch return RpcError.OutOfMemory; // 4-element fixarray
            try encodeRpcValue(&out, alloc, RpcValue{ .uint_val = 1 });
            try encodeRpcValue(&out, alloc, RpcValue{ .uint_val = r.msgid });
            try encodeRpcValue(&out, alloc, r.err);
            try encodeRpcValue(&out, alloc, r.result);
        },
        .notification => |n| {
            out.appendByte(0x93) catch return RpcError.OutOfMemory; // 3-element fixarray
            try encodeRpcValue(&out, alloc, RpcValue{ .uint_val = 2 });
            try encodeRpcValue(&out, alloc, RpcValue{ .str_val = n.method });
            try encodeRpcValue(&out, alloc, RpcValue{ .array_val = n.params });
        },
    }
    return out.toOwnedSlice() catch return RpcError.OutOfMemory;
}

const Reader = struct {
    data: []const u8,
    pos: usize = 0,

    fn readByte(*_): RpcError!u8 {
        if (_.pos >= _.data.len) { return RpcError.Incomplete; }
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    fn readSlice(*_, n: usize): RpcError![]const u8 {
        if (_.pos + n > _.data.len) { return RpcError.Incomplete; }
        const s = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return s;
    }

    fn readInt(*_, comptime T: type): RpcError!T {
        const s = try _.readSlice(@sizeOf(T));
        return std.mem.readInt(T, s[0..@sizeOf(T)], .big);
    }
};

fn decodeRpcValueAt(alloc: std.mem.Allocator, r: *Reader, depth: usize): RpcError!RpcValue {
    if (depth > MAX_RPC_DEPTH) {
        return RpcError.MaxDepthExceeded;
    }
    const b = try r.readByte();
    if (b <= 0x7F) {
        return RpcValue{ .uint_val = b };
    }
    if (b >= 0xE0) {
        const sv: i8 = @bitCast(b);
        return RpcValue{ .int_val = sv };
    }
    if (b >= 0xA0 and b <= 0xBF) {
        const n = @as(usize, b & 0x1F);
        const s = try r.readSlice(n);
        const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
        return RpcValue{ .str_val = duped };
    }
    if (b >= 0x90 and b <= 0x9F) {
        return decodeArray(alloc, r, @as(usize, b & 0x0F), depth + 1);
    }
    if (b >= 0x80 and b <= 0x8F) {
        return decodeMap(alloc, r, @as(usize, b & 0x0F), depth + 1);
    }

    switch (b) {
        0xC0 => return RpcValue.nil,
        0xC2 => return RpcValue{ .bool_val = false },
        0xC3 => return RpcValue{ .bool_val = true },
        0xC4 => {
            const n = @as(usize, try r.readByte());
            const s = try r.readSlice(n);
            const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
            return RpcValue{ .bin_val = duped };
        },
        0xC5 => {
            const n = @as(usize, try r.readInt(u16));
            const s = try r.readSlice(n);
            const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
            return RpcValue{ .bin_val = duped };
        },
        0xC6 => {
            const n = @as(usize, try r.readInt(u32));
            if (n > DEFAULT_MAX_MSG_BYTES) { return RpcError.MessageTooLarge; }
            const s = try r.readSlice(n);
            const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
            return RpcValue{ .bin_val = duped };
        },
        0xCB => {
            const bits = try r.readInt(u64);
            return RpcValue{ .float_val = @bitCast(bits) };
        },
        0xCC => return RpcValue{ .uint_val = try r.readByte() },
        0xCD => return RpcValue{ .uint_val = try r.readInt(u16) },
        0xCE => return RpcValue{ .uint_val = try r.readInt(u32) },
        0xCF => return RpcValue{ .uint_val = try r.readInt(u64) },
        0xD0 => {
            const sv: i8 = @bitCast(try r.readByte());
            return RpcValue{ .int_val = sv };
        },
        0xD1 => return RpcValue{ .int_val = try r.readInt(i16) },
        0xD2 => return RpcValue{ .int_val = try r.readInt(i32) },
        0xD3 => return RpcValue{ .int_val = try r.readInt(i64) },
        0xD9 => {
            const n = @as(usize, try r.readByte());
            const s = try r.readSlice(n);
            const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
            return RpcValue{ .str_val = duped };
        },
        0xDA => {
            const n = @as(usize, try r.readInt(u16));
            const s = try r.readSlice(n);
            const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
            return RpcValue{ .str_val = duped };
        },
        0xDB => {
            const n = @as(usize, try r.readInt(u32));
            if (n > DEFAULT_MAX_MSG_BYTES) { return RpcError.MessageTooLarge; }
            const s = try r.readSlice(n);
            const duped = unsafe { alloc.dupe(u8, s) } catch return RpcError.OutOfMemory;
            return RpcValue{ .str_val = duped };
        },
        0xDC => return decodeArray(alloc, r, @as(usize, try r.readInt(u16)), depth + 1),
        0xDD => {
            const n = @as(usize, try r.readInt(u32));
            if (n > 65536) { return RpcError.MessageTooLarge; }
            return decodeArray(alloc, r, n, depth + 1);
        },
        0xDE => return decodeMap(alloc, r, @as(usize, try r.readInt(u16)), depth + 1),
        0xDF => {
            const n = @as(usize, try r.readInt(u32));
            if (n > 65536) { return RpcError.MessageTooLarge; }
            return decodeMap(alloc, r, n, depth + 1);
        },
        else => return RpcError.InvalidFormat,
    }
}

fn decodeArray(alloc: std.mem.Allocator, r: *Reader, count: usize, depth: usize): RpcError!RpcValue {
    let list = ManagedVec<RpcValue>.init(alloc);
    errdefer {
        for (item of list.asSlice()) { item.deinit(alloc); }
        list.deinit();
    }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const v = try decodeRpcValueAt(alloc, r, depth);
        list.push(v) catch {
            v.deinit(alloc);
            return RpcError.OutOfMemory;
        };
    }
    const out = unsafe { alloc.alloc(RpcValue, list.length()) } catch return RpcError.OutOfMemory;
    if (list.length() > 0) {
        @memcpy(out, list.asSlice());
    }
    list.deinit();
    return RpcValue{ .array_val = out };
}

fn decodeMap(alloc: std.mem.Allocator, r: *Reader, count: usize, depth: usize): RpcError!RpcValue {
    let list = ManagedVec<RpcMapEntry>.init(alloc);
    errdefer {
        for (e of list.asSlice()) {
            e.key.deinit(alloc);
            e.value.deinit(alloc);
        }
        list.deinit();
    }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let k = try decodeRpcValueAt(alloc, r, depth);
        errdefer k.deinit(alloc);
        const v = try decodeRpcValueAt(alloc, r, depth);
        list.push(RpcMapEntry{ .key = k, .value = v }) catch {
            v.deinit(alloc);
            return RpcError.OutOfMemory;
        };
    }
    const out = unsafe { alloc.alloc(RpcMapEntry, list.length()) } catch return RpcError.OutOfMemory;
    if (list.length() > 0) {
        @memcpy(out, list.asSlice());
    }
    list.deinit();
    return RpcValue{ .map_val = out };
}

pub const DecodedRpcMessage = struct {
    message: RpcMessage,
    bytes_consumed: usize,
};

fn extractMsgId(v: RpcValue): RpcError!u32 {
    switch (v) {
        .uint_val => |u| {
            if (u > 0xFFFF_FFFF) { return RpcError.InvalidFrame; }
            return @intCast(u);
        },
        .int_val => |iv| {
            if (iv < 0 or iv > 0xFFFF_FFFF) { return RpcError.InvalidFrame; }
            return @intCast(iv);
        },
        else => return RpcError.InvalidFrame,
    }
}

pub fn decodeRpcMessage(alloc: std.mem.Allocator, bytes: []const u8): RpcError!DecodedRpcMessage {
    let r = Reader{ .data = bytes };
    let root = try decodeRpcValueAt(alloc, &r, 0);
    let owns_root = true;
    errdefer {
        if (owns_root) { root.deinit(alloc); }
    }

    switch (root) {
        .array_val => |arr| {
            if (arr.len < 3) { return RpcError.InvalidFrame; }
            const kind_val = arr[0];
            let kind: u64 = 99;
            switch (kind_val) {
                .uint_val => |u| kind = u,
                .int_val => |iv| {
                    if (iv < 0) { return RpcError.InvalidMsgType; }
                    kind = @intCast(iv);
                },
                else => return RpcError.InvalidMsgType,
            }

            if (kind == 0) {
                if (arr.len != 4) { return RpcError.InvalidFrame; }
                const msgid = try extractMsgId(arr[1]);
                const method = switch (arr[2]) {
                    .str_val => |s| s,
                    else => return RpcError.InvalidFrame,
                };
                const params = switch (arr[3]) {
                    .array_val => |p| p,
                    else => return RpcError.InvalidFrame,
                };
                owns_root = false;
                unsafe { alloc.free(arr); }
                return DecodedRpcMessage{
                    .message = RpcMessage{ .request = RpcRequest{
                        .msgid = msgid,
                        .method = method,
                        .params = params,
                    } },
                    .bytes_consumed = r.pos,
                };
            } else if (kind == 1) {
                if (arr.len != 4) { return RpcError.InvalidFrame; }
                const msgid = try extractMsgId(arr[1]);
                const err_val = arr[2];
                const res_val = arr[3];
                owns_root = false;
                unsafe { alloc.free(arr); }
                return DecodedRpcMessage{
                    .message = RpcMessage{ .response = RpcResponse{
                        .msgid = msgid,
                        .err = err_val,
                        .result = res_val,
                    } },
                    .bytes_consumed = r.pos,
                };
            } else if (kind == 2) {
                if (arr.len != 3) { return RpcError.InvalidFrame; }
                const method = switch (arr[1]) {
                    .str_val => |s| s,
                    else => return RpcError.InvalidFrame,
                };
                const params = switch (arr[2]) {
                    .array_val => |p| p,
                    else => return RpcError.InvalidFrame,
                };
                owns_root = false;
                unsafe { alloc.free(arr); }
                return DecodedRpcMessage{
                    .message = RpcMessage{ .notification = RpcNotification{
                        .method = method,
                        .params = params,
                    } },
                    .bytes_consumed = r.pos,
                };
            } else {
                return RpcError.InvalidMsgType;
            }
        },
        else => return RpcError.InvalidFrame,
    }
}

pub const RpcStreamDecoder = struct {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
    max_msg_bytes: usize,

    pub static fn init(alloc: std.mem.Allocator, max_msg_bytes: usize): RpcStreamDecoder {
        return RpcStreamDecoder{
            .alloc = alloc,
            .buf = OwnedBytes.init(alloc),
            .max_msg_bytes = if (max_msg_bytes == 0) DEFAULT_MAX_MSG_BYTES else max_msg_bytes,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn feed(*_, chunk: []const u8): RpcError!void {
        if (_.buf.items.len + chunk.len > _.max_msg_bytes) {
            return RpcError.MessageTooLarge;
        }
        _.buf.appendSlice(chunk) catch return RpcError.OutOfMemory;
    }

    pub fn next(*_): RpcError!(RpcMessage?) {
        if (_.buf.items.len == 0) { return null; }
        const decoded = decodeRpcMessage(_.alloc, _.buf.items) catch |e| {
            if (e == RpcError.Incomplete) { return null; }
            return e;
        };
        const consumed = decoded.bytes_consumed;
        const remaining = _.buf.items.len - consumed;
        if (remaining > 0) {
            std.mem.copyForwards(u8, _.buf.items[0..remaining], _.buf.items[consumed..]);
        }
        _.buf.len = remaining;
        _.buf.items = _.buf.buf[0..remaining];
        return decoded.message;
    }
};

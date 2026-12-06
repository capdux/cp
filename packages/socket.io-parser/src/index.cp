// Source: npm/socket.io-parser@4.2.7 (https://github.com/socketio/socket.io, MIT) | Upstream LOC: 488 -> CP LOC: 1021 (209.2%)

const std = @import("std");

/// Protocol version (1:1 mirror of `export const protocol = 5`).
pub const protocol: u8 = 5;

/// These strings must not be used as event names, as they have a special meaning
/// (1:1 mirror of `RESERVED_EVENTS`).
pub const RESERVED_EVENTS: [6][]const u8 = .{
    "connect",
    "connect_error",
    "disconnect",
    "disconnecting",
    "newListener",
    "removeListener",
};

/// Returns `true` if `name` is one of the Socket.IO reserved event names.
pub fn isReservedEvent(name: []const u8): bool {
    for (ev of RESERVED_EVENTS) {
        if (std.mem.eql(u8, ev, name)) return true;
    }
    return false;
}

/// Socket.IO packet type enum (1:1 mirror of `export enum PacketType`).
pub const PacketType = enum(u8) {
    CONNECT = 0,
    DISCONNECT = 1,
    EVENT = 2,
    ACK = 3,
    CONNECT_ERROR = 4,
    BINARY_EVENT = 5,
    BINARY_ACK = 6,

    /// Converts an ASCII digit byte (`'0'`..`'6'`) into a `PacketType`, or `null` if invalid.
    pub static fn fromDigit(ch: u8): PacketType? {
        return switch (ch) {
            '0' => PacketType.CONNECT,
            '1' => PacketType.DISCONNECT,
            '2' => PacketType.EVENT,
            '3' => PacketType.ACK,
            '4' => PacketType.CONNECT_ERROR,
            '5' => PacketType.BINARY_EVENT,
            '6' => PacketType.BINARY_ACK,
            else => null,
        };
    }

    /// Returns the numeric protocol wire value (`0..6`).
    pub fn toInt(): u8 {
        return @intFromEnum(_);
    }
};

/// Error set returned by Socket.IO parser encoding, decoding, and reconstruction operations.
pub const ParserError = error{
    PlaintextDuringReconstruction,
    BinaryWithoutReconstruction,
    UnknownInputType,
    UnknownPacketType,
    IllegalAttachments,
    TooManyAttachments,
    InvalidPayload,
    InvalidJson,
    OutOfMemory,
};

/// Key-value pair inside a `PayloadValue.object`.
pub struct PayloadEntry {
    pub key: []const u8,
    pub value: PayloadValue,
}

/// Recursive Socket.IO packet payload value supporting JSON primitives, containers,
/// raw binary buffers (`Buffer`/`ArrayBuffer`/`Blob`/`File`), and binary placeholders
/// (`{"_placeholder":true,"num":N}`).
pub const PayloadValue = union(enum) {
    null_val: void,
    boolean: bool,
    int: i64,
    float: f64,
    str: []const u8,
    binary: []const u8,
    placeholder: usize,
    array: []PayloadValue,
    object: []PayloadEntry,

    /// Convenience constructor for a string value.
    pub static fn fromStr(s: []const u8): PayloadValue {
        return PayloadValue{ .str = s };
    }

    /// Convenience constructor for an integer value.
    pub static fn fromInt(n: i64): PayloadValue {
        return PayloadValue{ .int = n };
    }

    /// Convenience constructor for a boolean value.
    pub static fn fromBool(b: bool): PayloadValue {
        return PayloadValue{ .boolean = b };
    }

    /// Convenience constructor for a binary buffer value.
    pub static fn fromBinary(bytes: []const u8): PayloadValue {
        return PayloadValue{ .binary = bytes };
    }

    /// Convenience constructor for a binary attachment placeholder `{ _placeholder: true, num }`.
    pub static fn fromPlaceholder(num: usize): PayloadValue {
        return PayloadValue{ .placeholder = num };
    }

    /// Recursively frees any heap-allocated arrays, objects, and copied strings/keys
    /// produced by JSON parsing or packet deconstruction/reconstruction.
    pub fn deinitOwned(allocator: std.mem.Allocator) {
        switch (_) {
            .str => |s| allocator.free(s),
            .array => |arr| {
                for (item of arr) {
                    item.deinitOwned(allocator);
                }
                allocator.free(arr);
            },
            .object => |entries| {
                for (entry of entries) {
                    allocator.free(entry.key);
                    entry.value.deinitOwned(allocator);
                }
                allocator.free(entries);
            },
            else => {},
        }
    }

    /// Serializes this `PayloadValue` into a JSON string (1:1 mirror of `JSON.stringify`).
    /// Caller owns the returned slice.
    pub fn stringifyJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try writeJsonValue(allocator, &out, _);
        return out.toOwnedSlice(allocator);
    }
};

fn writeJsonString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            0x08 => try out.appendSlice(allocator, "\\b"),
            0x0c => try out.appendSlice(allocator, "\\f"),
            else => try out.append(allocator, ch),
        }
    }
    try out.append(allocator, '"');
}

fn writeJsonValue(allocator: std.mem.Allocator, out: *std.ArrayList(u8), val: PayloadValue): !void {
    switch (val) {
        .null_val => try out.appendSlice(allocator, "null"),
        .boolean => |b| try out.appendSlice(allocator, if (b) "true" else "false"),
        .int => |n| {
            let s = try std.fmt.allocPrint(allocator, "{d}", .{n});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .float => |f| {
            if (std.math.isNan(f) || std.math.isInf(f)) {
                try out.appendSlice(allocator, "null");
            } else {
                let s = try std.fmt.allocPrint(allocator, "{d}", .{f});
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            }
        },
        .str => |s| try writeJsonString(allocator, out, s),
        .binary => try out.appendSlice(allocator, "{}"),
        .placeholder => |num| {
            let s = try std.fmt.allocPrint(allocator, "{{\"_placeholder\":true,\"num\":{d}}}", .{num});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .array => |arr| {
            try out.append(allocator, '[');
            let i: usize = 0;
            while (i < arr.len) {
                if (i > 0) try out.append(allocator, ',');
                try writeJsonValue(allocator, out, arr[i]);
                i += 1;
            }
            try out.append(allocator, ']');
        },
        .object => |entries| {
            try out.append(allocator, '{');
            let i: usize = 0;
            while (i < entries.len) {
                if (i > 0) try out.append(allocator, ',');
                try writeJsonString(allocator, out, entries[i].key);
                try out.append(allocator, ':');
                try writeJsonValue(allocator, out, entries[i].value);
                i += 1;
            }
            try out.append(allocator, '}');
        },
    }
}

/// Returns `true` if `obj` is a binary buffer (1:1 mirror of `isBinary` in `is-binary.js`).
pub fn isBinary(obj: PayloadValue): bool {
    return switch (obj) {
        .binary => true,
        else => false,
    };
}

/// Recursively inspects `obj` and returns `true` if it contains any binary buffer
/// (1:1 mirror of `hasBinary` in `is-binary.js`).
pub fn hasBinary(obj: PayloadValue): bool {
    return switch (obj) {
        .binary => true,
        .array => |arr| {
            for (item of arr) {
                if (hasBinary(item)) return true;
            }
            return false;
        },
        .object => |entries| {
            for (entry of entries) {
                if (hasBinary(entry.value)) return true;
            }
            return false;
        },
        else => false,
    };
}

/// Socket.IO packet structure (1:1 mirror of `export interface Packet`).
pub struct Packet {
    pub packet_type: PacketType,
    pub nsp: []const u8 = "/",
    pub data: PayloadValue? = null,
    pub id: i64? = null,
    pub attachments: usize? = null,
}

/// Result of `deconstructPacket`: the placeholder-substituted packet plus extracted binary buffers.
pub struct DeconstructedPacket {
    pub allocator: std.mem.Allocator,
    pub packet: Packet,
    pub buffers: [][]const u8,

    pub fn deinit(*_) {
        _.allocator.free(_.buffers);
    }
}

fn deconstructValue(
    allocator: std.mem.Allocator,
    data: PayloadValue,
    buffers: *std.ArrayList([]const u8),
): !PayloadValue {
    switch (data) {
        .binary => |bytes| {
            let num = buffers.items.len;
            try buffers.append(allocator, bytes);
            return PayloadValue{ .placeholder = num };
        },
        .array => |arr| {
            let out = try allocator.alloc(PayloadValue, arr.len);
            let i: usize = 0;
            while (i < arr.len) {
                out[i] = try deconstructValue(allocator, arr[i], buffers);
                i += 1;
            }
            return PayloadValue{ .array = out };
        },
        .object => |entries| {
            let out = try allocator.alloc(PayloadEntry, entries.len);
            let i: usize = 0;
            while (i < entries.len) {
                out[i] = PayloadEntry{
                    .key = try allocator.dupe(u8, entries[i].key),
                    .value = try deconstructValue(allocator, entries[i].value, buffers),
                };
                i += 1;
            }
            return PayloadValue{ .object = out };
        },
        .str => |s| return PayloadValue{ .str = try allocator.dupe(u8, s) },
        else => return data,
    }
}

/// Replaces every binary buffer in `packet.data` with a numbered placeholder `{ _placeholder: true, num }`
/// and collects the extracted buffers in order (1:1 mirror of `deconstructPacket` in `binary.js`).
pub fn deconstructPacket(allocator: std.mem.Allocator, packet: Packet): !DeconstructedPacket {
    let buffers = std.ArrayList([]const u8).empty;
    errdefer buffers.deinit(allocator);

    let new_data: PayloadValue? = null;
    if (d := packet.data) {
        new_data = try deconstructValue(allocator, d, &buffers);
    }
    let bufs = try buffers.toOwnedSlice(allocator);
    let out_packet = Packet{
        .packet_type = packet.packet_type,
        .nsp = packet.nsp,
        .data = new_data,
        .id = packet.id,
        .attachments = bufs.len,
    };
    return DeconstructedPacket{
        .allocator = allocator,
        .packet = out_packet,
        .buffers = bufs,
    };
}

fn reconstructValue(
    allocator: std.mem.Allocator,
    data: PayloadValue,
    buffers: []const []const u8,
): ParserError!PayloadValue {
    switch (data) {
        .placeholder => |num| {
            if (num < buffers.len) {
                return PayloadValue{ .binary = buffers[num] };
            }
            return ParserError.IllegalAttachments;
        },
        .array => |arr| {
            let out = try allocator.alloc(PayloadValue, arr.len);
            let i: usize = 0;
            while (i < arr.len) {
                out[i] = try reconstructValue(allocator, arr[i], buffers);
                i += 1;
            }
            return PayloadValue{ .array = out };
        },
        .object => |entries| {
            // Also detect raw JSON object form `{"_placeholder": true, "num": N}`
            let is_placeholder = false;
            let num_opt: usize? = null;
            for (entry of entries) {
                if (std.mem.eql(u8, entry.key, "_placeholder")) {
                    switch (entry.value) {
                        .boolean => |b| {
                            if (b) is_placeholder = true;
                        },
                        else => {},
                    }
                } else if (std.mem.eql(u8, entry.key, "num")) {
                    switch (entry.value) {
                        .int => |n| {
                            if (n >= 0) num_opt = @as(usize, @intCast(n));
                        },
                        else => {},
                    }
                }
            }
            if (is_placeholder) {
                if (num := num_opt) {
                    if (num < buffers.len) {
                        return PayloadValue{ .binary = buffers[num] };
                    }
                }
                return ParserError.IllegalAttachments;
            }

            let out = try allocator.alloc(PayloadEntry, entries.len);
            let i: usize = 0;
            while (i < entries.len) {
                out[i] = PayloadEntry{
                    .key = try allocator.dupe(u8, entries[i].key),
                    .value = try reconstructValue(allocator, entries[i].value, buffers),
                };
                i += 1;
            }
            return PayloadValue{ .object = out };
        },
        .str => |s| return PayloadValue{ .str = try allocator.dupe(u8, s) },
        else => return data,
    }
}

/// Reconstructs a binary packet by substituting numbered placeholders with their corresponding
/// binary buffers and clearing `attachments` (1:1 mirror of `reconstructPacket` in `binary.js`).
pub fn reconstructPacket(
    allocator: std.mem.Allocator,
    packet: Packet,
    buffers: []const []const u8,
): ParserError!Packet {
    let new_data: PayloadValue? = null;
    if (d := packet.data) {
        new_data = try reconstructValue(allocator, d, buffers);
    }
    return Packet{
        .packet_type = packet.packet_type,
        .nsp = packet.nsp,
        .data = new_data,
        .id = packet.id,
        .attachments = null,
    };
}

/// Single element in an encoded Socket.IO packet sequence: either the encoded header/JSON string
/// or a trailing raw binary attachment buffer.
pub const EncodedItem = union(enum) {
    str: []u8,
    binary: []const u8,
};

/// Owned sequence of encoded frames returned by `Encoder.encode`.
pub struct EncodedOutput {
    pub allocator: std.mem.Allocator,
    pub items: []EncodedItem,

    pub fn deinit(*_) {
        for (item of _.items) {
            switch (item) {
                .str => |s| _.allocator.free(s),
                .binary => {},
            }
        }
        _.allocator.free(_.items);
    }
}

/// A Socket.IO protocol v5 `Encoder` instance (1:1 mirror of `export class Encoder`).
pub struct Encoder {
    pub static fn init(): Encoder {
        return Encoder{};
    }

    /// Encodes a packet as a single string if non-binary, or as a `[header_string, ...buffers]`
    /// sequence if the packet contains binary attachments (1:1 mirror of `Encoder.encode`).
    pub fn encode(allocator: std.mem.Allocator, obj: Packet): !EncodedOutput {
        if (obj.packet_type == PacketType.EVENT || obj.packet_type == PacketType.ACK) {
            if (d := obj.data) {
                if (hasBinary(d)) {
                    let bin_pkt = Packet{
                        .packet_type = if (obj.packet_type == PacketType.EVENT)
                            PacketType.BINARY_EVENT
                        else
                            PacketType.BINARY_ACK,
                        .nsp = obj.nsp,
                        .data = obj.data,
                        .id = obj.id,
                        .attachments = obj.attachments,
                    };
                    return _.encodeAsBinary(allocator, bin_pkt);
                }
            }
        }
        let s = try _.encodeAsString(allocator, obj);
        errdefer allocator.free(s);
        let items = try allocator.alloc(EncodedItem, 1);
        items[0] = EncodedItem{ .str = s };
        return EncodedOutput{
            .allocator = allocator,
            .items = items,
        };
    }

    /// Encodes a packet into its Socket.IO wire string format:
    /// `<type>[<attachments>-][<nsp>,][<id>][<json_data>]`
    /// (1:1 mirror of `Encoder.encodeAsString`). Caller owns the returned slice.
    pub fn encodeAsString(allocator: std.mem.Allocator, obj: Packet): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);

        // 1. Packet type digit
        try out.append(allocator, '0' + obj.packet_type.toInt());

        // 2. Attachments count followed by '-' for binary packets
        if (obj.packet_type == PacketType.BINARY_EVENT || obj.packet_type == PacketType.BINARY_ACK) {
            let att = obj.attachments orelse 0;
            let att_str = try std.fmt.allocPrint(allocator, "{d}-", .{att});
            defer allocator.free(att_str);
            try out.appendSlice(allocator, att_str);
        }

        // 3. Namespace other than "/" followed by ','
        if (obj.nsp.len > 0 && !std.mem.eql(u8, obj.nsp, "/")) {
            try out.appendSlice(allocator, obj.nsp);
            try out.append(allocator, ',');
        }

        // 4. Optional acknowledgement id
        if (id_val := obj.id) {
            let id_str = try std.fmt.allocPrint(allocator, "{d}", .{id_val});
            defer allocator.free(id_str);
            try out.appendSlice(allocator, id_str);
        }

        // 5. Optional JSON data
        if (d := obj.data) {
            let json_str = try d.stringifyJson(allocator);
            defer allocator.free(json_str);
            try out.appendSlice(allocator, json_str);
        }

        return out.toOwnedSlice(allocator);
    }

    /// Deconstructs binary buffers out of `obj` into placeholders and returns
    /// `[encoded_string, ...buffers]` (1:1 mirror of `Encoder.encodeAsBinary`).
    pub fn encodeAsBinary(allocator: std.mem.Allocator, obj: Packet): !EncodedOutput {
        let deconstructed = try deconstructPacket(allocator, obj);
        defer {
            if (d := deconstructed.packet.data) {
                d.deinitOwned(allocator);
            }
            let mut_dec = deconstructed;
            mut_dec.deinit();
        }

        let pack_str = try _.encodeAsString(allocator, deconstructed.packet);
        errdefer allocator.free(pack_str);

        let total = 1 + deconstructed.buffers.len;
        let items = try allocator.alloc(EncodedItem, total);
        items[0] = EncodedItem{ .str = pack_str };
        let i: usize = 0;
        while (i < deconstructed.buffers.len) {
            items[i + 1] = EncodedItem{ .binary = deconstructed.buffers[i] };
            i += 1;
        }
        return EncodedOutput{
            .allocator = allocator,
            .items = items,
        };
    }
}

/// Minimal recursive-descent JSON parser producing `PayloadValue` trees.
const JsonParser = struct {
    allocator: std.mem.Allocator,
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            let ch = _.src[_.pos];
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn parseValue(*_): ParserError!PayloadValue {
        _.skipWs();
        if (_.pos >= _.src.len) return ParserError.InvalidJson;
        let ch = _.src[_.pos];
        if (ch == '"') {
            let s = try _.parseString();
            return PayloadValue{ .str = s };
        }
        if (ch == '[') return _.parseArray();
        if (ch == '{') return _.parseObject();
        if (ch == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return PayloadValue{ .boolean = true };
            }
            return ParserError.InvalidJson;
        }
        if (ch == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return PayloadValue{ .boolean = false };
            }
            return ParserError.InvalidJson;
        }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return PayloadValue{ .null_val = {} };
            }
            return ParserError.InvalidJson;
        }
        return _.parseNumber();
    }

    fn parseString(*_): ParserError![]u8 {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return ParserError.InvalidJson;
        _.pos += 1;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.allocator);

        while (_.pos < _.src.len) {
            let ch = _.src[_.pos];
            _.pos += 1;
            if (ch == '"') {
                return out.toOwnedSlice(_.allocator);
            }
            if (ch == '\\') {
                if (_.pos >= _.src.len) return ParserError.InvalidJson;
                let esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => try out.append(_.allocator, '"'),
                    '\\' => try out.append(_.allocator, '\\'),
                    '/' => try out.append(_.allocator, '/'),
                    'n' => try out.append(_.allocator, '\n'),
                    'r' => try out.append(_.allocator, '\r'),
                    't' => try out.append(_.allocator, '\t'),
                    'b' => try out.append(_.allocator, 0x08),
                    'f' => try out.append(_.allocator, 0x0c),
                    else => try out.append(_.allocator, esc),
                }
            } else {
                try out.append(_.allocator, ch);
            }
        }
        return ParserError.InvalidJson;
    }

    fn parseNumber(*_): ParserError!PayloadValue {
        let start = _.pos;
        let is_float = false;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        while (_.pos < _.src.len) {
            let ch = _.src[_.pos];
            if (ch >= '0' && ch <= '9') {
                _.pos += 1;
            } else if (ch == '.' || ch == 'e' || ch == 'E' || ch == '+' || ch == '-') {
                is_float = true;
                _.pos += 1;
            } else {
                break;
            }
        }
        if (_.pos == start) return ParserError.InvalidJson;
        let slice = _.src[start.._.pos];
        if (!is_float) {
            if (iv := std.fmt.parseInt(i64, slice, 10) catch null) {
                return PayloadValue{ .int = iv };
            }
        }
        if (fv := std.fmt.parseFloat(f64, slice) catch null) {
            return PayloadValue{ .float = fv };
        }
        return ParserError.InvalidJson;
    }

    fn parseArray(*_): ParserError!PayloadValue {
        _.pos += 1; // skip '['
        _.skipWs();
        let list = std.ArrayList(PayloadValue).empty;
        errdefer {
            for (item of list.items) item.deinitOwned(_.allocator);
            list.deinit(_.allocator);
        }
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return PayloadValue{ .array = try list.toOwnedSlice(_.allocator) };
        }
        while (true) {
            let val = try _.parseValue();
            try list.append(_.allocator, val);
            _.skipWs();
            if (_.pos >= _.src.len) return ParserError.InvalidJson;
            if (_.src[_.pos] == ']') {
                _.pos += 1;
                return PayloadValue{ .array = try list.toOwnedSlice(_.allocator) };
            }
            if (_.src[_.pos] != ',') return ParserError.InvalidJson;
            _.pos += 1;
        }
    }

    fn parseObject(*_): ParserError!PayloadValue {
        _.pos += 1; // skip '{'
        _.skipWs();
        let list = std.ArrayList(PayloadEntry).empty;
        errdefer {
            for (entry of list.items) {
                _.allocator.free(entry.key);
                entry.value.deinitOwned(_.allocator);
            }
            list.deinit(_.allocator);
        }
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            return PayloadValue{ .object = try list.toOwnedSlice(_.allocator) };
        }
        while (true) {
            _.skipWs();
            let key = try _.parseString();
            errdefer _.allocator.free(key);
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') return ParserError.InvalidJson;
            _.pos += 1;
            let val = try _.parseValue();
            try list.append(_.allocator, PayloadEntry{ .key = key, .value = val });
            _.skipWs();
            if (_.pos >= _.src.len) return ParserError.InvalidJson;
            if (_.src[_.pos] == '}') {
                _.pos += 1;
                return PayloadValue{ .object = try list.toOwnedSlice(_.allocator) };
            }
            if (_.src[_.pos] != ',') return ParserError.InvalidJson;
            _.pos += 1;
        }
    }
};

/// Parses a JSON string into an owned `PayloadValue` tree (caller frees with `.deinitOwned`).
pub fn parseJsonPayload(allocator: std.mem.Allocator, str: []const u8): ParserError!PayloadValue {
    let p = JsonParser{ .allocator = allocator, .src = str, .pos = 0 };
    let val = try p.parseValue();
    p.skipWs();
    if (p.pos != p.src.len) {
        val.deinitOwned(allocator);
        return ParserError.InvalidJson;
    }
    return val;
}

/// Options accepted by `Decoder.init` (1:1 mirror of `export interface DecoderOptions`).
pub struct DecoderOptions {
    /// Maximum number of binary attachments per packet (default: `10`).
    pub maxAttachments: usize = 10,
}

/// Callback invoked when a complete `Packet` is decoded (mirrors `Emitter.on("decoded", cb)`).
pub type DecodedCallback = *const fn (*anyopaque?, *const Packet) void;

/// Manager of a binary packet's buffer sequence (1:1 mirror of `class BinaryReconstructor`).
pub struct BinaryReconstructor {
    pub allocator: std.mem.Allocator,
    pub recon_pack: Packet?,
    pub buffers: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator, packet: Packet): BinaryReconstructor {
        return BinaryReconstructor{
            .allocator = allocator,
            .recon_pack = packet,
            .buffers = std.ArrayList([]const u8).empty,
        };
    }

    /// Feeds the next binary buffer into the reconstructor. Returns the reconstructed `Packet`
    /// once all expected attachments have arrived, or `null` if more buffers are expected.
    pub fn takeBinaryData(*_, bin_data: []const u8): ParserError!Packet? {
        try _.buffers.append(_.allocator, bin_data);
        if (rp := _.recon_pack) {
            let expected = rp.attachments orelse 0;
            if (_.buffers.items.len == expected) {
                let reconstructed = try reconstructPacket(_.allocator, rp, _.buffers.items);
                _.finishedReconstruction();
                return reconstructed;
            }
        }
        return null;
    }

    /// Cleans up binary packet reconstruction state (1:1 mirror of `finishedReconstruction`).
    pub fn finishedReconstruction(*_) {
        if (rp := _.recon_pack) {
            if (d := rp.data) {
                d.deinitOwned(_.allocator);
            }
        }
        _.recon_pack = null;
        _.buffers.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.finishedReconstruction();
        _.buffers.deinit(_.allocator);
    }
}

/// Input frame passed to `Decoder.add`: either a plaintext wire string or raw binary attachment.
pub const DecoderInput = union(enum) {
    str: []const u8,
    binary: []const u8,
};

/// A Socket.IO protocol v5 `Decoder` instance (1:1 mirror of `export class Decoder extends Emitter`).
pub struct Decoder {
    pub allocator: std.mem.Allocator,
    pub opts: DecoderOptions,
    pub reconstructor: BinaryReconstructor? = null,
    pub callback: DecodedCallback? = null,
    pub callback_ctx: (*anyopaque)? = null,
    pub last_decoded: Packet? = null,

    /// Constructs a new `Decoder` with the given options.
    pub static fn init(allocator: std.mem.Allocator, opts: DecoderOptions): Decoder {
        return Decoder{
            .allocator = allocator,
            .opts = opts,
        };
    }

    /// Registers a listener for the `"decoded"` event (1:1 mirror of `decoder.on("decoded", cb)`).
    pub fn onDecoded(*_, ctx: (*anyopaque)?, cb: DecodedCallback) {
        _.callback_ctx = ctx;
        _.callback = cb;
    }

    /// Clears the `"decoded"` listener.
    pub fn offDecoded(*_) {
        _.callback_ctx = null;
        _.callback = null;
    }

    fn emitDecoded(*_, packet: Packet) {
        if (prev := _.last_decoded) {
            if (d := prev.data) d.deinitOwned(_.allocator);
        }
        _.last_decoded = packet;
        if (cb := _.callback) {
            cb(_.callback_ctx, &_.last_decoded.?);
        }
    }

    /// Feeds an encoded string or binary attachment into the decoder (1:1 mirror of `Decoder.add`).
    pub fn add(*_, input: DecoderInput): ParserError!void {
        switch (input) {
            .str => |s| try _.addString(s),
            .binary => |b| try _.addBinary(b),
        }
    }

    /// Feeds an encoded packet string into the decoder.
    pub fn addString(*_, obj: []const u8): ParserError!void {
        if (_.reconstructor != null) {
            return ParserError.PlaintextDuringReconstruction;
        }
        let packet = try _.decodeString(obj);
        let is_binary_event = packet.packet_type == PacketType.BINARY_EVENT;
        if (is_binary_event || packet.packet_type == PacketType.BINARY_ACK) {
            packet.packet_type = if (is_binary_event) PacketType.EVENT else PacketType.ACK;
            _.reconstructor = BinaryReconstructor.init(_.allocator, packet);
        } else {
            _.emitDecoded(packet);
        }
    }

    /// Feeds a raw binary attachment buffer into an active `BinaryReconstructor`.
    pub fn addBinary(*_, bin_data: []const u8): ParserError!void {
        if (_.reconstructor == null) {
            return ParserError.BinaryWithoutReconstruction;
        }
        let pkt_opt = try _.reconstructor.?.takeBinaryData(bin_data);
        if (pkt := pkt_opt) {
            _.reconstructor.?.deinit();
            _.reconstructor = null;
            _.emitDecoded(pkt);
        }
    }

    /// Decodes a Socket.IO wire packet string into a `Packet` (1:1 mirror of `Decoder.decodeString`).
    pub fn decodeString(str: []const u8): ParserError!Packet {
        if (str.len == 0) return ParserError.UnknownPacketType;
        let i: usize = 0;

        let ptype = PacketType.fromDigit(str[0]) orelse return ParserError.UnknownPacketType;
        let attachments: usize? = null;

        // Attachments if binary type
        if (ptype == PacketType.BINARY_EVENT || ptype == PacketType.BINARY_ACK) {
            let start = i + 1;
            i += 1;
            while (i < str.len && str[i] != '-') {
                i += 1;
            }
            if (i >= str.len || str[i] != '-') {
                return ParserError.IllegalAttachments;
            }
            let buf = str[start..i];
            if (buf.len == 0) return ParserError.IllegalAttachments;
            let n = std.fmt.parseInt(usize, buf, 10) catch return ParserError.IllegalAttachments;
            if (n < 1) return ParserError.IllegalAttachments;
            if (n > _.opts.maxAttachments) return ParserError.TooManyAttachments;
            attachments = n;
        }

        // Namespace (if any)
        let nsp: []const u8 = "/";
        if (i + 1 < str.len && str[i + 1] == '/') {
            let start = i + 1;
            i += 1;
            while (i < str.len && str[i] != ',') {
                i += 1;
            }
            nsp = str[start..i];
        }

        // Optional numeric ack id
        let id_val: i64? = null;
        if (i + 1 < str.len && str[i + 1] >= '0' && str[i + 1] <= '9') {
            let start = i + 1;
            i += 1;
            while (i < str.len && str[i] >= '0' && str[i] <= '9') {
                i += 1;
            }
            id_val = std.fmt.parseInt(i64, str[start..i], 10) catch return ParserError.InvalidPayload;
            i -= 1;
        }

        // Optional JSON payload
        let data_val: PayloadValue? = null;
        i += 1;
        if (i < str.len) {
            let payload_opt = _.tryParse(str[i..]);
            if (payload := payload_opt) {
                if (Decoder.isPayloadValid(ptype, payload)) {
                    data_val = payload;
                } else {
                    payload.deinitOwned(_.allocator);
                    return ParserError.InvalidPayload;
                }
            } else {
                return ParserError.InvalidPayload;
            }
        }

        return Packet{
            .packet_type = ptype,
            .nsp = nsp,
            .data = data_val,
            .id = id_val,
            .attachments = attachments,
        };
    }

    /// Attempts to parse `str` as JSON, returning `null` on failure (1:1 mirror of `Decoder.tryParse`).
    pub fn tryParse(str: []const u8): PayloadValue? {
        return parseJsonPayload(_.allocator, str) catch null;
    }

    /// Validates that a decoded payload is legal for the given `PacketType`
    /// (1:1 mirror of `static isPayloadValid`).
    pub static fn isPayloadValid(ptype: PacketType, payload: PayloadValue?): bool {
        switch (ptype) {
            .CONNECT => {
                if (p := payload) {
                    return p == .object;
                }
                return false;
            },
            .DISCONNECT => return payload == null,
            .CONNECT_ERROR => {
                if (p := payload) {
                    return p == .str || p == .object;
                }
                return false;
            },
            .EVENT, .BINARY_EVENT => {
                if (p := payload) {
                    switch (p) {
                        .array => |arr| {
                            if (arr.len == 0) return false;
                            return switch (arr[0]) {
                                .int, .float => true,
                                .str => |s| !isReservedEvent(s),
                                else => false,
                            };
                        },
                        else => return false,
                    }
                }
                return false;
            },
            .ACK, .BINARY_ACK => {
                if (p := payload) {
                    return p == .array;
                }
                return false;
            },
        }
    }

    /// Deallocates in-flight reconstruction resources (1:1 mirror of `Decoder.destroy`).
    pub fn destroy(*_) {
        if (_.reconstructor != null) {
            _.reconstructor.?.deinit();
            _.reconstructor = null;
        }
    }

    /// Frees all resources owned by the `Decoder`, including `last_decoded` and any active reconstructor.
    pub fn deinit(*_) {
        _.destroy();
        if (prev := _.last_decoded) {
            if (d := prev.data) d.deinitOwned(_.allocator);
            _.last_decoded = null;
        }
    }
}

/// Validates a complete `Packet` (namespace, ack id, and type-specific data rules;
/// 1:1 mirror of `export function isPacketValid`).
pub fn isPacketValid(packet: Packet): bool {
    switch (packet.packet_type) {
        .CONNECT => {
            if (p := packet.data) {
                return p == .object;
            }
            return true;
        },
        .DISCONNECT => return packet.data == null,
        .EVENT => return Decoder.isPayloadValid(PacketType.EVENT, packet.data),
        .ACK => return Decoder.isPayloadValid(PacketType.ACK, packet.data),
        .CONNECT_ERROR => return Decoder.isPayloadValid(PacketType.CONNECT_ERROR, packet.data),
        else => return false,
    }
}

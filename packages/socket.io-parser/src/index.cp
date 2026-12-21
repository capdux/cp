// Source: npm/socket.io-parser@4.2.7 (https://github.com/socketio/socket.io, MIT) | Upstream LOC: 488 -> CP LOC: 477 (97.7%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const protocol: u8 = 5;
pub const RESERVED_EVENTS: [6][]const u8 = .{ "connect", "connect_error", "disconnect", "disconnecting", "newListener", "removeListener" };

pub fn isReservedEvent(name: []const u8): bool {
    for (ev of RESERVED_EVENTS) { if (std.mem.eql(u8, ev, name)) return true; }
    return false;
}

pub const PacketType = enum(u8) {
    CONNECT = 0,
    DISCONNECT = 1,
    EVENT = 2,
    ACK = 3,
    CONNECT_ERROR = 4,
    BINARY_EVENT = 5,
    BINARY_ACK = 6,

    pub static fn fromDigit(ch: u8): PacketType? {
        if (ch < '0' || ch > '6') return null;
        return @enumFromInt(ch - '0');
    }
    pub fn toInt(): u8 { return @intFromEnum(_); }
};

pub const ParserError = error{
    UnknownPacketType, IllegalAttachments, TooManyAttachments, InvalidPayload,
    InvalidJson, PlaintextDuringReconstruction, BinaryWithoutReconstruction, OutOfMemory,
};

pub struct PayloadEntry { pub key: []const u8, pub value: PayloadValue }

pub const PayloadValue = union(enum) {
    null_val: void,
    boolean: bool,
    int: i64,
    float: f64,
    str: []const u8,
    binary: []const u8,
    placeholder: usize,
    array: []const PayloadValue,
    object: []const PayloadEntry,

    pub static fn fromStr(s: []const u8): PayloadValue { return PayloadValue{ .str = s }; }
    pub static fn fromInt(n: i64): PayloadValue { return PayloadValue{ .int = n }; }
    pub static fn fromFloat(f: f64): PayloadValue { return PayloadValue{ .float = f }; }
    pub static fn fromBool(b: bool): PayloadValue { return PayloadValue{ .boolean = b }; }
    pub static fn fromBinary(bytes: []const u8): PayloadValue { return PayloadValue{ .binary = bytes }; }

    pub fn deinitOwned(allocator: std.mem.Allocator) {
        switch (_) {
            .str => |s| unsafe { allocator.free(s) },
            .array => |arr| { for (item of arr) item.deinitOwned(allocator); unsafe { allocator.free(arr); } },
            .object => |entries| {
                for (e of entries) { unsafe { allocator.free(e.key); } e.value.deinitOwned(allocator); }
                unsafe { allocator.free(entries); }
            },
            else => {},
        }
    }

    pub fn stringifyJson(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try writeJsonValue(allocator, &out, _.*);
        return out.toOwnedSlice(allocator);
    }
};

fn writeJsonValue(allocator: std.mem.Allocator, out: *std.ArrayList(u8), val: PayloadValue): !void {
    switch (val) {
        .null_val => try out.appendSlice(allocator, "null"),
        .boolean => |b| try out.appendSlice(allocator, if (b) "true" else "false"),
        .int => |n| {
            let s = try std.fmt.allocPrint(allocator, "{d}", .{n}); defer unsafe { allocator.free(s); }
            try out.appendSlice(allocator, s);
        },
        .float => |f| {
            let s = if (std.math.isNan(f) || std.math.isInf(f)) try unsafe { allocator.dupe(u8, "null") } else try std.fmt.allocPrint(allocator, "{d}", .{f});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .str => |s| {
            let j = try std.json.Stringify.valueAlloc(allocator, s, .{}); defer unsafe { allocator.free(j); }
            try out.appendSlice(allocator, j);
        },
        .binary => try out.appendSlice(allocator, "{}"),
        .placeholder => |num| {
            let s = try std.fmt.allocPrint(allocator, "{{\"_placeholder\":true,\"num\":{d}}}", .{num}); defer unsafe { allocator.free(s); }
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
                let k = try std.json.Stringify.valueAlloc(allocator, entries[i].key, .{}); defer unsafe { allocator.free(k); }
                try out.appendSlice(allocator, k);
                try out.append(allocator, ':');
                try writeJsonValue(allocator, out, entries[i].value);
                i += 1;
            }
            try out.append(allocator, '}');
        },
    }
}

pub fn isBinary(obj: PayloadValue): bool { return obj == .binary; }

pub fn hasBinary(obj: PayloadValue): bool {
    return switch (obj) {
        .binary => true,
        .array => |arr| { for (item of arr) { if (hasBinary(item)) return true; } return false; },
        .object => |entries| { for (e of entries) { if (hasBinary(e.value)) return true; } return false; },
        else => false,
    };
}

pub struct Packet {
    pub packet_type: PacketType,
    pub nsp: []const u8 = "/",
    pub data: PayloadValue? = null,
    pub id: i64? = null,
    pub attachments: usize? = null,
}

pub struct DeconstructedPacket {
    pub allocator: std.mem.Allocator,
    pub packet: Packet,
    pub buffers: [][]const u8,
    pub fn deinit(*_) { unsafe { _.allocator.free(_.buffers); } }
}

fn deconstructValue(allocator: std.mem.Allocator, data: PayloadValue, buffers: *std.ArrayList([]const u8)): !PayloadValue {
    return switch (data) {
        .binary => |bytes| {
            let num = buffers.items.len;
            try buffers.append(allocator, bytes);
            return PayloadValue{ .placeholder = num };
        },
        .array => |arr| {
            let out = try unsafe { allocator.alloc(PayloadValue, arr.len) };
            let i: usize = 0;
            while (i < arr.len) { out[i] = try deconstructValue(allocator, arr[i], buffers); i += 1; }
            return PayloadValue{ .array = out };
        },
        .object => |entries| {
            let out = try unsafe { allocator.alloc(PayloadEntry, entries.len) };
            let i: usize = 0;
            while (i < entries.len) {
                out[i] = PayloadEntry{ .key = try unsafe { allocator.dupe(u8, entries[i].key) }, .value = try deconstructValue(allocator, entries[i].value, buffers) };
                i += 1;
            }
            return PayloadValue{ .object = out };
        },
        .str => |s| PayloadValue{ .str = try unsafe { allocator.dupe(u8, s) } },
        else => data,
    };
}

pub fn deconstructPacket(allocator: std.mem.Allocator, packet: Packet): !DeconstructedPacket {
    let buffers = std.ArrayList([]const u8).empty;
    errdefer buffers.deinit(allocator);
    let new_data: PayloadValue? = if (d := packet.data) try deconstructValue(allocator, d, &buffers) else null;
    let bufs = try buffers.toOwnedSlice(allocator);
    return DeconstructedPacket{
        .allocator = allocator,
        .packet = Packet{ .packet_type = packet.packet_type, .nsp = packet.nsp, .data = new_data, .id = packet.id, .attachments = bufs.len },
        .buffers = bufs,
    };
}

fn reconstructValue(allocator: std.mem.Allocator, data: PayloadValue, buffers: []const []const u8): ParserError!PayloadValue {
    return switch (data) {
        .placeholder => |num| if (num < buffers.len) PayloadValue{ .binary = buffers[num] } else ParserError.IllegalAttachments,
        .array => |arr| {
            let out = try unsafe { allocator.alloc(PayloadValue, arr.len) };
            let i: usize = 0;
            while (i < arr.len) { out[i] = try reconstructValue(allocator, arr[i], buffers); i += 1; }
            return PayloadValue{ .array = out };
        },
        .object => |entries| {
            let is_ph = false;
            let num_opt: usize? = null;
            for (e of entries) {
                if (std.mem.eql(u8, e.key, "_placeholder") && e.value == .boolean && e.value.boolean) is_ph = true;
                if (std.mem.eql(u8, e.key, "num") && e.value == .int && e.value.int >= 0) num_opt = @as(usize, @intCast(e.value.int));
            }
            if (is_ph) {
                if (num := num_opt) { if (num < buffers.len) return PayloadValue{ .binary = buffers[num] }; }
                return ParserError.IllegalAttachments;
            }
            let out = try unsafe { allocator.alloc(PayloadEntry, entries.len) };
            let i: usize = 0;
            while (i < entries.len) {
                out[i] = PayloadEntry{ .key = try unsafe { allocator.dupe(u8, entries[i].key) }, .value = try reconstructValue(allocator, entries[i].value, buffers) };
                i += 1;
            }
            return PayloadValue{ .object = out };
        },
        .str => |s| PayloadValue{ .str = try unsafe { allocator.dupe(u8, s) } },
        else => data,
    };
}

pub fn reconstructPacket(allocator: std.mem.Allocator, packet: Packet, buffers: []const []const u8): ParserError!Packet {
    let new_data: PayloadValue? = if (d := packet.data) try reconstructValue(allocator, d, buffers) else null;
    return Packet{ .packet_type = packet.packet_type, .nsp = packet.nsp, .data = new_data, .id = packet.id, .attachments = null };
}

pub const EncodedItem = union(enum) { str: []u8, binary: []const u8 };

pub struct EncodedOutput {
    pub allocator: std.mem.Allocator,
    pub items: []EncodedItem,
    pub fn deinit(*_) {
        for (item of _.items) { if (item == .str) unsafe { _.allocator.free(item.str); } }
        unsafe { _.allocator.free(_.items); }
    }
}

pub struct Encoder {
    pub static fn init(): Encoder { return Encoder{}; }

    pub fn encode(allocator: std.mem.Allocator, obj: Packet): !EncodedOutput {
        if ((obj.packet_type == PacketType.EVENT || obj.packet_type == PacketType.ACK) && obj.data != null && hasBinary(obj.data.?)) {
            let bin_pkt = Packet{
                .packet_type = if (obj.packet_type == PacketType.EVENT) PacketType.BINARY_EVENT else PacketType.BINARY_ACK,
                .nsp = obj.nsp, .data = obj.data, .id = obj.id, .attachments = obj.attachments,
            };
            return _.encodeAsBinary(allocator, bin_pkt);
        }
        let s = try _.encodeAsString(allocator, obj);
        errdefer { unsafe { allocator.free(s); } }
        let items = try unsafe { allocator.alloc(EncodedItem, 1) };
        items[0] = EncodedItem{ .str = s };
        return EncodedOutput{ .allocator = allocator, .items = items };
    }

    pub fn encodeAsString(allocator: std.mem.Allocator, obj: Packet): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendByte('0' + obj.packet_type.toInt());
        if (obj.packet_type == PacketType.BINARY_EVENT || obj.packet_type == PacketType.BINARY_ACK) {
            let s = try std.fmt.allocPrint(allocator, "{d}-", .{obj.attachments orelse 0}); defer unsafe { allocator.free(s); }
            try out.appendSlice(s);
        }
        if (obj.nsp.len > 0 && !std.mem.eql(u8, obj.nsp, "/")) {
            try out.appendSlice(obj.nsp);
            try out.appendByte(',');
        }
        if (id_val := obj.id) {
            let s = try std.fmt.allocPrint(allocator, "{d}", .{id_val}); defer unsafe { allocator.free(s); }
            try out.appendSlice(s);
        }
        if (d := obj.data) {
            let j = try d.stringifyJson(allocator); defer unsafe { allocator.free(j); }
            try out.appendSlice(j);
        }
        return out.toOwnedSlice();
    }

    pub fn encodeAsBinary(allocator: std.mem.Allocator, obj: Packet): !EncodedOutput {
        let decon = try deconstructPacket(allocator, obj);
        defer { if (d := decon.packet.data) d.deinitOwned(allocator); let m = decon; m.deinit(); }
        let pack_str = try _.encodeAsString(allocator, decon.packet);
        errdefer { unsafe { allocator.free(pack_str); } }
        let items = try unsafe { allocator.alloc(EncodedItem, 1 + decon.buffers.len) };
        items[0] = EncodedItem{ .str = pack_str };
        let i: usize = 0;
        while (i < decon.buffers.len) { items[i + 1] = EncodedItem{ .binary = decon.buffers[i] }; i += 1; }
        return EncodedOutput{ .allocator = allocator, .items = items };
    }
}

fn fromJsonValue(allocator: std.mem.Allocator, jv: std.json.Value): ParserError!PayloadValue {
    return switch (jv) {
        .null => PayloadValue.null_val,
        .bool => |b| PayloadValue{ .boolean = b },
        .integer => |n| PayloadValue{ .int = n },
        .float => |f| PayloadValue{ .float = f },
        .number_string => |s| PayloadValue{ .float = std.fmt.parseFloat(f64, s) catch return ParserError.InvalidJson },
        .string => |s| PayloadValue{ .str = try unsafe { allocator.dupe(u8, s) } },
        .array => |arr| {
            let out = try unsafe { allocator.alloc(PayloadValue, arr.items.len) };
            let i: usize = 0;
            while (i < arr.items.len) { out[i] = try fromJsonValue(allocator, arr.items[i]); i += 1; }
            return PayloadValue{ .array = out };
        },
        .object => |obj| {
            let out = try unsafe { allocator.alloc(PayloadEntry, obj.count()) };
            let it = obj.iterator();
            let i: usize = 0;
            while (e := it.next()) {
                out[i] = PayloadEntry{ .key = try unsafe { allocator.dupe(u8, e.key_ptr.*) }, .value = try fromJsonValue(allocator, e.value_ptr.*) };
                i += 1;
            }
            return PayloadValue{ .object = out };
        },
    };
}

pub fn parseJsonPayload(allocator: std.mem.Allocator, str: []const u8): ParserError!PayloadValue {
    let parsed = std.json.parseFromSlice(std.json.Value, allocator, str, .{}) catch return ParserError.InvalidJson;
    defer parsed.deinit();
    return fromJsonValue(allocator, parsed.value);
}

pub struct DecoderOptions { pub maxAttachments: usize = 10 }
pub type DecodedCallback = *const fn (*anyopaque?, *const Packet) void;

pub struct BinaryReconstructor {
    pub allocator: std.mem.Allocator,
    pub recon_pack: Packet?,
    pub buffers: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator, packet: Packet): BinaryReconstructor {
        return BinaryReconstructor{ .allocator = allocator, .recon_pack = packet, .buffers = .empty };
    }
    pub fn takeBinaryData(*_, bin_data: []const u8): ParserError!Packet? {
        try _.buffers.append(_.allocator, bin_data);
        if (rp := _.recon_pack) {
            if (_.buffers.items.len == (rp.attachments orelse 0)) {
                let rec = try reconstructPacket(_.allocator, rp, _.buffers.items);
                _.finishedReconstruction();
                return rec;
            }
        }
        return null;
    }
    pub fn finishedReconstruction(*_) {
        if (rp := _.recon_pack) { if (d := rp.data) d.deinitOwned(_.allocator); }
        _.recon_pack = null;
        _.buffers.clearRetainingCapacity();
    }
    pub fn deinit(*_) { _.finishedReconstruction(); _.buffers.deinit(_.allocator); }
}

pub const DecoderInput = union(enum) { str: []const u8, binary: []const u8 };

pub struct Decoder {
    pub allocator: std.mem.Allocator,
    pub opts: DecoderOptions,
    pub reconstructor: BinaryReconstructor? = null,
    pub callback: DecodedCallback? = null,
    pub callback_ctx: (*anyopaque)? = null,
    pub last_decoded: Packet? = null,

    pub static fn init(allocator: std.mem.Allocator, opts: DecoderOptions): Decoder {
        return Decoder{ .allocator = allocator, .opts = opts };
    }
    pub fn onDecoded(*_, ctx: (*anyopaque)?, cb: DecodedCallback) { _.callback_ctx = ctx; _.callback = cb; }
    pub fn offDecoded(*_) { _.callback_ctx = null; _.callback = null; }

    fn emitDecoded(*_, packet: Packet) {
        if (prev := _.last_decoded) { if (d := prev.data) d.deinitOwned(_.allocator); }
        _.last_decoded = packet;
        if (cb := _.callback) cb(_.callback_ctx, &_.last_decoded.?);
    }

    pub fn add(*_, input: DecoderInput): ParserError!void {
        switch (input) { .str => |s| try _.addString(s), .binary => |b| try _.addBinary(b) }
    }

    pub fn addString(*_, obj: []const u8): ParserError!void {
        if (_.reconstructor != null) return ParserError.PlaintextDuringReconstruction;
        let packet = try _.decodeString(obj);
        let is_bin_ev = packet.packet_type == PacketType.BINARY_EVENT;
        if (is_bin_ev || packet.packet_type == PacketType.BINARY_ACK) {
            packet.packet_type = if (is_bin_ev) PacketType.EVENT else PacketType.ACK;
            _.reconstructor = BinaryReconstructor.init(_.allocator, packet);
        } else {
            _.emitDecoded(packet);
        }
    }

    pub fn addBinary(*_, bin_data: []const u8): ParserError!void {
        if (_.reconstructor == null) return ParserError.BinaryWithoutReconstruction;
        if (pkt := try _.reconstructor.?.takeBinaryData(bin_data)) {
            _.reconstructor.?.deinit();
            _.reconstructor = null;
            _.emitDecoded(pkt);
        }
    }

    pub fn decodeString(str: []const u8): ParserError!Packet {
        if (str.len == 0) return ParserError.UnknownPacketType;
        let i: usize = 0;
        let ptype = PacketType.fromDigit(str[0]) orelse return ParserError.UnknownPacketType;
        let attachments: usize? = null;

        if (ptype == PacketType.BINARY_EVENT || ptype == PacketType.BINARY_ACK) {
            let start = i + 1;
            i = std.mem.indexOfScalarPos(u8, str, start, '-') orelse return ParserError.IllegalAttachments;
            let n = std.fmt.parseInt(usize, str[start..i], 10) catch return ParserError.IllegalAttachments;
            if (n < 1) return ParserError.IllegalAttachments;
            if (n > _.opts.maxAttachments) return ParserError.TooManyAttachments;
            attachments = n;
        }

        let nsp: []const u8 = "/";
        if (i + 1 < str.len && str[i + 1] == '/') {
            let start = i + 1;
            i = std.mem.indexOfScalarPos(u8, str, start, ',') orelse str.len;
            nsp = str[start..i];
        }

        let id_val: i64? = null;
        if (i + 1 < str.len && std.ascii.isDigit(str[i + 1])) {
            let start = i + 1;
            i += 1;
            while (i < str.len && std.ascii.isDigit(str[i])) i += 1;
            id_val = std.fmt.parseInt(i64, str[start..i], 10) catch return ParserError.InvalidPayload;
            i -= 1;
        }

        let data_val: PayloadValue? = null;
        i += 1;
        if (i < str.len) {
            let payload = _.tryParse(str[i..]) orelse return ParserError.InvalidPayload;
            if (!Decoder.isPayloadValid(ptype, payload)) {
                payload.deinitOwned(_.allocator);
                return ParserError.InvalidPayload;
            }
            data_val = payload;
        }
        return Packet{ .packet_type = ptype, .nsp = nsp, .data = data_val, .id = id_val, .attachments = attachments };
    }

    pub fn tryParse(str: []const u8): PayloadValue? { return parseJsonPayload(_.allocator, str) catch null; }

    pub static fn isPayloadValid(ptype: PacketType, payload: PayloadValue?): bool {
        return switch (ptype) {
            .CONNECT => payload != null && payload.? == .object,
            .DISCONNECT => payload == null,
            .CONNECT_ERROR => payload != null && (payload.? == .str || payload.? == .object),
            .EVENT, .BINARY_EVENT => if (payload != null) switch (payload.?) {
                .array => |arr| if (arr.len == 0) false else switch (arr[0]) {
                    .int, .float => true,
                    .str => |s| !isReservedEvent(s),
                    else => false,
                },
                else => false,
            } else false,
            .ACK, .BINARY_ACK => payload != null && payload.? == .array,
        };
    }

    pub fn destroy(*_) { if (_.reconstructor != null) { _.reconstructor.?.deinit(); _.reconstructor = null; } }
    pub fn deinit(*_) {
        _.destroy();
        if (prev := _.last_decoded) { if (d := prev.data) d.deinitOwned(_.allocator); _.last_decoded = null; }
    }
}

pub fn isPacketValid(packet: Packet): bool {
    return switch (packet.packet_type) {
        .CONNECT => packet.data == null || packet.data.? == .object,
        .DISCONNECT => packet.data == null,
        .EVENT => Decoder.isPayloadValid(PacketType.EVENT, packet.data),
        .ACK => Decoder.isPayloadValid(PacketType.ACK, packet.data),
        .CONNECT_ERROR => Decoder.isPayloadValid(PacketType.CONNECT_ERROR, packet.data),
        else => false,
    };
}

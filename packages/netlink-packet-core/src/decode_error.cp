// DecodeError diagnostics, ErrorBuffer, and NLMSG_ERROR ErrorMessage.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/error.rs.

const std = @import("std");
import {
    NetlinkDecodeErr,
    parseI32,
    emitI32,
} from "./parsers.cp";

pub const ERROR_HEADER_LEN: usize = 4;

/// Rich diagnostic message produced during Netlink packet decoding.
pub struct DecodeDiagnostic {
    msg: []const u8;
    owned: bool = true;

    pub static fn fromSlice(allocator: std.mem.Allocator, text: []const u8): DecodeDiagnostic! {
        return .{ .msg = try unsafe { allocator.dupe(u8, text) }, .owned = true };
    }

    pub static fn fromStatic(text: []const u8): DecodeDiagnostic {
        return .{ .msg = text, .owned = false };
    }

    pub fn message(): []const u8 {
        return _.msg;
    }

    pub fn context(allocator: std.mem.Allocator, prefix: []const u8): DecodeDiagnostic! {
        const formatted = try std.fmt.allocPrint(allocator, "{s} caused by {s}", .{ prefix, _.msg });
        return .{ .msg = formatted, .owned = true };
    }

    pub static fn invalidBuffer(
        allocator: std.mem.Allocator,
        name: []const u8,
        received: usize,
        minimum_length: usize,
    ): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "Invalid buffer {s}. Expected at least {d} bytes, received {d} bytes",
            .{ name, minimum_length, received },
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn invalidMacAddress(allocator: std.mem.Allocator, received: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "Invalid MAC address. Expected 6 bytes, received {d} bytes",
            .{received},
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn invalidIpAddress(allocator: std.mem.Allocator, received: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "Invalid IP address. Expected 4 or 16 bytes, received {d} bytes",
            .{received},
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn invalidNumber(allocator: std.mem.Allocator, expected: usize, received: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "Invalid number. Expected {d} bytes, received {d} bytes",
            .{ expected, received },
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn nlaBufferTooSmall(allocator: std.mem.Allocator, buffer_len: usize, nla_len: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "buffer has length {d}, but an NLA header is {d} bytes",
            .{ buffer_len, nla_len },
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn nlaLengthMismatch(allocator: std.mem.Allocator, buffer_len: usize, nla_len: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "buffer has length: {d}, but the NLA is {d} bytes",
            .{ buffer_len, nla_len },
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn nlaInvalidLength(allocator: std.mem.Allocator, buffer_len: usize, nla_len: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "NLA has invalid length: {d} (should be at least {d} bytes)",
            .{ nla_len, buffer_len },
        );
        return .{ .msg = s, .owned = true };
    }

    pub static fn bufferTooSmall(allocator: std.mem.Allocator, buffer_len: usize, value_len: usize): DecodeDiagnostic! {
        const s = try std.fmt.allocPrint(
            allocator,
            "Buffer too small: {d} (should be at least {d} bytes)",
            .{ buffer_len, value_len },
        );
        return .{ .msg = s, .owned = true };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.msg); }
            _.owned = false;
        }
    }
}

pub const DecodeError = DecodeDiagnostic;

/// Zero-copy read-only view over an `NLMSG_ERROR` payload buffer.
pub struct ErrorBuffer {
    buffer: []const u8;

    pub static fn init(buf: []const u8): ErrorBuffer {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []const u8): ErrorBuffer! {
        const pkt = init(buf);
        try pkt.checkBufferLength();
        return pkt;
    }

    pub static fn new_checked(buf: []const u8): ErrorBuffer! {
        return initChecked(buf);
    }

    pub fn checkBufferLength(): void! {
        if (_.buffer.len < ERROR_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
    }

    pub fn intoInner(): []const u8 {
        return _.buffer;
    }

    /// Returns `null` for an ACK (code == 0), or the non-zero error code for a NACK.
    pub fn code(): i32? {
        const raw = parseI32(_.buffer[0..4]) catch 0;
        if (raw == 0) return null;
        return raw;
    }

    pub fn rawCode(): i32 {
        return parseI32(_.buffer[0..4]) catch 0;
    }

    pub fn payload(): []const u8 {
        return _.buffer[ERROR_HEADER_LEN..];
    }
}

/// Zero-copy mutable view over an `NLMSG_ERROR` payload buffer.
pub struct ErrorBufferMut {
    buffer: []u8;

    pub static fn init(buf: []u8): ErrorBufferMut {
        return .{ .buffer = buf };
    }

    pub static fn initChecked(buf: []u8): ErrorBufferMut! {
        if (buf.len < ERROR_HEADER_LEN) {
            return NetlinkDecodeErr.InvalidBufferLength;
        }
        return .{ .buffer = buf };
    }

    pub fn setCode(*_, value: i32) {
        emitI32(_.buffer[0..4], value) catch {};
    }

    pub fn set_code(*_, value: i32) {
        _.setCode(value);
    }

    pub fn code(): i32? {
        const raw = parseI32(_.buffer[0..4]) catch 0;
        if (raw == 0) return null;
        return raw;
    }

    pub fn payloadMut(*_): []u8 {
        return _.buffer[ERROR_HEADER_LEN..];
    }

    pub fn payload_mut(*_): []u8 {
        return _.payloadMut();
    }
}

/// An `NLMSG_ERROR` message carrying either an ACK (`code == null`) or NACK (`code == non-zero errno`).
pub struct ErrorMessage {
    code: i32? = null;
    header: []u8 = &.{};
    owned: bool = false;

    pub static fn initAck(allocator: std.mem.Allocator, orig_header: []const u8): ErrorMessage! {
        const copy = try unsafe { allocator.dupe(u8, orig_header) };
        return .{ .code = null, .header = copy, .owned = true };
    }

    pub static fn initNack(allocator: std.mem.Allocator, err_code: i32, orig_header: []const u8): ErrorMessage! {
        const copy = try unsafe { allocator.dupe(u8, orig_header) };
        const non_zero: i32? = if (err_code == 0) null else err_code;
        return .{ .code = non_zero, .header = copy, .owned = true };
    }

    pub fn rawCode(): i32 {
        return _.code orelse 0;
    }

    pub fn raw_code(): i32 {
        return _.rawCode();
    }

    pub fn isAck(): bool {
        return _.code == null;
    }

    pub fn isNack(): bool {
        return _.code != null;
    }

    /// Returns the positive OS errno corresponding to this Netlink error code.
    pub fn absErrno(): u32 {
        const raw = _.rawCode();
        if (raw < 0) {
            return @intCast(-@as(i64, raw));
        }
        return @intCast(raw);
    }

    pub fn bufferLen(): usize {
        return ERROR_HEADER_LEN + _.header.len;
    }

    pub fn buffer_len(): usize {
        return _.bufferLen();
    }

    pub fn emit(buf: []u8): void! {
        if (buf.len < _.bufferLen()) return NetlinkDecodeErr.BufferTooSmall;
        let eb = ErrorBufferMut.init(buf);
        eb.setCode(_.rawCode());
        if (_.header.len > 0) {
            @memcpy(eb.payloadMut()[0.._.header.len], _.header);
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, eb: ErrorBuffer): ErrorMessage! {
        const payload = eb.payload();
        const copy = try unsafe { allocator.dupe(u8, payload) };
        return .{
            .code = eb.code(),
            .header = copy,
            .owned = true,
        };
    }

    pub static fn parseBytes(allocator: std.mem.Allocator, bytes: []const u8): ErrorMessage! {
        const eb = try ErrorBuffer.initChecked(bytes);
        return parse(allocator, eb);
    }

    pub fn eql(other: ErrorMessage): bool {
        if (_.rawCode() != other.rawCode()) return false;
        return std.mem.eql(u8, _.header, other.header);
    }

    pub fn clone(allocator: std.mem.Allocator): ErrorMessage! {
        const copy = try unsafe { allocator.dupe(u8, _.header) };
        return .{ .code = _.code, .header = copy, .owned = true };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            unsafe { allocator.free(_.header); }
            _.header = &.{};
            _.owned = false;
        }
    }
}

// Buffered TCP line reader/writer, UDP datagram buffer, and network traffic metrics.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CapIoError, SocketAddr } from "cap-primitives";
import { TcpStream } from "./net_tcp.cp";
import { UdpRecvResult, UdpSocket } from "./net_udp.cp";

/// Traffic counters for capability-authorized network connections.
pub struct NetMetrics {
    bytes_sent: u64 = 0;
    bytes_received: u64 = 0;
    packets_sent: u64 = 0;
    packets_received: u64 = 0;
    errors: u64 = 0;

    pub fn recordSend(*_, bytes: usize) {
        _.bytes_sent += @as(u64, @intCast(bytes));
        _.packets_sent += 1;
    }

    pub fn recordRecv(*_, bytes: usize) {
        _.bytes_received += @as(u64, @intCast(bytes));
        _.packets_received += 1;
    }

    pub fn recordError(*_) {
        _.errors += 1;
    }

    pub fn reset(*_) {
        _.bytes_sent = 0;
        _.bytes_received = 0;
        _.packets_sent = 0;
        _.packets_received = 0;
        _.errors = 0;
    }
}

/// Buffered line-oriented reader wrapping a `TcpStream`.
pub struct TcpLineReader {
    allocator: std.mem.Allocator;
    stream: *TcpStream;
    buf: []u8;
    pos: usize;
    filled: usize;
    eof: bool;
    metrics: NetMetrics;

    pub static fn init(allocator: std.mem.Allocator, stream: *TcpStream, capacity: usize): TcpLineReader! {
        const cap = if (capacity == 0) 4096 else capacity;
        const buf = try unsafe { allocator.alloc(u8, cap) };
        return .{
            .allocator = allocator,
            .stream = stream,
            .buf = buf,
            .pos = 0,
            .filled = 0,
            .eof = false,
            .metrics = .{},
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buf); }
    }

    pub fn fillBuf(*_): ([]const u8)! {
        if (_.pos >= _.filled && !_.eof) {
            _.pos = 0;
            _.filled = _.stream.read(_.buf) catch |e| {
                _.metrics.recordError();
                return e;
            };
            if (_.filled == 0) {
                _.eof = true;
            } else {
                _.metrics.recordRecv(_.filled);
            }
        }
        return _.buf[_.pos.._.filled];
    }

    pub fn consume(*_, n: usize) {
        _.pos = @min(_.pos + n, _.filled);
    }

    /// Read a `\n`-terminated line (stripping optional `\r`), returning null on clean EOF.
    pub fn readLineAlloc(*_, allocator: std.mem.Allocator, max_len: usize): ([]u8)?! {
        let out = OwnedBytes.init(allocator);

        let saw_any = false;
        while (true) {
            const avail = try _.fillBuf();
            if (avail.len == 0) {
                if (!saw_any) {
                    out.deinit();
                    return null;
                }
                const slice = try out.toOwnedSlice();
                return slice;
            }
            saw_any = true;
            if (nl := std.mem.indexOfScalar(u8, avail, '\n')) {
                if (out.items.len + nl > max_len) {
                    return CapIoError.InvalidData;
                }
                try out.appendSlice(avail[0..nl]);
                _.consume(nl + 1);
                if (out.items.len > 0 && out.items[out.items.len - 1] == '\r') {
                    out.items.len -= 1;
                }
                const slice = try out.toOwnedSlice();
                return slice;
            }
            if (out.items.len + avail.len > max_len) {
                return CapIoError.InvalidData;
            }
            try out.appendSlice(avail);
            _.consume(avail.len);
        }
    }
}

/// Buffered writer wrapping a `TcpStream`.
pub struct TcpBufWriter {
    allocator: std.mem.Allocator;
    stream: *TcpStream;
    buf: []u8;
    len: usize;
    metrics: NetMetrics;

    pub static fn init(allocator: std.mem.Allocator, stream: *TcpStream, capacity: usize): TcpBufWriter! {
        const cap = if (capacity == 0) 4096 else capacity;
        const buf = try unsafe { allocator.alloc(u8, cap) };
        return .{
            .allocator = allocator,
            .stream = stream,
            .buf = buf,
            .len = 0,
            .metrics = .{},
        };
    }

    pub fn deinit(*_) {
        _.flush() catch {};
        unsafe { _.allocator.free(_.buf); }
    }

    pub fn writeAll(*_, data: []const u8): void! {
        if (_.len + data.len <= _.buf.len) {
            @memcpy(_.buf[_.len.._.len + data.len], data);
            _.len += data.len;
            return;
        }
        try _.flush();
        if (data.len >= _.buf.len) {
            _.stream.writeAll(data) catch |e| {
                _.metrics.recordError();
                return e;
            };
            _.metrics.recordSend(data.len);
        } else {
            @memcpy(_.buf[0..data.len], data);
            _.len = data.len;
        }
    }

    pub fn writeLine(*_, line: []const u8): void! {
        try _.writeAll(line);
        try _.writeAll("\n");
    }

    pub fn flush(*_): void! {
        if (_.len > 0) {
            _.stream.writeAll(_.buf[0.._.len]) catch |e| {
                _.metrics.recordError();
                return e;
            };
            _.metrics.recordSend(_.len);
            _.len = 0;
        }
    }
}

/// Owned UDP datagram packet with source address metadata.
pub struct UdpPacket {
    payload: []u8;
    peer: SocketAddr;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.payload); }
    }
}

/// Receive a single UDP datagram into an owned `UdpPacket` up to `max_size` bytes.
pub fn recvUdpPacketAlloc(
    allocator: std.mem.Allocator,
    sock: *UdpSocket,
    max_size: usize,
): UdpPacket! {
    const cap = if (max_size == 0) 65535 else max_size;
    let tmp = try unsafe { allocator.alloc(u8, cap) };
    defer { unsafe { allocator.free(tmp); } }

    const res: UdpRecvResult = try sock.recvFrom(tmp);
    const owned = try unsafe { allocator.dupe(u8, tmp[0..res.bytes_read]) };
    return .{
        .payload = owned,
        .peer = res.peer,
    };
}

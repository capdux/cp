// DNS over TCP stream framing (RFC 1035 Section 4.2.2 2-byte length prefix) and pipelined client stream (src/tcp/*).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { DnsNetErr } from "./error.cp";
import { SocketAddr } from "./runtime.cp";
import { DnsMessage, writeU16Be, readU16Be } from "./wire_dns.cp";

pub const MAX_TCP_DNS_MESSAGE_LEN: usize = 65535;
pub const DEFAULT_TCP_BUFFER_SIZE: usize = 100;

/// Encode a DNS wire message with its RFC 1035 2-byte big-endian length prefix.
pub fn encodeTcpDnsFrame(alloc: std.mem.Allocator, dns_wire: []const u8): ([]u8)! {
    if (dns_wire.len > MAX_TCP_DNS_MESSAGE_LEN) return DnsNetErr.TruncatedMessage;
    let out = OwnedBytes.init(alloc);
    writeU16Be(&out, alloc, @intCast(dns_wire.len))?;
    out.appendSlice(dns_wire)?;
    return out.toOwnedSlice();
}

/// Incremental DNS-over-TCP stream deframer handling partial reads and coalesced frames.
pub struct TcpFrameDecoder {
    buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    frames_decoded: u64 = 0,

    pub static fn init(): TcpFrameDecoder { return TcpFrameDecoder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn feedBytes(*_, alloc: std.mem.Allocator, chunk: []const u8): !void {
        if (_.buf.capacity() == 0) {
            _.buf.alloc = alloc;
        }
        _.buf.appendSlice(chunk)?;
    }

    /// Extract the next complete DNS message frame if available, or `null` if more bytes are needed.
    pub fn nextFrame(*_, alloc: std.mem.Allocator): ([]u8)?! {
        if (_.buf.items.len < 2) return null;
        const msg_len: usize = readU16Be(_.buf.items, 0);
        if (_.buf.items.len < 2 + msg_len) return null;

        const payload = unsafe { alloc.dupe(u8, _.buf.items[2 .. 2 + msg_len]) }?;
        const remaining = _.buf.items.len - (2 + msg_len);
        for (i of 0..remaining) {
            const idx: usize = @intCast(i);
            _.buf.items[idx] = _.buf.items[2 + msg_len + idx];
        }
        _.buf.truncate(remaining);
        _.frames_decoded += 1;
        return payload;
    }

    pub fn bufferedBytes(): usize { return _.buf.items.len; }
}

/// DNS-over-TCP bidirectional stream state (src/tcp/tcp_stream.rs `TcpStream`).
pub struct TcpDnsStream {
    peer_addr: SocketAddr,
    buffer_size: usize = DEFAULT_TCP_BUFFER_SIZE,
    decoder: TcpFrameDecoder = TcpFrameDecoder.init(),
    outbound_wire: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    closed: bool = false,
    keepalive_ms: u64 = 10_000,

    pub static fn init(peer_addr: SocketAddr): TcpDnsStream {
        return TcpDnsStream{ peer_addr: peer_addr };
    }

    pub static fn withBufferSize(peer_addr: SocketAddr, buffer_size: usize): TcpDnsStream {
        return TcpDnsStream{
            peer_addr: peer_addr,
            buffer_size: if (buffer_size == 0) 1 else buffer_size,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.decoder.deinit(alloc);
        _.outbound_wire.deinit();
    }

    pub fn peerAddr(): SocketAddr { return _.peer_addr; }

    pub fn sendMessage(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): !void {
        if (_.closed) return DnsNetErr.ConnectionClosed;
        const wire = msg.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        const frame = encodeTcpDnsFrame(alloc, wire)?;
        defer { unsafe { alloc.free(frame); } }
        if (_.outbound_wire.capacity() == 0) {
            _.outbound_wire.alloc = alloc;
        }
        _.outbound_wire.appendSlice(frame)?;
    }

    pub fn receiveBytes(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (_.closed) return DnsNetErr.ConnectionClosed;
        _.decoder.feedBytes(alloc, data)?;
    }

    pub fn nextMessage(*_, alloc: std.mem.Allocator): DnsMessage?! {
        const frame = (_.decoder.nextFrame(alloc)?) orelse return null;
        defer { unsafe { alloc.free(frame); } }
        return DnsMessage.fromBytes(alloc, frame)?;
    }

    pub fn close(*_) { _.closed = true; }
    pub fn isClosed(): bool { return _.closed; }
}

/// DNS-over-TCP client stream wrapper (src/tcp/tcp_client_stream.rs `TcpClientStream`).
pub struct TcpClientStream {
    stream: TcpDnsStream,
    connect_timeout_ms: u64 = 5000,

    pub static fn init(peer_addr: SocketAddr, timeout_ms: u64): TcpClientStream {
        return TcpClientStream{
            stream: TcpDnsStream.init(peer_addr),
            connect_timeout_ms: timeout_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stream.deinit(alloc);
    }

    pub fn peerAddr(): SocketAddr { return _.stream.peerAddr(); }
}

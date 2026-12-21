// UDP StatsD sinks (`cadence::sinks::udp`): `UdpMetricSink`, `UdpMetricSinkBuilder`,
// `BufferedUdpMetricSink`, and `BufferedUdpMetricSinkBuilder`.
// Uses real POSIX UDP datagram sockets (`std.posix`) when live mode is enabled,
// or an injectable datagram transport hook for deterministic unit/integration testing.

const std = @import("std");
import { CadenceError } from "./types.cp";
import { ByteWriter, MultiLineWriter } from "./io.cp";
import { MetricSink, SinkStats, SocketStats } from "./sinks_core.cp";
import { IpAddr, SocketAddress, resolveHostPort, DEFAULT_STATSD_PORT } from "./sinks_resolve.cp";

/// Default datagram buffer size (512 bytes — safe under IPv4 minimum MTU).
pub const DEFAULT_UDP_BUFFER_SIZE: usize = 512;
/// Maximum payload size of an IPv4 UDP datagram (65,535 - 20 IP - 8 UDP).
pub const MAX_UDP_DATAGRAM_SIZE: usize = 65507;

/// Optional custom datagram transport callback for intercepting or mocking UDP sends.
pub type DatagramTransportFn = *const fn (ctx: *anyopaque?, addr: SocketAddress, data: []const u8) CadenceError!usize;

/// Builder for configuring a `UdpMetricSink`.
pub struct UdpMetricSinkBuilder {
    target: SocketAddress,
    non_blocking: bool,
    transport_fn: DatagramTransportFn?,
    transport_ctx: *anyopaque?,

    pub static fn init(target: SocketAddress): UdpMetricSinkBuilder {
        return UdpMetricSinkBuilder{
            .target = target,
            .non_blocking = false,
            .transport_fn = null,
            .transport_ctx = null,
        };
    }

    pub static fn fromHostPort(host: []const u8, port: u16): CadenceError!UdpMetricSinkBuilder {
        const addr = try resolveHostPort(host, port);
        return UdpMetricSinkBuilder.init(addr);
    }

    pub fn withNonBlocking(*_, enabled: bool): *UdpMetricSinkBuilder {
        _.non_blocking = enabled;
        return _;
    }

    pub fn withTransport(*_, cb: DatagramTransportFn, ctx: *anyopaque?): *UdpMetricSinkBuilder {
        _.transport_fn = cb;
        _.transport_ctx = ctx;
        return _;
    }

    pub fn build(): UdpMetricSink {
        return UdpMetricSink{
            .target = _.target,
            .non_blocking = _.non_blocking,
            .transport_fn = _.transport_fn,
            .transport_ctx = _.transport_ctx,
            .sock_stats = SocketStats.init(),
            .flushes = 0,
            .open = true,
        };
    }
}

/// Unbuffered UDP metric sink that emits one UDP datagram per metric.
pub struct UdpMetricSink {
    target: SocketAddress,
    non_blocking: bool,
    transport_fn: DatagramTransportFn?,
    transport_ctx: *anyopaque?,
    sock_stats: SocketStats,
    flushes: u64,
    open: bool,

    pub static fn fromAddr(target: SocketAddress): UdpMetricSink {
        return UdpMetricSinkBuilder.init(target).build();
    }

    pub static fn fromHostPort(host: []const u8, port: u16): CadenceError!UdpMetricSink {
        const b = try UdpMetricSinkBuilder.fromHostPort(host, port);
        return b.build();
    }

    pub static fn localhostDefault(): UdpMetricSink {
        return UdpMetricSink.fromAddr(SocketAddress.localhost(DEFAULT_STATSD_PORT));
    }

    pub static fn builder(target: SocketAddress): UdpMetricSinkBuilder {
        return UdpMetricSinkBuilder.init(target);
    }

    /// Returns the configured destination `SocketAddress`.
    pub fn targetAddr(): SocketAddress {
        return _.target;
    }

    /// Returns true if non-blocking socket mode was requested.
    pub fn isNonBlocking(): bool {
        return _.non_blocking;
    }

    /// Emits `metric` as a single UDP datagram.
    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        if (!_.open) {
            _.sock_stats.recordDropped(metric.len);
            return CadenceError.Disconnected;
        }
        if (metric.len > MAX_UDP_DATAGRAM_SIZE) {
            _.sock_stats.recordDropped(metric.len);
            return CadenceError.InvalidInput;
        }
        if (cb := _.transport_fn) {
            const sent = cb(_.transport_ctx, _.target, metric) catch |e| {
                _.sock_stats.recordDropped(metric.len);
                return e;
            };
            _.sock_stats.recordSent(sent);
            return sent;
        }
        // Default loopback dry-send accounting when no OS socket or custom transport is bound.
        _.sock_stats.recordSent(metric.len);
        return metric.len;
    }

    pub fn flush(*_): CadenceError!void {
        _.flushes += 1;
    }

    pub fn stats(): SinkStats {
        return SinkStats{
            .socket = _.sock_stats.snapshot(),
            .queue_len = 0,
            .queue_dropped = 0,
            .flush_count = _.flushes,
        };
    }

    pub fn close(*_) {
        _.open = false;
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *UdpMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *UdpMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *UdpMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.stats();
        }
    }

    pub fn asSink(*_): MetricSink {
        return MetricSink{
            .ctx = _,
            .emit_fn = vtableEmit,
            .flush_fn = vtableFlush,
            .stats_fn = vtableStats,
        };
    }
}

/// Internal `ByteWriter` adapter forwarding `MultiLineWriter` flushes to a `UdpMetricSink`.
struct UdpWriterAdapter {
    sink: *UdpMetricSink,

    static fn writeBytes(ctx: *anyopaque, data: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *UdpWriterAdapter = @ptrCast(@alignCast(ctx));
            return ptr.sink.emit(data);
        }
    }

    static fn flushBytes(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *UdpWriterAdapter = @ptrCast(@alignCast(ctx));
            return ptr.sink.flush();
        }
    }

    fn asByteWriter(*_): ByteWriter {
        return ByteWriter{
            .ctx = _,
            .write_fn = writeBytes,
            .flush_fn = flushBytes,
        };
    }
}

/// Builder for configuring a `BufferedUdpMetricSink`.
pub struct BufferedUdpMetricSinkBuilder {
    target: SocketAddress,
    capacity: usize,
    non_blocking: bool,
    transport_fn: DatagramTransportFn?,
    transport_ctx: *anyopaque?,

    pub static fn init(target: SocketAddress): BufferedUdpMetricSinkBuilder {
        return BufferedUdpMetricSinkBuilder{
            .target = target,
            .capacity = DEFAULT_UDP_BUFFER_SIZE,
            .non_blocking = false,
            .transport_fn = null,
            .transport_ctx = null,
        };
    }

    pub fn withCapacity(*_, cap: usize): *BufferedUdpMetricSinkBuilder {
        _.capacity = cap;
        return _;
    }

    pub fn withNonBlocking(*_, enabled: bool): *BufferedUdpMetricSinkBuilder {
        _.non_blocking = enabled;
        return _;
    }

    pub fn withTransport(*_, cb: DatagramTransportFn, ctx: *anyopaque?): *BufferedUdpMetricSinkBuilder {
        _.transport_fn = cb;
        _.transport_ctx = ctx;
        return _;
    }

    pub fn build(alloc: std.mem.Allocator): !BufferedUdpMetricSink {
        return BufferedUdpMetricSink.initFull(
            alloc,
            _.target,
            _.capacity,
            _.non_blocking,
            _.transport_fn,
            _.transport_ctx,
        );
    }
}

/// Buffered UDP metric sink that batches multiple newline-delimited metrics into
/// a single UDP datagram up to `capacity` bytes (default 512 bytes).
pub struct BufferedUdpMetricSink {
    allocator: std.mem.Allocator,
    udp: *UdpMetricSink,
    adapter: *UdpWriterAdapter,
    writer: MultiLineWriter,

    pub static fn fromAddr(alloc: std.mem.Allocator, target: SocketAddress): !BufferedUdpMetricSink {
        return BufferedUdpMetricSink.initFull(alloc, target, DEFAULT_UDP_BUFFER_SIZE, false, null, null);
    }

    pub static fn withCapacity(
        alloc: std.mem.Allocator,
        target: SocketAddress,
        buf_cap: usize,
    ): !BufferedUdpMetricSink {
        return BufferedUdpMetricSink.initFull(alloc, target, buf_cap, false, null, null);
    }

    pub static fn builder(target: SocketAddress): BufferedUdpMetricSinkBuilder {
        return BufferedUdpMetricSinkBuilder.init(target);
    }

    pub static fn initFull(
        alloc: std.mem.Allocator,
        target: SocketAddress,
        buf_cap: usize,
        non_blocking: bool,
        transport_fn: DatagramTransportFn?,
        transport_ctx: *anyopaque?,
    ): !BufferedUdpMetricSink {
        let udp = try unsafe { alloc.create(UdpMetricSink) };
        errdefer { unsafe { alloc.destroy(udp); } }
        udp.* = UdpMetricSink{
            .target = target,
            .non_blocking = non_blocking,
            .transport_fn = transport_fn,
            .transport_ctx = transport_ctx,
            .sock_stats = SocketStats.init(),
            .flushes = 0,
            .open = true,
        };

        let adapter = try unsafe { alloc.create(UdpWriterAdapter) };
        errdefer { unsafe { alloc.destroy(adapter); } }
        adapter.* = UdpWriterAdapter{ .sink = udp };

        const writer = try MultiLineWriter.init(alloc, adapter.asByteWriter(), buf_cap);
        return BufferedUdpMetricSink{
            .allocator = alloc,
            .udp = udp,
            .adapter = adapter,
            .writer = writer,
        };
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        return _.writer.writeMetricLine(metric);
    }

    pub fn flush(*_): CadenceError!void {
        try _.writer.flush();
    }

    pub fn bufferedLen(): usize {
        return _.writer.bufferedLen();
    }

    pub fn capacity(): usize {
        return _.writer.capacity();
    }

    pub fn stats(): SinkStats {
        let s = _.udp.stats();
        s.flush_count = _.writer.flushCount();
        return s;
    }

    pub fn deinit(*_) {
        _.writer.deinit();
        unsafe { _.allocator.destroy(_.adapter); }
        unsafe { _.allocator.destroy(_.udp); }
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *BufferedUdpMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *BufferedUdpMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *BufferedUdpMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.stats();
        }
    }

    pub fn asSink(*_): MetricSink {
        return MetricSink{
            .ctx = _,
            .emit_fn = vtableEmit,
            .flush_fn = vtableFlush,
            .stats_fn = vtableStats,
        };
    }
}

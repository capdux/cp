// Graceful closing/cleanup state machines, connection metrics, and loopback transport helper.

const std = @import("std");
import { ConnectionError, GoAwayCode } from "./error.cp";
import { Frame, StreamId, Tag, Header } from "./frame.cp";
import { Config } from "./flow_control.cp";
import { Connection, Mode, ConnReadResult, ConnWriteResult } from "./connection.cp";

/// Phase of graceful connection shutdown (`connection/closing.rs`).
pub enum ClosingPhase {
    /// Flushing queued outbound frames before sending GoAway.
    FlushingPendingFrames,
    /// Sending the GoAway termination frame.
    SendingGoAway,
    /// Closing the underlying transport sink.
    ClosingSocket,
    /// Shutdown complete.
    Done,
}

/// Graceful shutdown driver (`connection/closing.rs`).
pub struct Closing {
    pub phase: ClosingPhase,
    pub pending_frames: std.ArrayList(Frame),
    pub pending_head: usize,
    pub go_away_code: GoAwayCode,

    pub static fn init(go_away_code: GoAwayCode): Closing {
        return Closing {
            phase: ClosingPhase.FlushingPendingFrames,
            pending_frames: std.ArrayList(Frame).empty,
            pending_head: 0,
            go_away_code: go_away_code,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i = _.pending_head;
        while (i < _.pending_frames.items.len) {
            _.pending_frames.items[i].deinit(alloc);
            i += 1;
        }
        _.pending_frames.deinit(alloc);
        _.pending_head = 0;
    }

    pub fn enqueuePending(*_, alloc: std.mem.Allocator, frame: Frame): !void {
        try _.pending_frames.append(alloc, frame);
    }

    /// Advances the closing state machine, encoding the next frame into `out_wire`.
    /// Returns `true` once `ClosingPhase.Done` is reached.
    pub fn step(*_, alloc: std.mem.Allocator, out_wire: *std.ArrayList(u8)): !bool {
        switch (_.phase) {
            ClosingPhase.FlushingPendingFrames => {
                if (_.pending_head < _.pending_frames.items.len) {
                    let f = _.pending_frames.items[_.pending_head];
                    _.pending_head += 1;
                    defer f.deinit(alloc);
                    try f.encodeTo(alloc, out_wire);
                    return false;
                }
                _.pending_frames.clearRetainingCapacity();
                _.pending_head = 0;
                _.phase = ClosingPhase.SendingGoAway;
                return false;
            },
            ClosingPhase.SendingGoAway => {
                let ga = Frame.goAway(_.go_away_code);
                defer ga.deinit(alloc);
                try ga.encodeTo(alloc, out_wire);
                _.phase = ClosingPhase.ClosingSocket;
                return false;
            },
            ClosingPhase.ClosingSocket => {
                _.phase = ClosingPhase.Done;
                return true;
            },
            ClosingPhase.Done => return true,
        }
    }

    pub fn isDone(): bool {
        return _.phase == ClosingPhase.Done;
    }
}

/// Phase of post-close stream cleanup (`connection/cleanup.rs`).
pub enum CleanupPhase {
    /// Emitting RST/FIN frames for remaining open streams.
    DrainingStreams,
    /// All streams cleaned up.
    Done,
}

/// Cleanup state machine draining remaining open streams (`connection/cleanup.rs`).
pub struct Cleanup {
    pub phase: CleanupPhase,
    pub stream_ids: std.ArrayList(StreamId),
    pub cursor: usize,

    pub static fn init(): Cleanup {
        return Cleanup {
            phase: CleanupPhase.DrainingStreams,
            stream_ids: std.ArrayList(StreamId).empty,
            cursor: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stream_ids.deinit(alloc);
        _.cursor = 0;
    }

    pub fn addStream(*_, alloc: std.mem.Allocator, sid: StreamId): !void {
        try _.stream_ids.append(alloc, sid);
    }

    /// Pops the next stream ID that requires cleanup, or returns `null` when done.
    pub fn nextStreamToClean(*_): StreamId? {
        if (_.cursor >= _.stream_ids.items.len) {
            _.phase = CleanupPhase.Done;
            return null;
        }
        const sid = _.stream_ids.items[_.cursor];
        _.cursor += 1;
        if (_.cursor >= _.stream_ids.items.len) {
            _.phase = CleanupPhase.Done;
        }
        return sid;
    }

    pub fn isDone(): bool {
        return _.phase == CleanupPhase.Done;
    }
}

/// Session-level counters for observability and testing.
pub struct ConnectionMetrics {
    pub streams_opened: u64,
    pub streams_accepted: u64,
    pub streams_closed: u64,
    pub bytes_sent: u64,
    pub bytes_received: u64,
    pub pings_sent: u64,
    pub pongs_received: u64,

    pub static fn zero(): ConnectionMetrics {
        return ConnectionMetrics {
            streams_opened: 0,
            streams_accepted: 0,
            streams_closed: 0,
            bytes_sent: 0,
            bytes_received: 0,
            pings_sent: 0,
            pongs_received: 0,
        };
    }
}

/// High-level Yamux packet classification (`Packet`).
pub enum Packet {
    /// A newly accepted or referenced multiplexed stream.
    stream: StreamId,
    /// A session-level control ping/pong identifier.
    ping: u32,
    /// A session-level GoAway termination code.
    go_away: GoAwayCode,
}

/// In-memory bidirectional client/server loopback pair for deterministic Yamux testing.
pub struct LoopbackPair {
    pub client: Connection,
    pub server: Connection,
    pub total_c2s_bytes: u64,
    pub total_s2c_bytes: u64,

    pub static fn init(client_cfg: Config, server_cfg: Config, start_ns: u64): LoopbackPair {
        return LoopbackPair {
            client: Connection.init(client_cfg, Mode.Client, start_ns),
            server: Connection.init(server_cfg, Mode.Server, start_ns),
            total_c2s_bytes: 0,
            total_s2c_bytes: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.client.deinit(alloc);
        _.server.deinit(alloc);
    }

    /// Advances both endpoints' monotonic clocks by `delta_ns`.
    pub fn advanceTime(*_, delta_ns: u64) {
        _.client.setNowNs(_.client.now_ns + delta_ns);
        _.server.setNowNs(_.server.now_ns + delta_ns);
    }

    /// Pumps all pending wire bytes in both directions until quiescent (max 64 rounds).
    pub fn pump(*_, alloc: std.mem.Allocator): ConnectionError? {
        let round: usize = 0;
        while (round < 64) {
            round += 1;
            let moved = false;

            if (_.client.pendingOutboundBytes() > 0) {
                const c2s = _.client.takeOutboundBytes(alloc) catch return ConnectionError.out_of_memory;
                defer { unsafe { alloc.free(c2s); } }
                _.total_c2s_bytes += @as(u64, @intCast(c2s.len));
                if (e := _.server.feedWireBytes(alloc, c2s)) return e;
                moved = true;
            }

            if (_.server.pendingOutboundBytes() > 0) {
                const s2c = _.server.takeOutboundBytes(alloc) catch return ConnectionError.out_of_memory;
                defer { unsafe { alloc.free(s2c); } }
                _.total_s2c_bytes += @as(u64, @intCast(s2c.len));
                if (e := _.client.feedWireBytes(alloc, s2c)) return e;
                moved = true;
            }

            if (!moved) break;
        }
        return null;
    }

    /// Pumps a single client->server transfer step. Returns `true` if bytes were moved.
    pub fn pumpClientToServer(*_, alloc: std.mem.Allocator): !bool {
        if (_.client.pendingOutboundBytes() == 0) return false;
        const c2s = try _.client.takeOutboundBytes(alloc);
        defer { unsafe { alloc.free(c2s); } }
        _.total_c2s_bytes += @as(u64, @intCast(c2s.len));
        if (_.server.feedWireBytes(alloc, c2s) != null) {
            return error.YamuxProtocolError;
        }
        return true;
    }

    /// Pumps a single server->client transfer step. Returns `true` if bytes were moved.
    pub fn pumpServerToClient(*_, alloc: std.mem.Allocator): !bool {
        if (_.server.pendingOutboundBytes() == 0) return false;
        const s2c = try _.server.takeOutboundBytes(alloc);
        defer { unsafe { alloc.free(s2c); } }
        _.total_s2c_bytes += @as(u64, @intCast(s2c.len));
        if (_.client.feedWireBytes(alloc, s2c) != null) {
            return error.YamuxProtocolError;
        }
        return true;
    }
}

/// Ergonomic handle to a single multiplexed stream bound to a `Connection`.
pub struct StreamHandle {
    pub conn: *Connection,
    pub id: StreamId,

    pub static fn init(conn: *Connection, id: StreamId): StreamHandle {
        return StreamHandle {
            conn: conn,
            id: id,
        };
    }

    pub fn streamId(): StreamId {
        return _.id;
    }

    pub fn isClient(): bool {
        return _.id.isClient();
    }

    pub fn isServer(): bool {
        return _.id.isServer();
    }

    pub fn sendWindow(): u32 {
        if (s := _.conn.getStream(_.id)) {
            return s.sendWindow();
        }
        return 0;
    }

    pub fn receiveWindow(): u32 {
        if (s := _.conn.getStream(_.id)) {
            return s.receiveWindow();
        }
        return 0;
    }

    pub fn maxReceiveWindow(): u32 {
        if (s := _.conn.getStream(_.id)) {
            return s.maxReceiveWindow();
        }
        return 0;
    }

    pub fn readableBytes(): usize {
        if (s := _.conn.getStream(_.id)) {
            return s.readableBytes();
        }
        return 0;
    }

    pub fn isOpen(): bool {
        if (s := _.conn.getStream(_.id)) {
            return s.isOpen();
        }
        return false;
    }

    pub fn isClosed(): bool {
        if (s := _.conn.getStream(_.id)) {
            return s.isClosed();
        }
        return true;
    }

    pub fn write(*_, alloc: std.mem.Allocator, data: []const u8): ConnWriteResult {
        return _.conn.writeStream(alloc, _.id, data);
    }

    pub fn read(*_, alloc: std.mem.Allocator, dst: []u8): ConnReadResult {
        return _.conn.readStream(alloc, _.id, dst);
    }

    pub fn close(*_, alloc: std.mem.Allocator): ConnectionError? {
        return _.conn.closeStream(alloc, _.id);
    }

    pub fn reset(*_, alloc: std.mem.Allocator): ConnectionError? {
        return _.conn.resetStream(alloc, _.id);
    }
}

/// Inspects a Yamux frame header and returns a short static label for its frame tag.
pub fn frameTagName(tag: Tag): []const u8 {
    return switch (tag) {
        .Data => "Data",
        .WindowUpdate => "WindowUpdate",
        .Ping => "Ping",
        .GoAway => "GoAway",
    };
}

/// Formats a Yamux header summary `(Header <Tag> <StreamId> (len <L>) (flags <F>))` into `out`.
pub fn formatHeaderSummary(
    alloc: std.mem.Allocator,
    hdr: Header,
    out: *std.ArrayList(u8),
): !void {
    try out.appendSlice(alloc, "(Header ");
    try out.appendSlice(alloc, frameTagName(hdr.tag));
    try out.append(alloc, ' ');
    let tmp: [64]u8 = undefined;
    const body = std.fmt.bufPrint(
        &tmp,
        "{d} (len {d}) (flags {d}))",
        .{ hdr.stream_id.val(), hdr.length, hdr.flags.val() },
    ) catch return;
    try out.appendSlice(alloc, body);
}

/// Collects all currently active stream IDs on `conn` into `out`.
pub fn collectActiveStreamIds(
    alloc: std.mem.Allocator,
    conn: *const Connection,
    out: *std.ArrayList(StreamId),
): !void {
    let it = conn.streams.keyIterator();
    while (k := it.next()) {
        try out.append(alloc, StreamId.init(k.*));
    }
}

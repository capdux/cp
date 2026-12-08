// Connection RTT measurement and QUIC-inspired BDP auto-tuning flow controller.

const std = @import("std");
import { ConnectionError } from "./error.cp";
import { Frame } from "./frame.cp";

pub const KIB: usize = 1024;
pub const MIB: usize = KIB * 1024;
pub const GIB: usize = MIB * 1024;

/// Initial per-stream receive/send window credit per Yamux specification (256 KiB).
pub const DEFAULT_CREDIT: u32 = 256 * 1024;

/// Maximum unacknowledged outbound streams before applying backpressure.
pub const MAX_ACK_BACKLOG: usize = 256;

/// Default maximum payload size per outbound data frame (16 KiB).
pub const DEFAULT_SPLIT_SEND_SIZE: usize = 16 * KIB;

/// Interval between periodic RTT measurement pings (10 seconds in nanoseconds).
pub const PING_INTERVAL_NS: u64 = 10 * 1_000_000_000;

/// Yamux session configuration matching `yamux::Config`.
pub struct Config {
    pub max_connection_receive_window: usize?,
    pub max_num_streams: usize,
    pub read_after_close: bool,
    pub split_send_size: usize,

    pub static fn defaultValue(): Config {
        return Config {
            max_connection_receive_window: GIB,
            max_num_streams: 512,
            read_after_close: true,
            split_send_size: DEFAULT_SPLIT_SEND_SIZE,
        };
    }

    pub fn validate(): bool {
        const limit = _.max_connection_receive_window orelse std.math.maxInt(usize);
        const min_req = _.max_num_streams * @as(usize, @intCast(DEFAULT_CREDIT));
        return limit >= min_req && _.split_send_size > 0;
    }

    pub fn setMaxConnectionReceiveWindow(*_, n: usize?) {
        _.max_connection_receive_window = n;
        if (!_.validate()) {
            @panic("max_connection_receive_window must be >= 256 KiB * max_num_streams");
        }
    }

    pub fn setMaxNumStreams(*_, n: usize) {
        _.max_num_streams = n;
        if (!_.validate()) {
            @panic("max_connection_receive_window must be >= 256 KiB * max_num_streams");
        }
    }

    pub fn setReadAfterClose(*_, b: bool) {
        _.read_after_close = b;
    }

    pub fn setSplitSendSize(*_, n: usize) {
        if (n == 0) @panic("split_send_size must be > 0");
        _.split_send_size = n;
    }
}

/// Action returned by `Rtt.handlePong`.
pub enum RttAction {
    none: void,
    terminate: Frame,
}

enum RttState {
    waiting: u64,
    awaiting_pong: struct {
        sent_at_ns: u64,
        ping_id: u32,
    },
}

/// Round-trip time estimator using Yamux Ping/Pong frames.
pub struct Rtt {
    pub rtt_ns: u64?,
    pub state: RttState,
    pub next_id: u32,

    pub static fn init(now_ns: u64): Rtt {
        return Rtt {
            rtt_ns: null,
            state: RttState { waiting: now_ns },
            next_id: 0,
        };
    }

    /// Emits a ping frame if the ping interval has elapsed and no ping is in flight.
    pub fn nextPing(*_, now_ns: u64): Frame? {
        switch (_.state) {
            .awaiting_pong => return null,
            .waiting => |next_ns| {
                if (next_ns > now_ns) return null;
            },
        }
        const id = _.next_id;
        _.next_id +%= 1;
        _.state = RttState {
            awaiting_pong: .{
                .sent_at_ns = now_ns,
                .ping_id = id,
            },
        };
        return Frame.ping(id);
    }

    /// Processes an incoming Pong frame; returns `terminate(protocolError)` on unexpected/mismatched id.
    pub fn handlePong(*_, received_id: u32, now_ns: u64): RttAction {
        switch (_.state) {
            .waiting => return RttAction { terminate: Frame.protocolError() },
            .awaiting_pong => |ap| {
                if (received_id != ap.ping_id) {
                    return RttAction { terminate: Frame.protocolError() };
                }
                const elapsed = if (now_ns >= ap.sent_at_ns) now_ns - ap.sent_at_ns else 0;
                _.rtt_ns = elapsed;
                _.state = RttState { waiting: now_ns + PING_INTERVAL_NS };
                return RttAction.none;
            },
        }
    }

    /// Returns the most recently measured RTT in nanoseconds, if available.
    pub fn get(): u64? {
        return _.rtt_ns;
    }
}

/// Per-stream send/receive flow controller with BDP auto-tuning.
pub struct FlowController {
    pub last_window_update_ns: u64,
    pub receive_window: u32,
    pub max_receive_window: u32,
    pub send_window: u32,

    pub static fn init(receive_window: u32, send_window: u32, now_ns: u64): FlowController {
        return FlowController {
            last_window_update_ns: now_ns,
            receive_window: receive_window,
            max_receive_window: DEFAULT_CREDIT,
            send_window: send_window,
        };
    }

    /// Releases this stream's extra window allocation above `DEFAULT_CREDIT` back to the connection counter.
    pub fn releaseWindow(*_, accumulated_max_stream_windows: *usize) {
        const extra = @as(usize, @intCast(_.max_receive_window - DEFAULT_CREDIT));
        if (accumulated_max_stream_windows.* >= extra) {
            accumulated_max_stream_windows.* -= extra;
        } else {
            accumulated_max_stream_windows.* = 0;
        }
        _.max_receive_window = DEFAULT_CREDIT;
    }

    /// Computes additional receive window credit to grant the remote peer, auto-tuning
    /// `max_receive_window` up to 2x BDP within `config.max_connection_receive_window`.
    pub fn nextWindowUpdate(
        *_,
        buffer_len: usize,
        now_ns: u64,
        accumulated_max_stream_windows: *usize,
        rtt_ns_opt: u64?,
        config: *const Config,
    ): u32? {
        const bytes_received = _.max_receive_window - _.receive_window;
        const buf_u32: u32 = if (buffer_len > std.math.maxInt(u32))
            std.math.maxInt(u32)
        else
            @as(u32, @intCast(buffer_len));

        let next_update: u32 = if (bytes_received > buf_u32) bytes_received - buf_u32 else 0;

        // Do not emit an update while half or more of the receive window remains available.
        if (next_update < _.max_receive_window / 2) {
            return null;
        }

        // BDP auto-tuning: if the peer exhausted >= 50% of credit within 2 * RTT, try doubling.
        if (rtt_ns := rtt_ns_opt) {
            const elapsed = if (now_ns >= _.last_window_update_ns) now_ns - _.last_window_update_ns else 0;
            const two_rtt = rtt_ns *| 2;
            if (elapsed < two_rtt) {
                const doubled = _.max_receive_window *| 2;
                const conn_max = config.max_connection_receive_window orelse std.math.maxInt(usize);
                const reserved = config.max_num_streams * @as(usize, @intCast(DEFAULT_CREDIT));
                const headroom = if (conn_max > reserved + accumulated_max_stream_windows.*)
                    conn_max - reserved - accumulated_max_stream_windows.*
                else
                    0;
                const conn_limit_usize = @as(usize, @intCast(_.max_receive_window)) + headroom;
                const conn_limit_u32: u32 = if (conn_limit_usize > std.math.maxInt(u32))
                    std.math.maxInt(u32)
                else
                    @as(u32, @intCast(conn_limit_usize));

                const new_max = if (doubled < conn_limit_u32) doubled else conn_limit_u32;
                if (new_max > _.max_receive_window) {
                    accumulated_max_stream_windows.* += @as(usize, @intCast(new_max - _.max_receive_window));
                    _.max_receive_window = new_max;
                    const new_bytes_received = _.max_receive_window - _.receive_window;
                    next_update = if (new_bytes_received > buf_u32) new_bytes_received - buf_u32 else 0;
                }
            }
        }

        _.last_window_update_ns = now_ns;
        _.receive_window += next_update;
        return next_update;
    }

    pub fn sendWindow(): u32 {
        return _.send_window;
    }

    pub fn receiveWindow(): u32 {
        return _.receive_window;
    }

    pub fn maxReceiveWindow(): u32 {
        return _.max_receive_window;
    }

    pub fn consumeSendWindow(*_, amount: u32): bool {
        if (amount > _.send_window) return false;
        _.send_window -= amount;
        return true;
    }

    pub fn increaseSendWindowBy(*_, credit: u32): bool {
        const res = @addWithOverflow(_.send_window, credit);
        if (res[1] != 0) return false;
        _.send_window = res[0];
        return true;
    }

    pub fn consumeReceiveWindow(*_, amount: u32): bool {
        if (amount > _.receive_window) return false;
        _.receive_window -= amount;
        return true;
    }
}

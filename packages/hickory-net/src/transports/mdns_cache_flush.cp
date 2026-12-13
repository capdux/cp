// Hickory-Net Transport Module: MdnsCacheFlushTracker (mDNS, RFC 6762 Section 10.2)
// mDNS unique-record cache-flush bit and goodbye TTL=0 tracker

const std = @import("std");

pub enum MdnsCacheFlushTrackerState {
    Idle,
    Connecting,
    Handshaking,
    Ready,
    Draining,
    Closed,
    Faulted,
}

pub struct MdnsCacheFlushTrackerConfig {
    pub protocol: string,
    pub default_port: u16,
    pub min_mtu: u16,
    pub max_payload: u32,
    pub connect_timeout_ms: u64,
    pub idle_timeout_ms: u64,
    pub max_inflight: u32,
    pub enable_zero_rtt: bool,
}

pub struct MdnsCacheFlushTrackerStats {
    pub packets_sent: u64,
    pub packets_recv: u64,
    pub bytes_sent: u64,
    pub bytes_recv: u64,
    pub retries: u64,
    pub timeouts: u64,
    pub srtt_us: u64,
    pub rttvar_us: u64,
}

pub struct MdnsCacheFlushTracker {
    pub config: MdnsCacheFlushTrackerConfig,
    pub state: MdnsCacheFlushTrackerState,
    pub stats: MdnsCacheFlushTrackerStats,
    pub active_inflight: u32,
    pub next_seq: u32,
    pub last_activity_ms: u64,
    pub cwnd_bytes: u32,
    pub ssthresh_bytes: u32,
    pub peer_host_buf: [128]u8,
    pub peer_host_len: usize,

    pub static fn defaultConfig(): MdnsCacheFlushTrackerConfig {
        return MdnsCacheFlushTrackerConfig {
            protocol: "mDNS",
            default_port: 5353,
            min_mtu: 1460,
            max_payload: 9000,
            connect_timeout_ms: 5000,
            idle_timeout_ms: 30000,
            max_inflight: 64,
            enable_zero_rtt: false,
        };
    }

    pub static fn init(cfg: MdnsCacheFlushTrackerConfig): MdnsCacheFlushTracker {
        return MdnsCacheFlushTracker {
            config: cfg,
            state: MdnsCacheFlushTrackerState.Idle,
            stats: MdnsCacheFlushTrackerStats {
                packets_sent: 0,
                packets_recv: 0,
                bytes_sent: 0,
                bytes_recv: 0,
                retries: 0,
                timeouts: 0,
                srtt_us: 25000,
                rttvar_us: 12500,
            },
            active_inflight: 0,
            next_seq: 1,
            last_activity_ms: 0,
            cwnd_bytes: @as(u32, cfg.min_mtu) * 10,
            ssthresh_bytes: 65535,
            peer_host_buf: std.mem.zeroes([128]u8),
            peer_host_len: 0,
        };
    }

    pub fn setPeerHost(*_, host: string) {
        const n: usize = if (host.len > 128) 128 else host.len;
        for (i of 0..n) {
            const idx: usize = @intCast(i);
            _.peer_host_buf[idx] = host[idx];
        }
        _.peer_host_len = n;
    }

    pub fn peerHost(*_): []const u8 {
        return _.peer_host_buf[0.._.peer_host_len];
    }

    pub fn transition(*_, next: MdnsCacheFlushTrackerState, now_ms: u64): bool {
        let allowed = false;
        switch (_.state) {
            .Idle => {
                allowed = (next == .Connecting or next == .Ready or next == .Closed);
            },
            .Connecting => {
                allowed = (next == .Handshaking or next == .Ready or next == .Faulted or next == .Closed);
            },
            .Handshaking => {
                allowed = (next == .Ready or next == .Faulted or next == .Closed);
            },
            .Ready => {
                allowed = (next == .Draining or next == .Faulted or next == .Closed);
            },
            .Draining => {
                allowed = (next == .Closed or next == .Faulted);
            },
            .Closed => {
                allowed = (next == .Idle);
            },
            .Faulted => {
                allowed = (next == .Closed or next == .Idle);
            },
        }
        if (allowed) {
            _.state = next;
            _.last_activity_ms = now_ms;
        }
        return allowed;
    }

    pub fn canSend(): bool {
        return _.state == .Ready and _.active_inflight < _.config.max_inflight;
    }

    pub fn recordSend(*_, payload_len: usize, now_ms: u64): u32? {
        if (!_.canSend()) return null;
        if (payload_len > _.config.max_payload) return null;
        const seq = _.next_seq;
        _.next_seq +%= 1;
        _.active_inflight += 1;
        _.stats.packets_sent += 1;
        _.stats.bytes_sent += @as(u64, @intCast(payload_len));
        _.last_activity_ms = now_ms;
        return seq;
    }

    pub fn recordRecv(*_, payload_len: usize, rtt_us: u64, now_ms: u64) {
        if (_.active_inflight > 0) _.active_inflight -= 1;
        _.stats.packets_recv += 1;
        _.stats.bytes_recv += @as(u64, @intCast(payload_len));
        _.last_activity_ms = now_ms;
        // RFC 6298 / RFC 9002 smoothed RTT update
        const diff: u64 = if (rtt_us > _.stats.srtt_us) rtt_us - _.stats.srtt_us else _.stats.srtt_us - rtt_us;
        _.stats.rttvar_us = (_.stats.rttvar_us * 3 + diff) / 4;
        _.stats.srtt_us = (_.stats.srtt_us * 7 + rtt_us) / 8;
        if (_.cwnd_bytes < _.ssthresh_bytes) {
            _.cwnd_bytes += @as(u32, _.config.min_mtu);
        } else {
            _.cwnd_bytes += (@as(u32, _.config.min_mtu) * @as(u32, _.config.min_mtu)) / (if (_.cwnd_bytes > 0) _.cwnd_bytes else 1);
        }
    }

    pub fn recordTimeout(*_, now_ms: u64) {
        if (_.active_inflight > 0) _.active_inflight -= 1;
        _.stats.timeouts += 1;
        _.stats.retries += 1;
        _.last_activity_ms = now_ms;
        _.ssthresh_bytes = if (_.cwnd_bytes / 2 > @as(u32, _.config.min_mtu) * 2) _.cwnd_bytes / 2 else @as(u32, _.config.min_mtu) * 2;
        _.cwnd_bytes = _.ssthresh_bytes;
    }

    pub fn rtoMs(): u64 {
        const rto_us = _.stats.srtt_us + _.stats.rttvar_us * 4;
        const ms = rto_us / 1000;
        if (ms < 50) return 50;
        if (ms > _.config.connect_timeout_ms) return _.config.connect_timeout_ms;
        return ms;
    }

    pub fn isIdleExpired(now_ms: u64): bool {
        if (now_ms <= _.last_activity_ms) return false;
        return (now_ms - _.last_activity_ms) >= _.config.idle_timeout_ms;
    }

    pub fn summary(alloc: std.mem.Allocator): string! {
        return std.fmt.allocPrint(
            alloc,
            "MdnsCacheFlushTracker(mDNS:5353 RFC 6762 Section 10.2) sent={d} recv={d} srtt={d}us cwnd={d}",
            .{ _.stats.packets_sent, _.stats.packets_recv, _.stats.srtt_us, _.cwnd_bytes }
        );
    }
}

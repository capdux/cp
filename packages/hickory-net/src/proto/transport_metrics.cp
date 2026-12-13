// Per-protocol DNS transport telemetry (UDP, TCP, DoT, DoH2, DoH3, DoQ, mDNS).

const std = @import("std");
import { DnsProtocol } from "../runtime.cp";

pub struct ProtocolCounters {
    queries_sent: u64 = 0,
    responses_ok: u64 = 0,
    timeouts: u64 = 0,
    errors: u64 = 0,
    truncations: u64 = 0,
    bytes_sent: u64 = 0,
    bytes_received: u64 = 0,
    total_rtt_us: u64 = 0,

    pub fn avgRttUs(): u64 {
        if (_.responses_ok == 0) return 0;
        return _.total_rtt_us / _.responses_ok;
    }
}

pub struct TransportMetricsRegistry {
    counters: [7]ProtocolCounters = std.mem.zeroes([7]ProtocolCounters),

    pub static fn init(): TransportMetricsRegistry { return TransportMetricsRegistry{}; }

    pub fn recordSuccess(*_, proto: DnsProtocol, rtt_us: u64, tx_bytes: usize, rx_bytes: usize) {
        const idx: usize = @intFromEnum(proto);
        _.counters[idx].queries_sent += 1;
        _.counters[idx].responses_ok += 1;
        _.counters[idx].bytes_sent += tx_bytes;
        _.counters[idx].bytes_received += rx_bytes;
        _.counters[idx].total_rtt_us += rtt_us;
    }

    pub fn recordTimeout(*_, proto: DnsProtocol) {
        const idx: usize = @intFromEnum(proto);
        _.counters[idx].queries_sent += 1;
        _.counters[idx].timeouts += 1;
    }

    pub fn recordTruncation(*_, proto: DnsProtocol) {
        const idx: usize = @intFromEnum(proto);
        _.counters[idx].truncations += 1;
    }

    pub fn getCounters(proto: DnsProtocol): ProtocolCounters {
        return _.counters[@intFromEnum(proto)];
    }

    pub fn totalQueries(): u64 {
        let sum: u64 = 0;
        for (c of _.counters) sum += c.queries_sent;
        return sum;
    }
}

// RFC 9250 Section 4.5 DoQ 0-RTT early-data replay protection policy.

const std = @import("std");
import { DnsMessage, OpCode, RecordType } from "../wire_dns.cp";

/// Determine whether a DNS message is safe to send in QUIC 0-RTT early data
/// per RFC 9250 Section 4.5 (only idempotent read-only QUERY messages; never UPDATE/NOTIFY).
pub fn isSafeForDoq0Rtt(msg: *const DnsMessage): bool {
    if (msg.header.op_code != .Query) return false;
    if (msg.queries.items.len != 1) return false;
    const qt = msg.queries.items[0].query_type;
    if (qt == .ANY) return false;
    return true;
}

pub struct DoqConnectionStats {
    streams_opened: u64 = 0,
    streams_reset: u64 = 0,
    zero_rtt_queries: u64 = 0,
    one_rtt_queries: u64 = 0,
    bytes_sent: u64 = 0,
    bytes_received: u64 = 0,

    pub static fn init(): DoqConnectionStats { return DoqConnectionStats{}; }

    pub fn recordQuery(*_, used_0rtt: bool, wire_len: usize) {
        _.streams_opened += 1;
        _.bytes_sent += wire_len;
        if (used_0rtt) { _.zero_rtt_queries += 1; } else { _.one_rtt_queries += 1; }
    }
}

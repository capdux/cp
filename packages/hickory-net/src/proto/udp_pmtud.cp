// EDNS0 UDP Path MTU Discovery and payload fallback state machine (1400 -> 1232 -> 512).

const std = @import("std");
import { SocketAddr } from "../runtime.cp";

pub const EDNS_PAYLOAD_FLAG_DAY: u16 = 1232;
pub const EDNS_PAYLOAD_IPV4_SAFE: u16 = 1400;
pub const EDNS_PAYLOAD_LEGACY_MIN: u16 = 512;

pub enum PmtudState: u8 {
    Optimal,
    FlagDay1232,
    Conservative512,
    TcpOnly,
}

pub struct UdpPmtudTracker {
    peer: SocketAddr,
    state: PmtudState = .FlagDay1232,
    current_payload: u16 = EDNS_PAYLOAD_FLAG_DAY,
    consecutive_timeouts: u32 = 0,
    truncations: u64 = 0,
    successes: u64 = 0,

    pub static fn init(peer: SocketAddr): UdpPmtudTracker {
        return UdpPmtudTracker{ peer: peer };
    }

    pub fn currentPayload(): u16 { return _.current_payload; }

    pub fn recordSuccess(*_, response_len: usize) {
        _.successes += 1;
        _.consecutive_timeouts = 0;
        if (response_len > @as(usize, _.current_payload) && response_len <= 4096) {
            _.current_payload = @intCast(response_len);
        }
    }

    pub fn recordTimeout(*_) {
        _.consecutive_timeouts += 1;
        if (_.consecutive_timeouts >= 2) {
            switch (_.state) {
                .Optimal => {
                    _.state = .FlagDay1232;
                    _.current_payload = EDNS_PAYLOAD_FLAG_DAY;
                },
                .FlagDay1232 => {
                    _.state = .Conservative512;
                    _.current_payload = EDNS_PAYLOAD_LEGACY_MIN;
                },
                .Conservative512 => {
                    _.state = .TcpOnly;
                },
                .TcpOnly => {},
            }
            _.consecutive_timeouts = 0;
        }
    }

    pub fn recordTruncation(*_) {
        _.truncations += 1;
    }

    pub fn shouldPreferTcp(): bool {
        return _.state == .TcpOnly;
    }

    pub fn reset(*_) {
        _.state = .FlagDay1232;
        _.current_payload = EDNS_PAYLOAD_FLAG_DAY;
        _.consecutive_timeouts = 0;
    }
}

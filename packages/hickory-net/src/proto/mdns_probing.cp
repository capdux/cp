// RFC 6762 Section 8 mDNS Probing, Announcing, Tie-Breaking, and Goodbye (TTL=0) state machine.

const std = @import("std");
import { DnsRecord } from "../wire_dns.cp";

pub const MDNS_PROBE_COUNT: u8 = 3;
pub const MDNS_PROBE_INTERVAL_MS: u64 = 250;
pub const MDNS_ANNOUNCE_COUNT: u8 = 2;
pub const MDNS_ANNOUNCE_INTERVAL_MS: u64 = 1000;

pub enum MdnsResponderState: u8 {
    Initial,
    Probing,
    Announcing,
    Established,
    Conflict,
    Goodbye,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Initial => "initial",
            .Probing => "probing",
            .Announcing => "announcing",
            .Established => "established",
            .Conflict => "conflict",
            .Goodbye => "goodbye",
        };
    }
}

pub struct MdnsServiceRegistration {
    service_name: []u8 = [],
    state: MdnsResponderState = .Initial,
    probes_sent: u8 = 0,
    announces_sent: u8 = 0,
    conflict_suffix: u32 = 1,
    next_action_at_ms: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, now_ms: u64): MdnsServiceRegistration! {
        return MdnsServiceRegistration{
            service_name: unsafe { alloc.dupe(u8, name) }?,
            state: .Probing,
            next_action_at_ms: now_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.service_name.len > 0) unsafe { alloc.free(_.service_name); }
    }

    pub fn tick(*_, now_ms: u64): MdnsResponderState {
        if (now_ms < _.next_action_at_ms) return _.state;
        switch (_.state) {
            .Probing => {
                _.probes_sent += 1;
                if (_.probes_sent >= MDNS_PROBE_COUNT) {
                    _.state = .Announcing;
                    _.next_action_at_ms = now_ms;
                } else {
                    _.next_action_at_ms = now_ms + MDNS_PROBE_INTERVAL_MS;
                }
            },
            .Announcing => {
                _.announces_sent += 1;
                if (_.announces_sent >= MDNS_ANNOUNCE_COUNT) {
                    _.state = .Established;
                } else {
                    _.next_action_at_ms = now_ms + MDNS_ANNOUNCE_INTERVAL_MS;
                }
            },
            else => {},
        }
        return _.state;
    }

    /// Handle an RFC 6762 Section 8.2 conflict by incrementing suffix and restarting probing.
    pub fn onConflict(*_, alloc: std.mem.Allocator, now_ms: u64): !void {
        _.conflict_suffix += 1;
        const renamed = std.fmt.allocPrint(alloc, "{s}-{d}", .{ _.service_name, _.conflict_suffix })?;
        unsafe { alloc.free(_.service_name); }
        _.service_name = renamed;
        _.state = .Probing;
        _.probes_sent = 0;
        _.announces_sent = 0;
        _.next_action_at_ms = now_ms + MDNS_PROBE_INTERVAL_MS;
    }

    /// Build an RFC 6762 Section 10.1 Goodbye record (TTL = 0).
    pub fn buildGoodbyeRecord(*_, alloc: std.mem.Allocator, original: *const DnsRecord): DnsRecord! {
        _.state = .Goodbye;
        let rec = original.clone(alloc)?;
        rec.ttl = 0;
        return rec;
    }
}

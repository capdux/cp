// Priority-ordered capability network policy router complementing `cap_std::net::CapPool`.
const std = @import("std");
import {
    AmbientAuthority,
    CapIoError,
    IpNet,
    Ipv4Net,
    NetProtocol,
    SocketAddr,
} from "cap-primitives";
import { CapPool } from "./net_pool.cp";

/// Policy verdict for a network capability check.
pub const PolicyAction = enum(u8) {
    allow,
    deny,
};

/// Single rule matching a CIDR range, port range, and transport protocol.
pub struct NetPolicyRule {
    priority: u16;
    action: PolicyAction;
    net: IpNet;
    port_start: u16;
    port_end: u16; // inclusive
    protocol: NetProtocol;

    pub fn matches(addr: SocketAddr, proto: NetProtocol): bool {
        if (_.protocol != .any && _.protocol != proto) {
            return false;
        }
        if (!_.net.contains(addr.ip)) {
            return false;
        }
        return addr.port >= _.port_start && addr.port <= _.port_end;
    }
}

/// Evaluation trace returned by `NetPolicyRouter.evaluate`.
pub struct PolicyDecision {
    allowed: bool;
    matched_rule_index: usize?;
    matched_priority: u16;
}

/// Default-deny capability network policy router supporting allow/deny overrides by priority.
pub struct NetPolicyRouter {
    allocator: std.mem.Allocator;
    rules: std.ArrayListUnmanaged(NetPolicyRule);
    default_action: PolicyAction;

    pub static fn init(allocator: std.mem.Allocator): NetPolicyRouter {
        return .{
            .allocator = allocator,
            .rules = .empty,
            .default_action = .deny,
        };
    }

    pub fn deinit(*_) {
        _.rules.deinit(_.allocator);
    }

    pub fn ruleCount(): usize {
        return _.rules.items.len;
    }

    pub fn addRule(*_, rule: NetPolicyRule): void! {
        try _.rules.append(_.allocator, rule);
    }

    pub fn allowCidrV4(*_, priority: u16, cidr: []const u8, port_start: u16, port_end: u16, proto: NetProtocol): void! {
        const net = try Ipv4Net.parse(cidr);
        try _.addRule(.{
            .priority = priority,
            .action = .allow,
            .net = .{ .v4 = net },
            .port_start = port_start,
            .port_end = port_end,
            .protocol = proto,
        });
    }

    pub fn denyCidrV4(*_, priority: u16, cidr: []const u8, port_start: u16, port_end: u16, proto: NetProtocol): void! {
        const net = try Ipv4Net.parse(cidr);
        try _.addRule(.{
            .priority = priority,
            .action = .deny,
            .net = .{ .v4 = net },
            .port_start = port_start,
            .port_end = port_end,
            .protocol = proto,
        });
    }

    /// Evaluate `addr` + `proto` against all rules; lowest priority number wins (deny breaks ties).
    pub fn evaluate(addr: SocketAddr, proto: NetProtocol): PolicyDecision {
        let best_idx: usize? = null;
        let best_prio: u16 = 65535;
        let best_action: PolicyAction = _.default_action;

        let i: usize = 0;
        while (i < _.rules.items.len) {
            const r = _.rules.items[i];
            if (r.matches(addr, proto)) {
                const better = (best_idx == null) ||
                    (r.priority < best_prio) ||
                    (r.priority == best_prio && r.action == .deny);
                if (better) {
                    best_idx = i;
                    best_prio = r.priority;
                    best_action = r.action;
                }
            }
            i += 1;
        }

        return .{
            .allowed = best_action == .allow,
            .matched_rule_index = best_idx,
            .matched_priority = best_prio,
        };
    }

    pub fn check(addr: SocketAddr, proto: NetProtocol): void! {
        const decision = _.evaluate(addr, proto);
        if (!decision.allowed) {
            return CapIoError.AddrDenied;
        }
    }

    /// Materialize all `allow` rules into a `CapPool` using explicit `AmbientAuthority`.
    pub fn toCapPool(allocator: std.mem.Allocator, auth: AmbientAuthority): CapPool! {
        let pool = CapPool.init(allocator);
        errdefer pool.deinit();

        let i: usize = 0;
        while (i < _.rules.items.len) {
            const r = _.rules.items[i];
            if (r.action == .allow) {
                const end_opt: u16? = if (r.port_end == 65535) null else r.port_end + 1;
                try pool.insertIpNetPortRange(r.net, r.port_start, end_opt, auth);
            }
            i += 1;
        }
        return pool;
    }
}

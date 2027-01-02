// RFC 5011 Automated Updates of DNSSEC Trust Anchors (30-day Add Hold-Down & Revocation state machine).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { DnssecAlgorithm } from "../dnssec_types.cp";

pub const RFC5011_ADD_HOLD_DOWN_SECS: u64 = 30 * 24 * 3600;
pub const RFC5011_REMOVE_HOLD_DOWN_SECS: u64 = 30 * 24 * 3600;

pub enum TrustAnchorState: u8 {
    Start,
    AddPend,
    Valid,
    Missing,
    Revoked,
    Removed,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Start => "START",
            .AddPend => "ADDPEND",
            .Valid => "VALID",
            .Missing => "MISSING",
            .Revoked => "REVOKED",
            .Removed => "REMOVED",
        };
    }

    pub fn isTrusted(): bool {
        return _ == .Valid || _ == .Missing;
    }
}

pub struct ManagedTrustAnchor {
    key_tag: u16 = 0,
    algorithm: DnssecAlgorithm = .RsaSha256,
    state: TrustAnchorState = .Start,
    first_seen_secs: u64 = 0,
    last_seen_secs: u64 = 0,
    hold_down_until_secs: u64 = 0,
    seen_count: u32 = 0,

    pub static fn init(key_tag: u16, alg: DnssecAlgorithm, now_secs: u64): ManagedTrustAnchor {
        return ManagedTrustAnchor{
            key_tag: key_tag,
            algorithm: alg,
            state: .AddPend,
            first_seen_secs: now_secs,
            last_seen_secs: now_secs,
            hold_down_until_secs: now_secs + RFC5011_ADD_HOLD_DOWN_SECS,
            seen_count: 1,
        };
    }

    pub static fn initTrusted(key_tag: u16, alg: DnssecAlgorithm, now_secs: u64): ManagedTrustAnchor {
        return ManagedTrustAnchor{
            key_tag: key_tag,
            algorithm: alg,
            state: .Valid,
            first_seen_secs: now_secs,
            last_seen_secs: now_secs,
            hold_down_until_secs: now_secs,
            seen_count: 1,
        };
    }

    pub fn observePresent(*_, now_secs: u64, is_revoked: bool) {
        _.last_seen_secs = now_secs;
        _.seen_count += 1;
        if (is_revoked) {
            if (_.state == .Valid || _.state == .Missing) {
                _.state = .Revoked;
                _.hold_down_until_secs = now_secs + RFC5011_REMOVE_HOLD_DOWN_SECS;
            } else if (_.state == .AddPend) {
                _.state = .Removed;
            }
            return;
        }
        switch (_.state) {
            .AddPend => {
                if (now_secs >= _.hold_down_until_secs) {
                    _.state = .Valid;
                }
            },
            .Missing => { _.state = .Valid; },
            else => {},
        }
    }

    pub fn observeAbsent(*_, now_secs: u64) {
        switch (_.state) {
            .AddPend => { _.state = .Start; },
            .Valid => { _.state = .Missing; },
            .Revoked => {
                if (now_secs >= _.hold_down_until_secs) {
                    _.state = .Removed;
                }
            },
            else => {},
        }
    }

    pub fn isTrusted(): bool { return _.state.isTrusted(); }
}

pub struct Rfc5011KeyManager {
    anchors: ManagedVec<ManagedTrustAnchor> = ManagedVec<ManagedTrustAnchor>.init(std.heap.page_allocator),

    pub static fn init(): Rfc5011KeyManager { return Rfc5011KeyManager{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.anchors.deinit();
    }

    pub fn addTrusted(*_, alloc: std.mem.Allocator, key_tag: u16, alg: DnssecAlgorithm, now_secs: u64): !void {
        if (_.anchors.capacity() == 0) {
            _.anchors.alloc = alloc;
        }
        _.anchors.push(ManagedTrustAnchor.initTrusted(key_tag, alg, now_secs))?;
    }

    pub fn observeKey(*_, alloc: std.mem.Allocator, key_tag: u16, alg: DnssecAlgorithm, now_secs: u64, revoked: bool): !void {
        for (*a of _.anchors.items) {
            if (a.key_tag == key_tag && a.algorithm == alg) {
                a.observePresent(now_secs, revoked);
                return;
            }
        }
        if (!revoked) {
            if (_.anchors.capacity() == 0) {
                _.anchors.alloc = alloc;
            }
            _.anchors.push(ManagedTrustAnchor.init(key_tag, alg, now_secs))?;
        }
    }

    pub fn trustedCount(): usize {
        let n: usize = 0;
        for (a of _.anchors.items) if (a.isTrusted()) n += 1;
        return n;
    }

    pub fn pruneRemoved(*_): usize {
        let w: usize = 0;
        let pruned: usize = 0;
        for (i of 0.._.anchors.items.len) {
            if (_.anchors.items[i].state == .Removed) {
                pruned += 1;
            } else {
                _.anchors.items[w] = _.anchors.items[i];
                w += 1;
            }
        }
        _.anchors.truncate(w);
        return pruned;
    }
}

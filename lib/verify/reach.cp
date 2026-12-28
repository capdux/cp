// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// lib/verify/reach.cp — Antithesis-Style ReachTracker & Groce SwarmMask
// (Pure Safe CP Strict-RAII, zero ambient state)
// ============================================================================

const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";
import { ChoiceTape, splitMix64Next } from "../test_runner/property";

/// Antithesis reachability contract kind across a test campaign.
pub enum ReachKind: u8 {
    Always = 0,
    Sometimes = 1,
    Reachable = 2,
    Unreachable = 3,
}

/// Accumulated observations for one named reachability assertion site.
pub struct ReachSite {
    pub name: []const u8 = "",
    pub kind: ReachKind = ReachKind.Always,
    pub hits: u64 = 0,
    pub true_hits: u64 = 0,

    pub fn falseHits(): u64 {
        return if (_.hits >= _.true_hits) _.hits - _.true_hits else 0;
    }

    pub fn passed(): bool {
        return switch (_.kind) {
            .Always => _.hits > 0 && _.true_hits == _.hits,
            .Sometimes => _.hits > 0 && _.true_hits > 0,
            .Reachable => _.hits > 0,
            .Unreachable => _.hits == 0,
        };
    }
}

/// Direction of a guidance watermark.
pub enum WatermarkDir: u8 {
    Maximize = 0,
    Minimize = 1,
}

/// Accumulated extreme value for a named guidance metric (`maximize` or `minimize`).
pub struct Watermark {
    pub name: []const u8 = "",
    pub dir: WatermarkDir = WatermarkDir.Maximize,
    pub hits: u64 = 0,
    pub best: i64 = 0,
    pub last: i64 = 0,
}

/// Zero-ambient-state tracker of Antithesis-style reachability sites and guidance watermarks.
pub struct ReachTracker {
    alloc: std.mem.Allocator,
    sites: ManagedVec<ReachSite>,
    site_ix: ManagedStringMap<usize>,
    marks: ManagedVec<Watermark>,
    mark_ix: ManagedStringMap<usize>,
    kind_mismatch_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): ReachTracker {
        return ReachTracker{
            alloc: alloc,
            sites: ManagedVec<ReachSite>.init(alloc),
            site_ix: ManagedStringMap<usize>.init(alloc),
            marks: ManagedVec<Watermark>.init(alloc),
            mark_ix: ManagedStringMap<usize>.init(alloc),
            kind_mismatch_count: 0,
        };
    }

    fn findOwnedSiteKey(target_idx: usize): []const u8 {
        const slots = _.site_ix.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.site_ix.isOccupied(s) && _.site_ix.valueAt(s) == target_idx) {
                return _.site_ix.keyAt(s);
            }
        }
        return "";
    }

    fn findOwnedMarkKey(target_idx: usize): []const u8 {
        const slots = _.mark_ix.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.mark_ix.isOccupied(s) && _.mark_ix.valueAt(s) == target_idx) {
                return _.mark_ix.keyAt(s);
            }
        }
        return "";
    }

    fn ensureSite(*_, name: []const u8, kind: ReachKind): usize? {
        if (existing := _.site_ix.get(name)) {
            if (_.sites.asSlice()[existing].kind != kind) {
                _.kind_mismatch_count += 1;
                return null;
            }
            return existing;
        }
        const idx = _.sites.length();
        _.site_ix.put(name, idx) catch return null;
        const owned_name = _.findOwnedSiteKey(idx);
        _.sites.push(ReachSite{
            name: owned_name,
            kind: kind,
            hits: 0,
            true_hits: 0,
        }) catch return null;
        return idx;
    }

    fn ensureMark(*_, name: []const u8, dir: WatermarkDir): usize? {
        if (existing := _.mark_ix.get(name)) {
            if (_.marks.asSlice()[existing].dir != dir) {
                _.kind_mismatch_count += 1;
                return null;
            }
            return existing;
        }
        const idx = _.marks.length();
        _.mark_ix.put(name, idx) catch return null;
        const owned_name = _.findOwnedMarkKey(idx);
        _.marks.push(Watermark{
            name: owned_name,
            dir: dir,
            hits: 0,
            best: 0,
            last: 0,
        }) catch return null;
        return idx;
    }

    /// Pre-declares a reachability site so `checkAll()` catches vacuous passes when never hit.
    pub fn expect(*_, kind: ReachKind, name: []const u8) {
        * = _.ensureSite(name, kind);
    }

    /// Records an `Always` assertion: must be evaluated at least once and true every time.
    pub fn always(*_, name: []const u8, cond: bool): bool {
        if (idx := _.ensureSite(name, ReachKind.Always)) {
            let site_mut = _.sites.asMutSlice();
            site_mut[idx].hits +|= 1;
            if (cond) {
                site_mut[idx].true_hits +|= 1;
            }
        }
        return cond;
    }

    /// Records a `Sometimes` assertion: must be true at least once across the campaign.
    pub fn sometimes(*_, name: []const u8, cond: bool): bool {
        if (idx := _.ensureSite(name, ReachKind.Sometimes)) {
            let site_mut = _.sites.asMutSlice();
            site_mut[idx].hits +|= 1;
            if (cond) {
                site_mut[idx].true_hits +|= 1;
            }
        }
        return cond;
    }

    /// Records that a `Reachable` site was reached at least once.
    pub fn reachable(*_, name: []const u8) {
        if (idx := _.ensureSite(name, ReachKind.Reachable)) {
            let site_mut = _.sites.asMutSlice();
            site_mut[idx].hits +|= 1;
            site_mut[idx].true_hits +|= 1;
        }
    }

    /// Records that an `Unreachable` site was hit (causes `checkAll()` to fail).
    pub fn @"unreachable"(*_, name: []const u8) {
        if (idx := _.ensureSite(name, ReachKind.Unreachable)) {
            let site_mut = _.sites.asMutSlice();
            site_mut[idx].hits +|= 1;
        }
    }

    /// Ergonomic non-keyword alias for `unreachable`.
    pub fn hitUnreachable(*_, name: []const u8) {
        _.@"unreachable"(name);
    }

    /// Updates a `Maximize` guidance watermark with `value`.
    pub fn maximize(*_, name: []const u8, value: i64) {
        if (idx := _.ensureMark(name, WatermarkDir.Maximize)) {
            let marks_mut = _.marks.asMutSlice();
            if (marks_mut[idx].hits == 0 || value > marks_mut[idx].best) {
                marks_mut[idx].best = value;
            }
            marks_mut[idx].last = value;
            marks_mut[idx].hits +|= 1;
        }
    }

    /// Updates a `Minimize` guidance watermark with `value`.
    pub fn minimize(*_, name: []const u8, value: i64) {
        if (idx := _.ensureMark(name, WatermarkDir.Minimize)) {
            let marks_mut = _.marks.asMutSlice();
            if (marks_mut[idx].hits == 0 || value < marks_mut[idx].best) {
                marks_mut[idx].best = value;
            }
            marks_mut[idx].last = value;
            marks_mut[idx].hits +|= 1;
        }
    }

    /// Number of failed reachability sites plus kind/direction mismatches.
    pub fn failedCount(): usize {
        let fails: usize = _.kind_mismatch_count;
        const all = _.sites.asSlice();
        let i: usize = 0;
        while (i < all.len) : (i += 1) {
            if (!all[i].passed()) {
                fails += 1;
            }
        }
        return fails;
    }

    /// Returns `true` iff every registered site satisfies its contract and no mismatches occurred.
    pub fn checkAll(): bool {
        return _.failedCount() == 0;
    }

    /// Looks up a registered reachability site by name.
    pub fn site(name: []const u8): ReachSite? {
        if (idx := _.site_ix.get(name)) {
            return _.sites.asSlice()[idx];
        }
        return null;
    }

    /// Looks up a guidance watermark by name.
    pub fn watermark(name: []const u8): Watermark? {
        if (idx := _.mark_ix.get(name)) {
            return _.marks.asSlice()[idx];
        }
        return null;
    }

    pub fn sitesLen(): usize {
        return _.sites.length();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.sites.deinit();
        _.site_ix.deinit();
        _.marks.deinit();
        _.mark_ix.deinit();
    }
}

fn maskOfWidth(n: usize): u64 {
    if (n == 0) return 0;
    if (n >= 64) return std.math.maxInt(u64);
    return ((1 as u64) << (n as u6)) - 1;
}

/// Groce swarm testing bitmask over up to 64 actions, features, or fault classes.
pub struct SwarmMask {
    pub bits: u64 = 0,
    pub count: u8 = 0,

    /// Enables all `count` features (clamped to `0..=64`).
    pub static fn all(count: usize): SwarmMask {
        const n: usize = if (count > 64) 64 else count;
        return SwarmMask{
            bits: maskOfWidth(n),
            count: n as u8,
        };
    }

    /// Constructs a mask from raw `bits`, masking out bits at or above `count` (clamped to `64`).
    pub static fn fromBits(bits: u64, count: usize): SwarmMask {
        const n: usize = if (count > 64) 64 else count;
        return SwarmMask{
            bits: bits & maskOfWidth(n),
            count: n as u8,
        };
    }

    /// Deterministically generates a non-empty (when `count > 0`) swarm subset from `seed`.
    pub static fn fromSeed(seed: u64, count: usize): SwarmMask {
        const n: usize = if (count > 64) 64 else count;
        if (n == 0) return SwarmMask{ bits: 0, count: 0 };
        let st: u64 = if (seed == 0) 0x9e3779b97f4a7c15 else seed;
        const first: usize = (splitMix64Next(*st) % (n as u64)) as usize;
        let bits: u64 = (1 as u64) << (first as u6);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (i != first) {
                if ((splitMix64Next(*st) & 1) != 0) {
                    bits |= (1 as u64) << (i as u6);
                }
            }
        }
        return SwarmMask{
            bits: bits,
            count: n as u8,
        };
    }

    /// Tape-backed Groce swarm subset (keeps tape length fixed so ShortLex shrinking disables unused features).
    pub static fn fromTape(tape: *ChoiceTape, count: usize): SwarmMask {
        const n: usize = if (count > 64) 64 else count;
        if (n == 0) return SwarmMask{ bits: 0, count: 0 };
        const first: usize = tape.pick(n as u64) as usize;
        let bits: u64 = (1 as u64) << (first as u6);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (i != first) {
                if (tape.drawBool()) {
                    bits |= (1 as u64) << (i as u6);
                }
            }
        }
        return SwarmMask{
            bits: bits,
            count: n as u8,
        };
    }

    /// Returns `true` iff feature `idx` is within range and enabled.
    pub fn enabled(idx: usize): bool {
        if (idx >= (_.count as usize)) return false;
        return ((_.bits >> (idx as u6)) & 1) != 0;
    }

    /// Returns the number of enabled features in this mask.
    pub fn activeCount(): usize {
        return @popCount(_.bits) as usize;
    }

    /// Uniformly picks one enabled feature index `0..count` from `tape`, or `null` if none enabled.
    pub fn pickEnabled(tape: *ChoiceTape): usize? {
        const active = _.activeCount();
        if (active == 0) return null;
        const target: usize = tape.pick(active as u64) as usize;
        const n: usize = _.count as usize;
        let seen: usize = 0;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (((_.bits >> (i as u6)) & 1) != 0) {
                if (seen == target) return i;
                seen += 1;
            }
        }
        return null;
    }
}

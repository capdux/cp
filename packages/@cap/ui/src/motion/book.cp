// Origin: Ported from _ref/blood/pkg/ui/motion/book.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Named draw-scoped spring book (`SpringBook`): remembers each named scalar spring's position and
// velocity across stateless `draw` passes, supports probe isolation, rollback on failed draws,
// nested `View.scope` rollback watermarks, and clock rebasing. Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { Token } from "../../../motion/src/index.cp";
import { Id } from "../gpu/abi.cp";
import { MotionPref, Track } from "./track.cp";

/// One named spring entry tracked across `draw` invocations.
pub struct NamedSpring {
    id: Id = Id{},
    track: Track = Track{},
    /// `track` before the last draw that asked, or `null` if that draw created the spring.
    before: Track? = null,
    /// The draw counter of the last draw that queried this spring.
    seen: u64 = 0,
}

/// Saved `SpringBook` watermark taken when entering a scoped draw block, so an unwound scope
/// rolls back only that scope's spring additions and retargets.
pub struct SpringScope {
    len: usize = 0,
    next: usize = 0,
    rb_len: usize = 0,
}

/// Undo journal record for a single spring touched inside an active `SpringScope`.
pub struct SpringRollback {
    idx: usize = 0,
    track: Track = Track{},
    before: Track? = null,
    seen: u64 = 0,
}

/// Draw-scoped registry of named closed-form springs.
///
/// A draw that commits calls `commit(now_ns)` to retain only springs referenced during that draw;
/// a draw that fails or is discarded calls `undo()` to restore pre-draw tracks; a probe pass sets
/// `probing = true` so queries read without retargeting or mutating state.
pub struct SpringBook {
    items: ManagedVec<NamedSpring>,
    pref: MotionPref = MotionPref.Full,
    /// Probe draws look up input targets without retargeting or persisting new springs.
    probing: bool = false,
    /// Monotonic draw counter distinguishing live springs from omitted ones.
    draw: u64 = 0,
    /// Fast-path cursor: draws typically ask for named springs in the same order every frame.
    next: usize = 0,
    /// True if the last committed draw left any spring still moving toward its target.
    moving: bool = false,
    /// True if any spring moved since the last presented frame.
    moved: bool = false,
    /// True if any spring moved during the last presented frame.
    slid: bool = false,
    /// Nesting depth of active `enterScope`/`leaveScope` regions.
    scope_depth: usize = 0,
    rollback: ManagedVec<SpringRollback>,

    static fn init(alloc: std.mem.Allocator): SpringBook {
        return SpringBook{
            items: ManagedVec<NamedSpring>.init(alloc),
            rollback: ManagedVec<SpringRollback>.init(alloc),
        };
    }

    static fn withCapacity(alloc: std.mem.Allocator, cap: usize): SpringBook ! RaiiColError {
        let b = SpringBook.init(alloc);
        let ok = false;
        defer if (!ok) b.~init();
        if (cap > 0) {
            b.items.reserve(cap)?;
            b.rollback.reserve(cap)?;
        }
        ok = true;
        return b;
    }

    /// Starts a fresh draw pass, incrementing `draw` (wrapping) and clearing scope journals.
    fn begin(*_) {
        _.draw = _.draw +% 1;
        _.next = 0;
        _.rollback.clearRetainingCapacity();
        _.scope_depth = 0;
    }

    fn setPref(*_, pref: MotionPref) { _.pref = pref; }
    fn setProbing(*_, probing: bool) { _.probing = probing; }
    fn isMoving(): bool { return _.moving; }
    fn count(): usize { return _.items.len; }

    /// Finds `id` in O(1) on steady-order frames via `next`, falling back to linear scan.
    fn find(id: Id): usize? {
        const items = _.items.asSlice();
        if (_.next < items.len && items[_.next].id.eql(id)) return _.next;
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].id.eql(id)) return i;
        }
        return null;
    }

    /// Samples spring `id` at `now_ns` heading toward `target`. A newly encountered spring starts
    /// at rest at `target`. The first call per draw retargets; subsequent calls in the same draw
    /// with the same `id` only sample.
    fn at(*_, id: Id, target: f32, token: Token, now_ns: u64): f32 ! RaiiColError {
        let idx: usize = 0;
        if (found := _.find(id)) {
            idx = found;
        } else {
            _.items.push(NamedSpring{
                id: id,
                track: Track.rest(target),
                before: null,
                seen: _.draw,
            })?;
            idx = _.items.len - 1;
        }
        _.next = idx + 1;
        if (!_.probing && _.items.buf[idx].seen != _.draw) {
            if (_.scope_depth > 0) {
                _.rollback.push(SpringRollback{
                    idx: idx,
                    track: _.items.buf[idx].track,
                    before: _.items.buf[idx].before,
                    seen: _.items.buf[idx].seen,
                })?;
            }
            _.items.buf[idx].seen = _.draw;
            _.items.buf[idx].before = _.items.buf[idx].track;
            _.items.buf[idx].track.aim(target, token, _.pref, now_ns);
        }
        return _.items.buf[idx].track.sample(now_ns).x;
    }

    /// Retains springs queried in the current draw, drops omitted springs, updates movement flags,
    /// and advances to the next draw generation.
    fn commit(*_, now_ns: u64) {
        const cur_draw = _.draw;
        let kept: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (_.items.buf[i].seen == cur_draw) {
                if (kept != i) _.items.buf[kept] = _.items.buf[i];
                kept += 1;
            }
        }
        _.items.truncate(kept);
        _.moved = _.moved || _.moving;
        _.moving = false;
        let j: usize = 0;
        while (j < _.items.len) : (j += 1) {
            const s = _.items.buf[j];
            if (s.track.isActive(now_ns)) {
                _.moving = true;
            } else if (!_.moved) {
                if (prev_track := s.before) {
                    if (prev_track.sample(now_ns).x != s.track.sample(now_ns).x) {
                        _.moved = true;
                    }
                }
            }
        }
        _.begin();
    }

    /// Reports whether the frame now being presented moved any spring and resets `moved`.
    fn show(*_): bool {
        _.slid = _.moved;
        _.moved = false;
        return _.slid;
    }

    /// True if a spring moved in the last presented frame or has moved since.
    fn slides(): bool { return _.moved || _.slid; }

    /// Restores springs to their state before a discarded draw pass.
    fn undo(*_) {
        _.rollback.clearRetainingCapacity();
        _.scope_depth = 0;
        if (_.draw == 0) return;
        const cur_draw = _.draw;
        let kept: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            let entry = _.items.buf[i];
            if (entry.seen != cur_draw || entry.before != null) {
                if (entry.seen == cur_draw) {
                    if (prev_track := entry.before) {
                        entry.track = prev_track;
                    }
                }
                _.items.buf[kept] = entry;
                kept += 1;
            }
        }
        _.items.truncate(kept);
        _.begin();
    }

    /// Moves springs started at time zero onto the host clock `now_ns`.
    fn rebase(*_, now_ns: u64) {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            _.items.buf[i].track.rebase(now_ns);
        }
    }

    /// Captures a rollback watermark before entering a nested draw scope.
    fn enterScope(*_): SpringScope {
        _.scope_depth += 1;
        return SpringScope{
            len: _.items.len,
            next: _.next,
            rb_len: _.rollback.len,
        };
    }

    /// Commits a nested draw scope, retaining rollback entries while outer scopes remain open.
    fn leaveScope(*_) {
        if (_.scope_depth > 0) _.scope_depth -= 1;
        if (_.scope_depth == 0) _.rollback.clearRetainingCapacity();
    }

    /// Restores springs added or retargeted since `snap` when a nested draw scope unwinds.
    fn rollbackScope(*_, snap: SpringScope) {
        if (_.scope_depth > 0) _.scope_depth -= 1;
        const floor = snap.rb_len;
        let k = _.rollback.len;
        while (k > floor) {
            k -= 1;
            const rb = _.rollback.buf[k];
            if (rb.idx < _.items.len) {
                _.items.buf[rb.idx].track = rb.track;
                _.items.buf[rb.idx].before = rb.before;
                _.items.buf[rb.idx].seen = rb.seen;
            }
        }
        if (_.rollback.len > floor) _.rollback.truncate(floor);
        if (_.items.len > snap.len) _.items.truncate(snap.len);
        _.next = snap.next;
        if (_.scope_depth == 0) _.rollback.clearRetainingCapacity();
    }

    /// Resets all stored springs and counters while retaining buffer capacity.
    fn clear(*_) {
        _.items.clearRetainingCapacity();
        _.rollback.clearRetainingCapacity();
        _.draw = 0;
        _.next = 0;
        _.moving = false;
        _.moved = false;
        _.slid = false;
        _.scope_depth = 0;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.items.~init();
        _.rollback.~init();
        _.draw = 0;
        _.next = 0;
        _.moving = false;
        _.moved = false;
        _.slid = false;
        _.scope_depth = 0;
    }
}

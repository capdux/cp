// nan::weak_traits — Copyable/NonCopyable PersistentTraits & Two-Pass Weak Finalizer Scheduler
const std = @import("std");
import { NanPersistent, NanWeakCallbackFn, NanWeakCallbackInfo, NanWeakCallbackType } from "./persistent.cp";

/// Policy enum distinguishing `Nan::CopyablePersistentTraits` vs `Nan::NonCopyablePersistentTraits`.
pub enum PersistentCopyPolicy {
    non_copyable,
    copyable,
}

/// Two-pass weak finalizer entry (Pass 1 runs during GC; Pass 2 runs safely outside GC).
pub struct TwoPassWeakEntry {
    pub slot_id: u64,
    pub parameter: usize,
    pub pass1_cb: NanWeakCallbackFn,
    pub pass2_cb: NanWeakCallbackFn?,
    pub pass1_done: bool,
    pub pass2_done: bool,
}

/// Two-pass phantom weak callback scheduler mirroring `nan_weak.h`.
pub struct NanWeakScheduler {
    pub entries: std.ArrayList(TwoPassWeakEntry),
    pub pass1_runs: u64,
    pub pass2_runs: u64,

    pub static fn init(): NanWeakScheduler {
        return NanWeakScheduler{
            entries: .empty,
            pass1_runs: 0,
            pass2_runs: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn register(*_, allocator: std.mem.Allocator, handle: NanPersistent, pass1: NanWeakCallbackFn, pass2: NanWeakCallbackFn?): !void {
        try _.entries.append(allocator, TwoPassWeakEntry{
            slot_id: handle.slot_id,
            parameter: handle.weak_param,
            pass1_cb: pass1,
            pass2_cb: pass2,
            pass1_done: false,
            pass2_done: false,
        });
    }

    /// Execute first-pass weak callbacks during GC sweep.
    pub fn runPass1(*_): usize {
        let count: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (!_.entries.items[i].pass1_done) {
                let info = NanWeakCallbackInfo.init(_.entries.items[i].slot_id, _.entries.items[i].parameter, .parameter);
                _.entries.items[i].pass1_cb(&info);
                _.entries.items[i].pass1_done = true;
                _.pass1_runs += 1;
                count += 1;
            }
        }
        return count;
    }

    /// Execute deferred second-pass weak callbacks on the JS thread.
    pub fn runPass2(*_): usize {
        let count: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].pass1_done and !_.entries.items[i].pass2_done) {
                if (cb2 := _.entries.items[i].pass2_cb) {
                    let info = NanWeakCallbackInfo.init(_.entries.items[i].slot_id, _.entries.items[i].parameter, .finalizer);
                    cb2(&info);
                    _.pass2_runs += 1;
                    count += 1;
                }
                _.entries.items[i].pass2_done = true;
            }
        }
        return count;
    }

    pub fn pendingCount(): usize {
        let n: usize = 0;
        for (e of _.entries.items) {
            if (!e.pass2_done) n += 1;
        }
        return n;
    }
}

/// Copy a `NanPersistent` handle if policy allows (`CopyablePersistentTraits`).
pub fn copyPersistent(src: NanPersistent, policy: PersistentCopyPolicy): NanPersistent? {
    if (policy == .non_copyable) return null;
    return NanPersistent{
        slot_id: src.slot_id,
        is_weak: src.is_weak,
        independent: src.independent,
        value: src.value,
        weak_param: src.weak_param,
        weak_type: src.weak_type,
    };
}

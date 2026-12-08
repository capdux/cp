import * as dispatch from "../../packages/dispatch/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

fn incCounter(counter: *u32) {
    counter.* += 1;
}

fn incOpaque(raw: *anyopaque) {
    const p: *u32 = unsafe { @ptrCast(@alignCast(raw)) };
    p.* += 10;
}

fn doubleVal(unused: u8, v: i32): i32 {
    * = unused;
    return v * 2;
}

fn addIdx(sum: *usize, idx: usize) {
    sum.* += idx;
}

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. Once
    let once = dispatch.Once.init();
    let count: u32 = 0;
    once.callOnce(&count, &incCounter);
    once.callOnce(&count, &incCounter);
    if (count != 1 or !once.isCompleted()) return error.OnceFailed;

    // 2. Semaphore
    let sem = dispatch.Semaphore.init(1);
    let g1 = sem.tryAccess() orelse return error.SemAcquireFailed;
    if (sem.tryAccess() != null) return error.SemShouldBlock;
    g1.release();
    if (sem.value() != 1) return error.SemReleaseFailed;

    // 3. Group
    let grp = dispatch.Group.create();
    grp.execSync(&count, &incCounter);
    if (!grp.isEmpty() or grp.completedCount() != 1 or count != 2) return error.GroupFailed;

    // 4. Queue sync, suspend/resume async, apply, map
    let q = dispatch.serialQueue(alloc, "com.cp.test");
    defer q.deinit();

    let sg = q.suspendQueue();
    try q.execAsync(unsafe { @ptrCast(&count) }, &incOpaque);
    if (count != 2) return error.ShouldBeSuspended;
    sg.resumeNow();
    if (count != 12) return error.ResumeDrainFailed;

    let sum: usize = 0;
    q.apply(5, &sum, &addIdx);
    if (sum != 10) return error.ApplyFailed;

    const nums: [3]i32 = .{ 1, 2, 3 };
    const doubled = try dispatch.parallelMap(alloc, .high, i32, i32, &nums, @as(u8, 0), &doubleVal);
    defer alloc.free(doubled);
    if (doubled[0] != 2 or doubled[2] != 6) return error.MapFailed;

    print("testPkgDispatch: ALL PASSED\n");
}

// Tests for are-we-there-yet (npm/are-we-there-yet@4.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { Tracker, TrackerStream, TrackerGroup, TrackerUnit, TrackerError } from "are-we-there-yet";

struct EventLog {
    count: usize = 0,
    lastCompleted: f64 = -1,
    lastName: []const u8 = "",
}

fn onTrackerChange(ctx: (*anyopaque)?, name: []const u8, completed: f64, id: usize) {
    * = id;
    const raw = ctx orelse return;
    let log: *EventLog = unsafe { @ptrCast(@alignCast(raw)) };
    log.count += 1;
    log.lastCompleted = completed;
    log.lastName = name;
}

test("are-we-there-yet: Tracker and TrackerStream lifecycle", () => {
    const alloc = std.testing.allocator;
    let log = EventLog{};
    let t = Tracker.init(alloc, "download", 10);
    defer t.deinit();
    try t.onChange(onTrackerChange, &log);

    expect(t.completed() == 0).toBe(true);
    t.completeWork(4);
    expect(t.completed() == 0.4).toBe(true);
    expect(log.count).toBe(1);
    t.completeWork(20);
    expect(t.completed() == 1.0).toBe(true);
    t.addWork(10);
    expect(t.completed() == 0.5).toBe(true);
    t.finish();
    expect(t.completed() == 1.0).toBe(true);

    let s = TrackerStream.init(alloc, "pipe", 10);
    defer s.deinit();
    const out = s.transform("hello");
    expect(std.mem.eql(u8, out, "hello")).toBe(true);
    expect(s.completed() == 0.5).toBe(true);
    s.flush();
    expect(s.completed() == 1.0).toBe(true);
});

test("are-we-there-yet: TrackerGroup weights, bubbling, cycle detection, and debug", () => {
    const alloc = std.testing.allocator;
    let log = EventLog{};
    let root = TrackerGroup.init(alloc, "root");
    defer root.deinit();
    try root.onChange(onTrackerChange, &log);

    let itemA = try root.newItem("a", 10, 1);
    let sub = try root.newGroup("sub", 3);
    let itemB = try sub.newItem("b", 10, 1);
    let st = try sub.newStream("s", 10, 1);

    const treeName = try sub.nameInTree(alloc);
    defer alloc.free(treeName);
    expect(std.mem.eql(u8, treeName, "root/sub")).toBe(true);

    // Cycle detection: adding root under sub must fail
    const cycleRes = sub.addUnit(TrackerUnit{ group: &root }, 1);
    expect(cycleRes == TrackerError.CircularTrackerGroup).toBe(true);

    itemA.completeWork(10); // itemA = 1.0 (weight 1/4 = 0.25)
    expect(@abs(root.completed() - 0.25) < 1e-9).toBe(true);

    itemB.completeWork(10); // sub = 0.5 -> root = 0.25 + 0.75 * 0.5 = 0.625
    expect(@abs(root.completed() - 0.625) < 1e-9).toBe(true);

    * = st.transform("1234567890"); // sub = 1.0 -> root = 1.0
    expect(@abs(root.completed() - 1.0) < 1e-9).toBe(true);
    expect(log.count > 0).toBe(true);

    const dbg = try root.debug(alloc, 0);
    defer alloc.free(dbg);
    expect(std.mem.indexOf(u8, dbg, "root:") != null).toBe(true);
    expect(std.mem.indexOf(u8, dbg, "sub:") != null).toBe(true);

    root.finish();
    expect(root.completed() == 1.0).toBe(true);
});

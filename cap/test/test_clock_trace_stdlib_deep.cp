// Source: cp/cap/test/test_clock_trace_stdlib_deep.cp
// Deep Production Test Suite for Shared Stdlib: cap:time/fakeClock & cap:obs/chromeTrace

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { FakeClock, FakeClockMode } from "cap:time/fakeClock";
import { ChromeTraceRecorder, ChromeTracePhase, ChromeTraceEvent } from "cap:obs/chromeTrace";

fn testFakeClockDeep()! {
    let clock = FakeClock.init();
    clock.install(1_000_000);
    expect_eq(clock.now(), 1_000_000 as i64);
    expect_eq(clock.mode == FakeClockMode.Installed, true);

    expect_eq(FakeClock.parseTicks("30")?, 30_000 as i64);
    expect_eq(FakeClock.parseTicks("02:15")?, 135_000 as i64);
    expect_eq(FakeClock.parseTicks("01:02:03")?, 3_723_000 as i64);

    const t1 = clock.scheduleTimeout(500, "once")?;
    const t2 = clock.scheduleInterval(1000, "heartbeat")?;
    const t3 = clock.scheduleTimeout(200, "cancelled")?;
    expect_eq(clock.cancelTimer(t3), true);
    expect_eq(clock.activeTimerCount(), 2 as usize);

    // runFor(2500): fires t1 at +500, t2 at +1000 and +2000 (3 fires total)
    const fired1 = clock.runFor(2500);
    expect_eq(fired1, 3 as u64);
    expect_eq(clock.now(), 1_002_500 as i64);
    expect_eq(clock.timerFiredCount(t1), 1 as u32);
    expect_eq(clock.timerFiredCount(t2), 2 as u32);
    expect_eq(clock.timerFiredCount(t3), 0 as u32);

    // fastForward(5000): jumps directly to +7500, fires repeating t2 at most once
    const fired2 = clock.fastForward(5000);
    expect_eq(fired2, 1 as u64);
    expect_eq(clock.now(), 1_007_500 as i64);
    expect_eq(clock.timerFiredCount(t2), 3 as u32);

    // pauseAt & resume & setFixedTime
    * = clock.pauseAt(1_008_000);
    expect_eq(clock.mode == FakeClockMode.Paused, true);
    expect_eq(clock.now(), 1_008_000 as i64);
    clock.resumeClock();
    expect_eq(clock.mode == FakeClockMode.Installed, true);
    clock.setFixedTime(2_000_000);
    expect_eq(clock.now(), 2_000_000 as i64);
}

fn testChromeTraceRecorderDeep()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        let rec = ChromeTraceRecorder.init(alloc);
        rec.recordComplete("page.goto", "browser", 1000, 450, 1, 2)?;
        rec.recordBegin("dom.query", "dom", 1500, 1, 2)?;
        rec.recordEnd("dom.query", "dom", 1620, 1, 2)?;
        rec.recordInstant("paint", "render", 1700, 1, 2)?;
        rec.recordCounter("heap_mb", 1800, 1, "{\"used\":42}")?;
        rec.record(ChromeTraceEvent{
            name: "process_name",
            cat: "__metadata",
            ph: ChromeTracePhase.Metadata,
            ts_us: 0,
            pid: 1,
            tid: 0,
            args_json: "{\"name\":\"CapWorker\"}",
        })?;
        expect_eq(rec.eventCount(), 6 as usize);

        const json = rec.toJson(alloc)?;
        expect_eq(std.mem.indexOf(u8, json, "\"traceEvents\":[") != null, true);
        expect_eq(std.mem.indexOf(u8, json, "\"name\":\"page.goto\"") != null, true);
        expect_eq(std.mem.indexOf(u8, json, "\"ph\":\"X\"") != null, true);
        expect_eq(std.mem.indexOf(u8, json, "\"dur\":450") != null, true);
        expect_eq(std.mem.indexOf(u8, json, "\"args\":{\"used\":42}") != null, true);
        alloc.free(json);
        rec.deinit();
    }
    expect_eq(gpa.deinit() == .ok, true);
}

fn main() {
    test("1. Shared cap:time/fakeClock Deterministic Virtual Time & Timer Queue", () => {
        testFakeClockDeep() catch |e| {
            std.debug.print("FakeClock test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
    test("2. Shared cap:obs/chromeTrace Perfetto / chrome://tracing JSON Recorder", () => {
        testChromeTraceRecorderDeep() catch |e| {
            std.debug.print("ChromeTrace test failed: {any}\n", .{e});
            expect_eq(false, true);
        };
    });
}

// Regression test for spawn.cpu({ stack_size: ... }, fn() { ... }) + synchronous task.join() + CP_THREAD_STACK_MB.
import { test, expect_eq } from "cap:test";

let g_counter: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_deep_result: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

fn deepStackProbe(depth: usize, acc: usize): usize {
    // Allocate a 4 KiB frame per call to genuinely exercise >8 MiB stack depth on 3000+ frames (~12 MiB)
    let buf: [4096]u8 = [0; 4096];
    buf[0] = @as(u8, @truncate(depth));
    buf[4095] = @as(u8, @truncate(acc));
    if (depth == 0) return acc + @as(usize, buf[0]) + @as(usize, buf[4095]);
    return deepStackProbe(depth - 1, acc + 1);
}

fn runSpawnCpuStackAndJoinTest()! {
    g_counter.store(0, .release);
    g_deep_result.store(0, .release);

    // 1. Custom 64 MiB stack_size + synchronous join() exercising ~12 MiB stack (> default 8 MiB!)
    let t_deep = spawn.cpu({ stack_size: 64 * 1024 * 1024 }, fn() {
        const r = deepStackProbe(3000, 0);
        g_deep_result.store(r, .release);
        * = g_counter.fetchAdd(1, .acq_rel);
    });
    t_deep.join();
    // Idempotent second join must not crash or double-join
    t_deep.join();

    expect_eq(g_deep_result.load(.acquire) >= 3000, true);
    expect_eq(g_counter.load(.acquire), 1);

    // 2. Multi-threaded fan-out with 3 parallel CPU threads (object config, default, numeric bytes) + deterministic join()
    let t1 = spawn.cpu({ stack_size: 16 * 1024 * 1024 }, fn() {
        * = g_counter.fetchAdd(10, .acq_rel);
    });
    let t2 = spawn.cpu(fn() {
        * = g_counter.fetchAdd(20, .acq_rel);
    });
    let t3 = spawn.cpu(16 * 1024 * 1024, fn() {
        * = g_counter.fetchAdd(30, .acq_rel);
    });
    t1.join();
    t2.join();
    t3.join();

    expect_eq(g_counter.load(.acquire), 61);

    // 3. Optional Task handle array `[2]Task?` (regression for task-capsurf-20261227-spawn-cpu-task-opt-type)
    let handles: [2]Task? = [null; 2];
    handles[0] = spawn.cpu({ stack_size: 16 * 1024 * 1024 }, fn() {
        * = g_counter.fetchAdd(100, .acq_rel);
    });
    handles[1] = spawn.cpu(fn() {
        * = g_counter.fetchAdd(200, .acq_rel);
    });
    let idx: usize = 0;
    while (idx < 2) : (idx += 1) {
        if (h := handles[idx]) {
            h.join();
        }
    }
    expect_eq(g_counter.load(.acquire), 361);
}

test("spawn.cpu custom 64 MiB stack_size and deterministic synchronous join", fn()! {
    runSpawnCpuStackAndJoinTest()?;
});

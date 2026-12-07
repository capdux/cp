// Tests for exit-x (npm/exit-x@0.2.2)
import { test, expect } from "cap:test";
import { ExitXStream, ExitXContext, drainAndExit, exitDefaultStdio, exitWithHook, isAllDrained } from "exit-x";

test("exit-x: drains custom streams and records exit hook", () => {
    let streams: [2]ExitXStream = [
        ExitXStream{ buffer_size: 32 },
        ExitXStream{ buffer_size: 0 },
    ];
    let slice: []ExitXStream = streams[0..];
    let ctx = ExitXContext{};
    const done = drainAndExit(5, &slice, &ctx);
    expect(done).toBe(true);
    expect(ctx.state.exit_code).toBe(5);
    expect(ctx.state.drain_count).toBe(2);
    expect(ctx.exit_hook_registered).toBe(true);
    expect(ctx.exit_hook_code).toBe(5);
    expect(isAllDrained(slice)).toBe(true);
    expect(streams[0].write("blocked")).toBe(0);
});

test("exit-x: exitDefaultStdio drains stdout and stderr", () => {
    let ctx = ExitXContext{};
    * = ctx.stdout.write("out-data");
    * = ctx.stderr.write("err-data");
    const done = exitDefaultStdio(1, &ctx);
    expect(done).toBe(true);
    expect(ctx.stdout.drained).toBe(true);
    expect(ctx.stderr.drained).toBe(true);
    expect(ctx.stdout.buffer_size).toBe(0);
    expect(ctx.stderr.buffer_size).toBe(0);
});

test("exit-x: exitWithHook preserves non-zero exit code", () => {
    let streams: [1]ExitXStream = [ExitXStream{ buffer_size: 16 }];
    let slice: []ExitXStream = streams[0..];
    let ctx = ExitXContext{};
    expect(exitWithHook(42, &slice, &ctx)).toBe(42);
});

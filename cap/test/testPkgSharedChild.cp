// cap/test/testPkgSharedChild.cp — Comprehensive tests for `shared-child`
const std = @import("std");
import { expect } from "cap:test";
import {
    SharedChild,
    CommandSpec,
    ExitStatus,
    StdioMode,
    SIGABRT,
    SIGTERM,
    SIGKILL,
    computeTimeoutChunk,
    MAX_DWMILLISECONDS,
} from "shared-child";

fn main(): !void {
    let io_impl = std.Io.Threaded.init(std.heap.page_allocator, .{});
    defer io_impl.deinit();
    const io = io_impl.io();

    // 1. Spawn `true` and wait()
    {
        const argv: [1][]const u8 = .{"true"};
        let child = SharedChild.spawn(io, .{ .argv = &argv })?;
        const pid = child.id();
        expect(pid > 0);
        const status = child.wait()?;
        expect(status.success());
        expect(status.code().? == 0);
        expect(status.signal() == null);
        // Calling wait() again returns cached ExitStatus
        const status2 = child.wait()?;
        expect(status.eql(status2));
        // Calling tryWait() after exit returns cached ExitStatus
        const tw = child.tryWait()?;
        expect(tw != null);
        expect(tw.?.eql(status));
        // Calling kill() after exit is a safe no-op
        child.kill()?;
    }

    // 2. Spawn `false` and verify non-zero exit code
    {
        const argv: [1][]const u8 = .{"false"};
        let child = SharedChild.spawn(io, .{ .argv = &argv })?;
        const status = child.wait()?;
        expect(!status.success());
        expect(status.code().? == 1);
    }

    // 3. Spawn `sleep 10`, tryWait returns null, waitTimeout expires, then kill & wait
    {
        const argv: [2][]const u8 = .{ "sleep", "10" };
        let child = SharedChild.spawn(io, .{ .argv = &argv })?;
        const tw = child.tryWait()?;
        expect(tw == null);
        const timed = child.waitTimeout(5_000_000)?; // 5ms
        expect(timed == null);
        child.kill()?;
        const status = child.wait()?;
        expect(!status.success());
        expect(status.signal().? == SIGKILL);
    }

    // 4. Unix SharedChildExt sendSignal (SIGTERM)
    {
        const argv: [2][]const u8 = .{ "sleep", "10" };
        let child = SharedChild.spawn(io, .{ .argv = &argv })?;
        child.sendSignal(SIGTERM)?;
        const status = child.wait()?;
        expect(!status.success());
        expect(status.signal().? == SIGTERM);
    }

    // 5. fromChild() constructor + piped stdio takeStdin/takeStdout/takeStderr
    {
        const argv: [2][]const u8 = .{ "echo", "hello-shared-child" };
        const raw_child = std.process.spawn(io, .{
            .argv = &argv,
            .stdin = .pipe,
            .stdout = .pipe,
            .stderr = .pipe,
        })?;
        let child = SharedChild.fromChild(io, raw_child)?;
        const sin = child.takeStdin();
        expect(sin != null);
        expect(child.takeStdin() == null);
        if (f := sin) f.close(io);

        const sout = child.takeStdout();
        expect(sout != null);
        expect(child.takeStdout() == null);
        if (f := sout) f.close(io);

        const serr = child.takeStderr();
        expect(serr != null);
        expect(child.takeStderr() == null);
        if (f := serr) f.close(io);

        const status = child.wait()?;
        expect(status.success());
    }

    // 6. Concurrent waiter thread + main thread sendSignal(SIGABRT)
    {
        const argv: [2][]const u8 = .{ "sleep", "10" };
        let child = SharedChild.spawn(io, .{ .argv = &argv })?;

        const WaitCtx = struct {
            child_ptr: *SharedChild,
            status: ExitStatus? = null,
            static fn run(wctx: *@This()) {
                wctx.status = wctx.child_ptr.wait() catch null;
            }
        };
        let wctx = WaitCtx{ .child_ptr = &child };
        const th = std.Thread.spawn(.{}, WaitCtx.run, .{&wctx})?;
        // Give the waiter thread a moment to enter waitNoreap
        const req: std.os.linux.timespec = .{ .sec = 0, .nsec = 20_000_000 };
        * = std.os.linux.nanosleep(&req, null);
        child.sendSignal(SIGABRT)?;
        th.join();
        expect(wctx.status != null);
        expect(wctx.status.?.signal().? == SIGABRT);
    }

    // 7. Windows timeout chunking helper sanity check
    {
        const c1 = computeTimeoutChunk(1_500_000); // 1.5ms -> rounds up to 2ms
        expect(c1.capped_ms == 2);
        expect(!c1.needs_more_loops);
        const huge: u64 = (@as(u64, MAX_DWMILLISECONDS) + 100) * 1_000_000;
        const c2 = computeTimeoutChunk(huge);
        expect(c2.capped_ms == MAX_DWMILLISECONDS);
        expect(c2.needs_more_loops);
    }
}

// cap/test/testPkgDuct.cp — Tests for duct package
import {
    cmd,
    Expression,
    Handle,
    ReaderHandle,
    Output,
    EnvNameString,
    EnvMap,
    ExpressionStatus,
    pipeStatusPrecedence,
    dotifyRelativeExePath,
    canonicalizeExePathForDir,
    ExitStatus,
    SIGTERM,
} from "duct";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. EnvNameString & EnvMap (Unix case-sensitive & Windows case-insensitive modes)
    {
        const ux1 = EnvNameString.initWithMode("PATH", false);
        const ux2 = EnvNameString.initWithMode("path", false);
        assertTrue(!ux1.eql(ux2));
        const w1 = EnvNameString.initWithMode("PATH", true);
        const w2 = EnvNameString.initWithMode("path", true);
        assertTrue(w1.eql(w2));
        assertTrue(w1.hash() == w2.hash());

        let m = EnvMap.initWithMode(alloc, true);
        defer m.deinit();
        try m.set("Foo", "bar");
        assertTrue(m.get("FOO") != null);
        assertTrue(std.mem.eql(u8, m.get("foo").?, "bar"));
        assertTrue(m.remove("FOO"));
        assertTrue(m.get("Foo") == null);
    }

    // 2. Executable path canonicalization
    {
        const p1 = try dotifyRelativeExePath(alloc, "sub/tool");
        defer alloc.free(p1);
        assertTrue(std.mem.eql(u8, p1, "./sub/tool"));

        const p2 = try canonicalizeExePathForDir(alloc, "sub/tool", "/tmp");
        defer alloc.free(p2);
        assertTrue(std.mem.eql(u8, p2, "/tmp/sub/tool"));
    }

    // 3. Basic cmd().read()
    {
        const args: [1][]const u8 = ["hello duct"];
        let e = try cmd(alloc, "echo", args[0..]);
        defer e.deinit();
        const out = try e.read();
        defer alloc.free(out);
        assertTrue(std.mem.eql(u8, out, "hello duct"));
    }

    // 4. Pipeline: echo -> tr a-z A-Z
    {
        const a1: [1][]const u8 = ["hello pipeline"];
        const a2: [2][]const u8 = ["a-z", "A-Z"];
        let c1 = try cmd(alloc, "echo", a1[0..]);
        defer c1.deinit();
        let c2 = try cmd(alloc, "tr", a2[0..]);
        defer c2.deinit();
        let piped = try c1.pipe(c2);
        defer piped.deinit();
        const out = try piped.read();
        defer alloc.free(out);
        assertTrue(std.mem.eql(u8, out, "HELLO PIPELINE"));
    }

    // 5. stdinBytes -> cat -> read()
    {
        const empty: [0][]const u8 = [];
        let c = try cmd(alloc, "cat", empty[0..]);
        defer c.deinit();
        let fed = try c.stdinBytes("from stdin bytes\n");
        defer fed.deinit();
        const out = try fed.read();
        defer alloc.free(out);
        assertTrue(std.mem.eql(u8, out, "from stdin bytes"));
    }

    // 6. env() and dir()
    {
        const sh_args: [2][]const u8 = ["-c", "echo $DUCT_TEST_VAR"];
        let c = try cmd(alloc, "sh", sh_args[0..]);
        defer c.deinit();
        let with_env = try c.env("DUCT_TEST_VAR", "cp_rocks");
        defer with_env.deinit();
        const out = try with_env.read();
        defer alloc.free(out);
        assertTrue(std.mem.eql(u8, out, "cp_rocks"));

        const pwd_args: [0][]const u8 = [];
        let p = try cmd(alloc, "pwd", pwd_args[0..]);
        defer p.deinit();
        let in_tmp = try p.dir("/tmp");
        defer in_tmp.deinit();
        const pwd_out = try in_tmp.read();
        defer alloc.free(pwd_out);
        assertTrue(std.mem.eql(u8, pwd_out, "/tmp"));
    }

    // 7. unchecked() on non-zero exit + stderrToStdout()
    {
        const sh_args: [2][]const u8 = ["-c", "echo err_msg 1>&2; exit 42"];
        let c = try cmd(alloc, "sh", sh_args[0..]);
        defer c.deinit();
        let merged = try c.stderrToStdout();
        defer merged.deinit();
        let cap = try merged.stdoutCapture();
        defer cap.deinit();
        let unchk = try cap.unchecked();
        defer unchk.deinit();
        let res = try unchk.run();
        defer res.deinit();
        assertTrue(!res.success());
        assertTrue(res.status.code() != null and res.status.code().? == 42);
        assertTrue(std.mem.indexOf(u8, res.stdoutStr(), "err_msg") != null);
    }

    // 8. ReaderHandle streaming
    {
        const args: [1][]const u8 = ["streamed"];
        let c = try cmd(alloc, "echo", args[0..]);
        defer c.deinit();
        let rh = try c.reader();
        defer rh.deinit();
        const data = try rh.readToEnd(alloc);
        defer alloc.free(data);
        assertTrue(std.mem.eql(u8, data, "streamed\n"));
    }

    // 9. Async start(), pids(), and kill()
    {
        const args: [1][]const u8 = ["5"];
        let c = try cmd(alloc, "sleep", args[0..]);
        defer c.deinit();
        let unchk = try c.unchecked();
        defer unchk.deinit();
        let h = try unchk.start();
        defer h.deinit();
        const pid_list = try h.pids();
        defer alloc.free(pid_list);
        assertTrue(pid_list.len == 1 and pid_list[0] > 0);
        try h.sendSignal(SIGTERM);
        let out = try h.wait();
        defer out.deinit();
        assertTrue(!out.success());
    }

    // 10. pipeStatusPrecedence
    {
        const ok_st = ExpressionStatus.init(ExitStatus { kind: ExitStatus.Kind.exited, code_val: 0, signal_val: 0, raw_val: 0 }, true, "l");
        const err_st = ExpressionStatus.init(ExitStatus { kind: ExitStatus.Kind.exited, code_val: 3, signal_val: 0, raw_val: 0 }, true, "r");
        const p1 = pipeStatusPrecedence(err_st, ok_st);
        assertTrue(p1.status.code().? == 3);
        const p2 = pipeStatusPrecedence(ok_st, err_st);
        assertTrue(p2.status.code().? == 3);
    }
}

// Tests for gix-prompt (crates.io/gix-prompt@0.19.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Mode,
    Options,
    PromptEnv,
    PromptError,
    parseGitBoolean,
    ask,
    unix,
} from "gix-prompt";

@c {
    fn pipe(fds: *[2]c_int): c_int;
    fn close(fd: c_int): c_int;
    fn write(fd: c_int, buf: [*]const u8, count: usize): isize;
}

test("gix-prompt: Options.applyEnvironmentWith precedence", () => {
    const env = PromptEnv {
        git_askpass: "/usr/bin/git-askpass",
        ssh_askpass: "/usr/bin/ssh-askpass",
        git_terminal_prompt: "0",
    };

    const opts1 = (Options { askpass: "/custom/ask", mode: .visible })
        .applyEnvironmentWith(env, true, true, true);
    expect(std.mem.eql(u8, opts1.askpass.?, "/usr/bin/git-askpass")).toBe(true);
    expect(opts1.mode == .disable).toBe(true);

    const opts2 = (Options { askpass: "/custom/ask", mode: .hidden })
        .applyEnvironmentWith(env, false, true, false);
    expect(std.mem.eql(u8, opts2.askpass.?, "/custom/ask")).toBe(true);
    expect(opts2.mode == .hidden).toBe(true);

    const opts3 = (Options { askpass: null, mode: .visible })
        .applyEnvironmentWith(env, false, true, false);
    expect(std.mem.eql(u8, opts3.askpass.?, "/usr/bin/ssh-askpass")).toBe(true);
    expect(opts3.mode == .visible).toBe(true);
});

test("gix-prompt: parseGitBoolean", () => {
    expect(parseGitBoolean("true").? == true).toBe(true);
    expect(parseGitBoolean("YES").? == true).toBe(true);
    expect(parseGitBoolean("on").? == true).toBe(true);
    expect(parseGitBoolean("1").? == true).toBe(true);
    expect(parseGitBoolean("false").? == false).toBe(true);
    expect(parseGitBoolean("no").? == false).toBe(true);
    expect(parseGitBoolean("OFF").? == false).toBe(true);
    expect(parseGitBoolean("0").? == false).toBe(true);
    expect(parseGitBoolean("").? == false).toBe(true);
    expect(parseGitBoolean("maybe") == null).toBe(true);
});

test("gix-prompt: Mode.disable returns TerminalPromptsDisabled", () => {
    const alloc = std.testing.allocator;
    const res = ask(alloc, "Password: ", Options { mode: .disable, askpass: null });
    expect(res == PromptError.TerminalPromptsDisabled).toBe(true);
});

test("gix-prompt: ask invokes askpass program and trims CRLF", () => {
    const alloc = std.testing.allocator;
    const res = try ask(alloc, "my-secret-prompt", Options {
        askpass: "/bin/echo",
        mode: .disable,
    });
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "my-secret-prompt")).toBe(true);
});

test("gix-prompt: unix.askWithFds handles hidden and visible modes", () => {
    const alloc: std.mem.Allocator = std.testing.allocator;
    let in_pipe: [2]c_int = .{ -1, -1 };
    let out_pipe: [2]c_int = .{ -1, -1 };
    expect(pipe(&in_pipe) == 0).toBe(true);
    expect(pipe(&out_pipe) == 0).toBe(true);
    defer {
        * = close(in_pipe[0]);
        * = close(in_pipe[1]);
        * = close(out_pipe[0]);
        * = close(out_pipe[1]);
    }

    const input = "secret123\r\n";
    * = write(in_pipe[1], input.ptr, input.len);
    const ans: []u8 = try unix.askWithFds(alloc, "Pass: ", Options { mode: .hidden }, in_pipe[0], out_pipe[1]);
    defer alloc.free(ans);
    expect(std.mem.eql(u8, ans, "secret123")).toBe(true);

    const input2 = "alice   \r\n";
    * = write(in_pipe[1], input2.ptr, input2.len);
    const ans2: []u8 = try unix.askWithFds(alloc, "User: ", Options { mode: .visible }, in_pipe[0], out_pipe[1]);
    defer alloc.free(ans2);
    expect(std.mem.eql(u8, ans2, "alice")).toBe(true);
});

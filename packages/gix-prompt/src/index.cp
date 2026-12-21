// Source: crates.io/gix-prompt@0.19.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 282 -> CP LOC: 296 (105.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { Mode, Options, PromptEnv, PromptError, parseGitBoolean } from "./types.cp";
import * as unix from "./unix.cp";

pub { Mode, Options, PromptEnv, PromptError, parseGitBoolean, unix };

@c {
    fn pipe(fds: *[2]c_int): c_int;
    fn fork(): c_int;
    fn dup2(oldfd: c_int, newfd: c_int): c_int;
    fn close(fd: c_int): c_int;
    fn read(fd: c_int, buf: [*]u8, count: usize): isize;
    fn execvp(file: [*:0]const u8, argv: [*]const ([*:0]const u8)?): c_int;
    fn _exit(status: c_int): noreturn;
    fn waitpid(pid: c_int, status: *c_int, options: c_int): c_int;
}

fn runAskpass(allocator: std.mem.Allocator, askpass: []const u8, prompt: []const u8): ([]u8)? {
    if (builtin.os.tag == .windows) return null;
    const prog_z = allocator.dupeSentinel(u8, askpass, 0) catch return null;
    defer { unsafe { allocator.free(prog_z); } }
    const arg_z = allocator.dupeSentinel(u8, prompt, 0) catch return null;
    defer { unsafe { allocator.free(arg_z); } }

    let fds: [2]c_int = .{ -1, -1 };
    if (pipe(&fds) != 0) return null;

    const pid = fork();
    if (pid < 0) {
        * = close(fds[0]);
        * = close(fds[1]);
        return null;
    }
    if (pid == 0) {
        * = close(fds[0]);
        * = dup2(fds[1], 1);
        * = close(fds[1]);
        const argv: [3]([*:0]const u8)? = .{ prog_z.ptr, arg_z.ptr, null };
        * = execvp(prog_z.ptr, &argv);
        _exit(127);
    }

    * = close(fds[1]);
    let out = OwnedBytes.init(allocator);
    let chunk: [256]u8 = undefined;
    while (true) {
        const n = read(fds[0], &chunk, chunk.len);
        if (n <= 0) break;
        out.appendSlice(chunk[0..@as(usize, @intCast(n))]) catch {
            * = close(fds[0]);
            out.deinit();
            return null;
        };
    }
    * = close(fds[0]);

    let status: c_int = 0;
    * = waitpid(pid, &status, 0);
    if ((status & 0x7f) != 0 || ((status >> 8) & 0xff) != 0) {
        out.deinit();
        return null;
    }
    if (!std.unicode.utf8ValidateSlice(out.items)) {
        out.deinit();
        return null;
    }
    const slice = out.toOwnedSlice() catch {
        out.deinit();
        return null;
    };
    let end = slice.len;
    if (end > 0 && slice[end - 1] == '\n') end -= 1;
    if (end > 0 && slice[end - 1] == '\r') end -= 1;
    if (end == slice.len) return slice;
    const trimmed = unsafe { allocator.dupe(u8, slice[0..end]) } catch {
        unsafe { allocator.free(slice); }
        return null;
    };
    unsafe { allocator.free(slice); }
    return trimmed;
}

/// Ask the user given a `prompt`, returning the result.
pub fn ask(allocator: std.mem.Allocator, prompt: []const u8, opts: Options): PromptError![]u8 {
    if (askpass := opts.askpass) {
        if (out := runAskpass(allocator, askpass, prompt)) return out;
    }
    if (builtin.os.tag == .windows) return PromptError.UnsupportedPlatform;
    return try unix.ask(allocator, prompt, opts);
}

/// Ask for information typed by the user into the terminal after showing the prompt.
pub fn openly(allocator: std.mem.Allocator, prompt: []const u8): PromptError![]u8 {
    if (builtin.os.tag == .windows) return PromptError.UnsupportedPlatform;
    return try unix.ask(allocator, prompt, Options { mode: .visible, askpass: null });
}

/// Ask for information securely after showing the prompt by not echoing typed characters.
pub fn securely(allocator: std.mem.Allocator, prompt: []const u8): PromptError![]u8 {
    if (builtin.os.tag == .windows) return PromptError.UnsupportedPlatform;
    return try unix.ask(allocator, prompt, Options { mode: .hidden, askpass: null });
}

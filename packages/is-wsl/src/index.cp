// Source: crates.io/is-wsl@0.4.0 (https://github.com/TheLarkInn/is-wsl, MIT) | Upstream LOC: 65 -> CP LOC: 71 (109.2%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { readFile } from "cap:sys";
import { isDocker } from "is-docker";

let cached_result: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);

/// Case-insensitive substring check for `"microsoft"` in kernel release or `/proc/version`.
pub fn containsMicrosoft(text: []const u8): bool {
    return cpIndexOfIgnoreCase(text, "microsoft") != null;
}

fn readProcFile(alloc: std.mem.Allocator, path: [*:0]const u8): ![]u8 {
    const fd = std.c.open(path, .{}, @as(std.c.mode_t, 0));
    if (fd < 0) return error.FileNotFound;
    defer { * = std.c.close(fd); }
    let out = OwnedBytes.init(alloc);
    let buf: [512]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &buf, buf.len);
        if (n <= 0) break;
        try out.appendSlice(buf[0..@as(usize, @intCast(n))]);
    }
    return out.toOwnedSlice();
}

/// Read `/proc/sys/kernel/osrelease` and trim the trailing newline (matching upstream `get_os_release`).
pub fn getOsRelease(alloc: std.mem.Allocator): ![]u8 {
    let contents = try readProcFile(alloc, "/proc/sys/kernel/osrelease");
    if (contents.len > 0 && contents[contents.len - 1] == '\n') {
        const trimmed = try unsafe { alloc.dupe(u8, contents[0 .. contents.len - 1]) };
        unsafe { alloc.free(contents); }
        return trimmed;
    }
    return contents;
}

/// Check whether `/proc/version` contains `"microsoft"` (case-insensitive).
pub fn procVersionIncludesMicrosoft(): bool {
    const contents = readProcFile(std.heap.page_allocator, "/proc/version") catch return false;
    defer { unsafe { std.heap.page_allocator.free(contents); } }
    return containsMicrosoft(contents);
}

/// Pure, deterministic WSL detection from explicit inputs (for unit testing).
pub fn isWslFrom(
    is_linux: bool,
    os_release: ([]const u8)?,
    proc_version: ([]const u8)?,
    in_docker: bool,
): bool {
    if (!is_linux) return false;
    if (rel := os_release) {
        if (containsMicrosoft(rel)) {
            return !in_docker;
        }
    }
    if (ver := proc_version) {
        if (containsMicrosoft(ver)) {
            return !in_docker;
        }
    }
    return false;
}

/// Detect whether the current process is running under Windows Subsystem for Linux (WSL).
pub fn isWsl(): bool {
    const cached = cached_result.load(.acquire);
    if (cached != 0) return cached == 2;
    const res = computeIsWsl();
    cached_result.store(if (res) 2 else 1, .release);
    return res;
}

fn computeIsWsl(): bool {
    if (builtin.os.tag != .linux) return false;
    const maybe_rel: ([]u8)? = getOsRelease(std.heap.page_allocator) catch null;
    if (rel := maybe_rel) {
        defer { unsafe { std.heap.page_allocator.free(rel); } }
        if (containsMicrosoft(rel)) return !isDocker();
    }
    if (procVersionIncludesMicrosoft()) return !isDocker();
    return false;
}

fn cpIndexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i..i + needle.len], needle)) return i;
    }
    return null;
}

// Source: crates.io/is-wsl@0.4.0 (https://github.com/TheLarkInn/is-wsl, MIT) | Upstream LOC: 65 -> CP LOC: 71 (109.2%)
const std = @import("std");
const builtin = @import("builtin");
import { readFile } from "cap:sys";
import { isDocker } from "is-docker";

let cached_result: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);

/// Case-insensitive substring check for `"microsoft"` in kernel release or `/proc/version`.
pub fn containsMicrosoft(text: []const u8): bool {
    return std.ascii.indexOfIgnoreCase(text, "microsoft") != null;
}

/// Read `/proc/sys/kernel/osrelease` and trim the trailing newline (matching upstream `get_os_release`).
pub fn getOsRelease(alloc: std.mem.Allocator): ![]u8 {
    let contents = try readFile(alloc, "/proc/sys/kernel/osrelease");
    if (contents.len > 0 && contents[contents.len - 1] == '\n') {
        const trimmed = try alloc.dupe(u8, contents[0 .. contents.len - 1]);
        alloc.free(contents);
        return trimmed;
    }
    return contents;
}

/// Check whether `/proc/version` contains `"microsoft"` (case-insensitive).
pub fn procVersionIncludesMicrosoft(): bool {
    const contents = readFile(std.heap.page_allocator, "/proc/version") catch return false;
    defer std.heap.page_allocator.free(contents);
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
        defer std.heap.page_allocator.free(rel);
        if (containsMicrosoft(rel)) return !isDocker();
    }
    if (procVersionIncludesMicrosoft()) return !isDocker();
    return false;
}

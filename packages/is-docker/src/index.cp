// Source: crates.io/is-docker@0.2.0 (https://github.com/TheLarkInn/is-docker, MIT) | Upstream LOC: 23 -> CP LOC: 27 (117.4%)
const std = @import("std");
import { exists, readFile } from "cap:sys";

let cached_result: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);

pub fn hasDockerEnvFile(): bool {
    return exists("/.dockerenv");
}

pub fn hasDockerInCgroup(): bool {
    const contents = readFile(std.heap.page_allocator, "/proc/self/cgroup") catch return false;
    defer { unsafe { std.heap.page_allocator.free(contents); } }
    return std.mem.indexOf(u8, contents, "docker") != null;
}

pub fn isDockerFrom(has_env_file: bool, cgroup_contents: []const u8): bool {
    return has_env_file || std.mem.indexOf(u8, cgroup_contents, "docker") != null;
}

pub fn isDocker(): bool {
    const cached = cached_result.load(.acquire);
    if (cached != 0) return cached == 2;
    const res = hasDockerEnvFile() || hasDockerInCgroup();
    cached_result.store(if (res) 2 else 1, .release);
    return res;
}

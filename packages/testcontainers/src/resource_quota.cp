// Human-readable Docker memory/CPU/duration quota parser and validator.

const std = @import("std");
import { TcErr } from "./error.cp";
import { ResourceLimits } from "./docker_api.cp";

pub const KIB: u64 = 1024;
pub const MIB: u64 = 1024 * 1024;
pub const GIB: u64 = 1024 * 1024 * 1024;
pub const MIN_DOCKER_MEMORY_BYTES: u64 = 6 * MIB;

/// Parse a Docker memory size string such as `"512m"`, `"2g"`, `"256k"`, `"1048576b"`, or `"1024"`.
pub fn parseMemoryBytes(raw: []const u8): u64! {
    const s = std.mem.trim(u8, raw, " \t");
    if (s.len == 0) return TcErr.InvalidConfig;

    let mult: u64 = 1;
    let num_part = s;
    const last = s[s.len - 1];
    if (last == 'b' || last == 'B') {
        num_part = s[0 .. s.len - 1];
        if (num_part.len > 0) {
            const prev = num_part[num_part.len - 1];
            if (prev == 'k' || prev == 'K') { mult = KIB; num_part = num_part[0 .. num_part.len - 1]; }
            else if (prev == 'm' || prev == 'M') { mult = MIB; num_part = num_part[0 .. num_part.len - 1]; }
            else if (prev == 'g' || prev == 'G') { mult = GIB; num_part = num_part[0 .. num_part.len - 1]; }
        }
    } else if (last == 'k' || last == 'K') {
        mult = KIB;
        num_part = s[0 .. s.len - 1];
    } else if (last == 'm' || last == 'M') {
        mult = MIB;
        num_part = s[0 .. s.len - 1];
    } else if (last == 'g' || last == 'G') {
        mult = GIB;
        num_part = s[0 .. s.len - 1];
    }

    if (num_part.len == 0) return TcErr.InvalidConfig;
    const base = std.fmt.parseInt(u64, num_part, 10) catch return TcErr.InvalidConfig;
    return base * mult;
}

/// Parse a Docker duration string (`"500ms"`, `"30s"`, `"2m"`, `"1h"`) into milliseconds.
pub fn parseDurationMs(raw: []const u8): u64! {
    const s = std.mem.trim(u8, raw, " \t");
    if (s.len == 0) return TcErr.InvalidConfig;

    if (s.len > 2 && s[s.len - 2] == 'm' && s[s.len - 1] == 's') {
        return std.fmt.parseInt(u64, s[0 .. s.len - 2], 10) catch return TcErr.InvalidConfig;
    }
    const last = s[s.len - 1];
    if (last == 's') {
        const v = std.fmt.parseInt(u64, s[0 .. s.len - 1], 10) catch return TcErr.InvalidConfig;
        return v * 1000;
    }
    if (last == 'm') {
        const v = std.fmt.parseInt(u64, s[0 .. s.len - 1], 10) catch return TcErr.InvalidConfig;
        return v * 60 * 1000;
    }
    if (last == 'h') {
        const v = std.fmt.parseInt(u64, s[0 .. s.len - 1], 10) catch return TcErr.InvalidConfig;
        return v * 3600 * 1000;
    }
    return std.fmt.parseInt(u64, s, 10) catch return TcErr.InvalidConfig;
}

/// Format a byte count into a human-readable Docker size string (e.g. `"512MiB"`, `"2GiB"`).
pub fn formatByteSize(alloc: std.mem.Allocator, bytes: u64): ([]u8)! {
    if (bytes >= GIB && (bytes % GIB) == 0) {
        return std.fmt.allocPrint(alloc, "{d}GiB", .{bytes / GIB});
    }
    if (bytes >= MIB && (bytes % MIB) == 0) {
        return std.fmt.allocPrint(alloc, "{d}MiB", .{bytes / MIB});
    }
    if (bytes >= KIB && (bytes % KIB) == 0) {
        return std.fmt.allocPrint(alloc, "{d}KiB", .{bytes / KIB});
    }
    return std.fmt.allocPrint(alloc, "{d}B", .{bytes});
}

/// Validate a `ResourceLimits` struct against Docker Engine minimum constraints.
pub fn validateResourceLimits(limits: ResourceLimits): !void {
    if (mem := limits.memory_bytes) {
        if (mem > 0 && @as(u64, @intCast(mem)) < MIN_DOCKER_MEMORY_BYTES) {
            return TcErr.InvalidConfig;
        }
    }
    if (nc := limits.nano_cpus) {
        if (nc < 0) return TcErr.InvalidConfig;
    }
    if (pl := limits.pids_limit) {
        if (pl < -1) return TcErr.InvalidConfig;
    }
}

/// Construct a `ResourceLimits` from human-readable strings (e.g. `memory="512m"`, `cpus=1.5`).
pub fn buildResourceLimitsFromStrings(memory_str: ([]const u8)?, cpus: f64?, pids_limit: i64?): ResourceLimits! {
    let lim = ResourceLimits.init();
    if (ms := memory_str) {
        const bytes = parseMemoryBytes(ms)?;
        lim.memory_bytes = @intCast(bytes);
    }
    if (c := cpus) {
        * = lim.withCpus(c);
    }
    if (p := pids_limit) {
        * = lim.withPidsLimit(p);
    }
    validateResourceLimits(lim)?;
    return lim;
}

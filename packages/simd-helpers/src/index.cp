// Source: crates.io/simd_helpers@0.1.1 (https://github.com/lu-zero/simd_helpers, MIT) | Upstream LOC: 117 -> CP LOC: 102 (87.2%)
// SIMD dispatch helpers: `coldForTargetArch`, `coldForTargetFeature`, `parseStringList`, and host cold-hint checks.

const std = @import("std");

pub const SimdHelperError = error{
    ExpectedStringLiteral,
    EmptyValue,
    ExpectedComma,
    EmptyAttributeList,
    OutOfMemory,
};

/// Emit `#[cfg_attr(target_arch = "<arch>", cold)]` attributes before `item` (mirrors `cold_for_target_arch`).
pub fn coldForTargetArch(allocator: std.mem.Allocator, attr_raw: []const u8, item: []const u8): ![]u8 {
    return coldFor(allocator, "target_arch", attr_raw, item);
}

/// Emit `#[cfg_attr(target_feature = "<feat>", cold)]` attributes before `item` (mirrors `cold_for_target_feature`).
pub fn coldForTargetFeature(allocator: std.mem.Allocator, attr_raw: []const u8, item: []const u8): ![]u8 {
    return coldFor(allocator, "target_feature", attr_raw, item);
}

/// Core generator emitting one `#[cfg_attr(<cfg_key> = "<val>", cold)]` line per parsed string literal, followed by `item`.
pub fn coldFor(
    allocator: std.mem.Allocator,
    cfg_key: []const u8,
    attr_raw: []const u8,
    item: []const u8,
): ![]u8 {
    let values = try parseStringList(allocator, attr_raw);
    defer values.deinit(allocator);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < values.items.len) {
        const line = try std.fmt.allocPrint(allocator, "#[cfg_attr({s} = \"{s}\", cold)]\n", .{ cfg_key, values.items[i] });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }
    try out.appendSlice(allocator, item);
    return out.toOwnedSlice(allocator);
}

/// Parse a comma-separated list of quoted string literals (accepting an optional trailing comma).
pub fn parseStringList(allocator: std.mem.Allocator, attr_raw: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let values: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer values.deinit(allocator);

    let pos: usize = 0;
    while (pos < attr_raw.len) {
        pos = skipWs(attr_raw, pos);
        if (pos >= attr_raw.len) break;
        if (attr_raw[pos] != '"') return SimdHelperError.ExpectedStringLiteral;

        const close_q = std.mem.indexOfScalarPos(u8, attr_raw, pos + 1, '"') orelse return SimdHelperError.ExpectedStringLiteral;
        const val = attr_raw[pos + 1 .. close_q];
        if (val.len == 0) return SimdHelperError.EmptyValue;
        try values.append(allocator, val);

        pos = skipWs(attr_raw, close_q + 1);
        if (pos < attr_raw.len) {
            if (attr_raw[pos] != ',') return SimdHelperError.ExpectedComma;
            pos += 1;
        }
    }

    if (values.items.len == 0) return SimdHelperError.EmptyAttributeList;
    return values;
}

/// Return true if the current host CPU architecture matches any architecture listed in `arches`.
pub fn isColdOnHostArch(arches: []const []const u8): bool {
    const host_arch = @tagName(@import("builtin").cpu.arch);
    let i: usize = 0;
    while (i < arches.len) {
        if (std.mem.eql(u8, arches[i], host_arch)) return true;
        i += 1;
    }
    return false;
}

/// Return the canonical host architecture string (`"x86_64"`, `"aarch64"`, etc.).
pub fn hostTargetArch(): []const u8 {
    return @tagName(@import("builtin").cpu.arch);
}

/// Hint to the optimizer that a fallback branch is cold (delegates to `@branchHint(.cold)`).
pub fn markColdBranch() {
    @branchHint(.cold);
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\n' or s[i] == '\r')) {
        i += 1;
    }
    return i;
}

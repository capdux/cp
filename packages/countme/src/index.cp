// Source: crates.io/countme@3.0.1 (https://github.com/matklad/countme, MIT OR Apache-2.0) | Upstream LOC: 368 -> CP LOC: 424 (115.2%)
// A library to quickly get the live/total/max counts of allocated instances.
const std = @import("std");
import * as imp from "./imp.cp";

pub const Counts = imp.Counts;
pub const Entry = imp.Entry;

/// Store this inside your struct as `_c: Count(Self)`.
/// Call `deinit()` (or `defer x._c.deinit();`) when the owning instance is destroyed.
pub fn Count(comptime T: type) -> type {
    return struct {
        const Self = @This();
        /// Marker keeping `T` bound to this counter type.
        _marker: [0]u8 = .{},

        /// Create new `Count`, incrementing the corresponding count if enabled.
        pub static fn new() -> Self {
            imp.inc(T);
            return Self {};
        }

        /// Alias for `new()`, matching Rust `Default::default`.
        pub static fn default() -> Self {
            return Self.new();
        }

        /// Clone this token, incrementing the corresponding count.
        pub fn clone() -> Self {
            return Self.new();
        }

        /// Decrement the live count when the owning instance is dropped.
        pub fn deinit(*_) {
            imp.dec(T);
        }

        /// Read the current counts for `T`.
        pub static fn counts() -> Counts {
            return imp.get(T);
        }
    };
}

/// Enable or disable counting at runtime.
pub fn enable(yes: bool) {
    imp.enable(yes);
}

/// Returns whether counting is currently enabled at runtime.
pub fn isEnabled() -> bool {
    return imp.enabled();
}

/// Returns the counts for the `T` type.
pub fn get(comptime T: type) -> Counts {
    return imp.get(T);
}

/// Returns the counts for a type registered under `name`.
pub fn getByName(name: []const u8) -> Counts {
    return imp.getByName(name);
}

/// Reset counters for all tracked types to zero.
pub fn reset() {
    imp.resetAll();
}

/// Reset counters for a specific type `T` to zero.
pub fn resetType(comptime T: type) {
    imp.resetType(T);
}

/// Reset and remove all registered type slots (useful between isolated test runs).
pub fn clear() {
    imp.clearRegistry();
}

/// Format an integer with `_` thousands separators (e.g. `1_234_567`).
fn formatSep(n_in: usize, buf: *[32]u8) -> []const u8 {
    let n = n_in;
    let pos: usize = buf.len;
    let digits_in_group: usize = 0;

    if (n == 0) {
        pos -= 1;
        buf[pos] = '0';
        return buf[pos..];
    }

    while (n > 0) {
        if (digits_in_group == 3) {
            pos -= 1;
            buf[pos] = '_';
            digits_in_group = 0;
        }
        pos -= 1;
        buf[pos] = @intCast('0' + (n % 10));
        n /= 10;
        digits_in_group += 1;
    }

    return buf[pos..];
}

fn writePaddedRight(list: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: []const u8, width: usize) -> !void {
    if (text.len < width) {
        try list.appendNTimes(alloc, ' ', width - text.len);
    }
    try list.appendSlice(alloc, text);
}

fn writePaddedLeft(list: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: []const u8, width: usize) -> !void {
    try list.appendSlice(alloc, text);
    if (text.len < width) {
        try list.appendNTimes(alloc, ' ', width - text.len);
    }
}

/// A collection of counts for all tracked types.
pub struct AllCounts {
    entries: []Entry,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.entries); }
        _.entries = &.{};
    }

    pub fn isEmpty() -> bool {
        return _.entries.len == 0;
    }

    pub fn len() -> usize {
        return _.entries.len;
    }

    pub fn find(name: []const u8) -> Counts? {
        for (entry of _.entries) {
            if (std.mem.eql(u8, entry.name, name)) {
                return entry.counts;
            }
        }
        return null;
    }

    /// Format the table matching upstream `fmt::Display for AllCounts`.
    pub fn toString(alloc: std.mem.Allocator) -> ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        if (_.entries.len == 0) {
            try out.appendSlice(alloc, "all counts are zero\n");
            return out.toOwnedSlice(alloc);
        }

        let max_width: usize = 0;
        for (entry of _.entries) {
            if (entry.name.len > max_width) {
                max_width = entry.name.len;
            }
        }

        let buf_total: [32]u8 = undefined;
        let buf_max: [32]u8 = undefined;
        let buf_live: [32]u8 = undefined;

        for (entry of _.entries) {
            try writePaddedLeft(&out, alloc, entry.name, max_width);
            try out.appendSlice(alloc, "  ");
            try writePaddedRight(&out, alloc, formatSep(entry.counts.total, &buf_total), 12);
            try out.append(alloc, ' ');
            try writePaddedRight(&out, alloc, formatSep(entry.counts.max_live, &buf_max), 12);
            try out.append(alloc, ' ');
            try writePaddedRight(&out, alloc, formatSep(entry.counts.live, &buf_live), 12);
            try out.append(alloc, '\n');
        }

        try writePaddedLeft(&out, alloc, "", max_width);
        try out.appendSlice(alloc, "  ");
        try writePaddedRight(&out, alloc, "total", 12);
        try out.append(alloc, ' ');
        try writePaddedRight(&out, alloc, "max_live", 12);
        try out.append(alloc, ' ');
        try writePaddedRight(&out, alloc, "live", 12);
        try out.append(alloc, '\n');

        return out.toOwnedSlice(alloc);
    }
}

/// Returns a sorted collection of counts for all tracked types.
pub fn getAll(alloc: std.mem.Allocator) -> !AllCounts {
    const entries = try imp.collectAll(alloc);
    return AllCounts {
        entries: entries,
        alloc: alloc,
    };
}

/// Snake-case alias matching upstream `countme::get_all`.
pub fn get_all(alloc: std.mem.Allocator) -> !AllCounts {
    return getAll(alloc);
}

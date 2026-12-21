// Source: npm/marky@1.3.0 (https://github.com/nolanlawson/marky, Apache-2.0) | Upstream LOC: 121 -> CP LOC: 120 (99.2%)

const std = @import("std");
import { osMonotonicNs, PerfClock } from "cap:perf";

pub error MarkyError {
    EmptyName,
    UnknownMark,
}

pub struct PerformanceEntry {
    startTime: f64,
    name: []const u8,
    duration: f64,
    entryType: []const u8 = "measure",
}

/// High-resolution performance timer mirroring `marky` (`mark`, `stop`, `getEntries`, `clear`).
pub struct Marky {
    alloc: std.mem.Allocator,
    clock: PerfClock,
    load_ns: u64,
    marks: std.StringHashMapUnmanaged(f64) = .{},
    entries: std.ArrayList(PerformanceEntry) = .empty,

    pub static fn init(alloc: std.mem.Allocator): Marky {
        const now_ns = osMonotonicNs();
        return Marky{
            alloc: alloc,
            clock: PerfClock.monotonic(),
            load_ns: now_ns,
        };
    }

    pub static fn initWithClock(alloc: std.mem.Allocator, clock: PerfClock): Marky {
        let clk = clock;
        const start_ns = clk.nowNs();
        return Marky{
            alloc: alloc,
            clock: clk,
            load_ns: start_ns,
        };
    }

    pub fn deinit(*_) {
        _.clear();
        _.marks.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    fn nowMs(*_): f64 {
        const cur_ns = _.clock.nowNs();
        const delta: u64 = if (cur_ns >= _.load_ns) cur_ns - _.load_ns else 0;
        return @as(f64, @floatFromInt(delta)) / 1_000_000.0;
    }

    fn checkName(name: []const u8): !void {
        if (name.len == 0) {
            return MarkyError.EmptyName;
        }
    }

    /// Binary-search insertion keeping `entries` sorted by `startTime` ascending.
    fn insertSorted(*_, item: PerformanceEntry): !void {
        let low: usize = 0;
        let high: usize = _.entries.items.len;
        while (low < high) {
            const mid: usize = (low + high) >> 1;
            if (_.entries.items[mid].startTime < item.startTime) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        try _.entries.insert(_.alloc, low, item);
    }

    pub fn mark(*_, name: []const u8): !void {
        try checkName(name);
        const start_time = _.nowMs();
        const gop = try _.marks.getOrPut(_.alloc, name);
        if (!gop.found_existing) {
            gop.key_ptr.* = try unsafe { _.alloc.dupe(u8, name) };
        }
        gop.value_ptr.* = start_time;
    }

    pub fn stop(*_, name: []const u8): !PerformanceEntry {
        try checkName(name);
        const end_time = _.nowMs();
        const start_time = _.marks.get(name) ?? return MarkyError.UnknownMark;
        const owned_name = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(owned_name); } }

        const entry = PerformanceEntry{
            startTime: start_time,
            name: owned_name,
            duration: end_time - start_time,
            entryType: "measure",
        };
        try _.insertSorted(entry);
        return entry;
    }

    pub fn getEntries(): []const PerformanceEntry {
        return _.entries.items;
    }

    pub fn clear(*_) {
        let it = _.marks.keyIterator();
        while (k := it.next()) {
            unsafe { _.alloc.free(k.*); }
        }
        _.marks.clearRetainingCapacity();
        for (entry of _.entries.items) {
            unsafe { _.alloc.free(entry.name); }
        }
        _.entries.clearRetainingCapacity();
    }
}

// tikv_jemalloc_ctl::metrics_exporter — Prometheus/OpenMetrics exporter, memory pressure & rolling history
const std = @import("std");
import { StatsSnapshot } from "./stats.cp";

/// Memory pressure level derived from resident/allocated usage against a configured budget.
pub const MemoryPressureLevel = enum {
    Normal,
    Elevated,
    High,
    Critical,

    pub fn label(): []const u8 {
        return switch (_) {
            .Normal => "normal",
            .Elevated => "elevated",
            .High => "high",
            .Critical => "critical",
        };
    }
};

/// Memory budget policy for triggering proactive jemalloc arena purges / decay.
pub struct MemoryBudgetPolicy {
    pub soft_limit_bytes: usize,
    pub hard_limit_bytes: usize,
    pub warn_fragmentation_ratio: f64 = 0.25,

    pub static fn init(soft_limit_bytes: usize, hard_limit_bytes: usize): MemoryBudgetPolicy {
        return .{
            .soft_limit_bytes = soft_limit_bytes,
            .hard_limit_bytes = hard_limit_bytes,
            .warn_fragmentation_ratio = 0.25,
        };
    }

    pub fn evaluate(snap: StatsSnapshot): MemoryPressureLevel {
        if (_.hard_limit_bytes > 0 and snap.resident >= _.hard_limit_bytes) return .Critical;
        if (_.soft_limit_bytes > 0 and snap.resident >= _.soft_limit_bytes) return .High;
        if (_.soft_limit_bytes > 0 and snap.resident * 4 >= _.soft_limit_bytes * 3) return .Elevated;
        return .Normal;
    }

    pub fn shouldTriggerPurge(snap: StatsSnapshot): bool {
        const lvl = _.evaluate(snap);
        if (lvl == .High or lvl == .Critical) return true;
        return snap.internalFragmentation() >= _.warn_fragmentation_ratio;
    }
}

/// Export a `StatsSnapshot` in Prometheus / OpenMetrics text exposition format.
pub fn exportPrometheusMetrics(allocator: std.mem.Allocator, prefix: []const u8, snap: StatsSnapshot): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        \\# TYPE {s}_allocated_bytes gauge
        \\{s}_allocated_bytes {d}
        \\# TYPE {s}_active_bytes gauge
        \\{s}_active_bytes {d}
        \\# TYPE {s}_metadata_bytes gauge
        \\{s}_metadata_bytes {d}
        \\# TYPE {s}_resident_bytes gauge
        \\{s}_resident_bytes {d}
        \\# TYPE {s}_mapped_bytes gauge
        \\{s}_mapped_bytes {d}
        \\# TYPE {s}_retained_bytes gauge
        \\{s}_retained_bytes {d}
        \\
        ,
        .{
            prefix, prefix, snap.allocated,
            prefix, prefix, snap.active,
            prefix, prefix, snap.metadata,
            prefix, prefix, snap.resident,
            prefix, prefix, snap.mapped,
            prefix, prefix, snap.retained,
        },
    );
}

/// Bounded ring buffer of historical `StatsSnapshot` samples for peak & average memory tracking.
pub struct StatsHistoryRing {
    pub samples: std.ArrayList(StatsSnapshot),
    pub max_samples: usize,

    pub static fn init(max_samples: usize): StatsHistoryRing {
        return .{
            .samples = .empty,
            .max_samples = if (max_samples == 0) 16 else max_samples,
        };
    }

    pub fn push(*_, allocator: std.mem.Allocator, snap: StatsSnapshot): !void {
        if (_.samples.items.len >= _.max_samples) {
            * = _.samples.orderedRemove(0);
        }
        try _.samples.append(allocator, snap);
    }

    pub fn peakAllocated(): usize {
        let peak: usize = 0;
        for (s of _.samples.items) {
            if (s.allocated > peak) peak = s.allocated;
        }
        return peak;
    }

    pub fn peakResident(): usize {
        let peak: usize = 0;
        for (s of _.samples.items) {
            if (s.resident > peak) peak = s.resident;
        }
        return peak;
    }

    pub fn avgAllocated(): usize {
        if (_.samples.items.len == 0) return 0;
        let sum: u64 = 0;
        for (s of _.samples.items) sum += @as(u64, s.allocated);
        return @intCast(sum / @as(u64, _.samples.items.len));
    }

    pub fn len(): usize {
        return _.samples.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.samples.deinit(allocator);
    }
}

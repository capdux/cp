// packages/metrics-exporter-prometheus/src/registry.cp
// Generational atomic metric storage & idle recency tracking for counters, gauges, and histograms.
const std = @import("std");
import mutexMod from "cap:sync/mutex";
const Mutex = mutexMod.Mutex;
import { LabelSet, MetricKindMask } from "./common.cp";
import { TimestampedSample } from "./distribution.cp";

pub struct CounterEntry {
    pub name: []u8,
    pub labels: LabelSet,
    pub canonical_key: []u8,
    pub value: u64 = 0,
    pub generation: u64 = 1,
    pub last_seen_gen: u64 = 0,
    pub last_updated_ns: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.labels.deinit();
        unsafe { alloc.free(_.canonical_key); }
    }
}

pub struct GaugeEntry {
    pub name: []u8,
    pub labels: LabelSet,
    pub canonical_key: []u8,
    pub value: f64 = 0.0,
    pub generation: u64 = 1,
    pub last_seen_gen: u64 = 0,
    pub last_updated_ns: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.labels.deinit();
        unsafe { alloc.free(_.canonical_key); }
    }
}

pub struct HistogramEntry {
    pub name: []u8,
    pub labels: LabelSet,
    pub canonical_key: []u8,
    pub pending_samples: std.ArrayList(TimestampedSample),
    pub generation: u64 = 1,
    pub last_seen_gen: u64 = 0,
    pub last_updated_ns: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.labels.deinit();
        unsafe { alloc.free(_.canonical_key); }
        _.pending_samples.deinit(alloc);
    }
}

fn makeSeriesKey(alloc: std.mem.Allocator, name: []const u8, labels: *const LabelSet): ![]u8 {
    const lk = labels.canonicalKey(alloc)?;
    defer { unsafe { alloc.free(lk); } }
    let out = unsafe { alloc.alloc(u8, name.len + 1 + lk.len) }?;
    @memcpy(out[0..name.len], name);
    out[name.len] = '\x1F';
    @memcpy(out[name.len + 1 ..], lk);
    return out;
}

/// Thread-safe generational storage for counters, gauges, and buffered histogram samples.
pub struct GenerationalRegistry {
    mutex: Mutex = .{},
    pub counters: std.ArrayList(CounterEntry),
    pub gauges: std.ArrayList(GaugeEntry),
    pub histograms: std.ArrayList(HistogramEntry),
    pub idle_timeout_ns: u64? = null,
    pub recency_mask: MetricKindMask = MetricKindMask.NONE,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): GenerationalRegistry {
        return GenerationalRegistry{
            .counters = .empty,
            .gauges = .empty,
            .histograms = .empty,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (*c of _.counters.items) c.deinit(_.alloc);
        _.counters.deinit(_.alloc);
        for (*g of _.gauges.items) g.deinit(_.alloc);
        _.gauges.deinit(_.alloc);
        for (*h of _.histograms.items) h.deinit(_.alloc);
        _.histograms.deinit(_.alloc);
    }

    pub fn incrementCounter(*_, name: []const u8, labels: *const LabelSet, delta: u64, now_ns: u64): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        const ck = makeSeriesKey(_.alloc, name, labels)?;
        for (*c of _.counters.items) {
            if (std.mem.eql(u8, c.canonical_key, ck)) {
                unsafe { _.alloc.free(ck); }
                c.value +|= delta;
                c.generation +|= 1;
                c.last_updated_ns = now_ns;
                return;
            }
        }
        const nd = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(nd); } }
        let lc = labels.clone(_.alloc)?;
        errdefer lc.deinit();
        _.counters.append(_.alloc, CounterEntry{
            .name = nd,
            .labels = lc,
            .canonical_key = ck,
            .value = delta,
            .generation = 1,
            .last_updated_ns = now_ns,
        })?;
    }

    pub fn absoluteCounter(*_, name: []const u8, labels: *const LabelSet, val: u64, now_ns: u64): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        const ck = makeSeriesKey(_.alloc, name, labels)?;
        for (*c of _.counters.items) {
            if (std.mem.eql(u8, c.canonical_key, ck)) {
                unsafe { _.alloc.free(ck); }
                if (val > c.value) c.value = val;
                c.generation +|= 1;
                c.last_updated_ns = now_ns;
                return;
            }
        }
        const nd = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(nd); } }
        let lc = labels.clone(_.alloc)?;
        errdefer lc.deinit();
        _.counters.append(_.alloc, CounterEntry{
            .name = nd,
            .labels = lc,
            .canonical_key = ck,
            .value = val,
            .generation = 1,
            .last_updated_ns = now_ns,
        })?;
    }

    pub fn setGauge(*_, name: []const u8, labels: *const LabelSet, val: f64, now_ns: u64): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        const ck = makeSeriesKey(_.alloc, name, labels)?;
        for (*g of _.gauges.items) {
            if (std.mem.eql(u8, g.canonical_key, ck)) {
                unsafe { _.alloc.free(ck); }
                g.value = val;
                g.generation +|= 1;
                g.last_updated_ns = now_ns;
                return;
            }
        }
        const nd = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(nd); } }
        let lc = labels.clone(_.alloc)?;
        errdefer lc.deinit();
        _.gauges.append(_.alloc, GaugeEntry{
            .name = nd,
            .labels = lc,
            .canonical_key = ck,
            .value = val,
            .generation = 1,
            .last_updated_ns = now_ns,
        })?;
    }

    pub fn incrementGauge(*_, name: []const u8, labels: *const LabelSet, delta: f64, now_ns: u64): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        const ck = makeSeriesKey(_.alloc, name, labels)?;
        for (*g of _.gauges.items) {
            if (std.mem.eql(u8, g.canonical_key, ck)) {
                unsafe { _.alloc.free(ck); }
                g.value += delta;
                g.generation +|= 1;
                g.last_updated_ns = now_ns;
                return;
            }
        }
        const nd = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(nd); } }
        let lc = labels.clone(_.alloc)?;
        errdefer lc.deinit();
        _.gauges.append(_.alloc, GaugeEntry{
            .name = nd,
            .labels = lc,
            .canonical_key = ck,
            .value = delta,
            .generation = 1,
            .last_updated_ns = now_ns,
        })?;
    }

    pub fn recordHistogram(*_, name: []const u8, labels: *const LabelSet, val: f64, now_ns: u64): !void {
        _.mutex.lock();
        defer _.mutex.unlock();
        const ck = makeSeriesKey(_.alloc, name, labels)?;
        for (*h of _.histograms.items) {
            if (std.mem.eql(u8, h.canonical_key, ck)) {
                unsafe { _.alloc.free(ck); }
                h.pending_samples.append(_.alloc, TimestampedSample{ .value = val, .timestamp_ns = now_ns })?;
                h.generation +|= 1;
                h.last_updated_ns = now_ns;
                return;
            }
        }
        const nd = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(nd); } }
        let lc = labels.clone(_.alloc)?;
        errdefer lc.deinit();
        let entry = HistogramEntry{
            .name = nd,
            .labels = lc,
            .canonical_key = ck,
            .pending_samples = .empty,
            .generation = 1,
            .last_updated_ns = now_ns,
        };
        errdefer entry.deinit(_.alloc);
        entry.pending_samples.append(_.alloc, TimestampedSample{ .value = val, .timestamp_ns = now_ns })?;
        _.histograms.append(_.alloc, entry)?;
    }

    /// Evict idle metrics whose age exceeds `idle_timeout_ns` (respecting `recency_mask`).
    pub fn evictIdle(*_, now_ns: u64): usize {
        const timeout = _.idle_timeout_ns orelse return 0;
        _.mutex.lock();
        defer _.mutex.unlock();
        let evicted: usize = 0;

        if (_.recency_mask.contains(MetricKindMask.COUNTER)) {
            let i: usize = 0;
            while (i < _.counters.items.len) {
                if (now_ns > _.counters.items[i].last_updated_ns and
                    (now_ns - _.counters.items[i].last_updated_ns) >= timeout)
                {
                    let rem = _.counters.orderedRemove(i);
                    rem.deinit(_.alloc);
                    evicted += 1;
                } else {
                    i += 1;
                }
            }
        }

        if (_.recency_mask.contains(MetricKindMask.GAUGE)) {
            let i: usize = 0;
            while (i < _.gauges.items.len) {
                if (now_ns > _.gauges.items[i].last_updated_ns and
                    (now_ns - _.gauges.items[i].last_updated_ns) >= timeout)
                {
                    let rem = _.gauges.orderedRemove(i);
                    rem.deinit(_.alloc);
                    evicted += 1;
                } else {
                    i += 1;
                }
            }
        }

        return evicted;
    }

    pub fn lock(*_) {
        _.mutex.lock();
    }

    pub fn unlock(*_) {
        _.mutex.unlock();
    }
}

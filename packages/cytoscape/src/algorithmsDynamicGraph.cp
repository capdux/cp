// Cytoscape Temporal & Dynamic Graph Analysis:
// Time-Interval Edge Filtering, Earliest-Arrival Temporal Shortest Path, Temporal Reachability, and Burstiness
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";

pub struct TemporalEdge {
    pub source: usize,
    pub target: usize,
    pub startTime: f64,
    pub duration: f64 = 0.0,
    pub edgeIdx: usize = NO_ELEM,
}

pub struct TemporalGraph {
    pub events: ManagedVec<TemporalEdge> = ManagedVec<TemporalEdge>.init(std.heap.page_allocator),

    pub static fn init(): TemporalGraph {
        return TemporalGraph{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.events.deinit();
    }

    pub fn addEvent(*_, allocator: std.mem.Allocator, ev: TemporalEdge): !void {
        if (_.events.capacity() == 0) _.events.alloc = allocator;
        try _.events.push(ev);
    }

    /// Sort temporal edge events chronologically by `startTime`.
    pub fn sortChronologically(*_) {
        let i: usize = 1;
        while (i < _.events.items.len) {
            const cur = _.events.items[i];
            let j = i;
            while (j > 0 && _.events.items[j - 1].startTime > cur.startTime) {
                _.events.items[j] = _.events.items[j - 1];
                j -= 1;
            }
            _.events.items[j] = cur;
            i += 1;
        }
    }

    /// Extract active edges from `store` whose `timestamp` (or `startTime`..`endTime`) falls inside `[tMin, tMax]`.
    pub static fn fromGraphStore(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !TemporalGraph {
        let tg = TemporalGraph.init();
        errdefer tg.deinit(allocator);
        for (idx of scope.ids.items) {
            if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
            const e = &store.elements.items[idx];
            if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
            const t = e.data.getFloat("timestamp") orelse (e.data.getFloat("startTime") orelse 0.0);
            const dur = e.data.getFloat("duration") orelse 0.0;
            try tg.addEvent(allocator, TemporalEdge{
                source: e.sourceIdx,
                target: e.targetIdx,
                startTime: t,
                duration: dur,
                edgeIdx: idx,
            });
        }
        tg.sortChronologically();
        return tg;
    }

    /// Return a `Collection` of edges active within `[tStart, tEnd]` and their incident nodes.
    pub fn snapshotWindow(allocator: std.mem.Allocator, tStart: f64, tEnd: f64): !Collection {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        for (ev of _.events.items) {
            const evEnd = ev.startTime + ev.duration;
            if (ev.startTime <= tEnd && evEnd >= tStart) {
                if (ev.edgeIdx != NO_ELEM) * = try col.addIndex(allocator, ev.edgeIdx);
                * = try col.addIndex(allocator, ev.source);
                * = try col.addIndex(allocator, ev.target);
            }
        }
        return col;
    }

    /// Earliest-Arrival Temporal Shortest Path (Wu et al. one-pass chronological scan, O(|E_T|)).
    pub fn earliestArrival(
        allocator: std.mem.Allocator,
        numElements: usize,
        sourceIdx: usize,
        startTime: f64,
        endTime: f64,
    ): ![]f64 {
        let arrival = try unsafe { allocator.alloc(f64, numElements) };
        @memset(arrival, std.math.inf(f64));
        if (sourceIdx >= numElements) return arrival;
        arrival[sourceIdx] = startTime;

        for (ev of _.events.items) {
            if (ev.startTime < startTime) continue;
            if (ev.startTime + ev.duration > endTime) continue;
            if (ev.source < numElements && ev.target < numElements) {
                if (arrival[ev.source] <= ev.startTime) {
                    const arrT = ev.startTime + ev.duration;
                    if (arrT < arrival[ev.target]) {
                        arrival[ev.target] = arrT;
                    }
                }
            }
        }
        return arrival;
    }

    /// Goh-Barabasi burstiness parameter B = (sigma - mu) / (sigma + mu) in [-1, 1] of inter-event times.
    pub fn burstiness(): f64 {
        if (_.events.items.len < 3) return 0.0;
        const m = _.events.items.len - 1;
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < m) {
            const dt = _.events.items[i + 1].startTime - _.events.items[i].startTime;
            sum += if (dt > 0.0) dt else 0.0;
            i += 1;
        }
        const mean = sum / @as(f64, @floatFromInt(m));
        let varSum: f64 = 0.0;
        i = 0;
        while (i < m) {
            const dt = @max(_.events.items[i + 1].startTime - _.events.items[i].startTime, 0.0);
            const diff = dt - mean;
            varSum += diff * diff;
            i += 1;
        }
        const sigma = @sqrt(varSum / @as(f64, @floatFromInt(m)));
        const denom = sigma + mean;
        if (denom <= 1e-12) return 0.0;
        return (sigma - mean) / denom;
    }
}

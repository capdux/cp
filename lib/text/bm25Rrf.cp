// Source: cp/lib/bm25/rrf.cp (Reciprocal Rank Fusion for Hybrid Search)
const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";
import { Bm25Hit, sortAndTruncateHits } from "./bm25.cp";

pub struct RankedDoc {
    doc_id: u64,
    rank: usize,
}

pub fn rrfFuse(
    alloc: std.mem.Allocator,
    lists: []const []const RankedDoc,
    weights: []const f64,
    k: f64,
    top_k: usize,
): ![]Bm25Hit {
    if (top_k == 0 or lists.len == 0) {
        return unsafe { alloc.alloc(Bm25Hit, 0) } catch return error.OutOfMemory;
    }

    let scores = ManagedAutoMap<u64, f64>.init(alloc);
    defer scores.deinit();

    let idx: usize = 0;
    for (list of lists) {
        const w = if (idx < weights.len) weights[idx] else 1.0;
        for (item of list) {
            const denom = k + @as(f64, @floatFromInt(item.rank));
            if (denom <= 0.0) {
                continue;
            }
            const contrib = w / denom;
            if (sp := scores.getPtr(item.doc_id)) {
                sp.* += contrib;
            } else {
                scores.put(item.doc_id, contrib) catch return error.OutOfMemory;
            }
        }
        idx += 1;
    }

    let hits = ManagedVec<Bm25Hit>.init(alloc);
    defer hits.deinit();

    let slot: usize = 0;
    while (slot < scores.slotCount()) : (slot += 1) {
        if (!scores.isOccupied(slot)) continue;
        hits.push(Bm25Hit{
            .doc_id = scores.keyAt(slot),
            .score = scores.valueAt(slot),
        }) catch return error.OutOfMemory;
    }

    return sortAndTruncateHits(alloc, &hits, top_k);
}

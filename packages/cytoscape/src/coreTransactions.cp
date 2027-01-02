// Cytoscape Graph Integrity Validator, Snapshots, and Transactional Batch Mutations
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore, NO_ELEM } from "./element.cp";
import { Point } from "./math.cp";
import { isFiniteF64 } from "./util.cp";

pub enum ValidationIssueKind {
    DanglingSource,
    DanglingTarget,
    RemovedEndpoint,
    InvalidPosition,
    CompoundCycle,
    SelfParent,
    EmptyId,
}

pub struct GraphValidationIssue {
    pub elemIdx: usize,
    pub kind: ValidationIssueKind,
}

pub struct GraphValidationReport {
    pub issues: ManagedVec<GraphValidationIssue> = ManagedVec<GraphValidationIssue>.init(std.heap.page_allocator),

    pub static fn init(): GraphValidationReport {
        return GraphValidationReport{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.issues.deinit();
    }

    pub fn isHealthy(): bool {
        return _.issues.items.len == 0;
    }
}

/// Audit a `GraphStore` for structural integrity (dangling edges, NaN positions, compound cycles, empty IDs).
pub fn validateGraphStore(allocator: std.mem.Allocator, store: *const GraphStore): !GraphValidationReport {
    let report = GraphValidationReport{
        issues: ManagedVec<GraphValidationIssue>.init(allocator),
    };
    errdefer report.deinit(allocator);

    const n = store.elements.items.len;
    let i: usize = 0;
    while (i < n) {
        const elem = &store.elements.items[i];
        if (elem.removed) {
            i += 1;
            continue;
        }
        if (elem.id.len == 0) {
            try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.EmptyId });
        }
        if (elem.isNode()) {
            if (!isFiniteF64(elem.position.x) || !isFiniteF64(elem.position.y)) {
                try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.InvalidPosition });
            }
            if (elem.parentIdx == i) {
                try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.SelfParent });
            } else if (elem.parentIdx != NO_ELEM) {
                // Walk ancestor chain to detect cycles
                let cur = elem.parentIdx;
                let steps: usize = 0;
                while (cur != NO_ELEM && steps <= n) {
                    if (cur == i) {
                        try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.CompoundCycle });
                        break;
                    }
                    if (cur >= n) break;
                    cur = store.elements.items[cur].parentIdx;
                    steps += 1;
                }
            }
        } else {
            if (elem.sourceIdx == NO_ELEM || elem.sourceIdx >= n) {
                try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.DanglingSource });
            } else if (store.elements.items[elem.sourceIdx].removed) {
                try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.RemovedEndpoint });
            }
            if (elem.targetIdx == NO_ELEM || elem.targetIdx >= n) {
                try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.DanglingTarget });
            } else if (store.elements.items[elem.targetIdx].removed) {
                try report.issues.push(GraphValidationIssue{ elemIdx: i, kind: ValidationIssueKind.RemovedEndpoint });
            }
        }
        i += 1;
    }
    return report;
}

/// Position & selection snapshot of all nodes for instant layout rollback / A-B comparison.
pub struct PositionSnapshotEntry {
    pub elemIdx: usize,
    pub position: Point,
    pub selected: bool,
    pub locked: bool,
}

pub struct GraphSnapshot {
    pub entries: ManagedVec<PositionSnapshotEntry> = ManagedVec<PositionSnapshotEntry>.init(std.heap.page_allocator),
    pub label: []u8 = "",

    pub static fn capture(allocator: std.mem.Allocator, store: *const GraphStore, label: []const u8): !GraphSnapshot {
        let snap = GraphSnapshot{
            entries: ManagedVec<PositionSnapshotEntry>.init(allocator),
            label: try unsafe { allocator.dupe(u8, label) },
        };
        errdefer snap.deinit(allocator);

        let i: usize = 0;
        while (i < store.elements.items.len) {
            const elem = &store.elements.items[i];
            if (!elem.removed && elem.isNode()) {
                try snap.entries.push(PositionSnapshotEntry{
                    elemIdx: i,
                    position: elem.position,
                    selected: elem.selected,
                    locked: elem.locked,
                });
            }
            i += 1;
        }
        return snap;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit();
        if (_.label.len > 0) unsafe { allocator.free(_.label); }
        _.label = "";
    }

    pub fn restore(store: *GraphStore): usize {
        let restored: usize = 0;
        for (e of _.entries.items) {
            if (e.elemIdx < store.elements.items.len && !store.elements.items[e.elemIdx].removed) {
                store.elements.items[e.elemIdx].position = e.position;
                store.elements.items[e.elemIdx].selected = e.selected;
                store.elements.items[e.elemIdx].locked = e.locked;
                restored += 1;
            }
        }
        return restored;
    }

    /// Interpolate node positions smoothly between `this` snapshot and `target` snapshot at t in [0, 1].
    pub fn interpolateTo(store: *GraphStore, target: *const GraphSnapshot, t: f64) {
        const count = @min(_.entries.items.len, target.entries.items.len);
        let i: usize = 0;
        while (i < count) {
            const a = _.entries.items[i];
            const b = target.entries.items[i];
            if (a.elemIdx == b.elemIdx && a.elemIdx < store.elements.items.len) {
                store.elements.items[a.elemIdx].position = Point{
                    x: a.position.x + (b.position.x - a.position.x) * t,
                    y: a.position.y + (b.position.y - a.position.y) * t,
                };
            }
            i += 1;
        }
    }
}

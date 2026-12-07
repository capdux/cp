// gix-trace/src/tree.cp — Arena-based hierarchical tracing forest (`TreeNode`, `TreeEvent`, `TreeSpan`, `TreeArena`).
// Mirrors upstream `gix-trace/src/forest/tree/mod.rs`.

import { Vec } from "cap:collections";
import { Level, EventLevel } from "./level.cp";
import { Field, FieldSet } from "./field.cp";
import { CpuTime, SpanTimer, monotonicNowNs } from "./cpu.cp";
import { Tag } from "./tag.cp";

const std = @import("std");

/// Sentinel representing no parent node (top-level root).
pub const NO_PARENT: usize = std.math.maxInt(usize);

/// Discriminant for nodes stored inside `TreeArena`.
pub enum TreeNodeKind: u8 {
    Event = 0,
    Span = 1,
}

/// Error returned when expecting a `TreeEvent` or `TreeSpan` from a mismatched node.
pub enum TreeExpectError: u8 {
    ExpectedEvent = 1,
    ExpectedSpan = 2,
    InvalidNodeId = 3,
}

/// A leaf event recorded inside a span or at the forest root (`gix_trace::forest::tree::Event`).
pub struct TreeEvent {
    id: usize = 0,
    parent_id: usize = NO_PARENT,
    level: EventLevel = EventLevel.Info,
    target: []const u8 = "gix",
    msg: []const u8 = "",
    tag: Tag? = null,
    timestamp_ns: u64 = 0,
    fields: FieldSet = FieldSet.init(),

    pub static fn init(
        node_id: usize,
        parent: usize,
        lvl: EventLevel,
        tgt: []const u8,
        text: []const u8,
    ): TreeEvent {
        return TreeEvent {
            id: node_id,
            parent_id: parent,
            level: lvl,
            target: tgt,
            msg: text,
            tag: null,
            timestamp_ns: monotonicNowNs(),
            fields: FieldSet.init(),
        };
    }

    pub fn isRoot(): bool {
        return _.parent_id == NO_PARENT;
    }

    pub fn recordField(*_, field: Field) {
        * = _.fields.set(field);
    }
}

/// A hierarchical tracing span node containing child spans and events (`gix_trace::forest::tree::Span`).
pub struct TreeSpan {
    id: usize = 0,
    parent_id: usize = NO_PARENT,
    level: Level = Level.Coarse,
    target: []const u8 = "gix",
    name: []const u8 = "",
    tag: Tag? = null,
    timer: SpanTimer = SpanTimer.zeroed(),
    total_duration_ns: u64 = 0,
    inner_duration_ns: u64 = 0,
    cpu_time: CpuTime = CpuTime.zero(),
    closed: bool = false,
    fields: FieldSet = FieldSet.init(),
    first_child: usize = NO_PARENT,
    last_child: usize = NO_PARENT,
    child_count: usize = 0,

    pub static fn init(
        node_id: usize,
        parent: usize,
        lvl: Level,
        tgt: []const u8,
        span_name: []const u8,
    ): TreeSpan {
        return TreeSpan {
            id: node_id,
            parent_id: parent,
            level: lvl,
            target: tgt,
            name: span_name,
            tag: null,
            timer: SpanTimer.start(),
            total_duration_ns: 0,
            inner_duration_ns: 0,
            cpu_time: CpuTime.zero(),
            closed: false,
            fields: FieldSet.init(),
            first_child: NO_PARENT,
            last_child: NO_PARENT,
            child_count: 0,
        };
    }

    pub fn isRoot(): bool {
        return _.parent_id == NO_PARENT;
    }

    /// Return wall-clock time spent directly in this span (excluding child spans).
    pub fn baseDurationNs(): u64 {
        return _.total_duration_ns -| _.inner_duration_ns;
    }

    /// Close this span, latching final wall-clock and CPU timings.
    pub fn close(*_) {
        if (_.closed) return;
        _.timer.stop();
        _.total_duration_ns = _.timer.elapsedWallNs();
        _.cpu_time = _.timer.elapsedCpu();
        _.closed = true;
    }

    /// Close this span with explicit deterministic timings (useful for unit tests and replay).
    pub fn closeWithDuration(*_, wall_ns: u64, cpu: CpuTime) {
        _.total_duration_ns = wall_ns;
        _.cpu_time = cpu;
        _.closed = true;
    }

    pub fn recordField(*_, field: Field) {
        * = _.fields.set(field);
    }
}

/// Polymorphic node entry stored in `TreeArena` with intrusive sibling links.
pub struct TreeNode {
    kind: TreeNodeKind = TreeNodeKind.Event,
    next_sibling: usize = NO_PARENT,
    event: TreeEvent = TreeEvent {},
    span: TreeSpan = TreeSpan {},

    pub fn isEvent(): bool {
        return _.kind == TreeNodeKind.Event;
    }

    pub fn isSpan(): bool {
        return _.kind == TreeNodeKind.Span;
    }

    pub fn parentId(): usize {
        return if (_.kind == TreeNodeKind.Span) _.span.parent_id else _.event.parent_id;
    }

    pub fn nodeName(): []const u8 {
        return if (_.kind == TreeNodeKind.Span) _.span.name else _.event.msg;
    }

    pub fn target(): []const u8 {
        return if (_.kind == TreeNodeKind.Span) _.span.target else _.event.target;
    }
}

/// Summary statistics computed across a `TreeArena`.
pub struct TreeStats {
    total_nodes: usize = 0,
    span_count: usize = 0,
    event_count: usize = 0,
    root_count: usize = 0,
    max_depth: usize = 0,
    total_root_wall_ns: u64 = 0,
    total_root_cpu_ns: u64 = 0,
}

/// Arena owning all spans and events in a trace forest with O(1) parent/child linking.
pub struct TreeArena {
    nodes: Vec<TreeNode>,
    roots: Vec<usize>,
    span_count: usize = 0,
    event_count: usize = 0,

    pub static fn init(): TreeArena {
        return TreeArena {
            nodes: Vec<TreeNode>.init(),
            roots: Vec<usize>.init(),
            span_count: 0,
            event_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit();
        _.roots.deinit();
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.roots.clearRetainingCapacity();
        _.span_count = 0;
        _.event_count = 0;
    }

    pub fn len(): usize {
        return _.nodes.len;
    }

    pub fn isEmpty(): bool {
        return _.nodes.len == 0;
    }

    pub fn rootCount(): usize {
        return _.roots.len;
    }

    pub fn rootIds(): []const usize {
        return _.roots.asSlice();
    }

    /// Append a child node ID to `parent_id` (or register as root if `parent_id == NO_PARENT`).
    fn attachChild(*_, parent_id: usize, child_id: usize) {
        if (parent_id == NO_PARENT || parent_id >= _.nodes.len) {
            _.roots.push(child_id);
            return;
        }
        let p = &_.nodes.asMutSlice()[parent_id];
        if (p.kind != TreeNodeKind.Span) {
            _.roots.push(child_id);
            return;
        }
        if (p.span.first_child == NO_PARENT) {
            p.span.first_child = child_id;
            p.span.last_child = child_id;
        } else {
            const prev_last = p.span.last_child;
            _.nodes.asMutSlice()[prev_last].next_sibling = child_id;
            p.span.last_child = child_id;
        }
        p.span.child_count += 1;
    }

    /// Create and attach a new `TreeSpan`, returning its node ID.
    pub fn openSpan(*_, parent_id: usize, lvl: Level, target: []const u8, name: []const u8, tag: Tag?): usize {
        const id = _.nodes.len;
        let sp = TreeSpan.init(id, parent_id, lvl, target, name);
        sp.tag = tag;
        _.nodes.push(TreeNode {
            kind: TreeNodeKind.Span,
            next_sibling: NO_PARENT,
            event: TreeEvent {},
            span: sp,
        });
        _.span_count += 1;
        _.attachChild(parent_id, id);
        return id;
    }

    /// Close span `span_id` and propagate its wall duration into its parent's `inner_duration_ns`.
    pub fn closeSpan(*_, span_id: usize) {
        if (span_id >= _.nodes.len) return;
        let slice = _.nodes.asMutSlice();
        if (slice[span_id].kind != TreeNodeKind.Span) return;
        slice[span_id].span.close();
        const dur = slice[span_id].span.total_duration_ns;
        const pid = slice[span_id].span.parent_id;
        if (pid != NO_PARENT && pid < slice.len && slice[pid].kind == TreeNodeKind.Span) {
            slice[pid].span.inner_duration_ns +|= dur;
        }
    }

    /// Close span `span_id` with deterministic wall/CPU timings.
    pub fn closeSpanWithDuration(*_, span_id: usize, wall_ns: u64, cpu: CpuTime) {
        if (span_id >= _.nodes.len) return;
        let slice = _.nodes.asMutSlice();
        if (slice[span_id].kind != TreeNodeKind.Span) return;
        slice[span_id].span.closeWithDuration(wall_ns, cpu);
        const pid = slice[span_id].span.parent_id;
        if (pid != NO_PARENT && pid < slice.len && slice[pid].kind == TreeNodeKind.Span) {
            slice[pid].span.inner_duration_ns +|= wall_ns;
        }
    }

    /// Create and attach a new `TreeEvent`, returning its node ID.
    pub fn addEvent(
        *_,
        parent_id: usize,
        lvl: EventLevel,
        target: []const u8,
        msg: []const u8,
        tag: Tag?,
    ): usize {
        const id = _.nodes.len;
        let ev = TreeEvent.init(id, parent_id, lvl, target, msg);
        ev.tag = tag;
        _.nodes.push(TreeNode {
            kind: TreeNodeKind.Event,
            next_sibling: NO_PARENT,
            event: ev,
            span: TreeSpan {},
        });
        _.event_count += 1;
        _.attachChild(parent_id, id);
        return id;
    }

    /// Record a `Field` onto an existing span or event node.
    pub fn recordField(*_, node_id: usize, field: Field) {
        if (node_id >= _.nodes.len) return;
        let slice = _.nodes.asMutSlice();
        if (slice[node_id].kind == TreeNodeKind.Span) {
            slice[node_id].span.recordField(field);
        } else {
            slice[node_id].event.recordField(field);
        }
    }

    /// Borrow a node by ID.
    pub fn getNode(node_id: usize): TreeNode? {
        if (node_id >= _.nodes.len) return null;
        return _.nodes.asSlice()[node_id];
    }

    /// Compute nesting depth of `node_id` (0 for roots).
    pub fn depthOf(node_id: usize): usize {
        let cur = node_id;
        let d: usize = 0;
        const slice = _.nodes.asSlice();
        while (cur < slice.len) {
            const p = slice[cur].parentId();
            if (p == NO_PARENT || p == cur) break;
            d += 1;
            cur = p;
            if (d > 256) break;
        }
        return d;
    }

    /// Compute aggregate statistics for the entire forest.
    pub fn stats(): TreeStats {
        let st = TreeStats {
            total_nodes: _.nodes.len,
            span_count: _.span_count,
            event_count: _.event_count,
            root_count: _.roots.len,
            max_depth: 0,
            total_root_wall_ns: 0,
            total_root_cpu_ns: 0,
        };
        const slice = _.nodes.asSlice();
        for (i of 0..slice.len) {
            const d = _.depthOf(i);
            if (d > st.max_depth) st.max_depth = d;
        }
        for (r_idx of 0.._.roots.len) {
            const rid = _.roots.asSlice()[r_idx];
            if (rid < slice.len && slice[rid].kind == TreeNodeKind.Span) {
                st.total_root_wall_ns +|= slice[rid].span.total_duration_ns;
                st.total_root_cpu_ns +|= slice[rid].span.cpu_time.total_ns;
            }
        }
        return st;
    }
}

// gix-trace/src/forest.cp — ForestLayer subscriber managing nested span stacks and event emission.
// Mirrors upstream `gix-trace/src/forest/layer.rs` and `forest/mod.rs`.

import { Vec } from "cap:collections";
import { Level, EventLevel } from "./level.cp";
import { Field } from "./field.cp";
import { CpuTime } from "./cpu.cp";
import { Tag, DefaultTagParser } from "./tag.cp";
import { TreeArena, TreeStats, NO_PARENT } from "./tree.cp";
import { PrettyConfig } from "./printer.cp";
import { LayerFilter, ForestProcessor, ProcessorResult } from "./processor.cp";

const std = @import("std");

/// Stateful forest tracing layer (`gix_trace::ForestLayer`).
/// Tracks active nested span stack, records events/fields into a `TreeArena`, and flushes
/// formatted trees to its configured `ForestProcessor`.
pub struct ForestLayer {
    arena: TreeArena,
    active_stack: Vec<usize>,
    filter: LayerFilter,
    tag_parser: DefaultTagParser,
    processor: ForestProcessor,
    use_tags: bool = true,
    auto_flush_roots: bool = false,

    /// Create a capture-mode `ForestLayer` suitable for tests and diagnostics.
    pub static fn initCapture(): ForestLayer {
        return ForestLayer {
            arena: TreeArena.init(),
            active_stack: Vec<usize>.init(),
            filter: LayerFilter.allowAll(),
            tag_parser: DefaultTagParser.init(),
            processor: ForestProcessor.captureAscii(),
            use_tags: true,
            auto_flush_roots: false,
        };
    }

    /// Create a `ForestLayer` with custom `PrettyConfig` and `LayerFilter`.
    pub static fn initWithConfig(cfg: PrettyConfig, flt: LayerFilter): ForestLayer {
        return ForestLayer {
            arena: TreeArena.init(),
            active_stack: Vec<usize>.init(),
            filter: flt,
            tag_parser: DefaultTagParser.init(),
            processor: ForestProcessor.captureWithConfig(cfg),
            use_tags: true,
            auto_flush_roots: false,
        };
    }

    /// Create a sink (zero-output) `ForestLayer`.
    pub static fn initSink(): ForestLayer {
        return ForestLayer {
            arena: TreeArena.init(),
            active_stack: Vec<usize>.init(),
            filter: LayerFilter.allowAll(),
            tag_parser: DefaultTagParser.init(),
            processor: ForestProcessor.sink(),
            use_tags: false,
            auto_flush_roots: false,
        };
    }

    /// Create a `ForestLayer` that prints trees to stderr.
    pub static fn initStderr(): ForestLayer {
        return ForestLayer {
            arena: TreeArena.init(),
            active_stack: Vec<usize>.init(),
            filter: LayerFilter.allowAll(),
            tag_parser: DefaultTagParser.init(),
            processor: ForestProcessor.stderr(),
            use_tags: true,
            auto_flush_roots: true,
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
        _.active_stack.deinit();
        _.processor.deinit();
    }

    /// Return the currently active span node ID, or `NO_PARENT` if at root.
    pub fn currentSpanId(): usize {
        if (_.active_stack.len == 0) return NO_PARENT;
        return _.active_stack.asSlice()[_.active_stack.len - 1];
    }

    /// Return current nesting depth of active open spans.
    pub fn activeDepth(): usize {
        return _.active_stack.len;
    }

    /// Open a new span and push it onto the active span stack.
    /// Returns the node ID, or `NO_PARENT` if filtered out.
    pub fn enterSpan(*_, lvl: Level, target: []const u8, name: []const u8): usize {
        if (!_.filter.allowsSpan(lvl, target)) return NO_PARENT;
        const parent = _.currentSpanId();
        const tag: Tag? = if (_.use_tags) _.tag_parser.parseSpan(lvl, target) else null;
        const id = _.arena.openSpan(parent, lvl, target, name, tag);
        _.active_stack.push(id);
        return id;
    }

    /// Convenience helper: enter a `Level.Coarse` span.
    pub fn enterCoarse(*_, name: []const u8): usize {
        return _.enterSpan(Level.Coarse, "gix", name);
    }

    /// Convenience helper: enter a `Level.Detail` span.
    pub fn enterDetail(*_, name: []const u8): usize {
        return _.enterSpan(Level.Detail, "gix", name);
    }

    /// Record a field on the currently active span (no-op if no span is active).
    pub fn recordCurrentField(*_, field: Field) {
        const cur = _.currentSpanId();
        if (cur == NO_PARENT) return;
        _.arena.recordField(cur, field);
    }

    /// Record a field on a specific span/event node ID.
    pub fn recordFieldOn(*_, node_id: usize, field: Field) {
        if (node_id == NO_PARENT) return;
        _.arena.recordField(node_id, field);
    }

    /// Close the top active span (or specific `span_id`) and pop it from the active stack.
    pub fn exitSpan(*_, span_id: usize) {
        if (span_id == NO_PARENT) return;
        _.arena.closeSpan(span_id);
        if (_.active_stack.len > 0 && _.active_stack.asSlice()[_.active_stack.len - 1] == span_id) {
            * = _.active_stack.pop();
        }
        if (_.auto_flush_roots && _.active_stack.len == 0) {
            * = _.flush();
        }
    }

    /// Close a span with deterministic wall/CPU timings (for reproducible formatting tests).
    pub fn exitSpanWithDuration(*_, span_id: usize, wall_ns: u64, cpu: CpuTime) {
        if (span_id == NO_PARENT) return;
        _.arena.closeSpanWithDuration(span_id, wall_ns, cpu);
        if (_.active_stack.len > 0 && _.active_stack.asSlice()[_.active_stack.len - 1] == span_id) {
            * = _.active_stack.pop();
        }
        if (_.auto_flush_roots && _.active_stack.len == 0) {
            * = _.flush();
        }
    }

    /// Emit a structured event attached to the currently active span (or root).
    pub fn emitEvent(*_, lvl: EventLevel, target: []const u8, msg: []const u8): usize {
        if (!_.filter.allowsEvent(lvl, target)) return NO_PARENT;
        const parent = _.currentSpanId();
        const tag: Tag? = if (_.use_tags) _.tag_parser.parseEvent(lvl, target) else null;
        return _.arena.addEvent(parent, lvl, target, msg, tag);
    }

    pub fn emitError(*_, msg: []const u8): usize { return _.emitEvent(EventLevel.Error, "gix", msg); }
    pub fn emitWarn(*_, msg: []const u8): usize { return _.emitEvent(EventLevel.Warn, "gix", msg); }
    pub fn emitInfo(*_, msg: []const u8): usize { return _.emitEvent(EventLevel.Info, "gix", msg); }
    pub fn emitDebug(*_, msg: []const u8): usize { return _.emitEvent(EventLevel.Debug, "gix", msg); }
    pub fn emitTrace(*_, msg: []const u8): usize { return _.emitEvent(EventLevel.Trace, "gix", msg); }

    /// Flush the current `TreeArena` through the configured `ForestProcessor`.
    pub fn flush(*_): ProcessorResult {
        const res = _.processor.process(&_.arena);
        _.arena.clear();
        _.active_stack.clearRetainingCapacity();
        return res;
    }

    /// Return captured output text (valid for capture-mode layers).
    pub fn capturedOutput(): []const u8 {
        return _.processor.capturedOutput();
    }

    /// Return summary statistics for the currently buffered arena.
    pub fn stats(): TreeStats {
        return _.arena.stats();
    }

    /// Reset arena, active stack, and captured output buffer.
    pub fn reset(*_) {
        _.arena.clear();
        _.active_stack.clearRetainingCapacity();
        _.processor.clearCapture();
    }
}

/// Thread-local / global initialization state for `gix_trace::forest::init()`.
let global_initialized: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

/// Initialize the default global tracing subscriber (idempotent; returns `false` if already initialized).
pub fn init(): bool {
    const prev = global_initialized.swap(true, .seq_cst);
    return !prev;
}

/// Initialize the test tracing subscriber.
pub fn testInit(): bool {
    return init();
}

/// Return `true` if global tracing has been initialized.
pub fn isInitialized(): bool {
    return global_initialized.load(.seq_cst);
}

/// Reset global initialization flag (for isolated unit tests).
pub fn resetGlobalInit() {
    global_initialized.store(false, .seq_cst);
}

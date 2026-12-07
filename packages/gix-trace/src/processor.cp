// gix-trace/src/processor.cp — Forest tree processors (`SinkProcessor`, `CaptureProcessor`, `LayerFilter`).
// Mirrors upstream `gix-trace/src/forest/processor.rs` and `forest/fail.rs`.

import { Level, EventLevel } from "./level.cp";
import { TreeArena } from "./tree.cp";
import { PrettyConfig, TestCapturePrinter, StreamPrinter } from "./printer.cp";

const std = @import("std");

/// Error kinds returned by a tree `Processor`.
pub enum ProcessorErrorKind: u8 {
    None = 0,
    WriteFailed = 1,
    FilteredOut = 2,
    SubscriberClosed = 3,
    AlreadyInitialized = 4,
}

/// Structured processor result (`gix_trace::forest::processor::Result`).
pub struct ProcessorResult {
    ok: bool = true,
    err_kind: ProcessorErrorKind = ProcessorErrorKind.None,
    processed_nodes: usize = 0,

    pub static fn success(nodes: usize): ProcessorResult {
        return ProcessorResult {
            ok: true,
            err_kind: ProcessorErrorKind.None,
            processed_nodes: nodes,
        };
    }

    pub static fn fail(kind: ProcessorErrorKind): ProcessorResult {
        return ProcessorResult {
            ok: false,
            err_kind: kind,
            processed_nodes: 0,
        };
    }
}

/// Filter deciding which spans and events are accepted by a `ForestLayer`.
pub struct LayerFilter {
    max_level: Level = Level.Detail,
    max_event_level: EventLevel = EventLevel.Trace,
    target_prefix: []const u8 = "",
    enabled: bool = true,

    pub static fn allowAll(): LayerFilter {
        return LayerFilter {};
    }

    pub static fn coarseOnly(): LayerFilter {
        return LayerFilter {
            max_level: Level.Coarse,
            max_event_level: EventLevel.Info,
        };
    }

    pub static fn disabled(): LayerFilter {
        return LayerFilter {
            enabled: false,
        };
    }

    pub static fn forTarget(prefix: []const u8): LayerFilter {
        return LayerFilter {
            target_prefix: prefix,
        };
    }

    pub fn allowsSpan(lvl: Level, target: []const u8): bool {
        if (!_.enabled) return false;
        if (!lvl.isEnabledUnder(_.max_level)) return false;
        if (_.target_prefix.len > 0 && !std.mem.startsWith(u8, target, _.target_prefix)) {
            return false;
        }
        return true;
    }

    pub fn allowsEvent(lvl: EventLevel, target: []const u8): bool {
        if (!_.enabled) return false;
        if (!lvl.isEnabledUnder(_.max_event_level)) return false;
        if (_.target_prefix.len > 0 && !std.mem.startsWith(u8, target, _.target_prefix)) {
            return false;
        }
        return true;
    }
}

/// Processor kind selector for `ForestProcessor`.
pub enum ProcessorKind: u8 {
    Sink = 0,
    Capture = 1,
    Stdout = 2,
    Stderr = 3,
}

/// Configurable processor dispatching completed trace forests (`Sink`, `Capture`, `Stdout`, `Stderr`).
pub struct ForestProcessor {
    kind: ProcessorKind = ProcessorKind.Capture,
    capture: TestCapturePrinter,
    stream: StreamPrinter,
    processed_trees: usize = 0,
    total_nodes_seen: usize = 0,

    pub static fn sink(): ForestProcessor {
        return ForestProcessor {
            kind: ProcessorKind.Sink,
            capture: TestCapturePrinter.init(),
            stream: StreamPrinter.stderr(),
        };
    }

    pub static fn captureAscii(): ForestProcessor {
        return ForestProcessor {
            kind: ProcessorKind.Capture,
            capture: TestCapturePrinter.init(),
            stream: StreamPrinter.stderr(),
        };
    }

    pub static fn captureWithConfig(cfg: PrettyConfig): ForestProcessor {
        return ForestProcessor {
            kind: ProcessorKind.Capture,
            capture: TestCapturePrinter.withConfig(cfg),
            stream: StreamPrinter.stderr(),
        };
    }

    pub static fn stdout(): ForestProcessor {
        return ForestProcessor {
            kind: ProcessorKind.Stdout,
            capture: TestCapturePrinter.init(),
            stream: StreamPrinter.stdout(),
        };
    }

    pub static fn stderr(): ForestProcessor {
        return ForestProcessor {
            kind: ProcessorKind.Stderr,
            capture: TestCapturePrinter.init(),
            stream: StreamPrinter.stderr(),
        };
    }

    pub fn deinit(*_) {
        _.capture.deinit();
    }

    /// Process a completed `TreeArena`.
    pub fn process(*_, arena: *const TreeArena): ProcessorResult {
        const count = arena.len();
        _.processed_trees += 1;
        _.total_nodes_seen += count;
        switch (_.kind) {
            .Sink => return ProcessorResult.success(count),
            .Capture => {
                _.capture.printArena(arena);
                return ProcessorResult.success(count);
            },
            .Stdout, .Stderr => {
                _.stream.printArena(arena);
                return ProcessorResult.success(count);
            },
        }
    }

    /// Return captured formatted output (when using `ProcessorKind.Capture`).
    pub fn capturedOutput(): []const u8 {
        return _.capture.output();
    }

    /// Clear captured output buffer.
    pub fn clearCapture(*_) {
        _.capture.clear();
    }
}

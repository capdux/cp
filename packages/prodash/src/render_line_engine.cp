// Line rendering engine, frame pacing, ANSI stripping, and terminal column layout (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { Key, Level } from "./key.cp";
import { TreeRoot, SnapshotItem } from "./tree.cp";
import {
    StreamKind,
    LevelFilter,
    LineOptions,
    LineState,
    LineRenderer,
    ANSI_RESET,
    ANSI_CLEAR_LINE,
    ANSI_HIDE_CURSOR,
    ANSI_SHOW_CURSOR,
} from "./render_line.cp";
import { appendSlice, appendUint } from "./unit.cp";

/// Result of stepping the `LineEngine` by one tick.
pub enum LineStepOutcome {
    /// Initial delay has not yet elapsed; nothing rendered.
    WaitingInitialDelay,
    /// Rendered a frame with `lines_drawn` task rows.
    Rendered,
    /// No active tasks and `keep_running_if_progress_is_empty` is false; engine stopped.
    FinishedEmpty,
    /// Engine was already shut down.
    Stopped,
}

/// Snapshot of terminal capabilities used to auto-configure line rendering.
pub struct TerminalCapabilities {
    pub is_tty: bool,
    pub supports_color: bool,
    pub supports_unicode: bool,
    pub width: usize,
    pub height: usize,

    pub static fn headless(width: usize): TerminalCapabilities {
        return TerminalCapabilities{
            is_tty: false,
            supports_color: false,
            supports_unicode: false,
            width: if (width < 20) 20 else width,
            height: 24,
        };
    }

    pub static fn standardTty(width: usize, height: usize): TerminalCapabilities {
        return TerminalCapabilities{
            is_tty: true,
            supports_color: true,
            supports_unicode: true,
            width: if (width < 20) 20 else width,
            height: if (height < 4) 4 else height,
        };
    }

    pub fn toLineOptions(): LineOptions {
        let opts = LineOptions.default();
        opts.terminal_width = _.width;
        opts.colored = _.supports_color;
        opts.hide_cursor = _.is_tty;
        return opts;
    }
}

/// Statistics collected across the lifetime of a `LineEngine` session.
pub struct LineEngineStats {
    pub frames_rendered: usize,
    pub total_lines_written: usize,
    pub peak_tasks: usize,
    pub total_elapsed_ns: u64,

    pub static fn zero(): LineEngineStats {
        return LineEngineStats{
            frames_rendered: 0,
            total_lines_written: 0,
            peak_tasks: 0,
            total_elapsed_ns: 0,
        };
    }

    pub fn averageFps(): f64 {
        if (_.total_elapsed_ns == 0 || _.frames_rendered == 0) return 0.0;
        const secs = Duration.fromNanos(_.total_elapsed_ns).asSecsF64();
        if (secs <= 0.0) return 0.0;
        return @as(f64, @floatFromInt(_.frames_rendered)) / secs;
    }
}

/// High-level frame-paced engine wrapping `LineRenderer` (mirrors `render::line::engine`).
pub struct LineEngine {
    pub renderer: LineRenderer,
    pub stats: LineEngineStats,
    pub elapsed_since_start_ms: u64,
    pub cursor_hidden: bool,
    pub running: bool,
    pub frame_interval_ms: u64,

    pub static fn start(options: LineOptions): LineEngine {
        const fps: f32 = if (options.frames_per_second <= 0.1) 1.0 else options.frames_per_second;
        const interval_f: f32 = 1000.0 / fps;
        const interval_ms: u64 = @intFromFloat(interval_f);
        return LineEngine{
            renderer: LineRenderer.new(options),
            stats: LineEngineStats.zero(),
            elapsed_since_start_ms: 0,
            cursor_hidden: false,
            running: true,
            frame_interval_ms: if (interval_ms == 0) 1 else interval_ms,
        };
    }

    pub fn deinit(*_) {
        _.renderer.deinit();
    }

    pub fn isRunning(): bool {
        return _.running;
    }

    pub fn frameInterval(): Duration {
        return Duration.fromMillis(_.frame_interval_ms);
    }

    /// Advance the engine by `delta` and emit the next frame into `out`.
    pub fn step(*_, root: *TreeRoot, delta: Duration, out: *List<u8>): LineStepOutcome {
        if (!_.running) return LineStepOutcome.Stopped;

        _.elapsed_since_start_ms +|= delta.asMillis();
        _.stats.total_elapsed_ns +|= delta.nanos;

        if (_.elapsed_since_start_ms < _.renderer.options.initial_delay_ms) {
            return LineStepOutcome.WaitingInitialDelay;
        }

        const active_tasks = root.numTasks();
        if (active_tasks == 0 && !_.renderer.options.keep_running_if_progress_is_empty && _.stats.frames_rendered > 0) {
            _.shutdown(out);
            return LineStepOutcome.FinishedEmpty;
        }

        if (_.renderer.options.hide_cursor && !_.cursor_hidden) {
            appendSlice(out, ANSI_HIDE_CURSOR);
            _.cursor_hidden = true;
        }

        if (_.stats.frames_rendered > 0 && _.renderer.options.colored) {
            _.renderer.clearPreviousFrame(out);
        }

        const drawn = _.renderer.renderFrame(root, delta, out);
        _.stats.frames_rendered += 1;
        _.stats.total_lines_written += drawn;
        if (active_tasks > _.stats.peak_tasks) {
            _.stats.peak_tasks = active_tasks;
        }
        return LineStepOutcome.Rendered;
    }

    /// Gracefully shut down the engine, clearing progress lines and restoring the cursor.
    pub fn shutdown(*_, out: *List<u8>) {
        if (!_.running) return;
        _.running = false;
        if (_.renderer.options.colored) {
            _.renderer.clearPreviousFrame(out);
        }
        if (_.cursor_hidden) {
            appendSlice(out, ANSI_SHOW_CURSOR);
            _.cursor_hidden = false;
        }
    }

    /// Flush all remaining messages from `root` and finalize output.
    pub fn shutdownAndFlush(*_, root: *TreeRoot, out: *List<u8>) {
        if (_.running) {
            * = _.renderer.renderFrame(root, Duration.zero(), out);
        }
        _.shutdown(out);
    }
}

/// Strip ANSI CSI escape sequences (`ESC [ ... letter`) from `input` into `out`.
pub fn stripAnsiCodes(input: []const u8, out: *List<u8>) {
    out.clear();
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b && i + 1 < input.len && input[i + 1] == '[') {
            i += 2;
            while (i < input.len) {
                const c = input[i];
                i += 1;
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
                    break;
                }
            }
        } else {
            out.push(input[i]);
            i += 1;
        }
    }
}

/// Measure visible display width of a string (excluding ANSI escape sequences).
pub fn visibleWidth(input: []const u8): usize {
    let width: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b && i + 1 < input.len && input[i + 1] == '[') {
            i += 2;
            while (i < input.len) {
                const c = input[i];
                i += 1;
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) break;
            }
        } else {
            width += 1;
            i += 1;
        }
    }
    return width;
}

/// Truncate or pad `text` to fit within `max_width` columns, appending `"..."` if truncated.
pub fn fitToWidth(text: []const u8, max_width: usize, out: *List<u8>) {
    if (max_width == 0) return;
    if (text.len <= max_width) {
        appendSlice(out, text);
        return;
    }
    if (max_width <= 3) {
        for (i of 0..max_width) out.push('.');
        return;
    }
    const keep = max_width - 3;
    for (i of 0..keep) out.push(text[i]);
    appendSlice(out, "...");
}

/// Compute adaptive column widths (name column, bar column, metric column) for a given terminal width.
pub struct LineColumnBudget {
    pub name_width: usize,
    pub bar_width: usize,
    pub metric_width: usize,

    pub static fn compute(terminal_width: usize): LineColumnBudget {
        if (terminal_width < 40) {
            return LineColumnBudget{
                name_width: terminal_width / 2,
                bar_width: 0,
                metric_width: terminal_width - (terminal_width / 2),
            };
        }
        const bar_w: usize = if (terminal_width >= 100) 24 else if (terminal_width >= 70) 16 else 10;
        const metric_w: usize = if (terminal_width >= 100) 32 else 22;
        const used = bar_w + metric_w + 4;
        const name_w: usize = if (terminal_width > used) terminal_width - used else 12;
        return LineColumnBudget{
            name_width: name_w,
            bar_width: bar_w,
            metric_width: metric_w,
        };
    }
}

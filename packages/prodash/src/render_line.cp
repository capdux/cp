// Terminal line renderer with ANSI colors, tree glyphs, progress bars, and ETA (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration, formatTimeForMessages } from "./time.cp";
import { MessageLevel, LogMessage, MessageCopyState } from "./messages.cp";
import { Key, Adjacency, SiblingLocation, Level } from "./key.cp";
import { Step, Unit, ThroughputDisplay, appendSlice, appendUint, formatDuration, formatPercentage } from "./unit.cp";
import { ProgressState, ProgressValue, ProgressTask } from "./progress.cp";
import { Throughput } from "./throughput.cp";
import { TreeRoot, SnapshotItem } from "./tree.cp";

/// Output stream mode for line rendering.
pub enum StreamKind {
    Stderr,
    Stdout,
    Buffer,
}

/// Level-of-detail filter for hiding deeply nested tasks.
pub struct LevelFilter {
    pub min_level: Level,
    pub max_level: Level,

    pub static fn all(): LevelFilter {
        return LevelFilter{ min_level: 0, max_level: 6 };
    }

    pub static fn upTo(max_lvl: Level): LevelFilter {
        return LevelFilter{ min_level: 0, max_level: max_lvl };
    }

    pub fn allows(lvl: Level): bool {
        return lvl >= _.min_level && lvl <= _.max_level;
    }
}

/// Configuration options for the line progress renderer (mirrors `render::line::Options`).
pub struct LineOptions {
    pub stream_kind: StreamKind,
    pub colored: bool,
    pub frames_per_second: f32,
    pub initial_delay_ms: u64,
    pub throughput: bool,
    pub keep_running_if_progress_is_empty: bool,
    pub level_filter: LevelFilter,
    pub terminal_width: usize,
    pub hide_cursor: bool,
    pub timestamp: bool,

    pub static fn default(): LineOptions {
        return LineOptions{
            stream_kind: StreamKind.Buffer,
            colored: true,
            frames_per_second: 10.0,
            initial_delay_ms: 0,
            throughput: true,
            keep_running_if_progress_is_empty: false,
            level_filter: LevelFilter.all(),
            terminal_width: 80,
            hide_cursor: true,
            timestamp: true,
        };
    }

    pub fn autoConfigure(width: usize, is_tty: bool): LineOptions {
        return LineOptions{
            stream_kind: _.stream_kind,
            colored: is_tty,
            frames_per_second: _.frames_per_second,
            initial_delay_ms: _.initial_delay_ms,
            throughput: _.throughput,
            keep_running_if_progress_is_empty: _.keep_running_if_progress_is_empty,
            level_filter: _.level_filter,
            terminal_width: if (width < 20) 20 else width,
            hide_cursor: is_tty,
            timestamp: _.timestamp,
        };
    }

    pub fn withWidth(width: usize): LineOptions {
        return LineOptions{
            stream_kind: _.stream_kind,
            colored: _.colored,
            frames_per_second: _.frames_per_second,
            initial_delay_ms: _.initial_delay_ms,
            throughput: _.throughput,
            keep_running_if_progress_is_empty: _.keep_running_if_progress_is_empty,
            level_filter: _.level_filter,
            terminal_width: if (width < 20) 20 else width,
            hide_cursor: _.hide_cursor,
            timestamp: _.timestamp,
        };
    }

    pub fn withColor(enabled: bool): LineOptions {
        return LineOptions{
            stream_kind: _.stream_kind,
            colored: enabled,
            frames_per_second: _.frames_per_second,
            initial_delay_ms: _.initial_delay_ms,
            throughput: _.throughput,
            keep_running_if_progress_is_empty: _.keep_running_if_progress_is_empty,
            level_filter: _.level_filter,
            terminal_width: _.terminal_width,
            hide_cursor: _.hide_cursor,
            timestamp: _.timestamp,
        };
    }
}

/// ANSI escape code helpers for colored terminal rendering.
pub const ANSI_RESET: []const u8 = "\x1b[0m";
pub const ANSI_BOLD: []const u8 = "\x1b[1m";
pub const ANSI_DIM: []const u8 = "\x1b[2m";
pub const ANSI_RED: []const u8 = "\x1b[31m";
pub const ANSI_GREEN: []const u8 = "\x1b[32m";
pub const ANSI_YELLOW: []const u8 = "\x1b[33m";
pub const ANSI_CYAN: []const u8 = "\x1b[36m";
pub const ANSI_CLEAR_LINE: []const u8 = "\x1b[2K";
pub const ANSI_HIDE_CURSOR: []const u8 = "\x1b[?25l";
pub const ANSI_SHOW_CURSOR: []const u8 = "\x1b[?25h";

const SPINNER_FRAMES: [4][]const u8 = ["-", "\\", "|", "/"];

/// Mutable rendering state persisted across frames of `LineRenderer`.
pub struct LineState {
    pub tick: usize,
    pub last_lines_drawn: usize,
    pub message_copy_state: MessageCopyState?,
    pub throughput: Throughput,
    pub paused: bool,

    pub static fn new(): LineState {
        return LineState{
            tick: 0,
            last_lines_drawn: 0,
            message_copy_state: null,
            throughput: Throughput.new(),
            paused: false,
        };
    }

    pub fn deinit(*_) {
        _.throughput.deinit();
    }

    pub fn spinnerChar(): []const u8 {
        return SPINNER_FRAMES[_.tick % 4];
    }

    pub fn advanceTick(*_) {
        _.tick +%= 1;
    }
}

/// Renders a `TreeRoot` snapshot and incremental messages into a line-oriented ANSI buffer.
pub struct LineRenderer {
    pub options: LineOptions,
    pub state: LineState,

    pub static fn new(options: LineOptions): LineRenderer {
        return LineRenderer{
            options: options,
            state: LineState.new(),
        };
    }

    pub fn deinit(*_) {
        _.state.deinit();
    }

    /// Render a single frame (new messages + active task hierarchy) into `out`.
    pub fn renderFrame(*_, root: *TreeRoot, elapsed: Duration, out: *List<u8>): usize {
        _.state.advanceTick();
        if (_.options.throughput) {
            _.state.throughput.setElapsed(elapsed);
        }

        // 1. Render newly arrived messages above the progress block
        let new_msgs = List<LogMessage>.new();
        defer new_msgs.deinit();
        _.state.message_copy_state = root.copyNewMessages(&new_msgs, _.state.message_copy_state);
        for (i of 0..new_msgs.len) {
            _.renderMessageLine(out, new_msgs.ptr[i]);
        }

        // 2. Take sorted snapshot of tasks
        let snap = List<SnapshotItem>.new();
        defer snap.deinit();
        root.sortedSnapshot(&snap);

        // Build key slice for adjacency calculation
        let keys = List<Key>.new();
        defer keys.deinit();
        for (i of 0..snap.len) {
            keys.push(snap.ptr[i].key);
        }

        let lines_drawn: usize = 0;
        let i: usize = 0;
        while (i < snap.len) {
            const item = snap.ptr[i];
            if (!_.options.level_filter.allows(item.key.level())) {
                i += 1;
                continue;
            }
            const adj = Key.adjacency(keys.asSlice(), i);
            let tp: ThroughputDisplay? = null;
            if (_.options.throughput) {
                tp = _.state.throughput.updateAndGet(item.key, item.task.progress);
            }
            _.renderTaskLine(out, item.key, item.task, adj, tp);
            lines_drawn += 1;
            i += 1;
        }

        if (_.options.throughput) {
            _.state.throughput.reconcileKeys(keys.asSlice());
        }
        _.state.last_lines_drawn = lines_drawn;
        return lines_drawn;
    }

    /// Render a single formatted log message line.
    pub fn renderMessageLine(out: *List<u8>, msg: LogMessage) {
        if (_.options.timestamp) {
            let tbuf: [16]u8 = @splat(0);
            const ts = formatTimeForMessages(msg.time_ms, &tbuf);
            if (_.options.colored) appendSlice(out, ANSI_DIM);
            appendSlice(out, ts);
            if (_.options.colored) appendSlice(out, ANSI_RESET);
            appendSlice(out, " ");
        }

        if (_.options.colored) {
            if (msg.level == MessageLevel.Failure) {
                appendSlice(out, ANSI_RED);
            } else if (msg.level == MessageLevel.Success) {
                appendSlice(out, ANSI_GREEN);
            } else {
                appendSlice(out, ANSI_CYAN);
            }
        }
        appendSlice(out, "[");
        appendSlice(out, msg.level.label());
        appendSlice(out, "]");
        if (_.options.colored) appendSlice(out, ANSI_RESET);
        appendSlice(out, " ");

        if (msg.origin.len > 0) {
            if (_.options.colored) appendSlice(out, ANSI_BOLD);
            appendSlice(out, msg.origin);
            if (_.options.colored) appendSlice(out, ANSI_RESET);
            appendSlice(out, ": ");
        }
        appendSlice(out, msg.text);
        out.push('\n');
    }

    /// Render a single task row with tree indentation, progress bar or spinner, and unit metrics.
    pub fn renderTaskLine(out: *List<u8>, key: Key, task: ProgressTask, adj: Adjacency, tp: ThroughputDisplay?) {
        // Tree indentation prefix
        const lvl = key.level();
        if (lvl > 1) {
            for (l of 1..lvl) {
                const loc = adj.get(@intCast(l)) ?? SiblingLocation.NotFound;
                if (l + 1 == lvl) {
                    if (loc.hasBelow()) {
                        appendSlice(out, "|- ");
                    } else {
                        appendSlice(out, "`- ");
                    }
                } else {
                    if (loc.hasBelow()) {
                        appendSlice(out, "|  ");
                    } else {
                        appendSlice(out, "   ");
                    }
                }
            }
        }

        // Spinner or state badge
        if (pv := task.progress) {
            if (pv.state.state == ProgressState.Blocked) {
                if (_.options.colored) appendSlice(out, ANSI_YELLOW);
                appendSlice(out, "[BLOCKED] ");
                if (_.options.colored) appendSlice(out, ANSI_RESET);
            } else if (pv.state.state == ProgressState.Halted) {
                if (_.options.colored) appendSlice(out, ANSI_RED);
                appendSlice(out, "[HALTED] ");
                if (_.options.colored) appendSlice(out, ANSI_RESET);
            } else if (pv.isComplete()) {
                if (_.options.colored) appendSlice(out, ANSI_GREEN);
                appendSlice(out, "[*] ");
                if (_.options.colored) appendSlice(out, ANSI_RESET);
            } else {
                appendSlice(out, "[");
                appendSlice(out, _.state.spinnerChar());
                appendSlice(out, "] ");
            }
        } else {
            appendSlice(out, "    ");
        }

        // Task name
        appendSlice(out, task.name);

        // Progress bar and formatted value
        if (pv := task.progress) {
            appendSlice(out, " ");
            if (frac := pv.fraction()) {
                _.renderProgressBar(out, frac, 16);
                appendSlice(out, " ");
            }
            const u = pv.unit ?? Unit.label("");
            u.formatValue(out, pv.step, pv.done_at, tp);

            // Optional ETA when throughput and remaining steps are known
            if (rem := pv.remaining()) {
                if (t := tp) {
                    if (t.value_change_in_timespan > 0 && rem > 0) {
                        const rate_per_sec = @as(f64, @floatFromInt(t.value_change_in_timespan)) / t.timespan.asSecsF64();
                        if (rate_per_sec > 0.0) {
                            const eta_secs = @as(f64, @floatFromInt(rem)) / rate_per_sec;
                            appendSlice(out, " ETA ");
                            formatDuration(out, Duration.fromSecsF64(eta_secs));
                        }
                    }
                }
            }
        }

        out.push('\n');
    }

    /// Render an ASCII progress bar of width `bar_width` for fraction `0.0..=1.0`.
    pub fn renderProgressBar(out: *List<u8>, fraction: f32, bar_width: usize) {
        const clamped: f32 = if (fraction < 0.0) 0.0 else if (fraction > 1.0) 1.0 else fraction;
        const filled: usize = @intFromFloat(clamped * @as(f32, @floatFromInt(bar_width)));
        appendSlice(out, "[");
        if (_.options.colored) appendSlice(out, ANSI_GREEN);
        for (i of 0..bar_width) {
            if (i < filled) {
                out.push('#');
            } else if (i == filled && filled < bar_width) {
                out.push('>');
            } else {
                out.push('-');
            }
        }
        if (_.options.colored) appendSlice(out, ANSI_RESET);
        appendSlice(out, "]");
    }

    /// Emit ANSI sequences to clear the previously drawn frame lines.
    pub fn clearPreviousFrame(out: *List<u8>) {
        if (_.state.last_lines_drawn == 0) return;
        for (i of 0.._.state.last_lines_drawn) {
            * = i;
            appendSlice(out, "\x1b[1A");
            appendSlice(out, ANSI_CLEAR_LINE);
        }
        appendSlice(out, "\r");
    }
}

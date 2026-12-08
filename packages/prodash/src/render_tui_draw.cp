// TUI pane drawers (all, progress, messages, information) (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration, formatTimeForMessages } from "./time.cp";
import { MessageLevel, LogMessage } from "./messages.cp";
import { Key, Adjacency, SiblingLocation } from "./key.cp";
import { Step, Unit, ThroughputDisplay, appendSlice, appendUint, formatPercentage } from "./unit.cp";
import { ProgressState, ProgressValue, ProgressTask } from "./progress.cp";
import { TreeRoot, SnapshotItem } from "./tree.cp";
import { ProgressSummary } from "./progress_utils.cp";
import {
    TuiColor,
    CellStyle,
    Rect,
    CellBuffer,
    TuiOptions,
    TuiEvent,
    TuiState,
} from "./render_tui.cp";

/// Complete TUI dashboard renderer combining `TuiOptions`, `TuiState`, and `CellBuffer`.
pub struct TuiRenderer {
    pub options: TuiOptions,
    pub state: TuiState,
    pub buffer: CellBuffer,

    pub static fn new(options: TuiOptions): TuiRenderer {
        return TuiRenderer{
            options: options,
            state: TuiState.fromOptions(options),
            buffer: CellBuffer.new(options.initial_window_width, options.initial_window_height),
        };
    }

    pub fn deinit(*_) {
        _.state.deinit();
        _.buffer.deinit();
    }

    pub fn dispatch(*_, ev: TuiEvent) {
        _.state.handleEvent(ev, &_.buffer);
    }

    /// Render a full dashboard frame (information bar + progress tree + message pane) into `buffer`.
    pub fn drawAll(*_, root: *TreeRoot, elapsed: Duration) {
        if (_.state.paused) return;
        _.state.frame_count +%= 1;
        if (_.options.throughput) {
            _.state.throughput.setElapsed(elapsed);
        }
        _.buffer.clear();

        const full = _.buffer.bounds();
        if (full.width < 10 || full.height < 4) return;

        // Reserve bottom 1 row for information / status bar
        const main_and_info = full.splitVertical(full.height - 1);
        const main_area = main_and_info.first;
        const info_area = main_and_info.second;

        // Collect snapshot and messages
        let snap = List<SnapshotItem>.new();
        defer snap.deinit();
        root.sortedSnapshot(&snap);

        let msgs = List<LogMessage>.new();
        defer msgs.deinit();
        root.copyMessages(&msgs);

        // Split main_area between progress pane and message pane
        if (_.state.show_messages && msgs.len > 0 && main_area.height >= 8) {
            const msg_height: u16 = if (main_area.height >= 16) main_area.height / 3 else 4;
            const split = main_area.splitVertical(main_area.height - msg_height);
            _.drawProgressPane(split.first, snap.asSlice());
            _.drawMessagesPane(split.second, msgs.asSlice());
        } else {
            _.drawProgressPane(main_area, snap.asSlice());
        }

        const summary = ProgressSummary.fromRoot(root);
        _.drawInformationBar(info_area, summary, msgs.len);
    }

    /// Draw the hierarchical progress tree and gauge bars inside `area`.
    pub fn drawProgressPane(*_, area: Rect, snap: []const SnapshotItem) {
        if (area.width < 4 || area.height < 3) return;
        const border_style = CellStyle.fgColor(TuiColor.Cyan);
        const title_style = CellStyle.boldFg(TuiColor.White);
        _.buffer.drawBox(area, _.state.title, border_style, title_style);

        const inner = area.inner(1);
        if (inner.isEmpty()) return;

        let keys = List<Key>.new();
        defer keys.deinit();
        for (i of 0..snap.len) {
            keys.push(snap[i].key);
        }

        const start_idx: usize = if (_.state.progress_scroll < snap.len) _.state.progress_scroll else 0;
        const max_rows: usize = @intCast(inner.height);
        let row: usize = 0;

        while (row < max_rows && start_idx + row < snap.len) {
            const idx = start_idx + row;
            const item = snap[idx];
            const adj = Key.adjacency(keys.asSlice(), idx);
            let tp: ThroughputDisplay? = null;
            if (_.options.throughput) {
                tp = _.state.throughput.updateAndGet(item.key, item.task.progress);
            }
            const y: u16 = inner.y + @as(u16, @intCast(row));
            _.drawProgressRow(inner.x, y, inner.width, item.key, item.task, adj, tp);
            row += 1;
        }

        if (_.options.throughput) {
            _.state.throughput.reconcileKeys(keys.asSlice());
        }
    }

    /// Draw a single task row with tree prefix, name, inline progress bar, and formatted unit metrics.
    pub fn drawProgressRow(
        *_,
        x: u16,
        y: u16,
        width: u16,
        key: Key,
        task: ProgressTask,
        adj: Adjacency,
        tp: ThroughputDisplay?,
    ) {
        let line = List<u8>.new();
        defer line.deinit();

        const lvl = key.level();
        if (lvl > 1) {
            for (l of 1..lvl) {
                const loc = adj.get(@intCast(l)) ?? SiblingLocation.NotFound;
                if (l + 1 == lvl) {
                    appendSlice(&line, if (loc.hasBelow()) "|- " else "`- ");
                } else {
                    appendSlice(&line, if (loc.hasBelow()) "|  " else "   ");
                }
            }
        }
        appendSlice(&line, task.name);

        let name_style = CellStyle.default();
        if (pv := task.progress) {
            if (pv.state.state == ProgressState.Blocked) {
                name_style = CellStyle.fgColor(TuiColor.Yellow);
            } else if (pv.state.state == ProgressState.Halted) {
                name_style = CellStyle.fgColor(TuiColor.Red);
            } else if (pv.isComplete()) {
                name_style = CellStyle.fgColor(TuiColor.Green);
            }
        }

        // Split width into label column and progress/metric column
        const label_w: u16 = if (width > 40) width / 2 else width;
        * = _.buffer.drawText(x, y, line.asSlice(), name_style, label_w);

        if (width <= 40) return;
        const right_x: u16 = x + label_w + 1;
        const right_w: u16 = if (width > label_w + 1) width - label_w - 1 else 0;
        if (right_w < 8) return;

        if (pv := task.progress) {
            let metric = List<u8>.new();
            defer metric.deinit();
            if (frac := pv.fraction()) {
                const bar_w: usize = if (right_w > 28) 12 else 6;
                const filled: usize = @intFromFloat(frac * @as(f32, @floatFromInt(bar_w)));
                metric.push('[');
                for (b of 0..bar_w) {
                    metric.push(if (b < filled) '#' else '-');
                }
                metric.push(']');
                metric.push(' ');
            }
            const u = pv.unit ?? Unit.label("");
            u.formatValue(&metric, pv.step, pv.done_at, tp);
            const metric_style = CellStyle.fgColor(if (pv.isComplete()) TuiColor.Green else TuiColor.Cyan);
            * = _.buffer.drawText(right_x, y, metric.asSlice(), metric_style, right_w);
        }
    }

    /// Draw the scrollable message log pane inside `area`.
    pub fn drawMessagesPane(*_, area: Rect, msgs: []const LogMessage) {
        if (area.width < 4 || area.height < 3) return;
        const border_style = CellStyle.fgColor(TuiColor.Yellow);
        const title_style = CellStyle.boldFg(TuiColor.White);
        _.buffer.drawBox(area, "Messages", border_style, title_style);

        const inner = area.inner(1);
        if (inner.isEmpty()) return;

        // Filter out Info messages if hide_info_messages is enabled
        let visible = List<LogMessage>.new();
        defer visible.deinit();
        for (i of 0..msgs.len) {
            if (_.state.hide_info_messages && msgs[i].level == MessageLevel.Info) continue;
            visible.push(msgs[i]);
        }

        const max_rows: usize = @intCast(inner.height);
        const start_idx: usize = if (visible.len > max_rows) visible.len - max_rows else 0;

        let row: usize = 0;
        while (row < max_rows && start_idx + row < visible.len) {
            const msg = visible.ptr[start_idx + row];
            const y: u16 = inner.y + @as(u16, @intCast(row));
            _.drawMessageRow(inner.x, y, inner.width, msg);
            row += 1;
        }
    }

    /// Draw a single message line with timestamp, severity tag, origin, and body.
    pub fn drawMessageRow(*_, x: u16, y: u16, width: u16, msg: LogMessage) {
        let line = List<u8>.new();
        defer line.deinit();

        let tbuf: [16]u8 = @splat(0);
        const ts = formatTimeForMessages(msg.time_ms, &tbuf);
        appendSlice(&line, ts);
        appendSlice(&line, " [");
        appendSlice(&line, msg.level.label());
        appendSlice(&line, "] ");
        if (msg.origin.len > 0) {
            appendSlice(&line, msg.origin);
            appendSlice(&line, ": ");
        }
        appendSlice(&line, msg.text);

        let color = TuiColor.White;
        if (msg.level == MessageLevel.Failure) {
            color = TuiColor.Red;
        } else if (msg.level == MessageLevel.Success) {
            color = TuiColor.Green;
        } else {
            color = TuiColor.Cyan;
        }
        * = _.buffer.drawText(x, y, line.asSlice(), CellStyle.fgColor(color), width);
    }

    /// Draw the 1-row information/status footer bar.
    pub fn drawInformationBar(*_, area: Rect, summary: ProgressSummary, msg_count: usize) {
        if (area.isEmpty()) return;
        const bar_style = CellStyle.default().withReversed(true);
        _.buffer.fillRect(area, ' ', bar_style);

        let info = List<u8>.new();
        defer info.deinit();
        appendSlice(&info, " Tasks: ");
        appendUint(&info, summary.total_tasks);
        appendSlice(&info, " (done ");
        appendUint(&info, summary.completed_tasks);
        appendSlice(&info, ") | Msgs: ");
        appendUint(&info, msg_count);
        if (_.state.show_help) {
            appendSlice(&info, " | [q]uit [m]sgs [p]ause [h]elp");
        } else if (_.state.paused) {
            appendSlice(&info, " | PAUSED");
        } else {
            appendSlice(&info, " | Frame #");
            appendUint(&info, _.state.frame_count);
        }

        * = _.buffer.drawText(area.x, area.y, info.asSlice(), bar_style, area.width);
    }

    /// Render the current TUI buffer to plain text.
    pub fn dumpText(out: *List<u8>) {
        _.buffer.toPlainText(out);
    }
}

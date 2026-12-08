// Additional progress adapters: DoOrDiscard, SubProgress, ThroughputOnDrop, CountingReader/Writer (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { MessageLevel } from "./messages.cp";
import { Step, Unit, ThroughputDisplay, appendSlice } from "./unit.cp";
import { ProgressId, UNKNOWN_ID, ProgressState, ProgressValue, StepCounter, LogProgress } from "./progress.cp";
import { TreeRoot, TreeItem } from "./tree.cp";

/// Adapter that forwards progress calls to a `TreeItem` if present, or silently discards them
/// (mirrors `prodash::progress::DoOrDiscard`).
pub struct DoOrDiscard {
    pub inner: TreeItem?,

    pub static fn some(item: TreeItem): DoOrDiscard {
        return DoOrDiscard{ inner: item };
    }

    pub static fn discard(): DoOrDiscard {
        return DoOrDiscard{ inner: null };
    }

    pub fn isEnabled(): bool {
        return _.inner != null;
    }

    pub fn init(*_, max_val: Step?, unit: Unit?) {
        if (item := _.inner) {
            let mut_item = item;
            mut_item.init(max_val, unit);
            _.inner = mut_item;
        }
    }

    pub fn set(*_, val: Step) {
        if (item := _.inner) {
            let mut_item = item;
            mut_item.set(val);
            _.inner = mut_item;
        }
    }

    pub fn incBy(*_, delta: Step) {
        if (item := _.inner) {
            let mut_item = item;
            mut_item.incBy(delta);
            _.inner = mut_item;
        }
    }

    pub fn inc(*_) {
        _.incBy(1);
    }

    pub fn step(): Step {
        if (item := _.inner) return item.step();
        return 0;
    }

    pub fn max(): Step? {
        if (item := _.inner) return item.max();
        return null;
    }

    pub fn setMax(*_, new_max: Step?) {
        if (item := _.inner) {
            let mut_item = item;
            mut_item.setMax(new_max);
            _.inner = mut_item;
        }
    }

    pub fn name(): []const u8 {
        if (item := _.inner) return item.name();
        return "";
    }

    pub fn setName(*_, new_name: []const u8): !void {
        if (item := _.inner) {
            let mut_item = item;
            try mut_item.setName(new_name);
            _.inner = mut_item;
        }
    }

    pub fn addChild(*_, child_name: []const u8): !DoOrDiscard {
        if (item := _.inner) {
            let mut_item = item;
            const child = try mut_item.addChild(child_name);
            return DoOrDiscard.some(child);
        }
        return DoOrDiscard.discard();
    }

    pub fn addChildWithId(*_, child_name: []const u8, id: ProgressId): !DoOrDiscard {
        if (item := _.inner) {
            let mut_item = item;
            const child = try mut_item.addChildWithId(child_name, id);
            return DoOrDiscard.some(child);
        }
        return DoOrDiscard.discard();
    }

    pub fn message(*_, level: MessageLevel, text: []const u8): !void {
        if (item := _.inner) {
            let mut_item = item;
            try mut_item.message(level, text);
        }
    }

    pub fn info(*_, text: []const u8): !void {
        try _.message(MessageLevel.Info, text);
    }

    pub fn done(*_, text: []const u8): !void {
        try _.message(MessageLevel.Success, text);
    }

    pub fn fail(*_, text: []const u8): !void {
        try _.message(MessageLevel.Failure, text);
    }

    pub fn close(*_) {
        if (item := _.inner) {
            let mut_item = item;
            mut_item.close();
            _.inner = null;
        }
    }
}

/// Records start time and emits a throughput summary message on explicit `finish(elapsed)`
/// (mirrors `prodash::progress::ThroughputOnDrop`).
pub struct ThroughputOnDrop {
    pub item: TreeItem,
    pub unit: Unit,
    pub finished: bool,

    pub static fn wrap(item: TreeItem, unit: Unit): ThroughputOnDrop {
        return ThroughputOnDrop{
            item: item,
            unit: unit,
            finished: false,
        };
    }

    pub fn set(*_, val: Step) {
        _.item.set(val);
    }

    pub fn incBy(*_, delta: Step) {
        _.item.incBy(delta);
    }

    pub fn inc(*_) {
        _.item.inc();
    }

    pub fn step(): Step {
        return _.item.step();
    }

    pub fn finish(*_, elapsed: Duration): !void {
        if (_.finished) return;
        _.finished = true;
        let buf = List<u8>.new();
        defer buf.deinit();
        const tp = ThroughputDisplay.create(_.item.step(), elapsed);
        _.unit.formatValue(&buf, _.item.step(), _.item.max(), tp);
        try _.item.done(buf.asSlice());
    }
}

/// Slice reader wrapper that advances a `TreeItem` (or `StepCounter`) by bytes read
/// (mirrors `prodash::progress::Read`).
pub struct ProgressReader {
    pub data: []const u8,
    pub pos: usize,
    pub item: TreeItem?,
    pub counter: (*StepCounter)?,

    pub static fn fromSlice(data: []const u8, item: TreeItem?): ProgressReader {
        return ProgressReader{
            data: data,
            pos: 0,
            item: item,
            counter: null,
        };
    }

    pub static fn withCounter(data: []const u8, counter: *StepCounter): ProgressReader {
        return ProgressReader{
            data: data,
            pos: 0,
            item: null,
            counter: counter,
        };
    }

    pub fn read(*_, dest: []u8): usize {
        if (_.pos >= _.data.len || dest.len == 0) return 0;
        const avail = _.data.len - _.pos;
        const n = if (avail < dest.len) avail else dest.len;
        let i: usize = 0;
        while (i < n) {
            dest[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += n;
        if (it := _.item) {
            let mut_it = it;
            mut_it.incBy(n);
            _.item = mut_it;
        }
        if (cnt := _.counter) {
            * = cnt.fetchAdd(n);
        }
        return n;
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }
}

/// Byte writer wrapper that appends into a `List<u8>` and advances a `TreeItem` or `StepCounter`
/// (mirrors `prodash::progress::Write`).
pub struct ProgressWriter {
    pub out: *List<u8>,
    pub written: usize,
    pub item: TreeItem?,
    pub counter: (*StepCounter)?,

    pub static fn attach(out: *List<u8>, item: TreeItem?): ProgressWriter {
        return ProgressWriter{
            out: out,
            written: 0,
            item: item,
            counter: null,
        };
    }

    pub static fn withCounter(out: *List<u8>, counter: *StepCounter): ProgressWriter {
        return ProgressWriter{
            out: out,
            written: 0,
            item: null,
            counter: counter,
        };
    }

    pub fn write(*_, bytes: []const u8): usize {
        for (i of 0..bytes.len) {
            _.out.push(bytes[i]);
        }
        _.written += bytes.len;
        if (it := _.item) {
            let mut_it = it;
            mut_it.incBy(bytes.len);
            _.item = mut_it;
        }
        if (cnt := _.counter) {
            * = cnt.fetchAdd(bytes.len);
        }
        return bytes.len;
    }

    pub fn totalWritten(): usize {
        return _.written;
    }
}

/// Aggregates progress across multiple child tasks into a single summary.
pub struct ProgressSummary {
    pub total_tasks: usize,
    pub running_tasks: usize,
    pub blocked_tasks: usize,
    pub halted_tasks: usize,
    pub completed_tasks: usize,
    pub total_steps: Step,
    pub total_max: Step,

    pub static fn empty(): ProgressSummary {
        return ProgressSummary{
            total_tasks: 0,
            running_tasks: 0,
            blocked_tasks: 0,
            halted_tasks: 0,
            completed_tasks: 0,
            total_steps: 0,
            total_max: 0,
        };
    }

    pub static fn fromRoot(root: *const TreeRoot): ProgressSummary {
        let s = ProgressSummary.empty();
        for (i of 0..root.entries.len) {
            const e = root.entries.ptr[i];
            if (!e.active) continue;
            s.total_tasks += 1;
            if (pv := e.task.progress) {
                s.total_steps +|= pv.step;
                if (m := pv.done_at) {
                    s.total_max +|= m;
                }
                if (pv.isComplete()) {
                    s.completed_tasks += 1;
                } else if (pv.state.state == ProgressState.Blocked) {
                    s.blocked_tasks += 1;
                } else if (pv.state.state == ProgressState.Halted) {
                    s.halted_tasks += 1;
                } else {
                    s.running_tasks += 1;
                }
            } else {
                s.running_tasks += 1;
            }
        }
        return s;
    }

    pub fn overallFraction(): f32? {
        if (_.total_max == 0) return null;
        const ratio: f32 = @as(f32, @floatFromInt(_.total_steps)) / @as(f32, @floatFromInt(_.total_max));
        return if (ratio > 1.0) 1.0 else ratio;
    }
}

// Core progress types, Discard, Log, StepCounter, and I/O wrappers (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { MessageLevel } from "./messages.cp";
import { Step, Unit, ThroughputDisplay, appendSlice, appendUint } from "./unit.cp";

/// 4-byte stable task identifier (mirrors `prodash::progress::Id`).
pub type ProgressId = [4]u8;

/// Sentinel identifier for tasks without an explicit id.
pub const UNKNOWN_ID: ProgressId = [0, 0, 0, 0];

/// Operational state of a progress task.
pub enum ProgressState {
    Running,
    Blocked,
    Halted,

    pub fn label(): []const u8 {
        if (_ == ProgressState.Running) return "running";
        if (_ == ProgressState.Blocked) return "blocked";
        return "halted";
    }
}

/// Progress state detail including optional reason and estimated time of arrival.
pub struct ProgressStateInfo {
    pub state: ProgressState,
    pub reason: []const u8,
    pub eta_ms: i64?,

    pub static fn running(): ProgressStateInfo {
        return ProgressStateInfo{ state: ProgressState.Running, reason: "", eta_ms: null };
    }

    pub static fn blocked(reason: []const u8, eta_ms: i64?): ProgressStateInfo {
        return ProgressStateInfo{ state: ProgressState.Blocked, reason: reason, eta_ms: eta_ms };
    }

    pub static fn halted(reason: []const u8, eta_ms: i64?): ProgressStateInfo {
        return ProgressStateInfo{ state: ProgressState.Halted, reason: reason, eta_ms: eta_ms };
    }
}

/// Fractional progress value with current step, optional upper bound, unit, and state.
pub struct ProgressValue {
    pub step: Step,
    pub done_at: Step?,
    pub unit: Unit?,
    pub state: ProgressStateInfo,

    pub static fn new(done_at: Step?, unit: Unit?): ProgressValue {
        return ProgressValue{
            step: 0,
            done_at: done_at,
            unit: unit,
            state: ProgressStateInfo.running(),
        };
    }

    pub fn fraction(): f32? {
        if (max_val := _.done_at) {
            if (max_val == 0) return 1.0;
            const num: f32 = @floatFromInt(_.step);
            const den: f32 = @floatFromInt(max_val);
            const ratio = num / den;
            return if (ratio > 1.0) 1.0 else ratio;
        }
        return null;
    }

    pub fn isComplete(): bool {
        if (max_val := _.done_at) {
            return _.step >= max_val;
        }
        return false;
    }

    pub fn remaining(): Step? {
        if (max_val := _.done_at) {
            return if (max_val > _.step) max_val - _.step else 0;
        }
        return null;
    }

    pub fn set(*_, step: Step) {
        _.step = step;
    }

    pub fn incBy(*_, delta: Step) {
        _.step +|= delta;
    }

    pub fn inc(*_) {
        _.step +|= 1;
    }
}

/// A named task entry stored in a progress tree.
pub struct ProgressTask {
    pub name: []const u8,
    pub id: ProgressId,
    pub progress: ProgressValue?,

    pub static fn create(name: []const u8, id: ProgressId): ProgressTask {
        return ProgressTask{
            name: name,
            id: id,
            progress: null,
        };
    }

    pub static fn withProgress(name: []const u8, id: ProgressId, value: ProgressValue): ProgressTask {
        return ProgressTask{
            name: name,
            id: id,
            progress: value,
        };
    }

    pub fn hasProgress(): bool {
        return _.progress != null;
    }
}

/// No-op progress sink mirroring `prodash::progress::Discard`.
pub struct DiscardProgress {
    pub id: ProgressId,

    pub static fn new(): DiscardProgress {
        return DiscardProgress{ id: UNKNOWN_ID };
    }

    pub fn init(*_, _max: Step?, _unit: Unit?) {}
    pub fn set(*_, _step: Step) {}
    pub fn incBy(*_, _step: Step) {}
    pub fn inc(*_) {}
    pub fn step(): Step {
        return 0;
    }
    pub fn setName(*_, _name: []const u8) {}
    pub fn name(): []const u8 {
        return "";
    }
    pub fn addChild(child_name: []const u8): DiscardProgress {
        * = child_name;
        return DiscardProgress.new();
    }
    pub fn addChildWithId(child_name: []const u8, child_id: ProgressId): DiscardProgress {
        * = child_name;
        return DiscardProgress{ id: child_id };
    }
    pub fn message(*_, _level: MessageLevel, _msg: []const u8) {}
    pub fn info(*_, _msg: []const u8) {}
    pub fn done(*_, _msg: []const u8) {}
    pub fn fail(*_, _msg: []const u8) {}
}

/// Shared step counter usable across sub-tasks (mirrors `progress::StepShared`).
pub struct StepCounter {
    pub value: Step,

    pub static fn new(initial: Step): StepCounter {
        return StepCounter{ value: initial };
    }

    pub fn load(): Step {
        return _.value;
    }

    pub fn store(*_, v: Step) {
        _.value = v;
    }

    pub fn fetchAdd(*_, delta: Step): Step {
        const prev = _.value;
        _.value +|= delta;
        return prev;
    }

    pub fn reset(*_) {
        _.value = 0;
    }
}

/// Log-based progress reporter that appends formatted progress & message lines to an output buffer.
pub struct LogProgress {
    pub task_name: []const u8,
    pub id: ProgressId,
    pub max_step: Step?,
    pub current_step: Step,
    pub unit: Unit?,
    pub current_level: usize,
    pub max_level: usize?,
    pub lines: List<u8>,

    pub static fn new(task_name: []const u8, max_level: usize?): LogProgress {
        return LogProgress{
            task_name: task_name,
            id: UNKNOWN_ID,
            max_step: null,
            current_step: 0,
            unit: null,
            current_level: 0,
            max_level: max_level,
            lines: List<u8>.new(),
        };
    }

    pub fn deinit(*_) {
        _.lines.deinit();
    }

    pub fn init(*_, max: Step?, unit: Unit?) {
        _.max_step = max;
        _.unit = unit;
        _.current_step = 0;
    }

    pub fn set(*_, val: Step) {
        _.current_step = val;
    }

    pub fn incBy(*_, delta: Step) {
        _.current_step +|= delta;
    }

    pub fn inc(*_) {
        _.current_step +|= 1;
    }

    pub fn step(): Step {
        return _.current_step;
    }

    pub fn setName(*_, new_name: []const u8) {
        _.task_name = new_name;
    }

    pub fn name(): []const u8 {
        return _.task_name;
    }

    pub fn isWithinMaxLevel(): bool {
        if (ml := _.max_level) {
            return _.current_level <= ml;
        }
        return true;
    }

    pub fn emitLine(*_, level: MessageLevel, msg: []const u8) {
        if (!_.isWithinMaxLevel()) return;
        appendSlice(&_.lines, "[");
        appendSlice(&_.lines, level.label());
        appendSlice(&_.lines, "] ");
        if (_.task_name.len > 0) {
            appendSlice(&_.lines, _.task_name);
            appendSlice(&_.lines, ": ");
        }
        appendSlice(&_.lines, msg);
        _.lines.push('\n');
    }

    pub fn info(*_, msg: []const u8) {
        _.emitLine(MessageLevel.Info, msg);
    }

    pub fn done(*_, msg: []const u8) {
        _.emitLine(MessageLevel.Success, msg);
    }

    pub fn fail(*_, msg: []const u8) {
        _.emitLine(MessageLevel.Failure, msg);
    }

    /// Emit a formatted throughput summary line for elapsed duration `elapsed`.
    pub fn showThroughput(*_, elapsed: Duration) {
        if (!_.isWithinMaxLevel()) return;
        const u = _.unit ?? Unit.label("items");
        let tmp = List<u8>.new();
        defer tmp.deinit();
        const tp = ThroughputDisplay.create(_.current_step, elapsed);
        u.formatValue(&tmp, _.current_step, _.max_step, tp);
        _.emitLine(MessageLevel.Info, tmp.asSlice());
    }

    pub fn output(): []const u8 {
        return _.lines.asSlice();
    }
}

/// Helper that tracks bytes transferred through read/write operations and updates a `StepCounter`.
pub struct IoProgressTracker {
    pub counter: *StepCounter,
    pub total_calls: usize,

    pub static fn attach(counter: *StepCounter): IoProgressTracker {
        return IoProgressTracker{ counter: counter, total_calls: 0 };
    }

    pub fn recordBytes(*_, n: usize) {
        * = _.counter.fetchAdd(n);
        _.total_calls += 1;
    }

    pub fn bytesTransferred(): Step {
        return _.counter.load();
    }
}

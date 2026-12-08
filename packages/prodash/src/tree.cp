// Hierarchical progress tree (TreeOptions, TreeRoot, TreeItem) (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { MessageLevel, LogMessage, MessageCopyState, MessageRingBuffer } from "./messages.cp";
import { Key, KeyId, Level } from "./key.cp";
import { Step, Unit, ThroughputDisplay } from "./unit.cp";
import { ProgressId, UNKNOWN_ID, ProgressState, ProgressStateInfo, ProgressValue, ProgressTask } from "./progress.cp";

/// Configuration options for creating a `TreeRoot`.
pub struct TreeOptions {
    pub initial_capacity: usize,
    pub message_buffer_capacity: usize,
    pub auto_remove_empty: bool,

    pub static fn default(): TreeOptions {
        return TreeOptions{
            initial_capacity: 64,
            message_buffer_capacity: 200,
            auto_remove_empty: true,
        };
    }

    pub fn withInitialCapacity(cap: usize): TreeOptions {
        return TreeOptions{
            initial_capacity: cap,
            message_buffer_capacity: _.message_buffer_capacity,
            auto_remove_empty: _.auto_remove_empty,
        };
    }

    pub fn withMessageBufferCapacity(cap: usize): TreeOptions {
        return TreeOptions{
            initial_capacity: _.initial_capacity,
            message_buffer_capacity: cap,
            auto_remove_empty: _.auto_remove_empty,
        };
    }

    pub fn create(allocator: std.mem.Allocator): TreeRoot {
        return TreeRoot.withOptions(allocator, _);
    }
}

/// A (Key, Task) entry stored inside `TreeRoot`.
pub struct TreeEntry {
    pub key: Key,
    pub task: ProgressTask,
    pub active: bool,
    pub next_child_id: KeyId,
}

/// Snapshot pair of `(Key, ProgressTask)` returned by `TreeRoot.sortedSnapshot`.
pub struct SnapshotItem {
    pub key: Key,
    pub task: ProgressTask,
}

/// Root of a hierarchical progress tree holding all tasks and a message ring buffer.
pub struct TreeRoot {
    pub allocator: std.mem.Allocator,
    pub entries: List<TreeEntry>,
    pub messages: MessageRingBuffer,
    pub next_root_child_id: KeyId,
    pub current_time_ms: i64,

    pub static fn new(allocator: std.mem.Allocator): TreeRoot {
        return TreeRoot.withOptions(allocator, TreeOptions.default());
    }

    pub static fn withOptions(allocator: std.mem.Allocator, opts: TreeOptions): TreeRoot {
        return TreeRoot{
            allocator: allocator,
            entries: List<TreeEntry>.new(),
            messages: MessageRingBuffer.withCapacity(allocator, opts.message_buffer_capacity),
            next_root_child_id: 1,
            current_time_ms: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.len) {
            if (_.entries.ptr[i].task.name.len > 0) {
                _.allocator.free(_.entries.ptr[i].task.name);
            }
        }
        _.entries.deinit();
        _.messages.deinit();
    }

    /// Set the logical clock (milliseconds since epoch) used when recording messages.
    pub fn setCurrentTimeMs(*_, now_ms: i64) {
        _.current_time_ms = now_ms;
    }

    /// Count active tasks in the tree.
    pub fn numTasks(): usize {
        let count: usize = 0;
        for (i of 0.._.entries.len) {
            if (_.entries.ptr[i].active) count += 1;
        }
        return count;
    }

    /// Capacity of the internal message ring buffer.
    pub fn messagesCapacity(): usize {
        return _.messages.capacity();
    }

    /// Find entry index by exact `Key`.
    pub fn findIndex(key: Key): usize? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].active && _.entries.ptr[i].key.eql(key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Add a new top-level child task with default `UNKNOWN_ID`.
    pub fn addChild(*_, name: []const u8): !TreeItem {
        return _.addChildWithId(name, UNKNOWN_ID);
    }

    /// Add a new top-level child task with an explicit 4-byte `ProgressId`.
    pub fn addChildWithId(*_, name: []const u8, id: ProgressId): !TreeItem {
        const child_id = _.next_root_child_id;
        _.next_root_child_id +%= 1;
        const key = Key.root().addChild(child_id);
        try _.insertEntry(key, name, id);
        return TreeItem{ root: _, key: key };
    }

    /// Internal helper to insert a new child under `parent_key`.
    pub fn addNestedChild(*_, parent_key: Key, name: []const u8, id: ProgressId): !TreeItem {
        let child_id: KeyId = 1;
        if (idx := _.findIndex(parent_key)) {
            child_id = _.entries.ptr[idx].next_child_id;
            _.entries.ptr[idx].next_child_id +%= 1;
        } else {
            child_id = _.next_root_child_id;
            _.next_root_child_id +%= 1;
        }
        const key = parent_key.addChild(child_id);
        try _.insertEntry(key, name, id);
        return TreeItem{ root: _, key: key };
    }

    fn insertEntry(*_, key: Key, name: []const u8, id: ProgressId): !void {
        const name_copy = try _.allocator.dupe(u8, name);
        _.entries.push(TreeEntry{
            key: key,
            task: ProgressTask.create(name_copy, id),
            active: true,
            next_child_id: 1,
        });
    }

    /// Remove a task entry and mark it inactive.
    pub fn removeKey(*_, key: Key): bool {
        if (idx := _.findIndex(key)) {
            _.entries.ptr[idx].active = false;
            return true;
        }
        return false;
    }

    /// Remove all descendants of `parent_key` (or all tasks if `parent_key` is root).
    pub fn forgetChildren(*_, parent_key: Key): usize {
        let removed: usize = 0;
        for (i of 0.._.entries.len) {
            if (!_.entries.ptr[i].active) continue;
            if (parent_key.level() == 0 || parent_key.isAncestorOf(_.entries.ptr[i].key)) {
                _.entries.ptr[i].active = false;
                removed += 1;
            }
        }
        return removed;
    }

    /// Fill `out` with a lexicographically sorted snapshot of all active `(Key, Task)` entries.
    pub fn sortedSnapshot(out: *List<SnapshotItem>) {
        out.clear();
        for (i of 0.._.entries.len) {
            if (_.entries.ptr[i].active) {
                out.push(SnapshotItem{
                    key: _.entries.ptr[i].key,
                    task: _.entries.ptr[i].task,
                });
            }
        }
        // Insertion sort by Key.cmp (deterministic, stable, fast for typical progress trees)
        let i: usize = 1;
        while (i < out.len) {
            const cur = out.ptr[i];
            let j: usize = i;
            while (j > 0 && cur.key.lessThan(out.ptr[j - 1].key)) {
                out.ptr[j] = out.ptr[j - 1];
                j -= 1;
            }
            out.ptr[j] = cur;
            i += 1;
        }
    }

    /// Copy all buffered messages into `out`.
    pub fn copyMessages(out: *List<LogMessage>) {
        _.messages.copyAll(out);
    }

    /// Copy only newly received messages since `prev` into `out`.
    pub fn copyNewMessages(out: *List<LogMessage>, prev: MessageCopyState?): MessageCopyState {
        return _.messages.copyNew(out, prev);
    }

    /// Push a message directly to the root ring buffer.
    pub fn pushMessage(*_, level: MessageLevel, origin: []const u8, text: []const u8): !void {
        try _.messages.pushOverwrite(_.current_time_ms, level, origin, text);
    }
}

/// Handle to a task node inside a `TreeRoot`.
pub struct TreeItem {
    pub root: *TreeRoot,
    pub key: Key,

    pub fn id(): ProgressId {
        if (idx := _.root.findIndex(_.key)) {
            return _.root.entries.ptr[idx].task.id;
        }
        return UNKNOWN_ID;
    }

    pub fn name(): []const u8 {
        if (idx := _.root.findIndex(_.key)) {
            return _.root.entries.ptr[idx].task.name;
        }
        return "";
    }

    pub fn setName(*_, new_name: []const u8): !void {
        if (idx := _.root.findIndex(_.key)) {
            const copy = try _.root.allocator.dupe(u8, new_name);
            if (_.root.entries.ptr[idx].task.name.len > 0) {
                _.root.allocator.free(_.root.entries.ptr[idx].task.name);
            }
            _.root.entries.ptr[idx].task.name = copy;
        }
    }

    /// Initialize progress bounds and display unit on this task.
    pub fn init(*_, max_val: Step?, unit: Unit?) {
        if (idx := _.root.findIndex(_.key)) {
            _.root.entries.ptr[idx].task.progress = ProgressValue.new(max_val, unit);
        }
    }

    pub fn set(*_, val: Step) {
        if (idx := _.root.findIndex(_.key)) {
            if (_.root.entries.ptr[idx].task.progress == null) {
                _.root.entries.ptr[idx].task.progress = ProgressValue.new(null, null);
            }
            if (pv := _.root.entries.ptr[idx].task.progress) {
                let updated = pv;
                updated.set(val);
                _.root.entries.ptr[idx].task.progress = updated;
            }
        }
    }

    pub fn incBy(*_, delta: Step) {
        if (idx := _.root.findIndex(_.key)) {
            if (_.root.entries.ptr[idx].task.progress == null) {
                _.root.entries.ptr[idx].task.progress = ProgressValue.new(null, null);
            }
            if (pv := _.root.entries.ptr[idx].task.progress) {
                let updated = pv;
                updated.incBy(delta);
                _.root.entries.ptr[idx].task.progress = updated;
            }
        }
    }

    pub fn inc(*_) {
        _.incBy(1);
    }

    pub fn step(): Step {
        if (idx := _.root.findIndex(_.key)) {
            if (pv := _.root.entries.ptr[idx].task.progress) {
                return pv.step;
            }
        }
        return 0;
    }

    pub fn max(): Step? {
        if (idx := _.root.findIndex(_.key)) {
            if (pv := _.root.entries.ptr[idx].task.progress) {
                return pv.done_at;
            }
        }
        return null;
    }

    pub fn setMax(*_, new_max: Step?) {
        if (idx := _.root.findIndex(_.key)) {
            if (pv := _.root.entries.ptr[idx].task.progress) {
                let updated = pv;
                updated.done_at = new_max;
                _.root.entries.ptr[idx].task.progress = updated;
            }
        }
    }

    pub fn blocked(*_, reason: []const u8, eta_ms: i64?) {
        if (idx := _.root.findIndex(_.key)) {
            if (pv := _.root.entries.ptr[idx].task.progress) {
                let updated = pv;
                updated.state = ProgressStateInfo.blocked(reason, eta_ms);
                _.root.entries.ptr[idx].task.progress = updated;
            }
        }
    }

    pub fn halted(*_, reason: []const u8, eta_ms: i64?) {
        if (idx := _.root.findIndex(_.key)) {
            if (pv := _.root.entries.ptr[idx].task.progress) {
                let updated = pv;
                updated.state = ProgressStateInfo.halted(reason, eta_ms);
                _.root.entries.ptr[idx].task.progress = updated;
            }
        }
    }

    pub fn running(*_) {
        if (idx := _.root.findIndex(_.key)) {
            if (pv := _.root.entries.ptr[idx].task.progress) {
                let updated = pv;
                updated.state = ProgressStateInfo.running();
                _.root.entries.ptr[idx].task.progress = updated;
            }
        }
    }

    pub fn addChild(*_, child_name: []const u8): !TreeItem {
        return _.root.addNestedChild(_.key, child_name, UNKNOWN_ID);
    }

    pub fn addChildWithId(*_, child_name: []const u8, child_id: ProgressId): !TreeItem {
        return _.root.addNestedChild(_.key, child_name, child_id);
    }

    pub fn message(*_, level: MessageLevel, text: []const u8): !void {
        try _.root.pushMessage(level, _.name(), text);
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

    /// Remove this item (and optionally its descendants) from the tree.
    pub fn close(*_) {
        * = _.root.forgetChildren(_.key);
        * = _.root.removeKey(_.key);
    }
}

// packages/chromium-bidi/src/bidi_command_queue.cp
// Per-context serialized command scheduler ensuring sequential execution per top-level context
// while allowing independent tabs to execute concurrently (`ProcessingQueue.js`).

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Execution status of a scheduled BiDi command.
pub enum ScheduledCmdState {
    Queued = 0,
    Running = 1,
    Completed = 2,
    Failed = 3,
}

/// Scheduled command item keyed by top-level context ID.
pub struct ScheduledBidiCommand {
    pub commandId: u64 = 0;
    pub contextKey: string = "global";
    pub method: string = "";
    pub state: ScheduledCmdState = ScheduledCmdState.Queued;
    pub enqueuedAtMs: u64 = 0;
    pub finishedAtMs: u64 = 0;
}

/// Per-context serialized command scheduler.
pub struct ContextCommandScheduler {
    pub items: ManagedVec<ScheduledBidiCommand>;
    pub totalCompleted: u64;

    pub static fn init(): ContextCommandScheduler {
        return ContextCommandScheduler{
            items: ManagedVec<ScheduledBidiCommand>.init(std.heap.page_allocator),
            totalCompleted: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.items.deinit();
    }

    pub fn enqueue(*_, alloc: std.mem.Allocator, cmdId: u64, contextKey: string, method: string, nowMs: u64): void! {
        if (_.items.capacity() == 0) _.items.alloc = alloc;
        try _.items.push(ScheduledBidiCommand{
            commandId: cmdId,
            contextKey: if (contextKey.len > 0) contextKey else "global",
            method: method,
            state: ScheduledCmdState.Queued,
            enqueuedAtMs: nowMs,
        });
    }

    /// Check if `contextKey` already has a `Running` command.
    pub fn isContextBusy(contextKey: string): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].state == ScheduledCmdState.Running &&
                std.mem.eql(u8, _.items.items[i].contextKey, contextKey)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Claim the next runnable queued command whose `contextKey` is not currently busy.
    pub fn claimNextRunnable(*_): ScheduledBidiCommand? {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].state == ScheduledCmdState.Queued) {
                if (!_.isContextBusy(_.items.items[i].contextKey)) {
                    _.items.items[i].state = ScheduledCmdState.Running;
                    return _.items.items[i];
                }
            }
            i += 1;
        }
        return null;
    }

    /// Mark a running command as completed or failed.
    pub fn finishCommand(*_, cmdId: u64, succeeded: bool, nowMs: u64): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].commandId == cmdId && _.items.items[i].state == ScheduledCmdState.Running) {
                _.items.items[i].state = if (succeeded) ScheduledCmdState.Completed else ScheduledCmdState.Failed;
                _.items.items[i].finishedAtMs = nowMs;
                _.totalCompleted += 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn pendingCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].state == ScheduledCmdState.Queued) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

// packages/chromium-bidi/src/bidi_dialog_queue.cp
// Per-context JavaScript user prompt queue & history (`browsingContext.handleUserPrompt`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { UserPromptType } from "./browsing_context.cp";
import { BidiException } from "./protocol_errors.cp";

/// Queued JavaScript dialog entry.
pub struct DialogEntry {
    pub id: u64 = 0;
    pub contextId: string = "";
    pub promptType: UserPromptType = UserPromptType.Alert;
    pub message: string = "";
    pub defaultValue: string = "";
    pub handled: bool = false;
    pub accepted: bool = false;
    pub userText: string = "";
    pub openedAtMs: u64 = 0;
    pub closedAtMs: u64 = 0;
}

/// Manages open and historical JS user prompts across all browsing contexts.
pub struct DialogQueueManager {
    pub dialogs: ManagedVec<DialogEntry>;
    pub nextId: u64;

    pub static fn init(): DialogQueueManager {
        return DialogQueueManager{
            dialogs: ManagedVec<DialogEntry>.init(std.heap.page_allocator),
            nextId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.dialogs.deinit();
    }

    pub fn openDialog(
        *_,
        alloc: std.mem.Allocator,
        contextId: string,
        pType: UserPromptType,
        message: string,
        defaultVal: string,
        nowMs: u64,
    ): u64! {
        const id = _.nextId;
        _.nextId += 1;
        if (_.dialogs.capacity() == 0) _.dialogs.alloc = alloc;
        try _.dialogs.push(DialogEntry{
            id: id,
            contextId: contextId,
            promptType: pType,
            message: message,
            defaultValue: defaultVal,
            openedAtMs: nowMs,
        });
        return id;
    }

    /// Find the oldest unhandled dialog for `contextId`.
    pub fn findOpenForContext(contextId: string): usize? {
        let i: usize = 0;
        while (i < _.dialogs.items.len) {
            if (!_.dialogs.items[i].handled && std.mem.eql(u8, _.dialogs.items[i].contextId, contextId)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Resolve the active dialog for `contextId` (`browsingContext.handleUserPrompt`).
    pub fn handleDialog(*_, contextId: string, accept: bool, userText: string, nowMs: u64): BidiException? {
        const idx = _.findOpenForContext(contextId) orelse {
            return BidiException{ errorCode: .NoSuchAlert, message: "No open user prompt for browsing context" };
        };
        _.dialogs.items[idx].handled = true;
        _.dialogs.items[idx].accepted = accept;
        _.dialogs.items[idx].userText = userText;
        _.dialogs.items[idx].closedAtMs = nowMs;
        return null;
    }

    pub fn openCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.dialogs.items.len) {
            if (!_.dialogs.items[i].handled) cnt += 1;
            i += 1;
        }
        return cnt;
    }

    /// Dismiss all open dialogs belonging to a closing context.
    pub fn dismissAllForContext(*_, contextId: string, nowMs: u64): usize {
        let dismissed: usize = 0;
        let i: usize = 0;
        while (i < _.dialogs.items.len) {
            if (!_.dialogs.items[i].handled && std.mem.eql(u8, _.dialogs.items[i].contextId, contextId)) {
                _.dialogs.items[i].handled = true;
                _.dialogs.items[i].accepted = false;
                _.dialogs.items[i].closedAtMs = nowMs;
                dismissed += 1;
            }
            i += 1;
        }
        return dismissed;
    }
}

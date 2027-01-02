// packages/chromium-bidi/src/bidi_cdp_session_pool.cp
// Bidirectional CDP sessionId <-> targetId <-> browsingContextId pool (`CdpTargetManager.js`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { CdpTargetKind } from "./cdp_connection.cp";

/// Binding between a CDP flat session ID, target ID, and BiDi browsing context / user context.
pub struct CdpSessionBinding {
    pub sessionId: string = "";
    pub targetId: string = "";
    pub contextId: string = "";
    pub userContextId: string = "default";
    pub kind: CdpTargetKind = CdpTargetKind.Page;
    pub active: bool = true;
    pub commandsSent: u64 = 0;
    pub eventsReceived: u64 = 0;
}

/// Fast bidirectional index of active CDP flat sessions (`CdpTargetManager.js`).
pub struct CdpSessionPool {
    pub bindings: ManagedVec<CdpSessionBinding>;

    pub static fn init(): CdpSessionPool {
        return CdpSessionPool{ bindings: ManagedVec<CdpSessionBinding>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.bindings.deinit();
    }

    pub fn attach(*_, alloc: std.mem.Allocator, b: CdpSessionBinding): void! {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (std.mem.eql(u8, _.bindings.items[i].sessionId, b.sessionId)) {
                _.bindings.items[i] = b;
                return;
            }
            i += 1;
        }
        if (_.bindings.capacity() == 0) _.bindings.alloc = alloc;
        try _.bindings.push(b);
    }

    pub fn detach(*_, sessionId: string): bool {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active && std.mem.eql(u8, _.bindings.items[i].sessionId, sessionId)) {
                _.bindings.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn findBySession(sessionId: string): CdpSessionBinding? {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active && std.mem.eql(u8, _.bindings.items[i].sessionId, sessionId)) {
                return _.bindings.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn findByContext(contextId: string): CdpSessionBinding? {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active && std.mem.eql(u8, _.bindings.items[i].contextId, contextId)) {
                return _.bindings.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn recordCommand(*_, sessionId: string) {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active && std.mem.eql(u8, _.bindings.items[i].sessionId, sessionId)) {
                _.bindings.items[i].commandsSent += 1;
                return;
            }
            i += 1;
        }
    }

    pub fn recordEvent(*_, sessionId: string) {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active && std.mem.eql(u8, _.bindings.items[i].sessionId, sessionId)) {
                _.bindings.items[i].eventsReceived += 1;
                return;
            }
            i += 1;
        }
    }

    pub fn activeCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active) cnt += 1;
            i += 1;
        }
        return cnt;
    }

    pub fn detachAllForUserContext(*_, ucId: string): usize {
        let detached: usize = 0;
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (_.bindings.items[i].active && std.mem.eql(u8, _.bindings.items[i].userContextId, ucId)) {
                _.bindings.items[i].active = false;
                detached += 1;
            }
            i += 1;
        }
        return detached;
    }
}

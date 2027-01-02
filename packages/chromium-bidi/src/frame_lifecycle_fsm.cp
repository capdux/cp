// packages/chromium-bidi/src/frame_lifecycle_fsm.cp
// Chromium Frame & Document lifecycle state machine: loaderId <-> documentId <-> realmId correlation,
// OOPIF target swap migration, and `wait` readiness condition evaluation for navigate/reload.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { ReadinessState } from "./browsing_context.cp";

/// Document lifecycle phase within a Chromium frame.
pub enum DocumentPhase {
    InitialEmpty = 0,
    Provisional = 1,
    Committed = 2,
    DomContentLoaded = 3,
    Complete = 4,
    Detached = 5,
}

/// Check if a `DocumentPhase` satisfies the requested `ReadinessState` (`none` | `interactive` | `complete`).
pub fn phaseSatisfiesReadiness(phase: DocumentPhase, wait: ReadinessState): bool {
    return switch (wait) {
        ReadinessState.None => true,
        ReadinessState.Interactive => @intFromEnum(phase) >= @intFromEnum(DocumentPhase.DomContentLoaded),
        ReadinessState.Complete => @intFromEnum(phase) >= @intFromEnum(DocumentPhase.Complete),
    };
}

/// Per-frame document & target binding tracked across navigations and OOPIF swaps.
pub struct FrameLifecycleState {
    pub frameId: string = "";
    pub parentFrameId: string = "";
    pub targetId: string = "";
    pub sessionId: string = "";
    pub currentLoaderId: string = "";
    pub currentUrl: string = "about:blank";
    pub securityOrigin: string = "null";
    pub defaultRealmId: string = "";
    pub phase: DocumentPhase = DocumentPhase.InitialEmpty;
    pub navigationCount: u64 = 0;
    pub swapCount: u32 = 0;
}

/// Tracks all active frames' document lifecycle and OOPIF target swaps (`BrowsingContextImpl.js`).
pub struct FrameLifecycleRegistry {
    pub frames: ManagedVec<FrameLifecycleState>;

    pub static fn init(): FrameLifecycleRegistry {
        return FrameLifecycleRegistry{ frames: ManagedVec<FrameLifecycleState>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.frames.deinit();
    }

    pub fn registerFrame(*_, alloc: std.mem.Allocator, frame: FrameLifecycleState): void! {
        let i: usize = 0;
        while (i < _.frames.items.len) {
            if (std.mem.eql(u8, _.frames.items[i].frameId, frame.frameId)) {
                _.frames.items[i] = frame;
                return;
            }
            i += 1;
        }
        if (_.frames.capacity() == 0) _.frames.alloc = alloc;
        try _.frames.push(frame);
    }

    fn findIndex(frameId: string): usize? {
        let i: usize = 0;
        while (i < _.frames.items.len) {
            if (std.mem.eql(u8, _.frames.items[i].frameId, frameId)) return i;
            i += 1;
        }
        return null;
    }

    pub fn onProvisionalNavigation(*_, frameId: string, loaderId: string, url: string): bool {
        const idx = _.findIndex(frameId) orelse return false;
        _.frames.items[idx].currentLoaderId = loaderId;
        _.frames.items[idx].currentUrl = url;
        _.frames.items[idx].phase = DocumentPhase.Provisional;
        _.frames.items[idx].navigationCount += 1;
        return true;
    }

    pub fn onFrameCommitted(*_, frameId: string, loaderId: string, url: string, origin: string): bool {
        const idx = _.findIndex(frameId) orelse return false;
        _.frames.items[idx].currentLoaderId = loaderId;
        _.frames.items[idx].currentUrl = url;
        _.frames.items[idx].securityOrigin = origin;
        _.frames.items[idx].phase = DocumentPhase.Committed;
        return true;
    }

    pub fn onDomContentLoaded(*_, frameId: string, loaderId: string): bool {
        const idx = _.findIndex(frameId) orelse return false;
        if (loaderId.len > 0 && !std.mem.eql(u8, _.frames.items[idx].currentLoaderId, loaderId)) return false;
        _.frames.items[idx].phase = DocumentPhase.DomContentLoaded;
        return true;
    }

    pub fn onLoadComplete(*_, frameId: string, loaderId: string): bool {
        const idx = _.findIndex(frameId) orelse return false;
        if (loaderId.len > 0 && !std.mem.eql(u8, _.frames.items[idx].currentLoaderId, loaderId)) return false;
        _.frames.items[idx].phase = DocumentPhase.Complete;
        return true;
    }

    /// Migrate a frame to a new OOPIF CDP target/session (`Page.frameDetached(reason="swap")`).
    pub fn onOopifTargetSwap(*_, frameId: string, newTargetId: string, newSessionId: string): bool {
        const idx = _.findIndex(frameId) orelse return false;
        _.frames.items[idx].targetId = newTargetId;
        _.frames.items[idx].sessionId = newSessionId;
        _.frames.items[idx].swapCount += 1;
        return true;
    }

    pub fn onFrameDetached(*_, frameId: string): bool {
        const idx = _.findIndex(frameId) orelse return false;
        _.frames.items[idx].phase = DocumentPhase.Detached;
        return true;
    }

    pub fn getFrame(frameId: string): FrameLifecycleState? {
        if (idx := _.findIndex(frameId)) return _.frames.items[idx];
        return null;
    }

    pub fn isReady(frameId: string, wait: ReadinessState): bool {
        if (f := _.getFrame(frameId)) {
            return phaseSatisfiesReadiness(f.phase, wait);
        }
        return false;
    }
}

// packages/chromium-bidi/src/cdp_target_bridge.cp
// Deep pure-CP port of `CdpTarget.js` (922L) + `CdpTargetManager.js` (496L):
// PreloadScript CDP handle tracking, Fetch.RequestPattern translation, target hierarchy, and domain bootstrap.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { CdpTarget, CdpTargetKind, CdpConnection } from "./cdp_connection.cp";
import { BidiUrlPattern, InterceptPhase } from "./network_core.cp";

/// CDP `Fetch.RequestPattern` generated from a BiDi `NetworkIntercept`.
pub struct CdpFetchPattern {
    pub urlPattern: []u8 = "",
    pub requestStage: string = "Request", // "Request" or "Response"

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.urlPattern.len > 0) unsafe { alloc.free(_.urlPattern); }
    }
}

/// Convert a BiDi `BidiUrlPattern` + `InterceptPhase` into a CDP `Fetch.RequestPattern` (`CdpTarget.js`).
pub fn bidiPatternToCdpFetchPattern(alloc: std.mem.Allocator, pat: BidiUrlPattern, phase: InterceptPhase): CdpFetchPattern! {
    const stage: string = if (phase == InterceptPhase.ResponseStarted) "Response" else "Request";
    if (pat.isExactString) {
        return CdpFetchPattern{
            urlPattern: try unsafe { alloc.dupe(u8, pat.exactPattern) },
            requestStage: stage,
        };
    }

    let out = OwnedBytes.init(alloc);
    if (pat.protocol.len > 0) {
        try out.appendSlice(pat.protocol);
        try out.appendSlice("://");
    } else {
        try out.appendSlice("*://");
    }
    if (pat.hostname.len > 0) {
        try out.appendSlice(pat.hostname);
    } else {
        try out.appendByte('*');
    }
    if (pat.port.len > 0) {
        try out.appendByte(':');
        try out.appendSlice(pat.port);
    }
    if (pat.pathname.len > 0) {
        if (pat.pathname[0] != '/') try out.appendByte('/');
        try out.appendSlice(pat.pathname);
    } else {
        try out.appendSlice("/*");
    }
    if (pat.search.len > 0) {
        try out.appendByte('?');
        try out.appendSlice(pat.search);
    }
    return CdpFetchPattern{
        urlPattern: try out.toOwnedSlice(),
        requestStage: stage,
    };
}

/// Mapping between a BiDi `PreloadScript` ID and its per-target CDP `Page.ScriptIdentifier`.
pub struct TargetPreloadHandle {
    pub bidiScriptId: string = "";
    pub targetId: string = "";
    pub cdpScriptIdentifier: string = "";
    pub sandbox: string = "";
    pub removed: bool = false;
}

/// Tracks CDP preload script handles installed across multiple Chromium targets (`PreloadScript.js` + `CdpTarget.js`).
pub struct PreloadTargetRegistry {
    pub handles: ManagedVec<TargetPreloadHandle>;

    pub static fn init(): PreloadTargetRegistry {
        return PreloadTargetRegistry{ handles: ManagedVec<TargetPreloadHandle>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.handles.deinit();
    }

    pub fn registerHandle(
        *_,
        alloc: std.mem.Allocator,
        bidiScriptId: string,
        targetId: string,
        cdpIdentifier: string,
        sandbox: string,
    ): void! {
        if (_.handles.capacity() == 0) _.handles.alloc = alloc;
        try _.handles.push(TargetPreloadHandle{
            bidiScriptId: bidiScriptId,
            targetId: targetId,
            cdpScriptIdentifier: cdpIdentifier,
            sandbox: sandbox,
        });
    }

    /// Collect all active CDP script identifiers for `bidiScriptId` so `Page.removeScriptToEvaluateOnNewDocument` can be sent.
    pub fn removeScriptOnAllTargets(*_, alloc: std.mem.Allocator, bidiScriptId: string): ManagedVec<TargetPreloadHandle>! {
        let removed = ManagedVec<TargetPreloadHandle>.init(alloc);
        errdefer removed.deinit();
        let i: usize = 0;
        while (i < _.handles.items.len) {
            if (!_.handles.items[i].removed && std.mem.eql(u8, _.handles.items[i].bidiScriptId, bidiScriptId)) {
                _.handles.items[i].removed = true;
                try removed.push(_.handles.items[i]);
            }
            i += 1;
        }
        return removed;
    }

    pub fn clearTarget(*_, targetId: string): usize {
        let cleared: usize = 0;
        let i: usize = 0;
        while (i < _.handles.items.len) {
            if (!_.handles.items[i].removed && std.mem.eql(u8, _.handles.items[i].targetId, targetId)) {
                _.handles.items[i].removed = true;
                cleared += 1;
            }
            i += 1;
        }
        return cleared;
    }
}

/// Ordered CDP domain bootstrap sequence executed when attaching to a new Chromium target (`CdpTarget.unblock`).
pub fn bootstrapTargetSession(
    alloc: std.mem.Allocator,
    conn: *CdpConnection,
    sessionId: string,
    kind: CdpTargetKind,
    enableFetch: bool,
    acceptInsecureCerts: bool,
): usize! {
    let cmdsSent: usize = 0;
    * = try conn.sendCommand(alloc, sessionId, "Runtime.enable", "{}");
    cmdsSent += 1;

    if (kind == CdpTargetKind.Page || kind == CdpTargetKind.Iframe) {
        * = try conn.sendCommand(alloc, sessionId, "Page.enable", "{}");
        * = try conn.sendCommand(alloc, sessionId, "Page.setLifecycleEventsEnabled", "{\"enabled\":true}");
        * = try conn.sendCommand(alloc, sessionId, "Network.enable", "{}");
        * = try conn.sendCommand(alloc, sessionId, "Log.enable", "{}");
        cmdsSent += 4;
    } else if (kind == CdpTargetKind.Worker || kind == CdpTargetKind.ServiceWorker || kind == CdpTargetKind.SharedWorker) {
        * = try conn.sendCommand(alloc, sessionId, "Network.enable", "{}");
        cmdsSent += 1;
    }

    if (enableFetch) {
        * = try conn.sendCommand(alloc, sessionId, "Fetch.enable", "{\"handleAuthRequests\":true}");
        cmdsSent += 1;
    }
    if (acceptInsecureCerts) {
        * = try conn.sendCommand(alloc, sessionId, "Security.setIgnoreCertificateErrors", "{\"ignore\":true}");
        cmdsSent += 1;
    }

    // Resume target after waitForDebuggerOnStart
    * = try conn.sendCommand(alloc, sessionId, "Runtime.runIfWaitingForDebugger", "{}");
    cmdsSent += 1;
    return cmdsSent;
}

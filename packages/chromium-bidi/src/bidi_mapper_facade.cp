// packages/chromium-bidi/src/bidi_mapper_facade.cp
// Unified end-to-end `BidiMapper` controller (`src/bidiMapper/BidiMapper.js`) integrating
// BidiServer, FrameLifecycleRegistry, DownloadTracker, ClientWindowManager, SecurityPolicyManager,
// ExtraHeadersRegistry, NetworkDataStore, BluetoothGattSimulator, and SessionTranscriptRecorder.

const std = @import("std");
import { BidiCommand, BidiOutgoingMessage, BidiMessageType, ErrorCode } from "./protocol_errors.cp";
import { BidiServer } from "./command_processor.cp";
import { BidiCdpTranslator } from "./bidi_cdp_mapper.cp";
import { FrameLifecycleRegistry, FrameLifecycleState } from "./frame_lifecycle_fsm.cp";
import { DownloadTracker } from "./browsing_context_tree.cp";
import { ClientWindowManager } from "./browser_window_manager.cp";
import { SecurityPolicyManager } from "./cdp_security_domain.cp";
import { ExtraHeadersRegistry } from "./network_interceptor_engine.cp";
import { NetworkDataStore } from "./network_data_store.cp";
import { BluetoothGattSimulator } from "./bluetooth_gatt.cp";
import { ChannelProxyManager, SandboxWorldStorage } from "./channel_proxy.cp";
import { SessionTranscriptRecorder, TranscriptDirection } from "./bidi_session_recorder.cp";
import { CdpTarget, CdpTargetKind } from "./cdp_connection.cp";
import { BrowsingContextNode, BidiViewport } from "./browsing_context.cp";
import { RealmInfo, RealmType } from "./script_realm.cp";
import { ClientWindowInfo } from "./browser_context.cp";
import { parseBidiCommandJson } from "./bidi_tab_transport.cp";

/// End-to-end `BidiMapper` session runtime (`BidiMapper.js` + `BidiServer.js`).
pub struct BidiMapper {
    pub server: BidiServer;
    pub frames: FrameLifecycleRegistry;
    pub downloads: DownloadTracker;
    pub windows: ClientWindowManager;
    pub security: SecurityPolicyManager;
    pub extraHeaders: ExtraHeadersRegistry;
    pub networkData: NetworkDataStore;
    pub gatt: BluetoothGattSimulator;
    pub channels: ChannelProxyManager;
    pub sandboxes: SandboxWorldStorage;
    pub transcript: SessionTranscriptRecorder;

    pub static fn init(alloc: std.mem.Allocator, sessionId: string, acceptInsecureCerts: bool): BidiMapper! {
        let srv = try BidiServer.init(alloc, sessionId);
        errdefer srv.deinit(alloc);
        let wins = ClientWindowManager.init();
        errdefer wins.deinit(alloc);
        try wins.registerWindow(alloc, ClientWindowInfo{
            clientWindow: "window-1",
            active: true,
            width: 1280,
            height: 720,
        });
        return BidiMapper{
            server: srv,
            frames: FrameLifecycleRegistry.init(),
            downloads: DownloadTracker.init(),
            windows: wins,
            security: SecurityPolicyManager.init(acceptInsecureCerts),
            extraHeaders: ExtraHeadersRegistry.init(),
            networkData: NetworkDataStore.init(),
            gatt: BluetoothGattSimulator.init(),
            channels: ChannelProxyManager.init(),
            sandboxes: SandboxWorldStorage.init(),
            transcript: SessionTranscriptRecorder.init(500, true),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.server.deinit(alloc);
        _.frames.deinit(alloc);
        _.downloads.deinit(alloc);
        _.windows.deinit(alloc);
        _.security.deinit(alloc);
        _.extraHeaders.deinit(alloc);
        _.networkData.deinit(alloc);
        _.gatt.deinit(alloc);
        _.channels.deinit(alloc);
        _.sandboxes.deinit(alloc);
        _.transcript.deinit(alloc);
    }

    /// Attach a new Chromium page/iframe target and register its BrowsingContext, FrameLifecycle, and default Realm.
    pub fn attachPageTarget(
        *_,
        alloc: std.mem.Allocator,
        targetId: string,
        sessionId: string,
        parentId: string,
        userContextId: string,
        url: string,
        realmId: string,
        execCtxId: i64,
        nowMs: u64,
    ): void! {
        try _.server.cdpTargets.attachTarget(alloc, CdpTarget{
            targetId: targetId,
            sessionId: sessionId,
            parentTargetId: parentId,
            browserContextId: userContextId,
            kind: if (parentId.len == 0) CdpTargetKind.Page else CdpTargetKind.Iframe,
            url: url,
        });
        try _.server.contexts.addContext(alloc, BrowsingContextNode{
            id: targetId,
            parentId: parentId,
            userContextId: userContextId,
            url: url,
            targetId: targetId,
            sessionId: sessionId,
        });
        try _.frames.registerFrame(alloc, FrameLifecycleState{
            frameId: targetId,
            parentFrameId: parentId,
            targetId: targetId,
            sessionId: sessionId,
            currentUrl: url,
            defaultRealmId: realmId,
        });
        try _.server.realms.addRealm(alloc, RealmInfo{
            realmId: realmId,
            origin: "null",
            realmType: RealmType.Window,
            browsingContextId: targetId,
            executionContextId: execCtxId,
        });
        * = try _.server.emitEvent(alloc, "browsingContext.contextCreated", targetId, userContextId, "{}");
        try _.transcript.record(alloc, TranscriptDirection.CdpRecv, "Target.attachedToTarget", targetId, nowMs);
    }

    /// Accept a raw JSON-RPC WebDriver BiDi command string, record it, dispatch it, and return JSON response.
    pub fn handleRawJsonCommand(*_, alloc: std.mem.Allocator, rawJson: string, nowMs: u64): []u8! {
        try _.transcript.record(alloc, TranscriptDirection.BidiRecv, "raw", rawJson, nowMs);
        const cmd = parseBidiCommandJson(rawJson) orelse {
            const errResp = BidiOutgoingMessage{
                msgType: BidiMessageType.Error,
                id: 0,
                errorCode: ErrorCode.InvalidArgument,
                errorMessage: "Malformed WebDriver BiDi JSON-RPC command",
            };
            return errResp.formatJson(alloc);
        };
        const resp = try _.server.processCommand(alloc, cmd);
        const jsonOut = try resp.formatJson(alloc);
        try _.transcript.record(alloc, TranscriptDirection.BidiSend, cmd.method, jsonOut, nowMs);
        return jsonOut;
    }

    /// Translate and queue a `browsingContext.navigate` onto the underlying `CdpConnection`.
    pub fn navigateContext(*_, alloc: std.mem.Allocator, contextId: string, url: string, loaderId: string): u64?! {
        const ctx = _.server.contexts.getContext(contextId) orelse return null;
        let translator = BidiCdpTranslator.init(&_.server.cdpConn);
        const tr = try translator.translateNavigate(alloc, ctx.sessionId, ctx.id, url);
        * = _.frames.onProvisionalNavigation(contextId, loaderId, url);
        return tr.firstCdpId;
    }

    /// Translate and queue a `browsingContext.setViewport` onto the underlying `CdpConnection`.
    pub fn setContextViewport(*_, alloc: std.mem.Allocator, contextId: string, vp: BidiViewport): bool! {
        const ctx = _.server.contexts.getContext(contextId) orelse return false;
        if (_.server.contexts.setViewport(contextId, vp) != null) return false;
        let translator = BidiCdpTranslator.init(&_.server.cdpConn);
        * = try translator.translateSetViewport(alloc, ctx.sessionId, vp);
        return true;
    }

    /// Close a browsing context and clean up its realms, sandboxes, and frame lifecycle state.
    pub fn closePageContext(*_, contextId: string): bool {
        if (_.server.contexts.closeContext(contextId) != null) return false;
        * = _.server.realms.deleteRealmsForContext(contextId);
        * = _.sandboxes.invalidateFrame(contextId);
        * = _.frames.onFrameDetached(contextId);
        return true;
    }
}

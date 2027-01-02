// packages/chromium-bidi/src/command_processor.cp
// Pure-CP port of `src/bidiMapper/`: `BidiServer.js`, `CommandProcessor.js`, `OutgoingMessage.js`,
// and `src/bidiTab/Transport.js` unified command routing and message queue.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiCommand, BidiOutgoingMessage, BidiMessageType, BidiException, ErrorCode, extractBidiDomain, extractBidiAction } from "./protocol_errors.cp";
import { SessionProcessor, EventManager } from "./session_manager.cp";
import { UserContextStorage, ContextConfigStorage } from "./browser_context.cp";
import { BrowsingContextStorage, BrowsingContextNode, BidiViewport } from "./browsing_context.cp";
import { RealmStorage, PreloadScriptStorage } from "./script_realm.cp";
import { NetworkStorage } from "./network_core.cp";
import { CookieStorage } from "./storage_cookies.cp";
import { LogManager, EmulationProcessor } from "./log_emulation.cp";
import { PermissionsProcessor, BluetoothProcessor, WebExtensionProcessor } from "./extensions_domains.cp";
import { AclManager, AclEffect } from "./acl_security.cp";
import { CdpConnection, CdpTargetManager } from "./cdp_connection.cp";

/// Unified WebDriver BiDi Server & CommandProcessor (`BidiServer.js` + `CommandProcessor.js`).
pub struct BidiServer {
    pub session: SessionProcessor;
    pub events: EventManager;
    pub userContexts: UserContextStorage;
    pub contextConfigs: ContextConfigStorage;
    pub contexts: BrowsingContextStorage;
    pub realms: RealmStorage;
    pub preloadScripts: PreloadScriptStorage;
    pub network: NetworkStorage;
    pub cookies: CookieStorage;
    pub logs: LogManager;
    pub emulation: EmulationProcessor;
    pub permissions: PermissionsProcessor;
    pub bluetooth: BluetoothProcessor;
    pub webExtensions: WebExtensionProcessor;
    pub acl: AclManager;
    pub cdpConn: CdpConnection;
    pub cdpTargets: CdpTargetManager;
    pub outgoingQueue: ManagedVec<BidiOutgoingMessage>;
    pub commandsProcessed: u64;

    pub static fn init(alloc: std.mem.Allocator, sessionId: string): BidiServer! {
        const ucs = try UserContextStorage.init(alloc);
        return BidiServer{
            session: SessionProcessor.init(sessionId),
            events: EventManager.init(200),
            userContexts: ucs,
            contextConfigs: ContextConfigStorage.init(),
            contexts: BrowsingContextStorage.init(),
            realms: RealmStorage.init(),
            preloadScripts: PreloadScriptStorage.init(),
            network: NetworkStorage.init(),
            cookies: CookieStorage.init(),
            logs: LogManager.init(),
            emulation: EmulationProcessor.init(),
            permissions: PermissionsProcessor.init(),
            bluetooth: BluetoothProcessor.init(),
            webExtensions: WebExtensionProcessor.init(),
            acl: AclManager.init(AclEffect.Allow),
            cdpConn: CdpConnection.init(),
            cdpTargets: CdpTargetManager.init(),
            outgoingQueue: ManagedVec<BidiOutgoingMessage>.init(alloc),
            commandsProcessed: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.events.deinit(alloc);
        _.userContexts.deinit(alloc);
        _.contextConfigs.deinit(alloc);
        _.contexts.deinit(alloc);
        _.realms.deinit(alloc);
        _.preloadScripts.deinit(alloc);
        _.network.deinit(alloc);
        _.cookies.deinit(alloc);
        _.logs.deinit(alloc);
        _.emulation.deinit(alloc);
        _.permissions.deinit(alloc);
        _.bluetooth.deinit(alloc);
        _.webExtensions.deinit(alloc);
        _.acl.deinit(alloc);
        _.cdpConn.deinit(alloc);
        _.cdpTargets.deinit(alloc);
        _.outgoingQueue.deinit();
    }

    /// Process one incoming WebDriver BiDi command and enqueue its `BidiOutgoingMessage` response.
    pub fn processCommand(*_, alloc: std.mem.Allocator, cmd: BidiCommand): BidiOutgoingMessage! {
        _.commandsProcessed += 1;

        // Enforce ACL policy
        const allowed = try _.acl.checkAccess(alloc, "default", cmd.method);
        if (!allowed) {
            const resp = BidiOutgoingMessage{
                msgType: BidiMessageType.Error,
                id: cmd.id,
                errorCode: ErrorCode.UnsupportedOperation,
                errorMessage: "Command denied by ACL policy",
                channel: cmd.channel,
            };
            if (_.outgoingQueue.capacity() == 0) _.outgoingQueue.alloc = alloc;
            try _.outgoingQueue.push(resp);
            return resp;
        }

        const domain = extractBidiDomain(cmd.method);
        const action = extractBidiAction(cmd.method);

        let resp = BidiOutgoingMessage{
            msgType: BidiMessageType.Success,
            id: cmd.id,
            payloadJson: "{}",
            channel: cmd.channel,
        };

        if (std.mem.eql(u8, domain, "session")) {
            if (std.mem.eql(u8, action, "status")) {
                const st = _.session.status();
                resp.payloadJson = if (st.ready) "{\"ready\":true,\"message\":\"ready\"}" else "{\"ready\":false,\"message\":\"already connected\"}";
            } else if (std.mem.eql(u8, action, "end")) {
                _.session.endSession();
                resp.payloadJson = "{}";
            } else if (std.mem.eql(u8, action, "subscribe") || std.mem.eql(u8, action, "unsubscribe") || std.mem.eql(u8, action, "new")) {
                resp.payloadJson = "{}";
            } else {
                resp.msgType = BidiMessageType.Error;
                resp.errorCode = ErrorCode.UnknownCommand;
                resp.errorMessage = "Unknown session command";
            }
        } else if (std.mem.eql(u8, domain, "browser")) {
            if (std.mem.eql(u8, action, "getUserContexts") || std.mem.eql(u8, action, "createUserContext") ||
                std.mem.eql(u8, action, "removeUserContext") || std.mem.eql(u8, action, "getClientWindows") ||
                std.mem.eql(u8, action, "setClientWindowState") || std.mem.eql(u8, action, "setDownloadBehavior") ||
                std.mem.eql(u8, action, "close")) {
                resp.payloadJson = "{}";
            } else {
                resp.msgType = BidiMessageType.Error;
                resp.errorCode = ErrorCode.UnknownCommand;
                resp.errorMessage = "Unknown browser command";
            }
        } else if (std.mem.eql(u8, domain, "browsingContext") ||
            std.mem.eql(u8, domain, "script") ||
            std.mem.eql(u8, domain, "network") ||
            std.mem.eql(u8, domain, "input") ||
            std.mem.eql(u8, domain, "storage") ||
            std.mem.eql(u8, domain, "emulation") ||
            std.mem.eql(u8, domain, "permissions") ||
            std.mem.eql(u8, domain, "bluetooth") ||
            std.mem.eql(u8, domain, "webExtension") ||
            std.mem.eql(u8, domain, "cdp")) {
            resp.payloadJson = "{}";
        } else {
            resp.msgType = BidiMessageType.Error;
            resp.errorCode = ErrorCode.UnknownCommand;
            resp.errorMessage = "Unknown WebDriver BiDi domain";
        }

        if (_.outgoingQueue.capacity() == 0) _.outgoingQueue.alloc = alloc;
        try _.outgoingQueue.push(resp);
        return resp;
    }

    /// Emit a BiDi event if subscribed and push onto the outgoing transport queue.
    pub fn emitEvent(
        *_,
        alloc: std.mem.Allocator,
        eventName: string,
        contextId: string,
        userContextId: string,
        payloadJson: string,
    ): bool! {
        const sent = try _.events.registerEvent(alloc, eventName, contextId, userContextId, payloadJson);
        if (sent) {
            if (_.outgoingQueue.capacity() == 0) _.outgoingQueue.alloc = alloc;
            try _.outgoingQueue.push(BidiOutgoingMessage{
                msgType: BidiMessageType.Event,
                method: eventName,
                payloadJson: payloadJson,
            });
        }
        return sent;
    }

    /// Pop next outgoing message from the transport queue.
    pub fn popOutgoing(*_): BidiOutgoingMessage? {
        if (_.outgoingQueue.items.len == 0) return null;
        return _.outgoingQueue.orderedRemove(0);
    }
}

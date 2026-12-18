// packages/chromium-bidi/src/bidi_goog_ext.cp
// Pure-CP port of Chromium-specific `goog:cdp.*` BiDi extensions (`protocol/generated/goog.js`):
// `cdp.sendCommand`, `cdp.getSession`, `cdp.resolveRealm`, and `cdp.event` forwarding.

const std = @import("std");
import { BidiException } from "./protocol_errors.cp";
import { CdpTargetManager, CdpConnection } from "./cdp_connection.cp";
import { RealmStorage } from "./script_realm.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Parameters for `cdp.sendCommand` (`goog:cdp.sendCommand`).
pub struct CdpSendCommandParams {
    pub method: string = "";
    pub paramsJson: string = "{}";
    pub session: string = "";

    pub fn validate(): BidiException? {
        if (_.method.len == 0) return BidiException.invalidArgument("cdp.sendCommand requires method");
        if (std.mem.indexOfScalar(u8, _.method, '.') == null) {
            return BidiException.invalidArgument("CDP method must be in Domain.command format");
        }
        return null;
    }
}

/// Parameters for `cdp.getSession` (`goog:cdp.getSession`).
pub struct CdpGetSessionParams {
    pub context: string = "";

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("cdp.getSession requires context");
        return null;
    }
}

/// Parameters for `cdp.resolveRealm` (`goog:cdp.resolveRealm`).
pub struct CdpResolveRealmParams {
    pub realm: string = "";

    pub fn validate(): BidiException? {
        if (_.realm.len == 0) return BidiException.invalidArgument("cdp.resolveRealm requires realm");
        return null;
    }
}

/// Processor for Chromium `cdp.*` / `goog:cdp.*` extension commands (`CdpProcessor.js`).
pub struct CdpExtensionProcessor {
    pub conn: *CdpConnection;
    pub targets: *CdpTargetManager;
    pub realms: *RealmStorage;

    pub static fn init(conn: *CdpConnection, targets: *CdpTargetManager, realms: *RealmStorage): CdpExtensionProcessor {
        return CdpExtensionProcessor{
            conn: conn,
            targets: targets,
            realms: realms,
        };
    }

    /// Execute `cdp.sendCommand` and return queued CDP command ID.
    pub fn sendCommand(*_, alloc: std.mem.Allocator, params: CdpSendCommandParams): u64! {
        return _.conn.sendCommand(alloc, params.session, params.method, params.paramsJson);
    }

    /// Resolve CDP `sessionId` for a browsing context ID (`cdp.getSession`).
    pub fn getSession(contextId: string): string? {
        if (t := _.targets.findByTargetId(contextId)) {
            return t.sessionId;
        }
        return null;
    }

    /// Resolve CDP `executionContextId` for a BiDi `realmId` (`cdp.resolveRealm`).
    pub fn resolveRealm(realmId: string): i64? {
        if (r := _.realms.findById(realmId)) {
            return r.executionContextId;
        }
        return null;
    }

    /// Format a `cdp.event` BiDi event payload JSON (`{"event":"...","params":...,"session":"..."}`).
    pub static fn formatCdpEventJson(alloc: std.mem.Allocator, eventName: string, paramsJson: string, sessionId: string): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"event\":");
        try appendJsonQuoted(alloc, &out, eventName);
        try out.appendSlice(alloc, ",\"params\":");
        try out.appendSlice(alloc, if (paramsJson.len > 0) paramsJson else "{}");
        if (sessionId.len > 0) {
            try out.appendSlice(alloc, ",\"session\":");
            try appendJsonQuoted(alloc, &out, sessionId);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

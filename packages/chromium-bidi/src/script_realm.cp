// packages/chromium-bidi/src/script_realm.cp
// Pure-CP port of `src/bidiMapper/modules/script/`:
// Realm, WindowRealm, WorkerRealm, RealmStorage, PreloadScript, PreloadScriptStorage,
// SharedId (`f.<frame>.d.<doc>.e.<backendNodeId>`), and ScriptProcessor.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

/// WebDriver BiDi `script.RealmType`.
pub enum RealmType {
    Window = 0,
    DedicatedWorker = 1,
    SharedWorker = 2,
    ServiceWorker = 3,
    Worker = 4,
    PaintWorklet = 5,
    AudioWorklet = 6,
    Worklet = 7,
}

pub fn realmTypeStr(rt: RealmType): string {
    return switch (rt) {
        RealmType.Window => "window",
        RealmType.DedicatedWorker => "dedicated-worker",
        RealmType.SharedWorker => "shared-worker",
        RealmType.ServiceWorker => "service-worker",
        RealmType.Worker => "worker",
        RealmType.PaintWorklet => "paint-worklet",
        RealmType.AudioWorklet => "audio-worklet",
        RealmType.Worklet => "worklet",
    };
}

/// WebDriver BiDi `script.RealmInfo`.
pub struct RealmInfo {
    pub realmId: string = "";
    pub origin: string = "null";
    pub realmType: RealmType = RealmType.Window;
    pub browsingContextId: string = "";
    pub sandbox: string = "";
    pub executionContextId: i64 = 0;
    pub destroyed: bool = false;
}

/// Storage & query index for JavaScript execution realms (`RealmStorage.js`).
pub struct RealmStorage {
    pub realms: ManagedVec<RealmInfo>;

    pub static fn init(): RealmStorage {
        return RealmStorage{ realms: ManagedVec<RealmInfo>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.realms.deinit();
    }

    pub fn addRealm(*_, alloc: std.mem.Allocator, realm: RealmInfo): void! {
        if (_.realms.capacity() == 0) _.realms.alloc = alloc;
        try _.realms.push(realm);
    }

    pub fn findById(realmId: string): RealmInfo? {
        let i: usize = 0;
        while (i < _.realms.items.len) {
            if (!_.realms.items[i].destroyed && std.mem.eql(u8, _.realms.items[i].realmId, realmId)) {
                return _.realms.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn findWindowRealm(contextId: string, sandbox: string): RealmInfo? {
        let i: usize = 0;
        while (i < _.realms.items.len) {
            const r = _.realms.items[i];
            if (!r.destroyed && r.realmType == RealmType.Window &&
                std.mem.eql(u8, r.browsingContextId, contextId) &&
                std.mem.eql(u8, r.sandbox, sandbox)) {
                return r;
            }
            i += 1;
        }
        return null;
    }

    pub fn deleteRealmsForContext(*_, contextId: string): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.realms.items.len) {
            if (!_.realms.items[i].destroyed && std.mem.eql(u8, _.realms.items[i].browsingContextId, contextId)) {
                _.realms.items[i].destroyed = true;
                removed += 1;
            }
            i += 1;
        }
        return removed;
    }

    /// Filter realms by optional `contextId` and optional `realmType` (`script.getRealms`).
    pub fn filterRealms(alloc: std.mem.Allocator, contextId: string, realmTypeOpt: RealmType?): ManagedVec<RealmInfo>! {
        let out = ManagedVec<RealmInfo>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.realms.items.len) {
            const r = _.realms.items[i];
            if (!r.destroyed) {
                const ctxOk = contextId.len == 0 || std.mem.eql(u8, r.browsingContextId, contextId);
                let typeOk = true;
                if (rt := realmTypeOpt) {
                    typeOk = r.realmType == rt;
                }
                if (ctxOk && typeOk) try out.push(r);
            }
            i += 1;
        }
        return out;
    }
}

/// Preload script registered via `script.addPreloadScript` (`PreloadScript.js`).
pub struct PreloadScriptEntry {
    pub id: string = "";
    pub functionDeclaration: string = "";
    pub sandbox: string = "";
    pub contextId: string = "";     // "" = all contexts
    pub userContextId: string = ""; // "" = all user contexts
    pub removed: bool = false;
}

/// Storage for preload scripts (`PreloadScriptStorage.js`).
pub struct PreloadScriptStorage {
    pub scripts: ManagedVec<PreloadScriptEntry>;

    pub static fn init(): PreloadScriptStorage {
        return PreloadScriptStorage{ scripts: ManagedVec<PreloadScriptEntry>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.scripts.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, entry: PreloadScriptEntry): void! {
        if (_.scripts.capacity() == 0) _.scripts.alloc = alloc;
        try _.scripts.push(entry);
    }

    pub fn remove(*_, id: string): BidiException? {
        let i: usize = 0;
        while (i < _.scripts.items.len) {
            if (!_.scripts.items[i].removed && std.mem.eql(u8, _.scripts.items[i].id, id)) {
                _.scripts.items[i].removed = true;
                return null;
            }
            i += 1;
        }
        return BidiException.noSuchScript("Preload script not found");
    }

    pub fn findForContext(alloc: std.mem.Allocator, contextId: string, userContextId: string): ManagedVec<PreloadScriptEntry>! {
        let out = ManagedVec<PreloadScriptEntry>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.scripts.items.len) {
            const s = _.scripts.items[i];
            if (!s.removed) {
                const ctxOk = s.contextId.len == 0 || std.mem.eql(u8, s.contextId, contextId);
                const ucOk = s.userContextId.len == 0 || std.mem.eql(u8, s.userContextId, userContextId);
                if (ctxOk && ucOk) try out.push(s);
            }
            i += 1;
        }
        return out;
    }
}

/// Chromium-BiDi `SharedId` (`f.<frameId>.d.<documentLoaderId>.e.<backendNodeId>` in `SharedId.js`).
pub struct SharedId {
    pub frameId: string = "";
    pub documentId: string = "";
    pub backendNodeId: i64 = 0;
    pub valid: bool = false;

    pub fn format(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "f.{s}.d.{s}.e.{d}", .{ _.frameId, _.documentId, _.backendNodeId });
    }
}

/// Parse a `SharedId` string (`f.<frame>.d.<doc>.e.<nodeId>`).
pub fn parseSharedId(raw: string): SharedId {
    if (!std.mem.startsWith(u8, raw, "f.")) return SharedId{};
    const dMarker = std.mem.indexOf(u8, raw, ".d.") orelse return SharedId{};
    const eMarker = std.mem.indexOfPos(u8, raw, dMarker + 3, ".e.") orelse return SharedId{};
    const frameId = raw[2..dMarker];
    const docId = raw[dMarker + 3 .. eMarker];
    const nodeId = std.fmt.parseInt(i64, raw[eMarker + 3 ..], 10) catch return SharedId{};
    return SharedId{
        frameId: frameId,
        documentId: docId,
        backendNodeId: nodeId,
        valid: frameId.len > 0 && docId.len > 0,
    };
}

/// JavaScript stack frame (`script.StackFrame`).
pub struct JsStackFrame {
    pub url: string = "";
    pub functionName: string = "";
    pub lineNumber: u32 = 0;
    pub columnNumber: u32 = 0;
}

/// JavaScript exception details (`script.ExceptionDetails`).
pub struct JsExceptionDetails {
    pub text: string = "";
    pub lineNumber: u32 = 0;
    pub columnNumber: u32 = 0;
    pub stackFrames: ManagedVec<JsStackFrame> = ManagedVec<JsStackFrame>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.stackFrames.deinit();
    }
}

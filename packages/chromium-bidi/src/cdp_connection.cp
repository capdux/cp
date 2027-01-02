// packages/chromium-bidi/src/cdp_connection.cp
// Pure-CP port of `src/cdp/` (`CdpConnection.js`, `CdpClient.js`) and
// `src/bidiMapper/modules/cdp/` (`CdpTarget.js`, `CdpTargetManager.js`, `CdpProcessor.js`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";

/// CDP Target type (`page`, `iframe`, `worker`, `service_worker`, `shared_worker`, `browser`).
pub enum CdpTargetKind {
    Browser = 0,
    Page = 1,
    Iframe = 2,
    Worker = 3,
    ServiceWorker = 4,
    SharedWorker = 5,
    Other = 6,
}

pub fn parseCdpTargetKind(raw: string): CdpTargetKind {
    if (eqIgnoreCase(raw, "browser")) return CdpTargetKind.Browser;
    if (eqIgnoreCase(raw, "page")) return CdpTargetKind.Page;
    if (eqIgnoreCase(raw, "iframe")) return CdpTargetKind.Iframe;
    if (eqIgnoreCase(raw, "worker")) return CdpTargetKind.Worker;
    if (eqIgnoreCase(raw, "service_worker")) return CdpTargetKind.ServiceWorker;
    if (eqIgnoreCase(raw, "shared_worker")) return CdpTargetKind.SharedWorker;
    return CdpTargetKind.Other;
}

/// Outgoing CDP command message (`{"id":1,"method":"Page.navigate","params":{...},"sessionId":"..."}`).
pub struct CdpCommandMessage {
    pub id: u64 = 0;
    pub method: string = "";
    pub paramsJson: string = "{}";
    pub sessionId: string = "";

    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        if (_.sessionId.len > 0) {
            return std.fmt.allocPrint(
                alloc,
                "{{\"id\":{d},\"method\":\"{s}\",\"params\":{s},\"sessionId\":\"{s}\"}}",
                .{ _.id, _.method, _.paramsJson, _.sessionId },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "{{\"id\":{d},\"method\":\"{s}\",\"params\":{s}}}",
            .{ _.id, _.method, _.paramsJson },
        );
    }
}

/// Incoming CDP response or event record.
pub struct CdpIncomingMessage {
    pub isEvent: bool = false;
    pub id: u64 = 0;
    pub method: string = "";
    pub sessionId: string = "";
    pub resultJson: string = "{}";
    pub errorCode: i32 = 0;
    pub errorMessage: string = "";
}

/// Attached CDP Target (`CdpTarget.js`).
pub struct CdpTarget {
    pub targetId: string = "";
    pub sessionId: string = "";
    pub parentTargetId: string = "";
    pub browserContextId: string = "default";
    pub kind: CdpTargetKind = CdpTargetKind.Page;
    pub url: string = "about:blank";
    pub title: string = "";
    pub attached: bool = true;
    pub networkEnabled: bool = false;
    pub runtimeEnabled: bool = false;
    pub pageEnabled: bool = false;
    pub fetchEnabled: bool = false;

    pub fn isWindowTarget(): bool {
        return _.kind == CdpTargetKind.Page || _.kind == CdpTargetKind.Iframe;
    }

    pub fn isWorkerTarget(): bool {
        return _.kind == CdpTargetKind.Worker || _.kind == CdpTargetKind.ServiceWorker || _.kind == CdpTargetKind.SharedWorker;
    }
}

/// Pending CDP request correlation entry.
pub struct PendingCdpRequest {
    pub id: u64 = 0;
    pub method: string = "";
    pub sessionId: string = "";
    pub completed: bool = false;
    pub hasError: bool = false;
    pub resultJson: string = "";
    pub errorMessage: string = "";
}

/// CDP Connection multiplexes commands/events across Browser & Target sessions (`CdpConnection.js`).
pub struct CdpConnection {
    pub nextId: u64;
    pub pending: ManagedVec<PendingCdpRequest>;
    pub sentCommands: ManagedVec<CdpCommandMessage>;
    pub receivedEvents: ManagedVec<CdpIncomingMessage>;
    pub closed: bool;

    pub static fn init(): CdpConnection {
        return CdpConnection{
            nextId: 1,
            pending: ManagedVec<PendingCdpRequest>.init(std.heap.page_allocator),
            sentCommands: ManagedVec<CdpCommandMessage>.init(std.heap.page_allocator),
            receivedEvents: ManagedVec<CdpIncomingMessage>.init(std.heap.page_allocator),
            closed: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pending.deinit();
        for (cmd of _.sentCommands.items) {
            if (cmd.paramsJson.len > 0) unsafe { alloc.free(cmd.paramsJson); }
        }
        _.sentCommands.deinit();
        _.receivedEvents.deinit();
    }

    /// Queue a CDP command on a specific session (`""` = browser session) and return its command ID.
    pub fn sendCommand(*_, alloc: std.mem.Allocator, sessionId: string, method: string, paramsJson: string): u64! {
        const id = _.nextId;
        _.nextId += 1;
        const owned_params: []const u8 = if (paramsJson.len > 0) try unsafe { alloc.dupe(u8, paramsJson) } else "";
        if (_.sentCommands.capacity() == 0) _.sentCommands.alloc = alloc;
        try _.sentCommands.push(CdpCommandMessage{
            id: id,
            method: method,
            paramsJson: owned_params,
            sessionId: sessionId,
        });
        if (_.pending.capacity() == 0) _.pending.alloc = alloc;
        try _.pending.push(PendingCdpRequest{
            id: id,
            method: method,
            sessionId: sessionId,
        });
        return id;
    }

    /// Deliver an incoming CDP response or event message.
    pub fn onMessage(*_, alloc: std.mem.Allocator, msg: CdpIncomingMessage): bool! {
        if (msg.isEvent) {
            if (_.receivedEvents.capacity() == 0) _.receivedEvents.alloc = alloc;
            try _.receivedEvents.push(msg);
            return true;
        }
        let i: usize = 0;
        while (i < _.pending.items.len) {
            if (_.pending.items[i].id == msg.id) {
                _.pending.items[i].completed = true;
                _.pending.items[i].hasError = msg.errorCode != 0;
                _.pending.items[i].resultJson = msg.resultJson;
                _.pending.items[i].errorMessage = msg.errorMessage;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getPendingResult(id: u64): PendingCdpRequest? {
        let i: usize = 0;
        while (i < _.pending.items.len) {
            if (_.pending.items[i].id == id) return _.pending.items[i];
            i += 1;
        }
        return null;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// Manages lifecycle of all attached CDP targets (`CdpTargetManager.js`).
pub struct CdpTargetManager {
    pub targets: ManagedVec<CdpTarget>;
    pub autoAttachEnabled: bool;

    pub static fn init(): CdpTargetManager {
        return CdpTargetManager{
            targets: ManagedVec<CdpTarget>.init(std.heap.page_allocator),
            autoAttachEnabled: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.targets.deinit();
    }

    pub fn attachTarget(*_, alloc: std.mem.Allocator, target: CdpTarget): void! {
        let i: usize = 0;
        while (i < _.targets.items.len) {
            if (std.mem.eql(u8, _.targets.items[i].targetId, target.targetId)) {
                _.targets.items[i] = target;
                return;
            }
            i += 1;
        }
        if (_.targets.capacity() == 0) _.targets.alloc = alloc;
        try _.targets.push(target);
    }

    pub fn detachBySession(*_, sessionId: string): bool {
        let i: usize = 0;
        while (i < _.targets.items.len) {
            if (std.mem.eql(u8, _.targets.items[i].sessionId, sessionId)) {
                _.targets.items[i].attached = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn findByTargetId(targetId: string): CdpTarget? {
        let i: usize = 0;
        while (i < _.targets.items.len) {
            if (_.targets.items[i].attached && std.mem.eql(u8, _.targets.items[i].targetId, targetId)) {
                return _.targets.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn findBySessionId(sessionId: string): CdpTarget? {
        let i: usize = 0;
        while (i < _.targets.items.len) {
            if (_.targets.items[i].attached && std.mem.eql(u8, _.targets.items[i].sessionId, sessionId)) {
                return _.targets.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Enable standard BiDi CDP domains (`Page`, `Runtime`, `Network`) on a target (`CdpTarget.enable`).
    pub fn enableBidiDomains(*_, alloc: std.mem.Allocator, conn: *CdpConnection, targetId: string): bool! {
        let i: usize = 0;
        while (i < _.targets.items.len) {
            if (std.mem.eql(u8, _.targets.items[i].targetId, targetId)) {
                const sid = _.targets.items[i].sessionId;
                * = try conn.sendCommand(alloc, sid, "Runtime.enable", "{}");
                * = try conn.sendCommand(alloc, sid, "Page.enable", "{}");
                * = try conn.sendCommand(alloc, sid, "Network.enable", "{}");
                _.targets.items[i].runtimeEnabled = true;
                _.targets.items[i].pageEnabled = true;
                _.targets.items[i].networkEnabled = true;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeTargetCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.targets.items.len) {
            if (_.targets.items[i].attached) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

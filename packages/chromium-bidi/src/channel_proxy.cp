// packages/chromium-bidi/src/channel_proxy.cp
// Pure-CP port of `src/bidiMapper/modules/script/ChannelProxy.js`, `WindowRealm.js`, and `WorkerRealm.js`:
// BiDi script.message channel proxies, isolated sandbox world tracking, and worker realm ownership.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { ResultOwnership, SerializationOptions } from "./serialization_engine.cp";

/// Emitted `script.message` event payload (`ChannelProxy.js`).
pub struct ScriptMessageEvent {
    pub channel: string = "";
    pub dataJson: string = "{}";
    pub realmId: string = "";
    pub contextId: string = "";

    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        if (_.contextId.len > 0) {
            return std.fmt.allocPrint(
                alloc,
                "{{\"channel\":\"{s}\",\"data\":{s},\"source\":{{\"realm\":\"{s}\",\"context\":\"{s}\"}}}}",
                .{ _.channel, _.dataJson, _.realmId, _.contextId },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "{{\"channel\":\"{s}\",\"data\":{s},\"source\":{{\"realm\":\"{s}\"}}}}",
            .{ _.channel, _.dataJson, _.realmId },
        );
    }
}

/// Active channel binding registered via `Runtime.addBinding` (`ChannelProxy.js`).
pub struct ChannelProxyEntry {
    pub channelId: string = "";
    pub bindingName: string = "";
    pub realmId: string = "";
    pub contextId: string = "";
    pub ownership: ResultOwnership = ResultOwnership.None;
    pub serialization: SerializationOptions = SerializationOptions{},
    pub messageCount: u64 = 0;
}

/// Manages `script.ChannelValue` bindings and translates CDP `Runtime.bindingCalled` into `script.message`.
pub struct ChannelProxyManager {
    pub bindings: ManagedVec<ChannelProxyEntry>;
    pub emittedMessages: ManagedVec<ScriptMessageEvent>;

    pub static fn init(): ChannelProxyManager {
        return ChannelProxyManager{
            bindings: ManagedVec<ChannelProxyEntry>.init(std.heap.page_allocator),
            emittedMessages: ManagedVec<ScriptMessageEvent>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.bindings.deinit();
        _.emittedMessages.deinit();
    }

    pub fn registerChannel(
        *_,
        alloc: std.mem.Allocator,
        channelId: string,
        bindingName: string,
        realmId: string,
        contextId: string,
        ownership: ResultOwnership,
    ): void! {
        if (_.bindings.capacity() == 0) _.bindings.alloc = alloc;
        try _.bindings.push(ChannelProxyEntry{
            channelId: channelId,
            bindingName: bindingName,
            realmId: realmId,
            contextId: contextId,
            ownership: ownership,
        });
    }

    /// Handle incoming CDP `Runtime.bindingCalled` and emit a `ScriptMessageEvent`.
    pub fn onCdpBindingCalled(*_, alloc: std.mem.Allocator, bindingName: string, payloadJson: string): bool! {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (std.mem.eql(u8, _.bindings.items[i].bindingName, bindingName)) {
                _.bindings.items[i].messageCount += 1;
                if (_.emittedMessages.capacity() == 0) _.emittedMessages.alloc = alloc;
                try _.emittedMessages.push(ScriptMessageEvent{
                    channel: _.bindings.items[i].channelId,
                    dataJson: payloadJson,
                    realmId: _.bindings.items[i].realmId,
                    contextId: _.bindings.items[i].contextId,
                });
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn totalMessagesSent(): usize {
        return _.emittedMessages.items.len;
    }
}

/// Isolated world sandbox entry created via CDP `Page.createIsolatedWorld` (`WindowRealm.js`).
pub struct SandboxWorldRecord {
    pub frameId: string = "";
    pub sandboxName: string = "";
    pub executionContextId: i64 = 0;
    pub realmId: string = "";
    pub active: bool = true;
}

/// Tracks per-frame isolated JS sandbox worlds and invalidates them on frame navigation.
pub struct SandboxWorldStorage {
    pub worlds: ManagedVec<SandboxWorldRecord>;

    pub static fn init(): SandboxWorldStorage {
        return SandboxWorldStorage{ worlds: ManagedVec<SandboxWorldRecord>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.worlds.deinit();
    }

    pub fn registerSandbox(
        *_,
        alloc: std.mem.Allocator,
        frameId: string,
        sandboxName: string,
        execCtxId: i64,
        realmId: string,
    ): void! {
        if (_.worlds.capacity() == 0) _.worlds.alloc = alloc;
        try _.worlds.push(SandboxWorldRecord{
            frameId: frameId,
            sandboxName: sandboxName,
            executionContextId: execCtxId,
            realmId: realmId,
        });
    }

    pub fn findSandbox(frameId: string, sandboxName: string): SandboxWorldRecord? {
        let i: usize = 0;
        while (i < _.worlds.items.len) {
            const w = _.worlds.items[i];
            if (w.active && std.mem.eql(u8, w.frameId, frameId) && std.mem.eql(u8, w.sandboxName, sandboxName)) {
                return w;
            }
            i += 1;
        }
        return null;
    }

    /// Invalidate all isolated sandboxes for a frame upon cross-document navigation.
    pub fn invalidateFrame(*_, frameId: string): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.worlds.items.len) {
            if (_.worlds.items[i].active && std.mem.eql(u8, _.worlds.items[i].frameId, frameId)) {
                _.worlds.items[i].active = false;
                count += 1;
            }
            i += 1;
        }
        return count;
    }
}

/// Owner-realm linkage for Web Workers (`WorkerRealm.js`).
pub struct WorkerOwnerLink {
    pub workerRealmId: string = "";
    pub ownerRealmId: string = "";
    pub workerUrl: string = "";
}

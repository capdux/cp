// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-broadcast-channel | Synced: 2026-12-25
// Pure-CP Strict-RAII renderer-neutral BroadcastChannel routing registry.

import std from "std";
import { ManagedAutoMap, ManagedVec, OwnedBytes } from "cap:col";
import { OpaqueOriginNonce, StorageKey } from "./storageKey.cp";

/// Stable runtime id for one registered BroadcastChannel endpoint.
pub type BroadcastChannelId = u64;

/// Embedding-supplied owner identifier (e.g. page or worker wake handle id).
pub type BroadcastChannelOwnerId = u64;

pub err BroadcastChannelError {
    OutOfMemory,
    ChannelNotFound,
}

pub enum BroadcastChannelEventKind {
    Message,
}

/// Pending event queued for a target BroadcastChannel.
pub struct BroadcastChannelEvent {
    pub kind: BroadcastChannelEventKind = BroadcastChannelEventKind.Message,
    payload: OwnedBytes,

    pub static fn message(move payload: OwnedBytes): BroadcastChannelEvent {
        return BroadcastChannelEvent{
            kind: BroadcastChannelEventKind.Message,
            payload: move payload,
        };
    }

    pub fn asBytes(): []const u8 {
        return _.payload.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.payload.deinit();
    }
}

struct BroadcastChannelState {
    id: BroadcastChannelId,
    storage_key: StorageKey,
    name: OwnedBytes,
    owner: BroadcastChannelOwnerId,
    pending_events: ManagedVec<OwnedBytes>,
    queue_head: usize = 0,

    fn deinit(*_) {
        let i: usize = _.queue_head;
        while (i < _.pending_events.items.len) : (i += 1) {
            _.pending_events.items[i].deinit();
        }
        _.pending_events.deinit();
        _.name.deinit();
        _.storage_key.deinit();
    }

    fn pendingCount(): usize {
        if (_.queue_head >= _.pending_events.items.len) return 0;
        return _.pending_events.items.len - _.queue_head;
    }

    fn isQueueEmpty(): bool {
        return _.pendingCount() == 0;
    }

    fn pushEvent(*_, move payload: OwnedBytes): BroadcastChannelError!void {
        _.pending_events.push(move payload) catch return BroadcastChannelError.OutOfMemory;
    }

    fn popEvent(*_): OwnedBytes? {
        if (_.queue_head >= _.pending_events.items.len) {
            return null;
        }
        const idx = _.queue_head;
        const item = move _.pending_events.items[idx];
        _.queue_head += 1;
        if (_.queue_head == _.pending_events.items.len) {
            _.pending_events.clearRetainingCapacity();
            _.queue_head = 0;
        }
        return item;
    }
}

/// Registry shared by related pages/workers for BroadcastChannel delivery.
/// Routes messages by `(StorageKey, channelName)`, excluding the sender itself.
pub struct BroadcastChannelRegistry {
    pub alloc: std.mem.Allocator,
    channels: ManagedAutoMap<BroadcastChannelId, BroadcastChannelState>,
    channel_order: ManagedVec<BroadcastChannelId>,
    next_channel_id: u64 = 1,
    next_opaque_context_nonce: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator): BroadcastChannelRegistry {
        return BroadcastChannelRegistry{
            alloc: alloc,
            channels: ManagedAutoMap<BroadcastChannelId, BroadcastChannelState>.init(alloc),
            channel_order: ManagedVec<BroadcastChannelId>.init(alloc),
            next_channel_id: 1,
            next_opaque_context_nonce: 1,
        };
    }

    fn allocChannelId(*_): BroadcastChannelId {
        const id = _.next_channel_id;
        _.next_channel_id += 1;
        return id;
    }

    /// Register a BroadcastChannel endpoint and return its runtime id.
    pub fn createBroadcastChannel(
        *_,
        storage_key: StorageKey,
        name: []const u8,
        owner: BroadcastChannelOwnerId,
    ): BroadcastChannelError!BroadcastChannelId {
        const channel_id = _.allocChannelId();
        let key_copy = storage_key.clone(_.alloc) catch return BroadcastChannelError.OutOfMemory;
        let name_copy = OwnedBytes.fromSlice(_.alloc, name) catch {
            key_copy.deinit();
            return BroadcastChannelError.OutOfMemory;
        };
        let state = BroadcastChannelState{
            id: channel_id,
            storage_key: move key_copy,
            name: move name_copy,
            owner: owner,
            pending_events: ManagedVec<OwnedBytes>.init(_.alloc),
            queue_head: 0,
        };
        _.channels.put(channel_id, move state) catch {
            return BroadcastChannelError.OutOfMemory;
        };
        _.channel_order.push(channel_id) catch {
            if (removed := _.channels.fetchRemove(channel_id)) {
                let r = move removed;
                r.deinit();
            }
            return BroadcastChannelError.OutOfMemory;
        };
        return channel_id;
    }

    /// Allocate a unique opaque-origin nonce scoped to this registry.
    pub fn nextOpaqueContextNonce(*_): OpaqueOriginNonce {
        const val = _.next_opaque_context_nonce;
        _.next_opaque_context_nonce += 1;
        return OpaqueOriginNonce.new(val);
    }

    /// Remove a channel and drop any pending events for it.
    pub fn closeBroadcastChannel(*_, channel_id: BroadcastChannelId) {
        if (removed := _.channels.fetchRemove(channel_id)) {
            let r = move removed;
            r.deinit();
        }
        let i: usize = 0;
        while (i < _.channel_order.items.len) : (i += 1) {
            if (_.channel_order.items[i] == channel_id) {
                * = _.channel_order.orderedRemove(i);
                break;
            }
        }
    }

    pub fn containsBroadcastChannel(channel_id: BroadcastChannelId): bool {
        return _.channels.contains(channel_id);
    }

    pub fn channelCount(): usize {
        return _.channels.count();
    }

    pub fn pendingEventCount(*_, channel_id: BroadcastChannelId): usize {
        if (state := _.channels.getPtr(channel_id)) {
            return state.pendingCount();
        }
        return 0;
    }

    /// Pop one pending event for a target channel.
    pub fn takePendingBroadcastChannelEvent(*_, channel_id: BroadcastChannelId): BroadcastChannelEvent? {
        let state = _.channels.getPtr(channel_id) ?? return null;
        const payload = state.popEvent() ?? return null;
        return BroadcastChannelEvent.message(move payload);
    }

    /// Return the JavaScript-facing origin string for a channel (`"null"` for opaque origins).
    pub fn broadcastChannelOrigin(*_, channel_id: BroadcastChannelId): ([]const u8)? {
        const state = _.channels.getPtr(channel_id) ?? return null;
        return state.storage_key.origin();
    }

    pub fn broadcastChannelName(*_, channel_id: BroadcastChannelId): ([]const u8)? {
        const state = _.channels.getPtr(channel_id) ?? return null;
        return state.name.asSlice();
    }

    pub fn broadcastChannelOwner(*_, channel_id: BroadcastChannelId): BroadcastChannelOwnerId? {
        const state = _.channels.getPtr(channel_id) ?? return null;
        return state.owner;
    }

    /// Wake a channel owner if the channel still has pending work.
    /// If waking fails (`wake_owner` returns `false`), the channel is removed.
    pub fn wakeBroadcastChannelIfPending(
        *_,
        channel_id: BroadcastChannelId,
        wake_owner: fn(BroadcastChannelOwnerId, BroadcastChannelId) bool,
    ): bool {
        let owner: BroadcastChannelOwnerId = 0;
        if (state := _.channels.getPtr(channel_id)) {
            if (state.isQueueEmpty()) {
                return true;
            }
            owner = state.owner;
        } else {
            return false;
        }
        if (wake_owner(owner, channel_id)) {
            return true;
        }
        _.closeBroadcastChannel(channel_id);
        return false;
    }

    /// Queue a cloned payload for every matching target channel in `(StorageKey, name)` order,
    /// excluding `source_id` itself. Returns the list of target channel ids that received the event.
    pub fn postBroadcastChannelMessage(
        *_,
        source_id: BroadcastChannelId,
        payload: []const u8,
    ): BroadcastChannelError!ManagedVec<BroadcastChannelId> {
        let recipients = ManagedVec<BroadcastChannelId>.init(_.alloc);
        const src_ptr = _.channels.getPtr(source_id) ?? return recipients;

        let src_key = src_ptr.storage_key.clone(_.alloc) catch return BroadcastChannelError.OutOfMemory;
        let src_name = OwnedBytes.fromSlice(_.alloc, src_ptr.name.asSlice()) catch return BroadcastChannelError.OutOfMemory;

        let i: usize = 0;
        while (i < _.channel_order.items.len) : (i += 1) {
            const cid = _.channel_order.items[i];
            if (cid == source_id) continue;
            let target_opt = _.channels.getPtr(cid);
            if (target_opt != null) {
                let target = target_opt.?;
                if (target.storage_key.eql(src_key) && std.mem.eql(u8, target.name.asSlice(), src_name.asSlice())) {
                    let msg_copy = OwnedBytes.fromSlice(_.alloc, payload) catch return BroadcastChannelError.OutOfMemory;
                    target.pushEvent(move msg_copy)?;
                    recipients.push(cid) catch return BroadcastChannelError.OutOfMemory;
                }
            }
        }
        return recipients;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let slot: usize = 0;
        const total = _.channels.slotCount();
        while (slot < total) : (slot += 1) {
            if (_.channels.isOccupied(slot)) {
                _.channels.valuePtrAt(slot).deinit();
            }
        }
        _.channels.deinit();
        _.channel_order.deinit();
    }
}

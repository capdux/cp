// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-message-port | Synced: 2026-12-25
// Pure-CP Strict-RAII renderer-neutral MessagePort registry and wake primitives.

import std from "std";
import { ManagedAutoMap, ManagedVec, OwnedBytes } from "cap:col";

/// Stable runtime id for one MessagePort endpoint.
pub type MessagePortId = u64;

/// Embedding-owned wake handle identifier (e.g. page queue or worker id).
pub type MessagePortOwnerId = u64;

pub err MessagePortError {
    OutOfMemory,
    PortNotFound,
    PortDisconnected,
}

pub enum MessagePortCloseKind {
    PeerClosed,
    ConnectionError,
}

pub struct MessagePortPair {
    pub port1: MessagePortId,
    pub port2: MessagePortId,
}

/// Work eligible for delivery when a worker task was scheduled.
pub struct MessagePortTask {
    pub attachment: u64 = 0,
    pub through_message: u64 = 0,
    pub includes_close: bool = false,

    /// A discarded endpoint only needs to retire its old wrapper.
    pub static fn discarded(): MessagePortTask {
        return MessagePortTask{
            attachment: 0,
            through_message: 0,
            includes_close: false,
        };
    }

    pub fn eql(other: MessagePortTask): bool {
        return _.attachment == other.attachment
            && _.through_message == other.through_message
            && _.includes_close == other.includes_close;
    }
}

/// Owner wake target for a port with pending work.
pub struct MessagePortWake {
    pub port_id: MessagePortId = 0,
    pub owner: MessagePortOwnerId = 0,
    pub messages_delivered: u64 = 0,
    pub task_val: MessagePortTask = MessagePortTask{},

    /// The work covered by a normal wake.
    pub fn task(): MessagePortTask {
        return _.task_val;
    }

    /// Expand an individual task for each event exposed by starting a queue.
    pub fn expandTasks(alloc: std.mem.Allocator): MessagePortError!ManagedVec<MessagePortTask> {
        let out = ManagedVec<MessagePortTask>.init(alloc);
        let msg_idx = _.messages_delivered + 1;
        while (msg_idx <= _.task_val.through_message) : (msg_idx += 1) {
            out.push(MessagePortTask{
                attachment: _.task_val.attachment,
                through_message: msg_idx,
                includes_close: false,
            }) catch return MessagePortError.OutOfMemory;
        }
        if (_.task_val.includes_close) {
            out.push(_.task_val) catch return MessagePortError.OutOfMemory;
        }
        return out;
    }

    pub fn eql(other: MessagePortWake): bool {
        return _.port_id == other.port_id
            && _.owner == other.owner
            && _.messages_delivered == other.messages_delivered
            && _.task_val.eql(other.task_val);
    }
}

/// Lightweight wake signal primitive for embedder event loops / workers.
pub struct WakeSignal {
    woken: bool = false,
    wake_count: u64 = 0,
    last_port_id: MessagePortId = 0,

    pub static fn init(): WakeSignal {
        return WakeSignal{
            woken: false,
            wake_count: 0,
            last_port_id: 0,
        };
    }

    pub fn notify(*_, port_id: MessagePortId) {
        _.woken = true;
        _.wake_count += 1;
        _.last_port_id = port_id;
    }

    pub fn isWoken(): bool {
        return _.woken;
    }

    pub fn count(): u64 {
        return _.wake_count;
    }

    pub fn lastPortId(): MessagePortId {
        return _.last_port_id;
    }

    pub fn consume(*_): bool {
        const was_woken = _.woken;
        _.woken = false;
        return was_woken;
    }
}

pub enum MessagePortPollKind {
    Removed,
    Idle,
    /// A valid worker task will become runnable when the port starts.
    WaitingForStart,
    Message,
    Close,
}

/// One atomic observation of an endpoint and its enabled receiving queue.
pub struct MessagePortPoll {
    pub kind: MessagePortPollKind = MessagePortPollKind.Idle,
    payload: OwnedBytes,
    pub close_kind: MessagePortCloseKind = MessagePortCloseKind.PeerClosed,

    pub static fn removed(alloc: std.mem.Allocator): MessagePortPoll {
        return MessagePortPoll{
            kind: MessagePortPollKind.Removed,
            payload: OwnedBytes.init(alloc),
            close_kind: MessagePortCloseKind.PeerClosed,
        };
    }

    pub static fn idle(alloc: std.mem.Allocator): MessagePortPoll {
        return MessagePortPoll{
            kind: MessagePortPollKind.Idle,
            payload: OwnedBytes.init(alloc),
            close_kind: MessagePortCloseKind.PeerClosed,
        };
    }

    pub static fn waitingForStart(alloc: std.mem.Allocator): MessagePortPoll {
        return MessagePortPoll{
            kind: MessagePortPollKind.WaitingForStart,
            payload: OwnedBytes.init(alloc),
            close_kind: MessagePortCloseKind.PeerClosed,
        };
    }

    pub static fn message(move payload: OwnedBytes): MessagePortPoll {
        return MessagePortPoll{
            kind: MessagePortPollKind.Message,
            payload: move payload,
            close_kind: MessagePortCloseKind.PeerClosed,
        };
    }

    pub static fn close(alloc: std.mem.Allocator, close_kind: MessagePortCloseKind): MessagePortPoll {
        return MessagePortPoll{
            kind: MessagePortPollKind.Close,
            payload: OwnedBytes.init(alloc),
            close_kind: close_kind,
        };
    }

    pub fn isRemoved(): bool {
        return _.kind == MessagePortPollKind.Removed;
    }

    pub fn isIdle(): bool {
        return _.kind == MessagePortPollKind.Idle;
    }

    pub fn isWaitingForStart(): bool {
        return _.kind == MessagePortPollKind.WaitingForStart;
    }

    pub fn isMessage(): bool {
        return _.kind == MessagePortPollKind.Message;
    }

    pub fn isClose(): bool {
        return _.kind == MessagePortPollKind.Close;
    }

    pub fn payloadBytes(): []const u8 {
        return _.payload.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.payload.deinit();
    }
}

/// Closing an endpoint cancels its queued messages and optionally wakes its peer.
pub struct MessagePortCloseResult {
    pub peer_wake: MessagePortWake? = null,
    pub discarded_messages: ManagedVec<OwnedBytes>,

    pub fn discardedCount(): usize {
        return _.discarded_messages.items.len;
    }

    pub fn discardedMessageAt(idx: usize): ([]const u8)? {
        if (idx >= _.discarded_messages.items.len) return null;
        return _.discarded_messages.items[idx].asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.discarded_messages.items.len) : (i += 1) {
            _.discarded_messages.items[i].deinit();
        }
        _.discarded_messages.deinit();
    }
}

/// A removed internal endpoint, including work and owner state to dispose of.
pub struct DiscardedMessagePort {
    pub port_id: MessagePortId,
    pub owner: MessagePortOwnerId? = null,
    pub discarded_messages: ManagedVec<OwnedBytes>,

    pub fn discardedCount(): usize {
        return _.discarded_messages.items.len;
    }

    pub fn discardedMessageAt(idx: usize): ([]const u8)? {
        if (idx >= _.discarded_messages.items.len) return null;
        return _.discarded_messages.items[idx].asSlice();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.discarded_messages.items.len) : (i += 1) {
            _.discarded_messages.items[i].deinit();
        }
        _.discarded_messages.deinit();
    }
}

/// RAII collection of discarded endpoints from `discardMessagePortChannel`.
pub struct DiscardedChannelResult {
    pub ports: ManagedVec<DiscardedMessagePort>,

    pub fn len(): usize {
        return _.ports.items.len;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.ports.items.len) : (i += 1) {
            _.ports.items[i].deinit();
        }
        _.ports.deinit();
    }
}

struct MessagePortState {
    peer_id: MessagePortId? = null,
    owner: MessagePortOwnerId? = null,
    pending_messages: ManagedVec<OwnedBytes>,
    queue_head: usize = 0,
    pending_close: MessagePortCloseKind? = null,
    attachment: u64 = 1,
    messages_delivered: u64 = 0,

    static fn init(alloc: std.mem.Allocator, peer_id: MessagePortId?, owner: MessagePortOwnerId): MessagePortState {
        return MessagePortState{
            peer_id: peer_id,
            owner: owner,
            pending_messages: ManagedVec<OwnedBytes>.init(alloc),
            queue_head: 0,
            pending_close: null,
            attachment: 1,
            messages_delivered: 0,
        };
    }

    fn pendingCount(): usize {
        if (_.queue_head >= _.pending_messages.items.len) return 0;
        return _.pending_messages.items.len - _.queue_head;
    }

    fn isQueueEmpty(): bool {
        return _.pendingCount() == 0;
    }

    fn pushMessage(*_, move payload: OwnedBytes): MessagePortError!void {
        _.pending_messages.push(move payload) catch return MessagePortError.OutOfMemory;
    }

    fn popMessage(*_): OwnedBytes? {
        if (_.queue_head >= _.pending_messages.items.len) return null;
        const idx = _.queue_head;
        const msg = move _.pending_messages.items[idx];
        _.queue_head += 1;
        if (_.queue_head == _.pending_messages.items.len) {
            _.pending_messages.clearRetainingCapacity();
            _.queue_head = 0;
        }
        return msg;
    }

    fn drainInto(*_, alloc: std.mem.Allocator): MessagePortError!ManagedVec<OwnedBytes> {
        let out = ManagedVec<OwnedBytes>.init(alloc);
        let i: usize = _.queue_head;
        while (i < _.pending_messages.items.len) : (i += 1) {
            out.push(move _.pending_messages.items[i]) catch return MessagePortError.OutOfMemory;
        }
        _.pending_messages.deinit();
        _.queue_head = 0;
        return out;
    }

    fn wake(port_id: MessagePortId): MessagePortWake? {
        const includes_close = _.pending_close != null;
        if (_.isQueueEmpty() && !includes_close) {
            return null;
        }
        const owner = _.owner ?? return null;
        return MessagePortWake{
            port_id: port_id,
            owner: owner,
            messages_delivered: _.messages_delivered,
            task_val: MessagePortTask{
                attachment: _.attachment,
                through_message: _.messages_delivered + u64(_.pendingCount()),
                includes_close: includes_close,
            },
        };
    }

    fn canDeliver(task: MessagePortTask): bool {
        if (_.attachment != task.attachment || _.owner == null) {
            return false;
        }
        if (_.isQueueEmpty()) {
            return task.includes_close && _.pending_close != null;
        }
        return _.messages_delivered < task.through_message;
    }

    fn deinit(*_) {
        let i: usize = _.queue_head;
        while (i < _.pending_messages.items.len) : (i += 1) {
            _.pending_messages.items[i].deinit();
        }
        _.pending_messages.deinit();
    }
}

/// Registry for MessagePort endpoint state.
pub struct MessagePortRegistry {
    pub alloc: std.mem.Allocator,
    ports: ManagedAutoMap<MessagePortId, MessagePortState>,
    next_port_id: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator): MessagePortRegistry {
        return MessagePortRegistry{
            alloc: alloc,
            ports: ManagedAutoMap<MessagePortId, MessagePortState>.init(alloc),
            next_port_id: 1,
        };
    }

    fn allocPortId(*_): MessagePortId {
        const id = _.next_port_id;
        _.next_port_id += 1;
        return id;
    }

    /// Register a single unentangled MessagePort endpoint.
    pub fn createMessagePort(*_, owner: MessagePortOwnerId): MessagePortError!MessagePortId {
        const port_id = _.allocPortId();
        let st = MessagePortState.init(_.alloc, null, owner);
        _.ports.put(port_id, move st) catch return MessagePortError.OutOfMemory;
        return port_id;
    }

    /// Register a dangling endpoint reconstructed from an already-closed port.
    /// Its ConnectionError is delivered when the receiver starts its queue.
    pub fn createDisconnectedMessagePort(*_, owner: MessagePortOwnerId): MessagePortError!MessagePortId {
        const port_id = _.allocPortId();
        let st = MessagePortState.init(_.alloc, null, owner);
        st.pending_close = MessagePortCloseKind.ConnectionError;
        _.ports.put(port_id, move st) catch return MessagePortError.OutOfMemory;
        return port_id;
    }

    /// Register an entangled pair of MessagePort endpoints.
    pub fn createEntangledMessagePortPair(*_, owner: MessagePortOwnerId): MessagePortError!MessagePortPair {
        const port1 = _.allocPortId();
        const port2 = _.allocPortId();
        let st1 = MessagePortState.init(_.alloc, port2, owner);
        let st2 = MessagePortState.init(_.alloc, port1, owner);
        _.ports.put(port1, move st1) catch return MessagePortError.OutOfMemory;
        _.ports.put(port2, move st2) catch {
            if (r := _.ports.fetchRemove(port1)) {
                let removed = move r;
                removed.deinit();
            }
            return MessagePortError.OutOfMemory;
        };
        return MessagePortPair{ port1: port1, port2: port2 };
    }

    /// Convenience alias for `createEntangledMessagePortPair`.
    pub fn createChannel(*_, owner: MessagePortOwnerId): MessagePortError!MessagePortPair {
        return _.createEntangledMessagePortPair(owner);
    }

    /// Attach an embedding owner after a port is transferred or materialized.
    /// Returns a wake target when the port already has queued messages or a pending close event.
    pub fn attachMessagePortOwner(*_, port_id: MessagePortId, owner: MessagePortOwnerId): MessagePortWake? {
        let state = _.ports.getPtr(port_id) ?? return null;
        state.owner = owner;
        state.attachment += 1;
        return state.wake(port_id);
    }

    /// Detach owner state before transferring a port to another context.
    pub fn detachMessagePortOwnerForTransfer(*_, port_id: MessagePortId) {
        let state_opt = _.ports.getPtr(port_id);
        if (state_opt != null) {
            let state = state_opt.?;
            state.owner = null;
        }
    }

    /// Return the owner that should be woken for already queued work.
    pub fn wakeMessagePortIfPending(*_, port_id: MessagePortId): MessagePortWake? {
        const state = _.ports.getPtr(port_id) ?? return null;
        return state.wake(port_id);
    }

    /// Return the current owner if the given task still covers queued work.
    pub fn messagePortTaskOwner(*_, port_id: MessagePortId, task: MessagePortTask): MessagePortOwnerId? {
        const state = _.ports.getPtr(port_id) ?? return null;
        if (!state.canDeliver(task)) {
            return null;
        }
        return state.owner;
    }

    /// Drop an owner whose delivery route failed if it still owns the port at `task.attachment`.
    pub fn clearMessagePortTaskOwner(*_, port_id: MessagePortId, task: MessagePortTask) {
        let state_opt = _.ports.getPtr(port_id);
        if (state_opt != null) {
            let state = state_opt.?;
            if (state.attachment == task.attachment) {
                state.owner = null;
            }
        }
    }

    /// Return the entangled peer id, if any.
    pub fn messagePortPeerId(*_, port_id: MessagePortId): MessagePortId? {
        const state = _.ports.getPtr(port_id) ?? return null;
        return state.peer_id;
    }

    pub fn isEntangled(*_, port_id: MessagePortId): bool {
        return _.messagePortPeerId(port_id) != null;
    }

    /// Enqueue directly to a previously captured destination endpoint.
    pub fn enqueueMessageToEndpoint(
        *_,
        port_id: MessagePortId,
        payload: []const u8,
    ): MessagePortError!void {
        let state = _.ports.getPtr(port_id) ?? return MessagePortError.PortNotFound;
        let msg = OwnedBytes.fromSlice(_.alloc, payload) catch return MessagePortError.OutOfMemory;
        state.pushMessage(move msg)?;
    }

    /// Enqueue a message to the peer endpoint of `port_id` and return the peer id.
    pub fn enqueueMessageToMessagePort(
        *_,
        port_id: MessagePortId,
        payload: []const u8,
    ): MessagePortError!MessagePortId {
        const src = _.ports.getPtr(port_id) ?? return MessagePortError.PortDisconnected;
        const peer_id = src.peer_id ?? return MessagePortError.PortDisconnected;
        let peer_state = _.ports.getPtr(peer_id) ?? return MessagePortError.PortDisconnected;
        let msg = OwnedBytes.fromSlice(_.alloc, payload) catch return MessagePortError.OutOfMemory;
        peer_state.pushMessage(move msg)?;
        return peer_id;
    }

    /// Observe removal even before `start()`, without consuming a disabled queue.
    /// Enabled queues deliver messages before their close notification.
    pub fn pollMessagePort(*_, port_id: MessagePortId, started: bool): MessagePortPoll {
        return _.pollMessagePortInner(port_id, started, null);
    }

    /// Poll a worker task without consuming messages queued after it was scheduled.
    pub fn pollMessagePortTask(
        *_,
        port_id: MessagePortId,
        started: bool,
        task: MessagePortTask,
    ): MessagePortPoll {
        return _.pollMessagePortInner(port_id, started, task);
    }

    fn pollMessagePortInner(
        *_,
        port_id: MessagePortId,
        started: bool,
        task_opt: MessagePortTask?,
    ): MessagePortPoll {
        let state = _.ports.getPtr(port_id) ?? return MessagePortPoll.removed(_.alloc);
        if (task := task_opt) {
            if (!state.canDeliver(task)) {
                return MessagePortPoll.idle(_.alloc);
            }
            if (!started) {
                return MessagePortPoll.waitingForStart(_.alloc);
            }
        } else if (!started) {
            return MessagePortPoll.idle(_.alloc);
        }
        if (msg := state.popMessage()) {
            state.messages_delivered += 1;
            return MessagePortPoll.message(move msg);
        }
        if (close_kind := state.pending_close) {
            state.pending_close = null;
            return MessagePortPoll.close(_.alloc, close_kind);
        }
        return MessagePortPoll.idle(_.alloc);
    }

    /// Pop one pending message for a port.
    pub fn takePendingMessagePortMessage(*_, port_id: MessagePortId): OwnedBytes? {
        let state = _.ports.getPtr(port_id) ?? return null;
        const msg = state.popMessage() ?? return null;
        state.messages_delivered += 1;
        return msg;
    }

    /// Take a pending close event for a port.
    pub fn takePendingMessagePortClose(*_, port_id: MessagePortId): MessagePortCloseKind? {
        let state = _.ports.getPtr(port_id) ?? return null;
        const close_kind = state.pending_close ?? return null;
        state.pending_close = null;
        return close_kind;
    }

    pub fn containsMessagePort(port_id: MessagePortId): bool {
        return _.ports.contains(port_id);
    }

    pub fn endpointCount(): usize {
        return _.ports.count();
    }

    pub fn pendingMessageCount(*_, port_id: MessagePortId): usize {
        if (state := _.ports.getPtr(port_id)) {
            return state.pendingCount();
        }
        return 0;
    }

    /// Close a port endpoint, cancel its queued messages, and queue a PeerClosed event on its peer.
    pub fn closeMessagePort(*_, port_id: MessagePortId): MessagePortError!MessagePortCloseResult {
        const removed_opt = _.ports.fetchRemove(port_id);
        if (removed_opt == null) {
            return MessagePortCloseResult{
                peer_wake: null,
                discarded_messages: ManagedVec<OwnedBytes>.init(_.alloc),
            };
        }
        let state = removed_opt.?;
        let peer_wake: MessagePortWake? = null;
        if (peer_id := state.peer_id) {
            let peer_opt = _.ports.getPtr(peer_id);
            if (peer_opt != null) {
                let peer_state = peer_opt.?;
                peer_state.peer_id = null;
                peer_state.pending_close = MessagePortCloseKind.PeerClosed;
                peer_wake = peer_state.wake(peer_id);
            }
        }
        let discarded = state.drainInto(_.alloc)?;
        return MessagePortCloseResult{
            peer_wake: peer_wake,
            discarded_messages: move discarded,
        };
    }

    /// Discard an entire entangled channel without publishing a peer close event.
    pub fn discardMessagePortChannel(*_, port_id: MessagePortId): MessagePortError!DiscardedChannelResult {
        const removed_opt = _.ports.fetchRemove(port_id);
        if (removed_opt == null) {
            return DiscardedChannelResult{
                ports: ManagedVec<DiscardedMessagePort>.init(_.alloc),
            };
        }
        let out = ManagedVec<DiscardedMessagePort>.init(_.alloc);
        let state = removed_opt.?;
        const peer_id_opt = state.peer_id;
        let discarded1 = state.drainInto(_.alloc)?;
        out.push(DiscardedMessagePort{
            port_id: port_id,
            owner: state.owner,
            discarded_messages: move discarded1,
        }) catch return MessagePortError.OutOfMemory;

        if (peer_id := peer_id_opt) {
            if (peer_removed := _.ports.fetchRemove(peer_id)) {
                let peer_state = move peer_removed;
                let discarded2 = peer_state.drainInto(_.alloc)?;
                out.push(DiscardedMessagePort{
                    port_id: peer_id,
                    owner: peer_state.owner,
                    discarded_messages: move discarded2,
                }) catch return MessagePortError.OutOfMemory;
            }
        }
        return DiscardedChannelResult{ ports: move out };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let slot: usize = 0;
        const total = _.ports.slotCount();
        while (slot < total) : (slot += 1) {
            if (_.ports.isOccupied(slot)) {
                _.ports.valuePtrAt(slot).deinit();
            }
        }
        _.ports.deinit();
    }
}

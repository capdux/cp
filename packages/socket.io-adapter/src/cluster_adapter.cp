// Socket.IO ClusterAdapter & ClusterAdapterWithHeartbeat (cluster-adapter.js 1:1 port)
const std = @import("std");
import {
    SocketId,
    Room,
    BroadcastFlags,
    BroadcastOptions,
    Packet,
    SocketHandle,
    Adapter,
} from "./in_memory_adapter.cp";

pub type ServerId = []const u8;
pub type Offset = []const u8;

/// Cluster inter-node message types (`MessageType`, 1:1 with socket.io-adapter).
pub enum MessageType : u8 {
    initial_heartbeat = 1,
    heartbeat = 2,
    broadcast = 3,
    sockets_join = 4,
    sockets_leave = 5,
    disconnect_sockets = 6,
    fetch_sockets = 7,
    fetch_sockets_response = 8,
    server_side_emit = 9,
    server_side_emit_response = 10,
    broadcast_client_count = 11,
    broadcast_ack = 12,
    adapter_close = 13,
}

/// Configuration options for `ClusterAdapterWithHeartbeat` (`ClusterAdapterOptions`).
pub struct ClusterAdapterOptions {
    pub heartbeat_interval_ms: u64 = 5000,
    pub heartbeat_timeout_ms: u64 = 10000,

    pub static fn defaults(): ClusterAdapterOptions {
        return ClusterAdapterOptions {};
    }
}

/// Serialized broadcast options transmitted across cluster nodes.
pub struct EncodedBroadcastOpts {
    pub rooms: []const Room = &.{},
    pub except: []const Room = &.{},
    pub flags: BroadcastFlags = BroadcastFlags.defaults(),

    pub static fn fromOptions(opts: BroadcastOptions): EncodedBroadcastOpts {
        return EncodedBroadcastOpts {
            rooms: opts.rooms,
            except: opts.except,
            flags: opts.flags,
        };
    }

    pub fn toOptions(): BroadcastOptions {
        return BroadcastOptions {
            rooms: _.rooms,
            except: _.except,
            flags: _.flags,
        };
    }
}

/// Message published from one cluster node to all other nodes (`ClusterMessage`).
pub struct ClusterMessage {
    pub uid: ServerId,
    pub nsp: []const u8,
    pub msg_type: MessageType,
    pub opts: EncodedBroadcastOpts = EncodedBroadcastOpts {},
    pub packet: Packet = Packet {},
    pub rooms_arg: []const Room = &.{},
    pub close_flag: bool = false,
    pub request_id: ([]const u8)? = null,
    pub server_emit_payload: []const u8 = "",
}

/// Remote socket metadata returned in `FETCH_SOCKETS_RESPONSE`.
pub struct RemoteSocketInfo {
    pub id: []const u8,
    pub data: []const u8,
    pub rooms: []const []const u8,
}

/// Response published back to a specific `requesterUid` (`ClusterResponse`).
pub struct ClusterResponse {
    pub uid: ServerId,
    pub nsp: []const u8,
    pub msg_type: MessageType,
    pub request_id: []const u8,
    pub sockets_info: []const RemoteSocketInfo = &.{},
    pub payload: []const u8 = "",
    pub client_count: usize = 0,
}

/// Pluggable transport hooks implemented by concrete cluster backends (Redis, Postgres, Mongo, InMemoryBus).
pub type PublishMessageFn = fn(ClusterMessage, *anyopaque): !Offset;
pub type PublishResponseFn = fn(ServerId, ClusterResponse, *anyopaque): !void;

pub struct ClusterTransport {
    pub publish_fn: PublishMessageFn,
    pub publish_response_fn: PublishResponseFn,
    pub ctx: *anyopaque,
}

/// Tracked in-flight cross-node request (e.g., `fetchSockets`, `serverSideEmit`, `broadcastWithAck`).
pub struct PendingClusterRequest {
    pub request_id: []const u8,
    pub msg_type: MessageType,
    pub expected_responses: usize,
    pub received_responses: usize,
    pub remote_sockets: std.ArrayListUnmanaged(RemoteSocketInfo),
    pub payloads: std.ArrayListUnmanaged([]const u8),
    pub total_client_count: usize,
    pub completed: bool,

    pub static fn init(request_id: []const u8, msg_type: MessageType, expected: usize): PendingClusterRequest {
        return PendingClusterRequest {
            request_id: request_id,
            msg_type: msg_type,
            expected_responses: expected,
            received_responses: 0,
            remote_sockets: std.ArrayListUnmanaged(RemoteSocketInfo).empty,
            payloads: std.ArrayListUnmanaged([]const u8).empty,
            total_client_count: 0,
            completed: expected == 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.remote_sockets.deinit(alloc);
        for (p of _.payloads.items) alloc.free(p);
        _.payloads.deinit(alloc);
    }
}

/// Cluster-ready Socket.IO adapter (`ClusterAdapter` 1:1 port).
pub struct ClusterAdapter {
    pub base: Adapter,
    pub uid: ServerId,
    pub transport: ClusterTransport?,
    pub next_req_seq: u64,
    pub requests: std.StringHashMapUnmanaged(PendingClusterRequest),
    pub last_offset: ([]const u8)?,

    pub static fn init(alloc: std.mem.Allocator, nsp: []const u8, uid: ServerId): ClusterAdapter {
        return ClusterAdapter {
            base: Adapter.init(alloc, nsp),
            uid: uid,
            transport: null,
            next_req_seq: 1,
            requests: .{},
            last_offset: null,
        };
    }

    pub fn deinit(*_) {
        const alloc = _.base.alloc;
        let it = _.requests.iterator();
        while (entry := it.next()) {
            entry.value_ptr.deinit(alloc);
            alloc.free(entry.key_ptr.*);
        }
        _.requests.deinit(alloc);
        _.base.deinit();
    }

    pub fn setTransport(*_, transport: ClusterTransport) {
        _.transport = transport;
    }

    fn allocRequestId(*_): ![]u8 {
        const id = try std.fmt.allocPrint(_.base.alloc, "{s}-{d}", .{ _.uid, _.next_req_seq });
        _.next_req_seq += 1;
        return id;
    }

    /// Publish a cluster message via the configured transport (`publish` / `doPublish`).
    pub fn publish(*_, msg_in: ClusterMessage): !Offset {
        const msg = ClusterMessage {
            uid: _.uid,
            nsp: _.base.nsp,
            msg_type: msg_in.msg_type,
            opts: msg_in.opts,
            packet: msg_in.packet,
            rooms_arg: msg_in.rooms_arg,
            close_flag: msg_in.close_flag,
            request_id: msg_in.request_id,
            server_emit_payload: msg_in.server_emit_payload,
        };
        if (tr := _.transport) {
            const off = try tr.publish_fn(msg, tr.ctx);
            _.last_offset = off;
            return off;
        }
        return "";
    }

    /// Publish a cluster response back to `requester_uid` (`publishResponse` / `doPublishResponse`).
    pub fn publishResponse(*_, requester_uid: ServerId, resp_in: ClusterResponse): !void {
        const resp = ClusterResponse {
            uid: _.uid,
            nsp: _.base.nsp,
            msg_type: resp_in.msg_type,
            request_id: resp_in.request_id,
            sockets_info: resp_in.sockets_info,
            payload: resp_in.payload,
            client_count: resp_in.client_count,
        };
        if (tr := _.transport) {
            try tr.publish_response_fn(requester_uid, resp, tr.ctx);
        }
    }

    /// Broadcast locally AND publish `BROADCAST` to cluster peers (`broadcast`).
    pub fn broadcast(*_, packet_in: Packet, opts: BroadcastOptions): !usize {
        let final_offset = packet_in.offset;
        if (!opts.flags.local) {
            const off = try _.publish(ClusterMessage {
                uid: _.uid,
                nsp: _.base.nsp,
                msg_type: .broadcast,
                opts: EncodedBroadcastOpts.fromOptions(opts),
                packet: packet_in,
            });
            if (off.len > 0) {
                final_offset = off;
            }
        }
        const packet = packet_in.withNspOffset(packet_in.nsp, final_offset);
        return try _.base.broadcast(packet, opts);
    }

    /// Add matching sockets to rooms locally and across cluster peers (`addSockets`).
    pub fn addSockets(*_, opts: BroadcastOptions, rooms_to_add: []const Room): !usize {
        if (!opts.flags.local) {
            let * = try _.publish(ClusterMessage {
                uid: _.uid,
                nsp: _.base.nsp,
                msg_type: .sockets_join,
                opts: EncodedBroadcastOpts.fromOptions(opts),
                rooms_arg: rooms_to_add,
            });
        }
        return try _.base.addSockets(opts, rooms_to_add);
    }

    /// Remove matching sockets from rooms locally and across cluster peers (`delSockets`).
    pub fn delSockets(*_, opts: BroadcastOptions, rooms_to_del: []const Room): !usize {
        if (!opts.flags.local) {
            let * = try _.publish(ClusterMessage {
                uid: _.uid,
                nsp: _.base.nsp,
                msg_type: .sockets_leave,
                opts: EncodedBroadcastOpts.fromOptions(opts),
                rooms_arg: rooms_to_del,
            });
        }
        return try _.base.delSockets(opts, rooms_to_del);
    }

    /// Disconnect matching sockets locally and across cluster peers (`disconnectSockets`).
    pub fn disconnectSockets(*_, opts: BroadcastOptions, close_underlying: bool): !usize {
        if (!opts.flags.local) {
            let * = try _.publish(ClusterMessage {
                uid: _.uid,
                nsp: _.base.nsp,
                msg_type: .disconnect_sockets,
                opts: EncodedBroadcastOpts.fromOptions(opts),
                close_flag: close_underlying,
            });
        }
        return try _.base.disconnectSockets(opts, close_underlying);
    }

    /// Initiate a cluster-wide `FETCH_SOCKETS` request and return the request ID.
    pub fn startFetchSockets(*_, opts: BroadcastOptions, peer_count: usize): ![]const u8 {
        const req_id = try _.allocRequestId();
        const req = PendingClusterRequest.init(req_id, .fetch_sockets, peer_count);
        try _.requests.put(_.base.alloc, req_id, req);

        if (!opts.flags.local && peer_count > 0) {
            let * = try _.publish(ClusterMessage {
                uid: _.uid,
                nsp: _.base.nsp,
                msg_type: .fetch_sockets,
                opts: EncodedBroadcastOpts.fromOptions(opts),
                request_id: req_id,
            });
        }
        return req_id;
    }

    /// Initiate a `SERVER_SIDE_EMIT` across cluster peers (`serverSideEmit`).
    pub fn serverSideEmit(*_, payload: []const u8, expect_ack: bool, peer_count: usize): !([]const u8)? {
        if (expect_ack) {
            const req_id = try _.allocRequestId();
            const req = PendingClusterRequest.init(req_id, .server_side_emit, peer_count);
            try _.requests.put(_.base.alloc, req_id, req);
            let * = try _.publish(ClusterMessage {
                uid: _.uid,
                nsp: _.base.nsp,
                msg_type: .server_side_emit,
                request_id: req_id,
                server_emit_payload: payload,
            });
            return req_id;
        }
        let * = try _.publish(ClusterMessage {
            uid: _.uid,
            nsp: _.base.nsp,
            msg_type: .server_side_emit,
            server_emit_payload: payload,
        });
        return null;
    }

    /// Handle an incoming cluster message from another server (`onMessage`).
    pub fn onMessage(*_, message: ClusterMessage, offset: ([]const u8)?): !void {
        if (std.mem.eql(u8, message.uid, _.uid)) {
            return; // Ignore messages originating from this server
        }
        if (!std.mem.eql(u8, message.nsp, _.base.nsp)) {
            return;
        }
        switch (message.msg_type) {
            .broadcast => {
                const pkt = message.packet.withNspOffset(message.packet.nsp, offset orelse message.packet.offset);
                const delivered = try _.base.broadcast(pkt, message.opts.toOptions());
                if (req_id := message.request_id) {
                    try _.publishResponse(message.uid, ClusterResponse {
                        uid: _.uid,
                        nsp: _.base.nsp,
                        msg_type: .broadcast_client_count,
                        request_id: req_id,
                        client_count: delivered,
                    });
                }
            },
            .sockets_join => {
                let * = try _.base.addSockets(message.opts.toOptions(), message.rooms_arg);
            },
            .sockets_leave => {
                let * = try _.base.delSockets(message.opts.toOptions(), message.rooms_arg);
            },
            .disconnect_sockets => {
                let * = try _.base.disconnectSockets(message.opts.toOptions(), message.close_flag);
            },
            .fetch_sockets => {
                const req_id = message.request_id orelse return;
                const local_socks = try _.base.fetchSockets(_.base.alloc, message.opts.toOptions());
                defer _.base.alloc.free(local_socks);
                let infos = try _.base.alloc.alloc(RemoteSocketInfo, local_socks.len);
                defer _.base.alloc.free(infos);
                for (i of 0..local_socks.len) {
                    infos[i] = RemoteSocketInfo {
                        id: local_socks[i].id,
                        data: local_socks[i].data,
                        rooms: &.{},
                    };
                }
                try _.publishResponse(message.uid, ClusterResponse {
                    uid: _.uid,
                    nsp: _.base.nsp,
                    msg_type: .fetch_sockets_response,
                    request_id: req_id,
                    sockets_info: infos,
                });
            },
            .server_side_emit => {
                try _.base.serverSideEmit(message.server_emit_payload);
                if (req_id := message.request_id) {
                    try _.publishResponse(message.uid, ClusterResponse {
                        uid: _.uid,
                        nsp: _.base.nsp,
                        msg_type: .server_side_emit_response,
                        request_id: req_id,
                        payload: message.server_emit_payload,
                    });
                }
            },
            else => {},
        }
    }

    /// Handle an incoming cluster response targeted at this server (`onResponse`).
    pub fn onResponse(*_, response: ClusterResponse): !void {
        let req = _.requests.getPtr(response.request_id) orelse return;
        switch (response.msg_type) {
            .fetch_sockets_response => {
                try req.remote_sockets.appendSlice(_.base.alloc, response.sockets_info);
                req.received_responses += 1;
                if (req.received_responses >= req.expected_responses) {
                    req.completed = true;
                }
            },
            .server_side_emit_response => {
                try req.payloads.append(_.base.alloc, try _.base.alloc.dupe(u8, response.payload));
                req.received_responses += 1;
                if (req.received_responses >= req.expected_responses) {
                    req.completed = true;
                }
            },
            .broadcast_client_count => {
                req.total_client_count += response.client_count;
                req.received_responses += 1;
                if (req.received_responses >= req.expected_responses) {
                    req.completed = true;
                }
            },
            .broadcast_ack => {
                try req.payloads.append(_.base.alloc, try _.base.alloc.dupe(u8, response.payload));
            },
            else => {},
        }
    }
}

/// Cluster adapter with heartbeat-based peer discovery and dead-node eviction (`ClusterAdapterWithHeartbeat`).
pub struct ClusterAdapterWithHeartbeat {
    pub cluster: ClusterAdapter,
    pub opts: ClusterAdapterOptions,
    pub nodes_map: std.StringHashMapUnmanaged(u64), // peer uid -> last seen ms
    pub last_heartbeat_sent_ms: u64,

    pub static fn init(
        alloc: std.mem.Allocator,
        nsp: []const u8,
        uid: ServerId,
        opts: ClusterAdapterOptions,
    ): ClusterAdapterWithHeartbeat {
        return ClusterAdapterWithHeartbeat {
            cluster: ClusterAdapter.init(alloc, nsp, uid),
            opts: opts,
            nodes_map: .{},
            last_heartbeat_sent_ms: 0,
        };
    }

    pub fn deinit(*_) {
        const alloc = _.cluster.base.alloc;
        let it = _.nodes_map.iterator();
        while (entry := it.next()) {
            alloc.free(entry.key_ptr.*);
        }
        _.nodes_map.deinit(alloc);
        _.cluster.deinit();
    }

    /// Announce this node to the cluster via `INITIAL_HEARTBEAT` (`init`).
    pub fn start(*_, now_ms: u64): !void {
        _.last_heartbeat_sent_ms = now_ms;
        let * = try _.cluster.publish(ClusterMessage {
            uid: _.cluster.uid,
            nsp: _.cluster.base.nsp,
            msg_type: .initial_heartbeat,
        });
    }

    /// Gracefully announce node shutdown via `ADAPTER_CLOSE` (`close`).
    pub fn close(*_): !void {
        let * = try _.cluster.publish(ClusterMessage {
            uid: _.cluster.uid,
            nsp: _.cluster.base.nsp,
            msg_type: .adapter_close,
        });
    }

    /// Send a periodic `HEARTBEAT` if `heartbeat_interval_ms` has elapsed.
    pub fn tickHeartbeat(*_, now_ms: u64): !bool {
        if (now_ms >= _.last_heartbeat_sent_ms + _.opts.heartbeat_interval_ms) {
            _.last_heartbeat_sent_ms = now_ms;
            let * = try _.cluster.publish(ClusterMessage {
                uid: _.cluster.uid,
                nsp: _.cluster.base.nsp,
                msg_type: .heartbeat,
            });
            return true;
        }
        return false;
    }

    /// Process incoming cluster message, updating `nodes_map` on heartbeats / closes (`onMessage`).
    pub fn onMessage(*_, message: ClusterMessage, offset: ([]const u8)?, now_ms: u64): !void {
        if (std.mem.eql(u8, message.uid, _.cluster.uid)) return;
        const alloc = _.cluster.base.alloc;
        switch (message.msg_type) {
            .initial_heartbeat => {
                try _.recordPeer(message.uid, now_ms);
                let * = try _.cluster.publish(ClusterMessage {
                    uid: _.cluster.uid,
                    nsp: _.cluster.base.nsp,
                    msg_type: .heartbeat,
                });
            },
            .heartbeat => {
                try _.recordPeer(message.uid, now_ms);
            },
            .adapter_close => {
                _.removeNode(message.uid);
            },
            else => {
                try _.recordPeer(message.uid, now_ms);
                try _.cluster.onMessage(message, offset);
            },
        }
        let * = alloc;
    }

    fn recordPeer(*_, peer_uid: ServerId, now_ms: u64): !void {
        const alloc = _.cluster.base.alloc;
        const gop = try _.nodes_map.getOrPut(alloc, peer_uid);
        if (!gop.found_existing) {
            gop.key_ptr.* = try alloc.dupe(u8, peer_uid);
        }
        gop.value_ptr.* = now_ms;
    }

    /// Evict a dead or closed peer node (`removeNode`).
    pub fn removeNode(*_, peer_uid: ServerId) {
        if (kv := _.nodes_map.fetchRemove(peer_uid)) {
            _.cluster.base.alloc.free(kv.key);
        }
    }

    /// Evict all peers whose last heartbeat exceeded `heartbeat_timeout_ms`.
    pub fn cleanupStaleNodes(*_, now_ms: u64): !usize {
        const alloc = _.cluster.base.alloc;
        let stale = std.ArrayListUnmanaged([]const u8).empty;
        defer stale.deinit(alloc);

        let it = _.nodes_map.iterator();
        while (entry := it.next()) {
            const last = entry.value_ptr.*;
            if (now_ms > last && (now_ms - last) > _.opts.heartbeat_timeout_ms) {
                try stale.append(alloc, entry.key_ptr.*);
            }
        }
        for (uid of stale.items) {
            _.removeNode(uid);
        }
        return stale.items.len;
    }

    /// Return total active servers in the cluster (1 self + active peers) (`serverCount`).
    pub fn serverCount(): usize {
        return 1 + _.nodes_map.count();
    }
}

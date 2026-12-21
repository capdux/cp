// Runtime adapters and in-memory bidirectional LoopbackBridge for graphql-ws
// (analogous to graphql-ws/lib/use/{ws,bun,deno,uWebSockets,crossws}).
const std = @import("std");
import { CloseCode, GRAPHQL_TRANSPORT_WS_PROTOCOL } from "./common.cp";
import { Client } from "./client.cp";
import { ServerConnection, handleProtocols } from "./server.cp";

pub enum RuntimeAdapterKind {
    Ws,
    Bun,
    Deno,
    UWebSockets,
    CrossWs,
    FastifyWebsocket,
}

pub struct AdapterHandshake {
    adapter: RuntimeAdapterKind,
    selected_protocol: ([]const u8)? = null,
    accepted: bool = false,
    reject_code: u16 = 0,
}

/// Perform subprotocol handshake validation for any supported WebSocket runtime adapter.
pub fn negotiateAdapterHandshake(adapter: RuntimeAdapterKind, offered: []const []const u8): AdapterHandshake {
    if (selected := handleProtocols(offered)) {
        return AdapterHandshake{
            .adapter = adapter,
            .selected_protocol = selected,
            .accepted = true,
            .reject_code = 0,
        };
    }
    return AdapterHandshake{
        .adapter = adapter,
        .selected_protocol = null,
        .accepted = false,
        .reject_code = CloseCode.SubprotocolNotAcceptable,
    };
}

/// In-memory full-duplex WebSocket bridge connecting a graphql-ws Client directly to a ServerConnection.
/// Delivers frames synchronously in FIFO order while recording wire traffic for diagnostics/tests.
pub struct LoopbackBridge {
    allocator: std.mem.Allocator,
    client: *Client,
    server: *ServerConnection,
    client_to_server_frames: std.ArrayListUnmanaged([]u8) = .empty,
    server_to_client_frames: std.ArrayListUnmanaged([]u8) = .empty,
    closed_code: u16 = 0,

    pub static fn init(allocator: std.mem.Allocator, client: *Client, server: *ServerConnection): LoopbackBridge {
        return LoopbackBridge{
            .allocator = allocator,
            .client = client,
            .server = server,
            .client_to_server_frames = .empty,
            .server_to_client_frames = .empty,
            .closed_code = 0,
        };
    }

    pub fn deinit(*_) {
        for (f of _.client_to_server_frames.items) unsafe { _.allocator.free(f); }
        _.client_to_server_frames.deinit(_.allocator);
        for (f of _.server_to_client_frames.items) unsafe { _.allocator.free(f); }
        _.server_to_client_frames.deinit(_.allocator);
    }

    pub fn bind(*_) {
        const ctx: usize = unsafe { @intFromPtr(_) };
        _.client.attachWire(&LoopbackBridge.onClientSend, ctx);
        _.server.attachTransport(&LoopbackBridge.onServerSend, &LoopbackBridge.onServerClose, ctx);
    }

    static fn onClientSend(raw_json: []const u8, ctx: usize): anyerror!void {
        const bridge: *LoopbackBridge = unsafe { @ptrFromInt(ctx) };
        try bridge.client_to_server_frames.append(bridge.allocator, try unsafe { bridge.allocator.dupe(u8, raw_json) });
        try bridge.server.handleMessage(raw_json);
    }

    static fn onServerSend(raw_json: []const u8, ctx: usize): anyerror!void {
        const bridge: *LoopbackBridge = unsafe { @ptrFromInt(ctx) };
        try bridge.server_to_client_frames.append(bridge.allocator, try unsafe { bridge.allocator.dupe(u8, raw_json) });
        try bridge.client.handleIncoming(raw_json);
    }

    static fn onServerClose(code: u16, reason: []const u8, ctx: usize) {
        * = reason;
        const bridge: *LoopbackBridge = unsafe { @ptrFromInt(ctx) };
        bridge.closed_code = code;
        * = bridge.client.handleClose(code);
    }

    pub fn protocolName(): []const u8 {
        return GRAPHQL_TRANSPORT_WS_PROTOCOL;
    }
}

// packages/msw/src/ws.cp
// `WebSocketHandler`, `ws.link`, `WebSocketClientManager`, `WebSocketClientStore`,
// client/server handles, frame/event dispatch, broadcast, connect/close/message
// interceptors, message truncation, and WebSocket upgrade validation.
// Mirrors npm/msw@3.0.10 src/ws/*.
const std = @import("std");
import {
    eqIgnoreCase,
    isSpace,
    trim,
    startsWith,
    findByte,
} from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    MswError,
    MswHeaders,
    MswRequest,
    MswResponse,
    PathParams,
    MatchResult,
    createRequestId,
    formatTimestamp,
    appendUint,
} from "./types.cp";
import {
    ParsedUrl,
    SimpleRegex,
    parseUrl,
    isAbsoluteUrl,
    stripSocketIoPrefix,
    resolveWebSocketUrl,
    matchRequestUrl,
    matchRequestUrlRegex,
    toPublicUrl,
} from "./url_matching.cp";

/// Maximum default length for truncated WebSocket log messages (mirrors `truncate-message.ts`).
pub const WS_DEFAULT_TRUNCATE_LIMIT: usize = 32;

/// Payload kind for a WebSocket message (`string | Blob | ArrayBuffer`).
pub enum WebSocketDataKind: u8 {
    Text,
    Binary,

    pub fn asStr(): []const u8 {
        return switch (_) {
            WebSocketDataKind.Text => "text",
            WebSocketDataKind.Binary => "binary",
        };
    }
}

/// Owned WebSocket message payload (text or binary bytes).
pub struct WebSocketData {
    kind: WebSocketDataKind = WebSocketDataKind.Text,
    payload: []u8 = "",

    pub static fn text(alloc: std.mem.Allocator, content: []const u8): WebSocketData! {
        return WebSocketData {
            kind: WebSocketDataKind.Text,
            payload: if (content.len > 0) try unsafe { alloc.dupe(u8, content) } else "",
        };
    }

    pub static fn binary(alloc: std.mem.Allocator, bytes: []const u8): WebSocketData! {
        return WebSocketData {
            kind: WebSocketDataKind.Binary,
            payload: if (bytes.len > 0) try unsafe { alloc.dupe(u8, bytes) } else "",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.payload.len > 0) unsafe { alloc.free(_.payload); }
        _.payload = "";
    }

    pub fn clone(alloc: std.mem.Allocator): WebSocketData! {
        return WebSocketData {
            kind: _.kind,
            payload: if (_.payload.len > 0) try unsafe { alloc.dupe(u8, _.payload) } else "",
        };
    }

    pub fn len(): usize {
        return _.payload.len;
    }

    pub fn isText(): bool {
        return _.kind == WebSocketDataKind.Text;
    }

    pub fn isBinary(): bool {
        return _.kind == WebSocketDataKind.Binary;
    }

    pub fn asText(): []const u8 {
        return _.payload;
    }

    pub fn asBytes(): []const u8 {
        return _.payload;
    }
}

/// RFC 6455 WebSocket connection ready state.
pub enum WebSocketReadyState: u16 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            WebSocketReadyState.Connecting => "CONNECTING",
            WebSocketReadyState.Open => "OPEN",
            WebSocketReadyState.Closing => "CLOSING",
            WebSocketReadyState.Closed => "CLOSED",
        };
    }
}

/// Direction of a WebSocket message event.
pub enum WebSocketDirection: u8 {
    Incoming,
    Outgoing,

    pub fn arrow(): []const u8 {
        return switch (_) {
            WebSocketDirection.Incoming => "▼",
            WebSocketDirection.Outgoing => "▲",
        };
    }
}

/// WebSocket close event metadata (RFC 6455 §7.4).
pub struct WebSocketCloseEvent {
    code: u16 = 1000,
    reason: []u8 = "",
    was_clean: bool = true,

    pub static fn init(alloc: std.mem.Allocator, code: u16, reason: []const u8): WebSocketCloseEvent! {
        return WebSocketCloseEvent {
            code: code,
            reason: if (reason.len > 0) try unsafe { alloc.dupe(u8, reason) } else "",
            was_clean: code == 1000 || code == 1001,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.reason.len > 0) unsafe { alloc.free(_.reason); }
        _.reason = "";
    }

    pub fn clone(alloc: std.mem.Allocator): WebSocketCloseEvent! {
        return WebSocketCloseEvent {
            code: _.code,
            reason: if (_.reason.len > 0) try unsafe { alloc.dupe(u8, _.reason) } else "",
            was_clean: _.was_clean,
        };
    }
}

/// Validates an RFC 6455 WebSocket close status code.
pub fn isValidWebSocketCloseCode(code: u16): bool {
    if (code == 1000) return true;
    if (code >= 3000 && code <= 4999) return true;
    return false;
}

/// Recorded WebSocket message event.
pub struct WebSocketMessageEvent {
    data: WebSocketData = WebSocketData {},
    origin: []u8 = "",
    direction: WebSocketDirection = WebSocketDirection.Outgoing,
    timestamp_ms: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        if (_.origin.len > 0) unsafe { alloc.free(_.origin); }
        _.origin = "";
    }

    pub fn clone(alloc: std.mem.Allocator): WebSocketMessageEvent! {
        return WebSocketMessageEvent {
            data: try _.data.clone(alloc),
            origin: if (_.origin.len > 0) try unsafe { alloc.dupe(u8, _.origin) } else "",
            direction: _.direction,
            timestamp_ms: _.timestamp_ms,
        };
    }
}

/// Returns byte length of a `WebSocketData` message.
/// Mirrors `src/ws/utils/get-message-length.ts`.
pub fn getMessageLength(data: *const WebSocketData): usize {
    return data.payload.len;
}

/// Truncates a WebSocket message string for console logging.
/// Mirrors `src/ws/utils/truncate-message.ts`.
pub fn truncateMessage(alloc: std.mem.Allocator, message: []const u8, max_len: usize): ([]u8)! {
    const limit = if (max_len == 0) WS_DEFAULT_TRUNCATE_LIMIT else max_len;
    if (message.len <= limit) {
        return try unsafe { alloc.dupe(u8, message) };
    }
    let out = try unsafe { alloc.alloc(u8, limit + 3) };
    std.mem.copyForwards(u8, out[0..limit], message[0..limit]);
    out[limit] = '.';
    out[limit + 1] = '.';
    out[limit + 2] = '.';
    return out;
}

/// Formats a public display summary of `WebSocketData` (`"hello"` or `ArrayBuffer(16)`).
/// Mirrors `src/ws/utils/get-public-data.ts`.
pub fn getPublicData(alloc: std.mem.Allocator, data: *const WebSocketData): ([]u8)! {
    if (data.isText()) {
        return try truncateMessage(alloc, data.payload, WS_DEFAULT_TRUNCATE_LIMIT);
    }
    return try std.fmt.allocPrint(alloc, "ArrayBuffer({d})", .{ data.payload.len });
}

/// Formats a WebSocket traffic log line mirroring `src/ws/utils/attach-websocket-logger.ts`.
pub fn formatWebSocketLog(
    alloc: std.mem.Allocator,
    direction: WebSocketDirection,
    url: []const u8,
    data: *const WebSocketData,
    epoch_ms: u64,
): ([]u8)! {
    const ts = try formatTimestamp(alloc, epoch_ms, true);
    defer { unsafe { alloc.free(ts); } }
    const pub_data = try getPublicData(alloc, data);
    defer { unsafe { alloc.free(pub_data); } }
    return try std.fmt.allocPrint(
        alloc,
        "[MSW] {s} {s} {s} ({d}B) {s}",
        .{ ts, direction.arrow(), url, data.len(), pub_data },
    );
}

/// Handle representing a single connected WebSocket client.
/// Mirrors `@mswjs/interceptors` `WebSocketClientHandle` used by MSW's `ws.link()`.
pub struct WebSocketClientHandle {
    id: []u8 = "",
    url: []u8 = "",
    protocol: []u8 = "",
    ready_state: WebSocketReadyState = WebSocketReadyState.Open,
    sent_to_client: std.ArrayListUnmanaged(WebSocketData) = .empty,
    received_from_client: std.ArrayListUnmanaged(WebSocketData) = .empty,
    close_event: WebSocketCloseEvent? = null,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, url: []const u8, protocol: []const u8): WebSocketClientHandle! {
        const id_dup = try unsafe { alloc.dupe(u8, id) };
        errdefer { unsafe { alloc.free(id_dup); } }
        const url_dup = try unsafe { alloc.dupe(u8, url) };
        errdefer { unsafe { alloc.free(url_dup); } }
        const proto_dup: []u8 = if (protocol.len > 0) try unsafe { alloc.dupe(u8, protocol) } else &.{};

        return WebSocketClientHandle {
            id: id_dup,
            url: url_dup,
            protocol: proto_dup,
            ready_state: WebSocketReadyState.Open,
            sent_to_client: .empty,
            received_from_client: .empty,
            close_event: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.protocol.len > 0) unsafe { alloc.free(_.protocol); }
        let i: usize = 0;
        while (i < _.sent_to_client.items.len) : (i += 1) {
            _.sent_to_client.items[i].deinit(alloc);
        }
        _.sent_to_client.deinit(alloc);
        let j: usize = 0;
        while (j < _.received_from_client.items.len) : (j += 1) {
            _.received_from_client.items[j].deinit(alloc);
        }
        _.received_from_client.deinit(alloc);
        if (ce := _.close_event) {
            let owned = ce;
            owned.deinit(alloc);
            _.close_event = null;
        }
        _.id = "";
        _.url = "";
        _.protocol = "";
    }

    pub fn isOpen(): bool {
        return _.ready_state == WebSocketReadyState.Open;
    }

    pub fn isClosed(): bool {
        return _.ready_state == WebSocketReadyState.Closed;
    }

    /// Sends a text message from the mock handler to this client.
    pub fn send(*_, alloc: std.mem.Allocator, text_msg: []const u8): void! {
        if (_.ready_state != WebSocketReadyState.Open) {
            return error.ConnectionClosed;
        }
        const msg = try WebSocketData.text(alloc, text_msg);
        try _.sent_to_client.append(alloc, msg);
    }

    /// Sends a binary message from the mock handler to this client.
    pub fn sendBinary(*_, alloc: std.mem.Allocator, bytes: []const u8): void! {
        if (_.ready_state != WebSocketReadyState.Open) {
            return error.ConnectionClosed;
        }
        const msg = try WebSocketData.binary(alloc, bytes);
        try _.sent_to_client.append(alloc, msg);
    }

    /// Sends a `WebSocketData` payload to this client.
    pub fn sendData(*_, alloc: std.mem.Allocator, data: *const WebSocketData): void! {
        if (_.ready_state != WebSocketReadyState.Open) {
            return error.ConnectionClosed;
        }
        try _.sent_to_client.append(alloc, try data.clone(alloc));
    }

    /// Records a message sent by the client to the mock handler.
    pub fn receiveFromClient(*_, alloc: std.mem.Allocator, data: *const WebSocketData): void! {
        if (_.ready_state != WebSocketReadyState.Open) {
            return error.ConnectionClosed;
        }
        try _.received_from_client.append(alloc, try data.clone(alloc));
    }

    /// Closes this client connection with an optional RFC 6455 status code & reason.
    pub fn close(*_, alloc: std.mem.Allocator, code: u16, reason: []const u8): void! {
        if (_.ready_state == WebSocketReadyState.Closed) return;
        const effective_code = if (code == 0) 1000 else code;
        if (old := _.close_event) {
            let owned = old;
            owned.deinit(alloc);
        }
        _.close_event = try WebSocketCloseEvent.init(alloc, effective_code, reason);
        _.ready_state = WebSocketReadyState.Closed;
    }

    pub fn sentCount(): usize {
        return _.sent_to_client.items.len;
    }

    pub fn receivedCount(): usize {
        return _.received_from_client.items.len;
    }

    pub fn lastSentText(): ([]const u8)? {
        if (_.sent_to_client.items.len == 0) return null;
        return _.sent_to_client.items[_.sent_to_client.items.len - 1].payload;
    }

    pub fn lastReceivedText(): ([]const u8)? {
        if (_.received_from_client.items.len == 0) return null;
        return _.received_from_client.items[_.received_from_client.items.len - 1].payload;
    }
}

/// Handle representing the upstream real WebSocket server connection (`server.connect()`).
pub struct WebSocketServerHandle {
    url: []u8 = "",
    connected: bool = false,
    sent_to_server: std.ArrayListUnmanaged(WebSocketData) = .empty,

    pub static fn init(alloc: std.mem.Allocator, url: []const u8): WebSocketServerHandle! {
        return WebSocketServerHandle {
            url: if (url.len > 0) try unsafe { alloc.dupe(u8, url) } else "",
            connected: false,
            sent_to_server: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        let i: usize = 0;
        while (i < _.sent_to_server.items.len) : (i += 1) {
            _.sent_to_server.items[i].deinit(alloc);
        }
        _.sent_to_server.deinit(alloc);
        _.url = "";
    }

    pub fn connect(*_) {
        _.connected = true;
    }

    pub fn close(*_) {
        _.connected = false;
    }

    pub fn send(*_, alloc: std.mem.Allocator, text_msg: []const u8): void! {
        if (!_.connected) return error.ConnectionClosed;
        try _.sent_to_server.append(alloc, try WebSocketData.text(alloc, text_msg));
    }

    pub fn sendBinary(*_, alloc: std.mem.Allocator, bytes: []const u8): void! {
        if (!_.connected) return error.ConnectionClosed;
        try _.sent_to_server.append(alloc, try WebSocketData.binary(alloc, bytes));
    }
}

/// In-memory WebSocket client store mirroring `src/ws/websocket-memory-client-store.ts`.
pub struct WebSocketClientStore {
    clients: std.ArrayListUnmanaged(WebSocketClientHandle) = .empty,

    pub static fn init(): WebSocketClientStore {
        return WebSocketClientStore { clients: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            _.clients.items[i].deinit(alloc);
        }
        _.clients.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, client: WebSocketClientHandle): void! {
        try _.clients.append(alloc, client);
    }

    pub fn has(client_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            if (bytesEq(_.clients.items[i].id, client_id)) return true;
        }
        return false;
    }

    pub fn getMut(*_, client_id: []const u8): (*WebSocketClientHandle)? {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            if (bytesEq(_.clients.items[i].id, client_id)) {
                return &_.clients.items[i];
            }
        }
        return null;
    }

    pub fn get(*_, client_id: []const u8): (*const WebSocketClientHandle)? {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            if (bytesEq(_.clients.items[i].id, client_id)) {
                return &_.clients.items[i];
            }
        }
        return null;
    }

    pub fn delete(*_, alloc: std.mem.Allocator, client_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            if (bytesEq(_.clients.items[i].id, client_id)) {
                let removed = _.clients.orderedRemove(i);
                removed.deinit(alloc);
                return true;
            }
        }
        return false;
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            _.clients.items[i].deinit(alloc);
        }
        _.clients.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.clients.items.len;
    }
}

/// Manages active WebSocket clients and broadcasting.
/// Mirrors `src/ws/websocket-client-manager.ts`.
pub struct WebSocketClientManager {
    store: WebSocketClientStore = WebSocketClientStore.init(),

    pub static fn init(): WebSocketClientManager {
        return WebSocketClientManager { store: WebSocketClientStore.init() };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
    }

    pub fn addClient(*_, alloc: std.mem.Allocator, client: WebSocketClientHandle): void! {
        try _.store.add(alloc, client);
    }

    pub fn removeClient(*_, alloc: std.mem.Allocator, client_id: []const u8): bool {
        return _.store.delete(alloc, client_id);
    }

    pub fn getClient(*_, client_id: []const u8): (*WebSocketClientHandle)? {
        return _.store.getMut(client_id);
    }

    pub fn count(): usize {
        return _.store.count();
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.store.clients.items.len) : (i += 1) {
            if (_.store.clients.items[i].isOpen()) n += 1;
        }
        return n;
    }

    /// Broadcasts a text message to all open clients. Returns number of clients notified.
    pub fn broadcast(*_, alloc: std.mem.Allocator, text_msg: []const u8): usize! {
        let sent: usize = 0;
        let i: usize = 0;
        while (i < _.store.clients.items.len) : (i += 1) {
            if (_.store.clients.items[i].isOpen()) {
                try _.store.clients.items[i].send(alloc, text_msg);
                sent += 1;
            }
        }
        return sent;
    }

    /// Broadcasts a binary message to all open clients.
    pub fn broadcastBinary(*_, alloc: std.mem.Allocator, bytes: []const u8): usize! {
        let sent: usize = 0;
        let i: usize = 0;
        while (i < _.store.clients.items.len) : (i += 1) {
            if (_.store.clients.items[i].isOpen()) {
                try _.store.clients.items[i].sendBinary(alloc, bytes);
                sent += 1;
            }
        }
        return sent;
    }

    /// Broadcasts a text message to all open clients EXCEPT `excluded_client_id`.
    /// Mirrors `ws.link(...).broadcastExcept(client, data)`.
    pub fn broadcastExcept(
        *_,
        alloc: std.mem.Allocator,
        excluded_client_id: []const u8,
        text_msg: []const u8,
    ): usize! {
        let sent: usize = 0;
        let i: usize = 0;
        while (i < _.store.clients.items.len) : (i += 1) {
            if (bytesEq(_.store.clients.items[i].id, excluded_client_id)) continue;
            if (_.store.clients.items[i].isOpen()) {
                try _.store.clients.items[i].send(alloc, text_msg);
                sent += 1;
            }
        }
        return sent;
    }

    /// Closes all active clients with the given close code and reason.
    pub fn closeAll(*_, alloc: std.mem.Allocator, code: u16, reason: []const u8): void! {
        let i: usize = 0;
        while (i < _.store.clients.items.len) : (i += 1) {
            try _.store.clients.items[i].close(alloc, code, reason);
        }
    }
}

/// Active connection context passed to WebSocket connection interceptors.
pub struct WebSocketConnection {
    client: *WebSocketClientHandle,
    server: *WebSocketServerHandle,
    params: *const PathParams,
    url: []const u8,
    propagation_stopped: bool = false,

    pub fn stopPropagation(*_) {
        _.propagation_stopped = true;
    }
}

/// Callback signatures for `WebSocketHandler` interceptors.
pub type WebSocketConnectFn = fn (
    alloc: std.mem.Allocator,
    conn: *WebSocketConnection,
): anyerror!void;

pub type WebSocketMessageFn = fn (
    alloc: std.mem.Allocator,
    client: *WebSocketClientHandle,
    data: *const WebSocketData,
): anyerror!void;

pub type WebSocketCloseFn = fn (
    alloc: std.mem.Allocator,
    client: *WebSocketClientHandle,
    event: *const WebSocketCloseEvent,
): anyerror!void;

let g_ws_handler_counter: u64 = 1;
let g_ws_client_counter: u64 = 1;

/// WebSocket mock handler (`ws.link(url)`).
/// Mirrors `src/ws/websocket-handler.ts` & `src/ws/ws.ts`.
pub struct WebSocketHandler {
    id: []u8 = "",
    url_pattern: []u8 = "",
    is_regex: bool = false,
    url_regex: SimpleRegex? = null,
    clients: WebSocketClientManager = WebSocketClientManager.init(),
    connect_listeners: std.ArrayListUnmanaged(WebSocketConnectFn) = .empty,
    message_listeners: std.ArrayListUnmanaged(WebSocketMessageFn) = .empty,
    close_listeners: std.ArrayListUnmanaged(WebSocketCloseFn) = .empty,
    logs: std.ArrayListUnmanaged([]u8) = .empty,
    quiet: bool = false,

    pub static fn init(alloc: std.mem.Allocator, url_pattern: []const u8): WebSocketHandler! {
        const id = try createRequestId(alloc, g_ws_handler_counter);
        g_ws_handler_counter += 1;
        errdefer { unsafe { alloc.free(id); } }
        const pat = try unsafe { alloc.dupe(u8, url_pattern) };

        return WebSocketHandler {
            id: id,
            url_pattern: pat,
            is_regex: false,
            url_regex: null,
            clients: WebSocketClientManager.init(),
            connect_listeners: .empty,
            message_listeners: .empty,
            close_listeners: .empty,
            logs: .empty,
            quiet: false,
        };
    }

    pub static fn initRegex(alloc: std.mem.Allocator, regex_pattern: []const u8, ignore_case: bool): WebSocketHandler! {
        const id = try createRequestId(alloc, g_ws_handler_counter);
        g_ws_handler_counter += 1;
        errdefer { unsafe { alloc.free(id); } }
        const rx = try SimpleRegex.compile(alloc, regex_pattern, ignore_case);
        const pat = try std.fmt.allocPrint(alloc, "/{s}/", .{ regex_pattern });

        return WebSocketHandler {
            id: id,
            url_pattern: pat,
            is_regex: true,
            url_regex: rx,
            clients: WebSocketClientManager.init(),
            connect_listeners: .empty,
            message_listeners: .empty,
            close_listeners: .empty,
            logs: .empty,
            quiet: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.url_pattern.len > 0) unsafe { alloc.free(_.url_pattern); }
        if (rx := _.url_regex) {
            let owned = rx;
            owned.deinit(alloc);
            _.url_regex = null;
        }
        _.clients.deinit(alloc);
        _.connect_listeners.deinit(alloc);
        _.message_listeners.deinit(alloc);
        _.close_listeners.deinit(alloc);
        let i: usize = 0;
        while (i < _.logs.items.len) : (i += 1) {
            unsafe { alloc.free(_.logs.items[i]); }
        }
        _.logs.deinit(alloc);
        _.id = "";
        _.url_pattern = "";
    }

    pub fn onConnection(*_, alloc: std.mem.Allocator, cb: WebSocketConnectFn): void! {
        try _.connect_listeners.append(alloc, cb);
    }

    pub fn onMessage(*_, alloc: std.mem.Allocator, cb: WebSocketMessageFn): void! {
        try _.message_listeners.append(alloc, cb);
    }

    pub fn onClose(*_, alloc: std.mem.Allocator, cb: WebSocketCloseFn): void! {
        try _.close_listeners.append(alloc, cb);
    }

    /// Matches an incoming WebSocket URL against this handler's pattern
    /// (preserving Socket.IO `/socket.io/` prefix stripping and relative ws:// resolution).
    pub fn matchUrl(
        alloc: std.mem.Allocator,
        client_url: []const u8,
        base_url: ([]const u8)?,
    ): MatchResult! {
        let parsed_client = parseUrl(alloc, client_url) catch return MatchResult.noMatch();
        defer parsed_client.deinit(alloc);

        // Strip `/socket.io/` prefix per MSW WebSocketHandler.parse()
        const stripped_path = try stripSocketIoPrefix(alloc, parsed_client.pathname);
        if (parsed_client.pathname.len > 0) unsafe { alloc.free(parsed_client.pathname); }
        parsed_client.pathname = stripped_path;

        const clean_client_url = try parsed_client.cleanUrl(alloc);
        defer { unsafe { alloc.free(clean_client_url); } }

        if (_.is_regex) {
            if (rx := _.url_regex) {
                return try matchRequestUrlRegex(alloc, clean_client_url, &rx);
            }
            return MatchResult.noMatch();
        }

        const resolved_pattern = try resolveWebSocketUrl(alloc, _.url_pattern, base_url);
        defer { unsafe { alloc.free(resolved_pattern); } }

        return try matchRequestUrl(alloc, clean_client_url, resolved_pattern, base_url);
    }

    /// Accepts a new client connection, adds it to `clients`, and invokes all `onConnection` listeners.
    /// Returns the newly assigned client ID (owned by caller).
    pub fn dispatchConnect(
        *_,
        alloc: std.mem.Allocator,
        client_url: []const u8,
        protocol: []const u8,
        base_url: ([]const u8)?,
    ): ([]u8)?! {
        let match_res = try _.matchUrl(alloc, client_url, base_url);
        defer match_res.deinit(alloc);
        if (!match_res.matches) return null;

        const client_id = try createRequestId(alloc, g_ws_client_counter);
        g_ws_client_counter += 1;
        errdefer { unsafe { alloc.free(client_id); } }

        const handle = try WebSocketClientHandle.init(alloc, client_id, client_url, protocol);
        try _.clients.addClient(alloc, handle);

        let server_handle = try WebSocketServerHandle.init(alloc, client_url);
        defer server_handle.deinit(alloc);

        if (client_ptr := _.clients.getClient(client_id)) {
            let conn = WebSocketConnection {
                client: client_ptr,
                server: &server_handle,
                params: &match_res.params,
                url: client_url,
                propagation_stopped: false,
            };
            let i: usize = 0;
            while (i < _.connect_listeners.items.len) : (i += 1) {
                try _.connect_listeners.items[i](alloc, &conn);
                if (conn.propagation_stopped) break;
            }
        }

        return client_id;
    }

    /// Dispatches an outgoing client message to this handler's message interceptors.
    pub fn dispatchClientMessage(
        *_,
        alloc: std.mem.Allocator,
        client_id: []const u8,
        data: *const WebSocketData,
        epoch_ms: u64,
    ): void! {
        const client_ptr = _.clients.getClient(client_id) ?? return error.ClientNotFound;
        try client_ptr.receiveFromClient(alloc, data);

        if (!_.quiet) {
            const log_line = try formatWebSocketLog(alloc, WebSocketDirection.Outgoing, client_ptr.url, data, epoch_ms);
            try _.logs.append(alloc, log_line);
        }

        let i: usize = 0;
        while (i < _.message_listeners.items.len) : (i += 1) {
            try _.message_listeners.items[i](alloc, client_ptr, data);
        }
    }

    /// Dispatches a client close event and notifies `onClose` listeners.
    pub fn dispatchClose(
        *_,
        alloc: std.mem.Allocator,
        client_id: []const u8,
        code: u16,
        reason: []const u8,
    ): void! {
        const client_ptr = _.clients.getClient(client_id) ?? return error.ClientNotFound;
        try client_ptr.close(alloc, code, reason);
        if (ce := client_ptr.close_event) {
            let i: usize = 0;
            while (i < _.close_listeners.items.len) : (i += 1) {
                try _.close_listeners.items[i](alloc, client_ptr, &ce);
            }
        }
    }

    /// Broadcasts a text message to all connected open clients on this link.
    pub fn broadcast(*_, alloc: std.mem.Allocator, text_msg: []const u8): usize! {
        return try _.clients.broadcast(alloc, text_msg);
    }

    /// Broadcasts a text message to all open clients except `excluded_client_id`.
    pub fn broadcastExcept(
        *_,
        alloc: std.mem.Allocator,
        excluded_client_id: []const u8,
        text_msg: []const u8,
    ): usize! {
        return try _.clients.broadcastExcept(alloc, excluded_client_id, text_msg);
    }
}

/// Validates RFC 6455 WebSocket HTTP upgrade request headers.
/// Mirrors `src/ws/websocket-upgrade.ts`.
pub fn isWebSocketUpgradeRequest(request: *const MswRequest): bool {
    if (!eqIgnoreCase(request.method, "GET")) return false;
    const upgrade = request.headers.get("upgrade") ?? return false;
    if (!eqIgnoreCase(upgrade, "websocket")) return false;
    const conn = request.headers.get("connection") ?? return false;
    // Connection header may be "Upgrade" or "keep-alive, Upgrade"
    if (!containsIgnoreCase(conn, "upgrade")) return false;
    return request.headers.has("sec-websocket-key");
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (eqIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

/// Namespace mirroring MSW's `ws` object (`ws.link(url)`).
pub struct ws {
    pub static fn link(alloc: std.mem.Allocator, url: []const u8): WebSocketHandler! {
        return try WebSocketHandler.init(alloc, url);
    }

    pub static fn linkRegex(alloc: std.mem.Allocator, pattern: []const u8, ignore_case: bool): WebSocketHandler! {
        return try WebSocketHandler.initRegex(alloc, pattern, ignore_case);
    }
}

/// Room membership entry for WebSocket room extensions (e.g. Socket.IO / MSW v3 WS extensions).
pub struct WebSocketRoom {
    name: []u8 = "",
    client_ids: std.ArrayListUnmanaged([]u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        let i: usize = 0;
        while (i < _.client_ids.items.len) : (i += 1) {
            unsafe { alloc.free(_.client_ids.items[i]); }
        }
        _.client_ids.deinit(alloc);
        _.name = "";
    }

    pub fn hasClient(client_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.client_ids.items.len) : (i += 1) {
            if (bytesEq(_.client_ids.items[i], client_id)) return true;
        }
        return false;
    }

    pub fn addClient(*_, alloc: std.mem.Allocator, client_id: []const u8): void! {
        if (_.hasClient(client_id)) return;
        try _.client_ids.append(alloc, try unsafe { alloc.dupe(u8, client_id) });
    }

    pub fn removeClient(*_, alloc: std.mem.Allocator, client_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.client_ids.items.len) : (i += 1) {
            if (bytesEq(_.client_ids.items[i], client_id)) {
                const removed = _.client_ids.orderedRemove(i);
                unsafe { alloc.free(removed); }
                return true;
            }
        }
        return false;
    }
}

/// Manages named rooms for WebSocket connections and room-scoped broadcasts.
pub struct WebSocketRoomManager {
    rooms: std.ArrayListUnmanaged(WebSocketRoom) = .empty,

    pub static fn init(): WebSocketRoomManager {
        return WebSocketRoomManager {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rooms.items.len) : (i += 1) {
            _.rooms.items[i].deinit(alloc);
        }
        _.rooms.deinit(alloc);
    }

    /// Adds `client_id` to `room_name` (creating the room if needed).
    pub fn join(*_, alloc: std.mem.Allocator, room_name: []const u8, client_id: []const u8): void! {
        let i: usize = 0;
        while (i < _.rooms.items.len) : (i += 1) {
            if (bytesEq(_.rooms.items[i].name, room_name)) {
                try _.rooms.items[i].addClient(alloc, client_id);
                return;
            }
        }
        let room = WebSocketRoom {
            name: try unsafe { alloc.dupe(u8, room_name) },
            client_ids: .empty,
        };
        errdefer room.deinit(alloc);
        try room.addClient(alloc, client_id);
        try _.rooms.append(alloc, room);
    }

    /// Removes `client_id` from `room_name`.
    pub fn leave(*_, alloc: std.mem.Allocator, room_name: []const u8, client_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.rooms.items.len) : (i += 1) {
            if (bytesEq(_.rooms.items[i].name, room_name)) {
                return _.rooms.items[i].removeClient(alloc, client_id);
            }
        }
        return false;
    }

    /// Removes `client_id` from all rooms (e.g. on disconnect).
    pub fn leaveAll(*_, alloc: std.mem.Allocator, client_id: []const u8) {
        let i: usize = 0;
        while (i < _.rooms.items.len) : (i += 1) {
            * = _.rooms.items[i].removeClient(alloc, client_id);
        }
    }

    /// Returns number of clients currently in `room_name`.
    pub fn memberCount(room_name: []const u8): usize {
        let i: usize = 0;
        while (i < _.rooms.items.len) : (i += 1) {
            if (bytesEq(_.rooms.items[i].name, room_name)) {
                return _.rooms.items[i].client_ids.items.len;
            }
        }
        return 0;
    }

    /// Broadcasts a text message to all open clients in `room_name`.
    pub fn broadcastToRoom(
        alloc: std.mem.Allocator,
        manager: *WebSocketClientManager,
        room_name: []const u8,
        text_msg: []const u8,
    ): usize! {
        let sent: usize = 0;
        let i: usize = 0;
        while (i < _.rooms.items.len) : (i += 1) {
            if (bytesEq(_.rooms.items[i].name, room_name)) {
                let j: usize = 0;
                while (j < _.rooms.items[i].client_ids.items.len) : (j += 1) {
                    const cid = _.rooms.items[i].client_ids.items[j];
                    if (client := manager.getClient(cid)) {
                        if (client.isOpen()) {
                            try client.send(alloc, text_msg);
                            sent += 1;
                        }
                    }
                }
                break;
            }
        }
        return sent;
    }
}

/// Parses comma-separated `Sec-WebSocket-Protocol` header values.
pub fn parseWebSocketProtocols(alloc: std.mem.Allocator, header_val: []const u8): ([][]u8)! {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            unsafe { alloc.free(out.items[j]); }
        }
        out.deinit(alloc);
    }
    let pos: usize = 0;
    while (pos < header_val.len) {
        const comma = findByte(header_val, ',', pos) ?? header_val.len;
        const part = trim(header_val[pos..comma]);
        pos = if (comma < header_val.len) comma + 1 else header_val.len;
        if (part.len > 0) {
            try out.append(alloc, try unsafe { alloc.dupe(u8, part) });
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Selects the first mutually supported WebSocket subprotocol, or `null`.
pub fn negotiateWebSocketSubprotocol(
    requested: []const []const u8,
    supported: []const []const u8,
): ([]const u8)? {
    let i: usize = 0;
    while (i < requested.len) : (i += 1) {
        let j: usize = 0;
        while (j < supported.len) : (j += 1) {
            if (bytesEq(requested[i], supported[j])) {
                return requested[i];
            }
        }
    }
    return null;
}

/// Builds a `101 Switching Protocols` mock WebSocket handshake response.
pub fn buildWebSocketUpgradeResponse(
    alloc: std.mem.Allocator,
    accept_key: []const u8,
    selected_protocol: ([]const u8)?,
): MswResponse! {
    let res = try MswResponse.init(alloc, 101, "");
    errdefer res.deinit(alloc);
    try res.headers.set(alloc, "upgrade", "websocket");
    try res.headers.set(alloc, "connection", "Upgrade");
    try res.headers.set(alloc, "sec-websocket-accept", accept_key);
    if (proto := selected_protocol) {
        if (proto.len > 0) {
            try res.headers.set(alloc, "sec-websocket-protocol", proto);
        }
    }
    return res;
}

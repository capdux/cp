// packages/msw/src/sse.cp
// `SseHandler`, `sse`, Server-Sent Events (WHATWG EventSource) stream framing,
// incremental & batch SSE parser, retry/event/id/data/comment formatting,
// and `SseClient` / `SseServer` event emitters.
// Mirrors npm/msw@3.0.10 src/sse/sse.ts & src/sse/index.ts.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    eqIgnoreCase,
    isDigit,
    trim,
    startsWith,
    findByte,
} from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    MswError,
    MswRequest,
    MswResponse,
    PathParams,
    CookieMap,
    MatchResult,
    createRequestId,
    formatTimestamp,
    appendUint,
    parseUintDecimal,
} from "./types.cp";
import {
    SimpleRegex,
    toPublicUrl,
    matchRequestUrl,
    matchRequestUrlRegex,
} from "./url_matching.cp";
import {
    RequestHandlerBase,
    RequestHandlerOptions,
    ResponseResolutionContext,
    HandlerExecutionResult,
} from "./http_handler.cp";

/// A single Server-Sent Event message to send (`client.send(msg)`).
/// Mirrors MSW's `ServerSentEventMessage`.
pub struct SseEventMessage {
    id: ([]const u8)? = null,
    event: ([]const u8)? = null,
    data: ([]const u8)? = null,
    retry: u64? = null,
    comment: ([]const u8)? = null,

    pub static fn withData(data: []const u8): SseEventMessage {
        return SseEventMessage { data: data };
    }

    pub static fn withEvent(event: []const u8, data: []const u8): SseEventMessage {
        return SseEventMessage { event: event, data: data };
    }

    pub static fn withRetry(retry_ms: u64): SseEventMessage {
        return SseEventMessage { retry: retry_ms };
    }

    pub static fn withComment(comment: []const u8): SseEventMessage {
        return SseEventMessage { comment: comment };
    }
}

/// Owned parsed Server-Sent Event frame emitted by `parseSseStream` / `SseStreamParser`.
pub struct SseParsedEvent {
    event: []u8 = "",
    data: []u8 = "",
    id: []u8 = "",
    retry: u64? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.event.len > 0) unsafe { alloc.free(_.event); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        _.event = "";
        _.data = "";
        _.id = "";
    }

    pub fn clone(alloc: std.mem.Allocator): SseParsedEvent! {
        let out = SseParsedEvent { retry: _.retry };
        errdefer out.deinit(alloc);
        if (_.event.len > 0) out.event = try unsafe { alloc.dupe(u8, _.event) };
        if (_.data.len > 0) out.data = try unsafe { alloc.dupe(u8, _.data) };
        if (_.id.len > 0) out.id = try unsafe { alloc.dupe(u8, _.id) };
        return out;
    }

    /// Returns effective event type (`"message"` when omitted per WHATWG spec).
    pub fn eventType(): []const u8 {
        return if (_.event.len > 0) _.event else "message";
    }
}

/// Formats an `SseEventMessage` into WHATWG `text/event-stream` wire bytes.
/// Splits multi-line `data` across separate `data: ` lines and terminates with `\n\n`.
pub fn formatSseMessage(alloc: std.mem.Allocator, msg: SseEventMessage): ([]u8)! {
    let buf = OwnedBytes.init(alloc);

    if (comment := msg.comment) {
        let pos: usize = 0;
        while (pos <= comment.len) {
            const nl = findByte(comment, '\n', pos) ?? comment.len;
            let line = comment[pos..nl];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            try buf.appendSlice(": ");
            try buf.appendSlice(line);
            try buf.appendByte('\n');
            if (nl >= comment.len) break;
            pos = nl + 1;
        }
    }

    if (id := msg.id) {
        try buf.appendSlice("id: ");
        try buf.appendSlice(id);
        try buf.appendByte('\n');
    }

    if (ev := msg.event) {
        if (ev.len > 0 && !bytesEq(ev, "message")) {
            try buf.appendSlice("event: ");
            try buf.appendSlice(ev);
            try buf.appendByte('\n');
        }
    }

    if (retry_ms := msg.retry) {
        try buf.appendSlice("retry: ");
        try appendUint(alloc, *buf, retry_ms);
        try buf.appendByte('\n');
    }

    if (data := msg.data) {
        if (data.len == 0) {
            try buf.appendSlice("data:\n");
        } else {
            let pos: usize = 0;
            while (pos <= data.len) {
                const nl = findByte(data, '\n', pos) ?? data.len;
                let line = data[pos..nl];
                if (line.len > 0 && line[line.len - 1] == '\r') {
                    line = line[0 .. line.len - 1];
                }
                try buf.appendSlice("data: ");
                try buf.appendSlice(line);
                try buf.appendByte('\n');
                if (nl >= data.len) break;
                pos = nl + 1;
            }
        }
    }

    // Blank line terminates the SSE event block
    try buf.appendByte('\n');
    return try buf.toOwnedSlice();
}

/// Incremental WHATWG EventSource stream parser.
pub struct SseStreamParser {
    line_buf: std.ArrayListUnmanaged(u8) = .empty,
    data_buf: std.ArrayListUnmanaged(u8) = .empty,
    has_data: bool = false,
    cur_event: []u8 = "",
    last_event_id: []u8 = "",
    cur_retry: u64? = null,
    bom_checked: bool = false,
    events: std.ArrayListUnmanaged(SseParsedEvent) = .empty,

    pub static fn init(): SseStreamParser {
        return SseStreamParser {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.line_buf.deinit(alloc);
        _.data_buf.deinit(alloc);
        if (_.cur_event.len > 0) unsafe { alloc.free(_.cur_event); }
        if (_.last_event_id.len > 0) unsafe { alloc.free(_.last_event_id); }
        let i: usize = 0;
        while (i < _.events.items.len) : (i += 1) {
            _.events.items[i].deinit(alloc);
        }
        _.events.deinit(alloc);
        _.cur_event = "";
        _.last_event_id = "";
    }

    /// Feeds a raw byte chunk into the incremental SSE parser.
    pub fn feed(*_, alloc: std.mem.Allocator, chunk: []const u8): void! {
        let input = chunk;
        if (!_.bom_checked) {
            _.bom_checked = true;
            if (input.len >= 3 && input[0] == 0xEF && input[1] == 0xBB && input[2] == 0xBF) {
                input = input[3..];
            }
        }

        let i: usize = 0;
        while (i < input.len) : (i += 1) {
            const c = input[i];
            if (c == '\n') {
                // Strip trailing '\r' if CRLF
                if (_.line_buf.items.len > 0 && _.line_buf.items[_.line_buf.items.len - 1] == '\r') {
                    * = _.line_buf.pop();
                }
                try _.processLine(alloc, _.line_buf.items);
                _.line_buf.clearRetainingCapacity();
            } else {
                try _.line_buf.append(alloc, c);
            }
        }
    }

    /// Flushes any pending buffered line/event at end-of-stream.
    pub fn flush(*_, alloc: std.mem.Allocator): void! {
        if (_.line_buf.items.len > 0) {
            if (_.line_buf.items[_.line_buf.items.len - 1] == '\r') {
                * = _.line_buf.pop();
            }
            try _.processLine(alloc, _.line_buf.items);
            _.line_buf.clearRetainingCapacity();
        }
        if (_.has_data || _.cur_retry != null) {
            try _.dispatchEvent(alloc);
        }
    }

    fn processLine(*_, alloc: std.mem.Allocator, line: []const u8): void! {
        if (line.len == 0) {
            try _.dispatchEvent(alloc);
            return;
        }
        // Comment line starts with `:`
        if (line[0] == ':') return;

        let field: []const u8 = line;
        let value: []const u8 = "";
        if (colon := findByte(line, ':', 0)) {
            field = line[0..colon];
            value = line[colon + 1 ..];
            // Strip single optional leading space per WHATWG spec
            if (value.len > 0 && value[0] == ' ') {
                value = value[1..];
            }
        }

        if (bytesEq(field, "data")) {
            if (_.has_data) {
                try _.data_buf.append(alloc, '\n');
            }
            try _.data_buf.appendSlice(alloc, value);
            _.has_data = true;
        } else if (bytesEq(field, "event")) {
            if (_.cur_event.len > 0) unsafe { alloc.free(_.cur_event); }
            _.cur_event = try unsafe { alloc.dupe(u8, value) };
        } else if (bytesEq(field, "id")) {
            // Per WHATWG spec, ignore `id` containing NUL byte
            if (findByte(value, 0, 0) == null) {
                if (_.last_event_id.len > 0) unsafe { alloc.free(_.last_event_id); }
                _.last_event_id = try unsafe { alloc.dupe(u8, value) };
            }
        } else if (bytesEq(field, "retry")) {
            if (parsed := parseUintDecimal(value)) {
                _.cur_retry = parsed;
            }
        }
    }

    fn dispatchEvent(*_, alloc: std.mem.Allocator): void! {
        if (!_.has_data && _.cur_retry == null) {
            if (_.cur_event.len > 0) {
                unsafe { alloc.free(_.cur_event); }
                _.cur_event = "";
            }
            return;
        }

        let ev = SseParsedEvent {
            event: if (_.cur_event.len > 0) try unsafe { alloc.dupe(u8, _.cur_event) } else try unsafe { alloc.dupe(u8, "message") },
            data: if (_.data_buf.items.len > 0) try unsafe { alloc.dupe(u8, _.data_buf.items) } else "",
            id: if (_.last_event_id.len > 0) try unsafe { alloc.dupe(u8, _.last_event_id) } else "",
            retry: _.cur_retry,
        };
        errdefer ev.deinit(alloc);

        try _.events.append(alloc, ev);

        _.data_buf.clearRetainingCapacity();
        _.has_data = false;
        if (_.cur_event.len > 0) {
            unsafe { alloc.free(_.cur_event); }
            _.cur_event = "";
        }
        _.cur_retry = null;
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }
}

/// Parses a complete SSE response body into an owned slice of `SseParsedEvent`s.
pub fn parseSseStream(alloc: std.mem.Allocator, raw: []const u8): ([]SseParsedEvent)! {
    let parser = SseStreamParser.init();
    defer parser.deinit(alloc);
    try parser.feed(alloc, raw);
    try parser.flush(alloc);

    let out: std.ArrayListUnmanaged(SseParsedEvent) = .empty;
    errdefer {
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            out.items[j].deinit(alloc);
        }
        out.deinit(alloc);
    }
    let i: usize = 0;
    while (i < parser.events.items.len) : (i += 1) {
        try out.append(alloc, try parser.events.items[i].clone(alloc));
    }
    return try out.toOwnedSlice(alloc);
}

/// Lifecycle state of a mocked `SseClient`.
pub enum SseClientState: u8 {
    Open,
    Closed,
    Errored,

    pub fn asStr(): []const u8 {
        return switch (_) {
            SseClientState.Open => "OPEN",
            SseClientState.Closed => "CLOSED",
            SseClientState.Errored => "ERRORED",
        };
    }
}

/// Mocked SSE client handle passed to `sse(path, ({ client }) => ...)` resolvers.
/// Accumulates framed SSE events and materializes the `text/event-stream` `MswResponse`.
pub struct SseClient {
    id: []u8 = "",
    state: SseClientState = SseClientState.Open,
    last_event_id: []u8 = "",
    retry_ms: u64? = null,
    raw_stream: std.ArrayListUnmanaged(u8) = .empty,
    emitted_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8): SseClient! {
        return SseClient {
            id: try unsafe { alloc.dupe(u8, id) },
            state: SseClientState.Open,
            last_event_id: "",
            retry_ms: null,
            raw_stream: .empty,
            emitted_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.last_event_id.len > 0) unsafe { alloc.free(_.last_event_id); }
        _.raw_stream.deinit(alloc);
        _.id = "";
        _.last_event_id = "";
    }

    pub fn isOpen(): bool {
        return _.state == SseClientState.Open;
    }

    /// Sends a structured `SseEventMessage` to the client stream.
    pub fn send(*_, alloc: std.mem.Allocator, msg: SseEventMessage): void! {
        if (_.state != SseClientState.Open) return error.ConnectionClosed;
        const framed = try formatSseMessage(alloc, msg);
        defer { unsafe { alloc.free(framed); } }
        try _.raw_stream.appendSlice(alloc, framed);
        if (id := msg.id) {
            if (_.last_event_id.len > 0) unsafe { alloc.free(_.last_event_id); }
            _.last_event_id = try unsafe { alloc.dupe(u8, id) };
        }
        if (r := msg.retry) {
            _.retry_ms = r;
        }
        _.emitted_count += 1;
    }

    /// Convenience: sends a default `message` event with `data`.
    pub fn sendData(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        try _.send(alloc, SseEventMessage.withData(data));
    }

    /// Convenience: sends a named SSE event with `event` and `data`.
    pub fn sendEvent(*_, alloc: std.mem.Allocator, event: []const u8, data: []const u8): void! {
        try _.send(alloc, SseEventMessage.withEvent(event, data));
    }

    /// Convenience: sends a `retry` directive in milliseconds.
    pub fn sendRetry(*_, alloc: std.mem.Allocator, retry_ms: u64): void! {
        try _.send(alloc, SseEventMessage.withRetry(retry_ms));
    }

    /// Convenience: sends a keep-alive comment line (`: <comment>`).
    pub fn sendComment(*_, alloc: std.mem.Allocator, comment: []const u8): void! {
        try _.send(alloc, SseEventMessage.withComment(comment));
    }

    /// Marks the SSE stream as errored (network failure / EventSource error event).
    pub fn fail(*_) {
        _.state = SseClientState.Errored;
    }

    /// Closes the SSE stream cleanly.
    pub fn close(*_) {
        if (_.state == SseClientState.Open) {
            _.state = SseClientState.Closed;
        }
    }

    /// Materializes the accumulated SSE stream into a standard `text/event-stream` `MswResponse`.
    pub fn toResponse(alloc: std.mem.Allocator): MswResponse! {
        if (_.state == SseClientState.Errored) {
            let err_res = try MswResponse.init(alloc, 0, "");
            err_res.is_network_error = true;
            return err_res;
        }
        let res = try MswResponse.init(alloc, 200, _.raw_stream.items);
        errdefer res.deinit(alloc);
        try res.headers.set(alloc, "content-type", "text/event-stream");
        try res.headers.set(alloc, "cache-control", "no-cache");
        try res.headers.set(alloc, "connection", "keep-alive");
        return res;
    }
}

/// Upstream SSE server handle (`server.connect()`).
pub struct SseServer {
    url: []u8 = "",
    connected: bool = false,

    pub static fn init(alloc: std.mem.Allocator, url: []const u8): SseServer! {
        return SseServer {
            url: if (url.len > 0) try unsafe { alloc.dupe(u8, url) } else "",
            connected: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        _.url = "";
    }

    pub fn connect(*_) {
        _.connected = true;
    }

    pub fn close(*_) {
        _.connected = false;
    }
}

/// Resolver arguments passed to an `SseHandler` callback.
pub struct SseResolverInfo {
    request: *const MswRequest,
    request_id: []const u8,
    params: *const PathParams,
    cookies: *const CookieMap,
    client: *SseClient,
    server: *SseServer,
}

/// SSE handler resolver callback signature.
pub type SseResolverFn = fn (
    alloc: std.mem.Allocator,
    info: *const SseResolverInfo,
): anyerror!void;

let g_sse_handler_counter: u64 = 1;

/// Request handler for Server-Sent Events (`sse(path, resolver)`).
/// Mirrors `src/sse/sse.ts` (`ServerSentEventHandler`).
pub struct SseHandler {
    base: RequestHandlerBase = RequestHandlerBase {},
    path_pattern: []u8 = "",
    is_regex: bool = false,
    path_regex: SimpleRegex? = null,
    resolver: SseResolverFn,

    pub static fn init(
        alloc: std.mem.Allocator,
        path_pattern: []const u8,
        resolver: SseResolverFn,
        opts: RequestHandlerOptions?,
    ): SseHandler! {
        const o = opts ?? RequestHandlerOptions {};
        const id = try createRequestId(alloc, g_sse_handler_counter);
        g_sse_handler_counter += 1;
        errdefer { unsafe { alloc.free(id); } }
        const hdr = try std.fmt.allocPrint(alloc, "SSE {s}", .{ path_pattern });
        errdefer { unsafe { alloc.free(hdr); } }
        const pat = try unsafe { alloc.dupe(u8, path_pattern) };

        return SseHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: o.once,
                header: hdr,
                warning_message: "",
            },
            path_pattern: pat,
            is_regex: false,
            path_regex: null,
            resolver: resolver,
        };
    }

    pub static fn initRegex(
        alloc: std.mem.Allocator,
        regex_pattern: []const u8,
        ignore_case: bool,
        resolver: SseResolverFn,
        opts: RequestHandlerOptions?,
    ): SseHandler! {
        const o = opts ?? RequestHandlerOptions {};
        const id = try createRequestId(alloc, g_sse_handler_counter);
        g_sse_handler_counter += 1;
        errdefer { unsafe { alloc.free(id); } }
        const rx = try SimpleRegex.compile(alloc, regex_pattern, ignore_case);
        const hdr = try std.fmt.allocPrint(alloc, "SSE /{s}/", .{ regex_pattern });
        errdefer { unsafe { alloc.free(hdr); } }

        return SseHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: o.once,
                header: hdr,
                warning_message: "",
            },
            path_pattern: "",
            is_regex: true,
            path_regex: rx,
            resolver: resolver,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc);
        if (_.path_pattern.len > 0) unsafe { alloc.free(_.path_pattern); }
        if (rx := _.path_regex) {
            let owned = rx;
            owned.deinit(alloc);
            _.path_regex = null;
        }
        _.path_pattern = "";
    }

    pub fn clone(alloc: std.mem.Allocator): SseHandler! {
        let out = SseHandler {
            base: try _.base.clone(alloc),
            path_pattern: if (_.path_pattern.len > 0) try unsafe { alloc.dupe(u8, _.path_pattern) } else "",
            is_regex: _.is_regex,
            path_regex: null,
            resolver: _.resolver,
        };
        errdefer out.deinit(alloc);
        if (rx := _.path_regex) {
            out.path_regex = try SimpleRegex.compile(alloc, rx.pattern, rx.ignore_case);
        }
        return out;
    }

    pub fn shouldSkip(): bool {
        return _.base.shouldSkip();
    }

    pub fn restore(*_) {
        _.base.restore();
    }

    /// Checks whether `request` is an SSE `GET` request with `Accept: text/event-stream` matching this path.
    pub fn run(
        *_,
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        request_id: []const u8,
        context: ResponseResolutionContext,
    ): HandlerExecutionResult! {
        if (_.shouldSkip()) {
            return HandlerExecutionResult { matched: false };
        }
        if (!eqIgnoreCase(request.method, "GET")) {
            return HandlerExecutionResult { matched: false };
        }
        const accept = request.headers.get("accept") ?? return HandlerExecutionResult { matched: false };
        if (!startsWith(trim(accept), "text/event-stream")) {
            return HandlerExecutionResult { matched: false };
        }

        let match_res = if (_.is_regex) blk: {
            if (rx := _.path_regex) {
                break :blk try matchRequestUrlRegex(alloc, request.url, &rx);
            }
            break :blk MatchResult.noMatch();
        } else try matchRequestUrl(alloc, request.url, _.path_pattern, context.base_url);
        defer match_res.deinit(alloc);

        if (!match_res.matches) {
            return HandlerExecutionResult { matched: false };
        }

        let cookies = try request.getCookies(alloc);
        defer cookies.deinit(alloc);

        let client = try SseClient.init(alloc, request_id);
        defer client.deinit(alloc);

        let server = try SseServer.init(alloc, request.url);
        defer server.deinit(alloc);

        const info = SseResolverInfo {
            request: request,
            request_id: request_id,
            params: &match_res.params,
            cookies: &cookies,
            client: &client,
            server: &server,
        };

        try _.resolver(alloc, &info);
        _.base.markUsed();

        let response = try client.toResponse(alloc);
        errdefer response.deinit(alloc);

        let log_entry: []u8 = "";
        if (!context.quiet) {
            const ts = try formatTimestamp(alloc, context.epoch_ms, false);
            defer { unsafe { alloc.free(ts); } }
            const pub_url = try toPublicUrl(alloc, request.url, context.base_url);
            defer { unsafe { alloc.free(pub_url); } }
            log_entry = try std.fmt.allocPrint(
                alloc,
                "[MSW] {s} SSE {s} ({d} events)",
                .{ ts, pub_url, client.emitted_count },
            );
        }

        return HandlerExecutionResult {
            matched: true,
            handler_header: try unsafe { alloc.dupe(u8, _.base.header) },
            response: response,
            is_passthrough: false,
            log_entry: log_entry,
        };
    }
}

/// Top-level `sse(path, resolver)` constructor mirroring MSW's `sse()`.
pub fn sse(
    alloc: std.mem.Allocator,
    path: []const u8,
    resolver: SseResolverFn,
    opts: RequestHandlerOptions?,
): SseHandler! {
    return try SseHandler.init(alloc, path, resolver, opts);
}

/// Regex variant of `sse()`.
pub fn sseRegex(
    alloc: std.mem.Allocator,
    regex_pattern: []const u8,
    ignore_case: bool,
    resolver: SseResolverFn,
    opts: RequestHandlerOptions?,
): SseHandler! {
    return try SseHandler.initRegex(alloc, regex_pattern, ignore_case, resolver, opts);
}

/// Helper constructing an `MswRequest` configured for an EventSource (`Accept: text/event-stream`)
/// with optional `Last-Event-ID` header for reconnection tests.
pub fn createSseRequest(
    alloc: std.mem.Allocator,
    url: []const u8,
    last_event_id: ([]const u8)?,
): MswRequest! {
    let req = try MswRequest.init(alloc, "GET", url);
    errdefer req.deinit(alloc);
    try req.setHeader(alloc, "accept", "text/event-stream");
    try req.setHeader(alloc, "cache-control", "no-cache");
    if (eid := last_event_id) {
        if (eid.len > 0) {
            try req.setHeader(alloc, "last-event-id", eid);
        }
    }
    return req;
}

/// Stored SSE event entry for resumable `Last-Event-ID` replay.
pub struct SseHistoryEntry {
    id: []u8 = "",
    event: []u8 = "",
    data: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.event.len > 0) unsafe { alloc.free(_.event); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        _.id = "";
        _.event = "";
        _.data = "";
    }
}

/// Resumable SSE event log & reconnection state tracker.
/// Supports `Last-Event-ID` cursor replay and retry backoff calculation.
pub struct SseReconnectTracker {
    retry_ms: u64 = 3000,
    reconnect_attempts: usize = 0,
    last_event_id: []u8 = "",
    history: std.ArrayListUnmanaged(SseHistoryEntry) = .empty,

    pub static fn init(default_retry_ms: u64): SseReconnectTracker {
        return SseReconnectTracker {
            retry_ms: if (default_retry_ms > 0) default_retry_ms else 3000,
            reconnect_attempts: 0,
            last_event_id: "",
            history: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.last_event_id.len > 0) unsafe { alloc.free(_.last_event_id); }
        let i: usize = 0;
        while (i < _.history.items.len) : (i += 1) {
            _.history.items[i].deinit(alloc);
        }
        _.history.deinit(alloc);
        _.last_event_id = "";
    }

    /// Records an emitted event into the replay log.
    pub fn recordEvent(
        *_,
        alloc: std.mem.Allocator,
        id: []const u8,
        event: []const u8,
        data: []const u8,
    ): void! {
        let entry = SseHistoryEntry {};
        errdefer entry.deinit(alloc);
        if (id.len > 0) entry.id = try unsafe { alloc.dupe(u8, id) };
        if (event.len > 0) entry.event = try unsafe { alloc.dupe(u8, event) };
        if (data.len > 0) entry.data = try unsafe { alloc.dupe(u8, data) };
        try _.history.append(alloc, entry);

        if (id.len > 0) {
            const dup_id = try unsafe { alloc.dupe(u8, id) };
            if (_.last_event_id.len > 0) unsafe { alloc.free(_.last_event_id); }
            _.last_event_id = dup_id;
        }
    }

    /// Updates retry interval and increments reconnect attempt counter.
    pub fn registerReconnect(*_, new_retry_ms: u64?): u64 {
        if (r := new_retry_ms) {
            _.retry_ms = r;
        }
        _.reconnect_attempts += 1;
        return _.retry_ms;
    }

    /// Replays all recorded events strictly after `last_id` into `client`.
    /// Returns the number of replayed events.
    pub fn replayAfter(
        alloc: std.mem.Allocator,
        last_id: []const u8,
        client: *SseClient,
    ): usize! {
        let start_idx: usize = 0;
        if (last_id.len > 0) {
            let found: bool = false;
            let i: usize = 0;
            while (i < _.history.items.len) : (i += 1) {
                if (bytesEq(_.history.items[i].id, last_id)) {
                    start_idx = i + 1;
                    found = true;
                    break;
                }
            }
            if (!found) return 0;
        }

        let replayed: usize = 0;
        let idx = start_idx;
        while (idx < _.history.items.len) : (idx += 1) {
            const e = _.history.items[idx];
            try client.send(alloc, SseEventMessage {
                id: if (e.id.len > 0) e.id else null,
                event: if (e.event.len > 0) e.event else null,
                data: e.data,
            });
            replayed += 1;
        }
        return replayed;
    }

    pub fn historyCount(): usize {
        return _.history.items.len;
    }
}

/// Multi-client SSE broadcast channel for fan-out streaming mocks.
pub struct SseEventChannel {
    clients: std.ArrayListUnmanaged(SseClient) = .empty,

    pub static fn init(): SseEventChannel {
        return SseEventChannel {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            _.clients.items[i].deinit(alloc);
        }
        _.clients.deinit(alloc);
    }

    pub fn addClient(*_, alloc: std.mem.Allocator, client: SseClient): void! {
        try _.clients.append(alloc, client);
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            if (_.clients.items[i].isOpen()) n += 1;
        }
        return n;
    }

    pub fn broadcast(*_, alloc: std.mem.Allocator, msg: SseEventMessage): usize! {
        let sent: usize = 0;
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            if (_.clients.items[i].isOpen()) {
                try _.clients.items[i].send(alloc, msg);
                sent += 1;
            }
        }
        return sent;
    }

    pub fn broadcastEvent(*_, alloc: std.mem.Allocator, event: []const u8, data: []const u8): usize! {
        return try _.broadcast(alloc, SseEventMessage.withEvent(event, data));
    }

    pub fn closeAll(*_) {
        let i: usize = 0;
        while (i < _.clients.items.len) : (i += 1) {
            _.clients.items[i].close();
        }
    }
}

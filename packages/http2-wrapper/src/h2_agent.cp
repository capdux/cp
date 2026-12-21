const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Http2WrapperError } from "./errors.cp";
import { HeaderMap, ParsedUrl, parseHttpUrl, calculateServerName, ProxySocketHandle } from "./utils.cp";

pub struct Http2Settings {
    pub header_table_size: u32 = 4096,
    pub enable_push: bool = false,
    pub initial_window_size: u32 = 65535,
    pub max_frame_size: u32 = 16384,
    pub max_concurrent_streams: u32 = 100,
    pub max_header_list_size: u32 = 65535,
    pub enable_connect_protocol: bool = false,
}

pub struct Http2Stream {
    pub id: u32 = 1,
    pub session_id: u64 = 0,
    pub request_headers: HeaderMap = HeaderMap{},
    pub response_headers: HeaderMap = HeaderMap{},
    pub request_body: std.ArrayList(u8) = .empty,
    pub response_body: std.ArrayList(u8) = .empty,
    pub closed: bool = false,
    pub destroyed: bool = false,
    pub aborted: bool = false,
    pub end_stream: bool = false,
    pub rst_code: u32 = 0,
    pub timeout_ms: u64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.request_headers.deinit(allocator);
        _.response_headers.deinit(allocator);
        _.request_body.deinit(allocator);
        _.response_body.deinit(allocator);
    }

    pub fn write(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        if (_.closed || _.destroyed) return Http2WrapperError.RequestDestroyed;
        try _.request_body.appendSlice(allocator, chunk);
    }

    pub fn end(*_) {
        _.end_stream = true;
    }

    pub fn close(*_, rst_code: u32) {
        _.rst_code = rst_code;
        _.closed = true;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
        _.closed = true;
    }
}

pub struct Http2Session {
    pub id: u64 = 0,
    pub origin_key: []const u8 = "",
    pub server_name: []const u8 = "",
    pub alpn_protocol: []const u8 = "h2",
    pub remote_settings: Http2Settings = Http2Settings{},
    pub local_settings: Http2Settings = Http2Settings{},
    pub active_streams: u32 = 0,
    pub next_stream_id: u32 = 1,
    pub closed: bool = false,
    pub destroyed: bool = false,
    pub goaway_received: bool = false,
    pub socket: ProxySocketHandle = ProxySocketHandle{},
    pub origin_set: std.ArrayList([]const u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.origin_key.len > 0) unsafe { allocator.free(_.origin_key); }
        if (_.server_name.len > 0) unsafe { allocator.free(_.server_name); }
        for (o of _.origin_set.items) unsafe { allocator.free(o); }
        _.origin_set.deinit(allocator);
    }

    pub fn isEmpty(): bool {
        return _.active_streams == 0 && !_.closed && !_.destroyed;
    }

    pub fn canAcceptStream(): bool {
        if (_.closed || _.destroyed || _.goaway_received) return false;
        return _.active_streams < _.remote_settings.max_concurrent_streams;
    }

    pub fn openStream(*_, allocator: std.mem.Allocator, headers: HeaderMap): !Http2Stream {
        if (_.destroyed) return Http2WrapperError.SessionDestroyed;
        if (_.closed || _.goaway_received) return Http2WrapperError.SessionClosed;
        if (_.active_streams >= _.remote_settings.max_concurrent_streams) {
            return Http2WrapperError.MaxConcurrentStreamsReached;
        }
        const sid = _.next_stream_id;
        _.next_stream_id += 2;
        _.active_streams += 1;
        return Http2Stream{
            id: sid,
            session_id: _.id,
            request_headers: try headers.clone(allocator),
        };
    }

    pub fn releaseStream(*_) {
        if (_.active_streams > 0) _.active_streams -= 1;
    }

    pub fn addOrigin(*_, allocator: std.mem.Allocator, origin: []const u8): !void {
        for (o of _.origin_set.items) {
            if (std.mem.eql(u8, o, origin)) return;
        }
        try _.origin_set.append(allocator, try unsafe { allocator.dupe(u8, origin) });
    }

    pub fn hasOrigin(origin: []const u8): bool {
        if (std.mem.eql(u8, _.origin_key, origin)) return true;
        for (o of _.origin_set.items) {
            if (std.mem.eql(u8, o, origin)) return true;
        }
        return false;
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn destroy(*_) {
        _.closed = true;
        _.destroyed = true;
        _.active_streams = 0;
        _.socket.destroyed = true;
    }
}

pub struct TlsCacheEntry {
    pub key: []const u8 = "",
    pub session_ticket: []const u8 = "",
    pub seq: u64 = 0,
}

pub struct TlsSessionCache {
    pub max_size: usize = 100,
    pub entries: std.ArrayList(TlsCacheEntry) = .empty,
    pub seq: u64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.session_ticket); }
        }
        _.entries.deinit(allocator);
    }

    pub fn get(*_, key: []const u8): ([]const u8)? {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                _.seq += 1;
                e.seq = _.seq;
                return e.session_ticket;
            }
        }
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, ticket: []const u8): !void {
        if (_.max_size == 0) return;
        _.seq += 1;
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                unsafe { allocator.free(e.session_ticket); }
                e.session_ticket = try unsafe { allocator.dupe(u8, ticket) };
                e.seq = _.seq;
                return;
            }
        }
        if (_.entries.items.len >= _.max_size) {
            let lru_idx: usize = 0;
            let min_seq = _.entries.items[0].seq;
            let i: usize = 1;
            while (i < _.entries.items.len) : (i += 1) {
                if (_.entries.items[i].seq < min_seq) {
                    min_seq = _.entries.items[i].seq;
                    lru_idx = i;
                }
            }
            unsafe { allocator.free(_.entries.items[lru_idx].key); }
            unsafe { allocator.free(_.entries.items[lru_idx].session_ticket); }
            * = _.entries.swapRemove(lru_idx);
        }
        try _.entries.append(allocator, TlsCacheEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            session_ticket: try unsafe { allocator.dupe(u8, ticket) },
            seq: _.seq,
        });
    }
}

pub struct SessionConnectOptions {
    pub servername: ([]const u8)? = null,
    pub reject_unauthorized: bool = true,
    pub alpn_protocol: []const u8 = "h2",
    pub max_concurrent_streams: u32 = 100,
    pub ca: ([]const u8)? = null,
    pub cert: ([]const u8)? = null,
    pub key: ([]const u8)? = null,
    pub min_version: ([]const u8)? = null,
    pub max_version: ([]const u8)? = null,
}

pub struct AgentOptions {
    pub timeout_ms: u64 = 60000,
    pub max_sessions: usize = 1000,
    pub max_empty_sessions: usize = 10,
    pub max_cached_tls_sessions: usize = 100,
}

pub struct Http2Agent {
    pub timeout_ms: u64 = 60000,
    pub max_sessions: usize = 1000,
    pub max_empty_sessions: usize = 10,
    pub protocol: []const u8 = "https:",
    pub settings: Http2Settings = Http2Settings{},
    pub sessions: std.ArrayList(Http2Session) = .empty,
    pub tls_session_cache: TlsSessionCache = TlsSessionCache{},
    pub next_session_id: u64 = 1,
    pub destroyed: bool = false,

    pub static fn init(options: AgentOptions): Http2Agent {
        return Http2Agent{
            timeout_ms: options.timeout_ms,
            max_sessions: options.max_sessions,
            max_empty_sessions: options.max_empty_sessions,
            tls_session_cache: TlsSessionCache{ max_size: options.max_cached_tls_sessions },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*s of _.sessions.items) s.deinit(allocator);
        _.sessions.deinit(allocator);
        _.tls_session_cache.deinit(allocator);
    }

    pub fn normalizeOptions(allocator: std.mem.Allocator, opts: SessionConnectOptions): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(if (opts.reject_unauthorized) "ru=1" else "ru=0");
        if (sn := opts.servername) {
            try out.appendSlice(":sn=");
            try out.appendSlice(sn);
        }
        if (min_v := opts.min_version) {
            try out.appendSlice(":min=");
            try out.appendSlice(min_v);
        }
        if (max_v := opts.max_version) {
            try out.appendSlice(":max=");
            try out.appendSlice(max_v);
        }
        if (ca := opts.ca) {
            try out.appendSlice(":ca=");
            try out.appendSlice(ca);
        }
        return out.toOwnedSlice();
    }

    pub fn sessionCount(): usize {
        let count: usize = 0;
        for (s of _.sessions.items) {
            if (!s.closed && !s.destroyed) count += 1;
        }
        return count;
    }

    pub fn emptySessionCount(): usize {
        let count: usize = 0;
        for (s of _.sessions.items) {
            if (s.isEmpty()) count += 1;
        }
        return count;
    }

    pub fn closeEmptySessions(*_, max_to_close: usize): usize {
        let closed_count: usize = 0;
        for (*s of _.sessions.items) {
            if (s.isEmpty()) {
                s.close();
                closed_count += 1;
                if (max_to_close > 0 && closed_count >= max_to_close) break;
            }
        }
        return closed_count;
    }

    pub fn formatOriginKey(allocator: std.mem.Allocator, parsed: ParsedUrl, norm: []const u8): ![]u8 {
        return std.fmt.allocPrint(allocator, "{s}//{s}:{d}:{s}", .{ parsed.protocol, parsed.hostname, parsed.port, norm });
    }

    pub fn getSessionIndex(*_, allocator: std.mem.Allocator, origin_url: []const u8, opts: SessionConnectOptions): !usize {
        if (_.destroyed) return Http2WrapperError.SessionDestroyed;
        const parsed = try parseHttpUrl(origin_url);
        const norm = try _.normalizeOptions(allocator, opts);
        defer { unsafe { allocator.free(norm); } }
        const key = try _.formatOriginKey(allocator, parsed, norm);
        errdefer { unsafe { allocator.free(key); } }

        let i: usize = 0;
        while (i < _.sessions.items.len) : (i += 1) {
            if (_.sessions.items[i].hasOrigin(key) && _.sessions.items[i].canAcceptStream()) {
                unsafe { allocator.free(key); }
                return i;
            }
        }

        if (_.sessionCount() >= _.max_sessions) {
            const freed = _.closeEmptySessions(1);
            if (freed == 0) return Http2WrapperError.MaxSessionsReached;
        }

        const sname = opts.servername ?? calculateServerName(parsed.hostname);
        const sid = _.next_session_id;
        _.next_session_id += 1;
        let sess = Http2Session{
            id: sid,
            origin_key: key,
            server_name: if (sname.len > 0) try unsafe { allocator.dupe(u8, sname) } else "",
            alpn_protocol: opts.alpn_protocol,
            remote_settings: Http2Settings{ max_concurrent_streams: opts.max_concurrent_streams },
            local_settings: _.settings,
            socket: ProxySocketHandle{
                encrypted: std.mem.eql(u8, parsed.protocol, "https:"),
                remote_address: parsed.hostname,
                remote_port: parsed.port,
                alpn_protocol: opts.alpn_protocol,
            },
        };
        try _.sessions.append(allocator, sess);
        return _.sessions.items.len - 1;
    }

    pub fn request(
        *_,
        allocator: std.mem.Allocator,
        origin_url: []const u8,
        opts: SessionConnectOptions,
        headers: HeaderMap,
    ): !Http2Stream {
        const idx = try _.getSessionIndex(allocator, origin_url, opts);
        return _.sessions.items[idx].openStream(allocator, headers);
    }

    pub fn releaseStream(*_, session_id: u64) {
        for (*s of _.sessions.items) {
            if (s.id == session_id) {
                s.releaseStream();
                if (_.emptySessionCount() > _.max_empty_sessions) {
                    * = _.closeEmptySessions(_.emptySessionCount() - _.max_empty_sessions);
                }
                return;
            }
        }
    }

    pub fn destroy(*_) {
        _.destroyed = true;
        for (*s of _.sessions.items) s.destroy();
    }
}

pub struct PendingQueueEntry {
    pub origin_key: []const u8 = "",
    pub normalized_options: []const u8 = "",
    pub completed: bool = false,
    pub destroyed: bool = false,
    pub waiting_count: usize = 1,
}

pub struct PendingSessionQueue {
    pub entries: std.ArrayList(PendingQueueEntry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            if (e.origin_key.len > 0) unsafe { allocator.free(e.origin_key); }
            if (e.normalized_options.len > 0) unsafe { allocator.free(e.normalized_options); }
        }
        _.entries.deinit(allocator);
    }

    pub fn enqueue(*_, allocator: std.mem.Allocator, origin_key: []const u8, norm_opts: []const u8): !usize {
        for (*e of _.entries.items) {
            if (!e.completed && !e.destroyed && std.mem.eql(u8, e.origin_key, origin_key) && std.mem.eql(u8, e.normalized_options, norm_opts)) {
                e.waiting_count += 1;
                return e.waiting_count;
            }
        }
        try _.entries.append(allocator, PendingQueueEntry{
            origin_key: try unsafe { allocator.dupe(u8, origin_key) },
            normalized_options: try unsafe { allocator.dupe(u8, norm_opts) },
            completed: false,
            destroyed: false,
            waiting_count: 1,
        });
        return 1;
    }

    pub fn complete(*_, origin_key: []const u8, norm_opts: []const u8): bool {
        for (*e of _.entries.items) {
            if (!e.completed && !e.destroyed && std.mem.eql(u8, e.origin_key, origin_key) && std.mem.eql(u8, e.normalized_options, norm_opts)) {
                e.completed = true;
                return true;
            }
        }
        return false;
    }

    pub fn destroyAll(*_) {
        for (*e of _.entries.items) {
            e.destroyed = true;
        }
    }

    pub fn pendingCount(): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (!e.completed && !e.destroyed) count += 1;
        }
        return count;
    }
}

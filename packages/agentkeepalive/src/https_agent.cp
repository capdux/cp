// HTTPS keep-alive agent with TLS session cache (LRU eviction)
import { strEq } from "cap:ascii";
import {
    AgentError,
    AgentOptions,
    AgentStatus,
    SocketEntry,
    HttpAgent,
} from "./agent.cp";
const std = @import("std");

pub struct CachedTlsSession {
    pub key: []u8,
    pub session: []u8,
}

pub struct HttpsAgent {
    pub inner: HttpAgent,
    pub max_cached_sessions: usize,
    pub session_list: std.ArrayListUnmanaged(CachedTlsSession),

    pub static fn init(alloc: std.mem.Allocator, opts: AgentOptions): HttpsAgent {
        let agent = HttpAgent.init(alloc, opts);
        agent.default_port = 443;
        agent.protocol = "https:";
        return HttpsAgent{
            .inner = agent,
            .max_cached_sessions = opts.max_cached_sessions,
            .session_list = std.ArrayListUnmanaged(CachedTlsSession).empty,
        };
    }

    pub fn deinit(*_) {
        for (entry of _.session_list.items) {
            unsafe { _.inner.alloc.free(entry.key); }
            unsafe { _.inner.alloc.free(entry.session); }
        }
        _.session_list.deinit(_.inner.alloc);
        _.inner.deinit();
    }

    pub fn getName(alloc: std.mem.Allocator, host: []const u8, port: u16, servername: ([]const u8)?): ![]u8 {
        const eff_port = if (port == 0) _.inner.default_port else port;
        const sni = servername orelse host;
        return try std.fmt.allocPrint(alloc, "{s}:{d}:::{s}", .{ host, eff_port, sni });
    }

    pub fn getSession(key: []const u8): ([]const u8)? {
        for (entry of _.session_list.items) {
            if (strEq(entry.key, key)) {
                return entry.session;
            }
        }
        return null;
    }

    pub fn cacheSession(*_, key: []const u8, session_data: []const u8): AgentError!void {
        if (_.max_cached_sessions == 0) return;
        _.evictSession(key);
        while (_.session_list.items.len >= _.max_cached_sessions) {
            const oldest = _.session_list.orderedRemove(0);
            unsafe { _.inner.alloc.free(oldest.key); }
            unsafe { _.inner.alloc.free(oldest.session); }
        }
        const k_copy = unsafe { _.inner.alloc.dupe(u8, key) } catch return AgentError.OutOfMemory;
        errdefer { unsafe { _.inner.alloc.free(k_copy); } }
        const s_copy = unsafe { _.inner.alloc.dupe(u8, session_data) } catch return AgentError.OutOfMemory;
        _.session_list.append(_.inner.alloc, CachedTlsSession{ .key = k_copy, .session = s_copy }) catch {
            unsafe { _.inner.alloc.free(s_copy); }
            return AgentError.OutOfMemory;
        };
    }

    pub fn evictSession(*_, key: []const u8) {
        let i: usize = 0;
        while (i < _.session_list.items.len) : (i += 1) {
            if (strEq(_.session_list.items[i].key, key)) {
                const removed = _.session_list.orderedRemove(i);
                unsafe { _.inner.alloc.free(removed.key); }
                unsafe { _.inner.alloc.free(removed.session); }
                return;
            }
        }
    }

    pub fn cachedSessionCount(): usize { return _.session_list.items.len; }
    pub fn acquireSocket(*_, agent_key: []const u8, current_ms: i64): AgentError!*SocketEntry { return _.inner.acquireSocket(agent_key, current_ms); }
    pub fn releaseSocket(*_, sock: *SocketEntry, current_ms: i64): bool { return _.inner.releaseSocket(sock, current_ms); }
    pub fn statusChanged(*_): bool { return _.inner.statusChanged(); }
    pub fn getCurrentStatus(): AgentStatus { return _.inner.getCurrentStatus(); }
}

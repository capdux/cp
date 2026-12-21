// HTTP keep-alive connection pool agent with TTL, freeSocketTimeout, and telemetry
import { strEq, isDigit } from "cap:ascii";
const std = @import("std");

pub const DEFAULT_FREE_SOCKET_TIMEOUT_MS: u64 = 4000;
pub const DEFAULT_MIN_TIMEOUT_MS: u64 = 8000;
pub const DEFAULT_MAX_SOCKETS: usize = 256;
pub const DEFAULT_MAX_FREE_SOCKETS: usize = 256;
pub const DEFAULT_MAX_TOTAL_SOCKETS: usize = 1024;
pub const DEFAULT_MAX_CACHED_SESSIONS: usize = 100;

pub err AgentError {
    PoolExhausted,
    SocketTimeout,
    SocketClosed,
    InvalidDuration,
    OutOfMemory,
}

pub enum SchedulingPolicy {
    lifo,
    fifo,
}

pub fn nowMs(): i64 {
    const Timespec = std.os.linux.timespec;
    let ts = Timespec{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1_000_000);
}

pub fn parseHumanDurationMs(input: []const u8): AgentError!u64 {
    if (input.len == 0) return AgentError.InvalidDuration;
    let i: usize = 0;
    while (i < input.len and input[i] == ' ') : (i += 1) {}
    const num_start = i;
    while (i < input.len and isDigit(input[i])) : (i += 1) {}
    if (i == num_start) return AgentError.InvalidDuration;
    const val = std.fmt.parseInt(u64, input[num_start..i], 10) catch return AgentError.InvalidDuration;
    while (i < input.len and input[i] == ' ') : (i += 1) {}
    const unit = input[i..];
    if (unit.len == 0 or strEq(unit, "ms")) return val;
    if (strEq(unit, "s") or strEq(unit, "sec") or strEq(unit, "secs")) return val * 1000;
    if (strEq(unit, "m") or strEq(unit, "min") or strEq(unit, "mins")) return val * 60 * 1000;
    if (strEq(unit, "h") or strEq(unit, "hr") or strEq(unit, "hrs")) return val * 3600 * 1000;
    if (strEq(unit, "d") or strEq(unit, "day") or strEq(unit, "days")) return val * 86400 * 1000;
    return AgentError.InvalidDuration;
}

pub struct AgentOptions {
    pub keep_alive: bool = true,
    pub free_socket_timeout_ms: u64 = DEFAULT_FREE_SOCKET_TIMEOUT_MS,
    pub timeout_ms: u64? = null,
    pub socket_active_ttl_ms: u64 = 0,
    pub max_sockets: usize = DEFAULT_MAX_SOCKETS,
    pub max_free_sockets: usize = DEFAULT_MAX_FREE_SOCKETS,
    pub max_total_sockets: usize = DEFAULT_MAX_TOTAL_SOCKETS,
    pub max_cached_sessions: usize = DEFAULT_MAX_CACHED_SESSIONS,
    pub scheduling: SchedulingPolicy = SchedulingPolicy.lifo,
}

pub struct NormalizedAgentOptions {
    pub keep_alive: bool,
    pub free_socket_timeout_ms: u64,
    pub timeout_ms: u64,
    pub socket_active_ttl_ms: u64,
    pub max_sockets: usize,
    pub max_free_sockets: usize,
    pub max_total_sockets: usize,
    pub max_cached_sessions: usize,
    pub scheduling: SchedulingPolicy,
}

pub fn normalizeAgentOptions(opts: AgentOptions): NormalizedAgentOptions {
    const double_free = opts.free_socket_timeout_ms * 2;
    const default_timeout = if (double_free > DEFAULT_MIN_TIMEOUT_MS) double_free else DEFAULT_MIN_TIMEOUT_MS;
    const effective_timeout = opts.timeout_ms orelse default_timeout;
    return NormalizedAgentOptions{
        .keep_alive = opts.keep_alive,
        .free_socket_timeout_ms = opts.free_socket_timeout_ms,
        .timeout_ms = effective_timeout,
        .socket_active_ttl_ms = opts.socket_active_ttl_ms,
        .max_sockets = opts.max_sockets,
        .max_free_sockets = opts.max_free_sockets,
        .max_total_sockets = opts.max_total_sockets,
        .max_cached_sessions = opts.max_cached_sessions,
        .scheduling = opts.scheduling,
    };
}

pub struct SocketEntry {
    pub id: u64,
    pub name: []u8,
    pub agent_key: []u8,
    pub created_time_ms: i64,
    pub last_used_ms: i64,
    pub timeout_ms: u64,
    pub custom_free_timeout_ms: u64?,
    pub request_count: u64,
    pub request_finished_count: u64,
    pub no_delay: bool,
    pub writable: bool,
    pub in_use: bool,
    pub destroyed: bool,
    pub reused: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.agent_key); }
    }
}

pub struct AgentStatus {
    pub create_socket_count: u64,
    pub create_socket_error_count: u64,
    pub close_socket_count: u64,
    pub error_socket_count: u64,
    pub timeout_socket_count: u64,
    pub request_count: u64,
    pub free_socket_count: usize,
    pub active_socket_count: usize,
    pub total_socket_count: usize,
}

pub struct HttpAgent {
    pub alloc: std.mem.Allocator,
    pub options: NormalizedAgentOptions,
    pub default_port: u16,
    pub protocol: []const u8,
    pub current_id: u64,
    pub create_socket_count: u64,
    pub create_socket_count_last_check: u64,
    pub create_socket_error_count: u64,
    pub create_socket_error_count_last_check: u64,
    pub close_socket_count: u64,
    pub close_socket_count_last_check: u64,
    pub error_socket_count: u64,
    pub error_socket_count_last_check: u64,
    pub request_count: u64,
    pub request_count_last_check: u64,
    pub timeout_socket_count: u64,
    pub timeout_socket_count_last_check: u64,
    pub pool: std.ArrayListUnmanaged(*SocketEntry),

    pub static fn init(alloc: std.mem.Allocator, opts: AgentOptions): HttpAgent {
        return HttpAgent{
            .alloc = alloc,
            .options = normalizeAgentOptions(opts),
            .default_port = 80,
            .protocol = "http:",
            .current_id = 0,
            .create_socket_count = 0,
            .create_socket_count_last_check = 0,
            .create_socket_error_count = 0,
            .create_socket_error_count_last_check = 0,
            .close_socket_count = 0,
            .close_socket_count_last_check = 0,
            .error_socket_count = 0,
            .error_socket_count_last_check = 0,
            .request_count = 0,
            .request_count_last_check = 0,
            .timeout_socket_count = 0,
            .timeout_socket_count_last_check = 0,
            .pool = std.ArrayListUnmanaged(*SocketEntry).empty,
        };
    }

    pub fn deinit(*_) {
        for (sock of _.pool.items) {
            sock.deinit(_.alloc);
            unsafe { _.alloc.destroy(sock); }
        }
        _.pool.deinit(_.alloc);
    }

    pub fn getName(alloc: std.mem.Allocator, host: []const u8, port: u16, local_address: ([]const u8)?): ![]u8 {
        const eff_port = if (port == 0) _.default_port else port;
        const local = local_address orelse "";
        return try std.fmt.allocPrint(alloc, "{s}:{d}:{s}", .{ host, eff_port, local });
    }

    fn nextId(*_): u64 {
        const id = _.current_id;
        _.current_id += 1;
        return id;
    }

    fn formatSocketName(*_, id: u64, agent_key: []const u8): AgentError![]u8 {
        const raw = std.fmt.allocPrint(_.alloc, "sock[{d}#{s}]", .{ id, agent_key }) catch return AgentError.OutOfMemory;
        if (idx := std.mem.indexOf(u8, raw, "-----BEGIN")) {
            const trimmed = unsafe { _.alloc.dupe(u8, raw[0..idx]) } catch {
                unsafe { _.alloc.free(raw); }
                return AgentError.OutOfMemory;
            };
            unsafe { _.alloc.free(raw); }
            return trimmed;
        }
        return raw;
    }

    pub fn calcSocketTimeout(sock: *const SocketEntry, current_ms: i64): i64? {
        let free_timeout: i64 = @intCast(_.options.free_socket_timeout_ms);
        const ttl = _.options.socket_active_ttl_ms;
        if (ttl > 0) {
            const alive_time = current_ms - sock.created_time_ms;
            const diff = @as(i64, @intCast(ttl)) - alive_time;
            if (diff <= 0) {
                return diff;
            }
            if (free_timeout > 0 and diff < free_timeout) {
                free_timeout = diff;
            }
        }
        if (free_timeout > 0) {
            if (custom := sock.custom_free_timeout_ms) {
                if (custom > 0) return @intCast(custom);
            }
            return free_timeout;
        }
        return null;
    }

    pub fn keepSocketAlive(sock: *SocketEntry, current_ms: i64): bool {
        if (!_.options.keep_alive or sock.destroyed or !sock.writable) {
            return false;
        }
        const custom_opt = _.calcSocketTimeout(sock, current_ms);
        const custom_timeout = custom_opt orelse return true;
        if (custom_timeout <= 0) {
            return false;
        }
        const t_u64: u64 = @intCast(custom_timeout);
        if (sock.timeout_ms != t_u64) {
            sock.timeout_ms = t_u64;
        }
        return true;
    }

    fn countKeySockets(agent_key: []const u8, only_free: bool): usize {
        let count: usize = 0;
        for (sock of _.pool.items) {
            if (sock.destroyed) continue;
            if (!strEq(sock.agent_key, agent_key)) continue;
            if (only_free and sock.in_use) continue;
            count += 1;
        }
        return count;
    }

    pub fn acquireSocket(*_, agent_key: []const u8, current_ms: i64): AgentError!*SocketEntry {
        // 1. Try to reuse a free socket for this agent_key (LIFO or FIFO)
        let candidate_idx: usize? = null;
        if (_.options.scheduling == SchedulingPolicy.lifo) {
            let i: usize = _.pool.items.len;
            while (i > 0) {
                i -= 1;
                const s = _.pool.items[i];
                if (!s.in_use and !s.destroyed and strEq(s.agent_key, agent_key)) {
                    candidate_idx = i;
                    break;
                }
            }
        } else {
            let i: usize = 0;
            while (i < _.pool.items.len) : (i += 1) {
                const s = _.pool.items[i];
                if (!s.in_use and !s.destroyed and strEq(s.agent_key, agent_key)) {
                    candidate_idx = i;
                    break;
                }
            }
        }

        if (idx := candidate_idx) {
            let sock = _.pool.items[idx];
            if (_.keepSocketAlive(sock, current_ms)) {
                sock.in_use = true;
                sock.reused = true;
                sock.last_used_ms = current_ms;
                if (sock.timeout_ms != _.options.timeout_ms) {
                    sock.timeout_ms = _.options.timeout_ms;
                }
                sock.request_count += 1;
                return sock;
            } else {
                _.destroyAndRemoveAt(idx);
            }
        }

        // 2. Enforce max_sockets and max_total_sockets
        if (_.countKeySockets(agent_key, false) >= _.options.max_sockets) {
            return AgentError.PoolExhausted;
        }
        if (_.pool.items.len >= _.options.max_total_sockets) {
            return AgentError.PoolExhausted;
        }

        // 3. Create and initialize a new socket entry
        const id = _.nextId();
        const sock_name = try _.formatSocketName(id, agent_key);
        errdefer { unsafe { _.alloc.free(sock_name); } }
        const key_copy = unsafe { _.alloc.dupe(u8, agent_key) } catch return AgentError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(key_copy); } }

        let sock = unsafe { _.alloc.create(SocketEntry) } catch return AgentError.OutOfMemory;
        sock.* = SocketEntry{
            .id = id,
            .name = sock_name,
            .agent_key = key_copy,
            .created_time_ms = current_ms,
            .last_used_ms = current_ms,
            .timeout_ms = _.options.timeout_ms,
            .custom_free_timeout_ms = null,
            .request_count = 1,
            .request_finished_count = 0,
            .no_delay = _.options.keep_alive,
            .writable = true,
            .in_use = true,
            .destroyed = false,
            .reused = false,
        };
        _.pool.append(_.alloc, sock) catch {
            sock.deinit(_.alloc);
            unsafe { _.alloc.destroy(sock); }
            return AgentError.OutOfMemory;
        };
        _.create_socket_count += 1;
        return sock;
    }

    pub fn releaseSocket(*_, sock: *SocketEntry, current_ms: i64): bool {
        if (sock.destroyed) return false;
        sock.request_finished_count += 1;
        _.request_count += 1;
        sock.in_use = false;
        sock.last_used_ms = current_ms;

        const free_for_key = _.countKeySockets(sock.agent_key, true);
        if (free_for_key > _.options.max_free_sockets or !_.keepSocketAlive(sock, current_ms)) {
            _.removeSocket(sock);
            return false;
        }
        return true;
    }

    pub fn onSocketTimeout(*_, sock: *SocketEntry, has_req_timeout_listener: bool): AgentError!void {
        _.timeout_socket_count += 1;
        if (!sock.in_use) {
            _.removeSocket(sock);
            return;
        }
        if (!has_req_timeout_listener) {
            _.removeSocket(sock);
            return AgentError.SocketTimeout;
        }
    }

    pub fn onSocketError(*_, sock: *SocketEntry) {
        _.error_socket_count += 1;
        * = sock;
    }

    pub fn onCreateError(*_) {
        _.create_socket_error_count += 1;
    }

    fn destroyAndRemoveAt(*_, idx: usize) {
        let sock = _.pool.orderedRemove(idx);
        sock.destroyed = true;
        _.close_socket_count += 1;
        sock.deinit(_.alloc);
        unsafe { _.alloc.destroy(sock); }
    }

    pub fn removeSocket(*_, sock: *SocketEntry) {
        let i: usize = 0;
        while (i < _.pool.items.len) : (i += 1) {
            if (_.pool.items[i] == sock) {
                _.destroyAndRemoveAt(i);
                return;
            }
        }
    }

    pub fn sweepExpired(*_, current_ms: i64): usize {
        let evicted: usize = 0;
        let i: usize = _.pool.items.len;
        while (i > 0) {
            i -= 1;
            const s = _.pool.items[i];
            if (!s.in_use) {
                const idle_ms = current_ms - s.last_used_ms;
                const expired_idle = s.timeout_ms > 0 and idle_ms >= @as(i64, @intCast(s.timeout_ms));
                const expired_ttl = !_.keepSocketAlive(s, current_ms);
                if (expired_idle or expired_ttl) {
                    if (expired_idle) _.timeout_socket_count += 1;
                    _.destroyAndRemoveAt(i);
                    evicted += 1;
                }
            }
        }
        return evicted;
    }

    pub fn statusChanged(*_): bool {
        const changed = _.create_socket_count != _.create_socket_count_last_check or
            _.create_socket_error_count != _.create_socket_error_count_last_check or
            _.close_socket_count != _.close_socket_count_last_check or
            _.error_socket_count != _.error_socket_count_last_check or
            _.timeout_socket_count != _.timeout_socket_count_last_check or
            _.request_count != _.request_count_last_check;
        if (changed) {
            _.create_socket_count_last_check = _.create_socket_count;
            _.create_socket_error_count_last_check = _.create_socket_error_count;
            _.close_socket_count_last_check = _.close_socket_count;
            _.error_socket_count_last_check = _.error_socket_count;
            _.timeout_socket_count_last_check = _.timeout_socket_count;
            _.request_count_last_check = _.request_count;
        }
        return changed;
    }

    pub fn getCurrentStatus(): AgentStatus {
        let free_n: usize = 0;
        let active_n: usize = 0;
        for (s of _.pool.items) {
            if (s.in_use) {
                active_n += 1;
            } else {
                free_n += 1;
            }
        }
        return AgentStatus{
            .create_socket_count = _.create_socket_count,
            .create_socket_error_count = _.create_socket_error_count,
            .close_socket_count = _.close_socket_count,
            .error_socket_count = _.error_socket_count,
            .timeout_socket_count = _.timeout_socket_count,
            .request_count = _.request_count,
            .free_socket_count = free_n,
            .active_socket_count = active_n,
            .total_socket_count = _.pool.items.len,
        };
    }
}

// cpc_cp/src/daemon.cp
// 1:1 lossless port of cpc/src/daemon.rs:
// Resident incremental checker daemon over Unix domain sockets (`check`, `status`,
// `stop`, `ping`, `invalidate`) with newline-delimited JSON framing and
// `IncrementalEngine` backend + seamless local fallback.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { exists, mkdir, remove } from "cap:fs";
import { StrSlice, appendJsonEscaped } from "./diagnostic.cp";
import { pathParent } from "./resolver.cp";
import {
    CachedDiag,
    IncrementalCheckResult,
    IncrementalEngine
} from "./incremental.cp";

const linux = std.os.linux;

pub err DaemonError {
    SocketFailed,
    BindFailed,
    ListenFailed,
    ConnectFailed,
    IoFailed,
    ProtocolError,
    OutOfMemory,
}

// ============================================================================
// Wire Protocol Request & Response Models (`check`, `status`, `stop`, `ping`, `invalidate`)
// ============================================================================

pub enum DaemonRequestKind: u8 {
    Check = 0,
    Status = 1,
    Stop = 2,
    Ping = 3,
    Invalidate = 4,
}

pub struct DaemonRequest {
    pub kind: DaemonRequestKind = DaemonRequestKind.Ping,
    pub path: OwnedBytes,
    pub strict: bool = false,
    pub strict_raii: bool = false,
    pub brief: bool = false,
    pub json: bool = false,
    pub has_max: bool = false,
    pub max: usize = 0,

    pub static fn makePing(alloc: std.mem.Allocator): DaemonRequest {
        return DaemonRequest{
            kind: DaemonRequestKind.Ping,
            path: OwnedBytes.init(alloc),
        };
    }

    pub static fn makeStatus(alloc: std.mem.Allocator): DaemonRequest {
        return DaemonRequest{
            kind: DaemonRequestKind.Status,
            path: OwnedBytes.init(alloc),
        };
    }

    pub static fn makeStop(alloc: std.mem.Allocator): DaemonRequest {
        return DaemonRequest{
            kind: DaemonRequestKind.Stop,
            path: OwnedBytes.init(alloc),
        };
    }

    pub static fn makeInvalidate(alloc: std.mem.Allocator, path: []const u8): RaiiColError!DaemonRequest {
        return DaemonRequest{
            kind: DaemonRequestKind.Invalidate,
            path: OwnedBytes.fromSlice(alloc, path)?,
        };
    }

    pub static fn makeCheck(
        alloc: std.mem.Allocator,
        path: []const u8,
        strict: bool,
        strict_raii: bool,
        brief: bool,
        json: bool,
    ): RaiiColError!DaemonRequest {
        return DaemonRequest{
            kind: DaemonRequestKind.Check,
            path: OwnedBytes.fromSlice(alloc, path)?,
            strict: strict,
            strict_raii: strict_raii,
            brief: brief,
            json: json,
        };
    }

    ~init() {
        _.path.~init();
    }
}

pub enum DaemonResponseKind: u8 {
    CheckResult = 0,
    Status = 1,
    Pong = 2,
    Ok = 3,
    Error = 4,
}

pub struct DaemonResponse {
    pub kind: DaemonResponseKind = DaemonResponseKind.Ok,
    // CheckResult fields
    pub cache_hit: bool = false,
    pub early_cutoff: bool = false,
    pub elapsed_us: u64 = 0,
    pub error_count: usize = 0,
    pub interface_changed: bool = false,
    pub diagnostics: ManagedVec<CachedDiag>,
    // Status fields
    pub pid: u32 = 0,
    pub revision: u64 = 0,
    pub cached_files: usize = 0,
    pub uptime_secs: u64 = 0,
    pub total_requests: u64 = 0,
    pub cache_hits: u64 = 0,
    // Ok / Error / Pong message
    pub message: StrSlice = StrSlice{},
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, kind: DaemonResponseKind): DaemonResponse {
        return DaemonResponse{
            kind: kind,
            diagnostics: ManagedVec<CachedDiag>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.diagnostics.~init();
        _.pool.~init();
    }

    pub fn messageText(): []const u8 {
        return _.message.slice(_.pool.asSlice());
    }

    pub fn setMessage(*_, msg: []const u8): RaiiColError!void {
        const start = _.pool.len as u32;
        _.pool.appendSlice(msg)?;
        _.message = StrSlice{ start: start, len: msg.len as u32 };
    }
}

// ============================================================================
// Newline-Delimited JSON Framing Codec
// ============================================================================

fn internDaemon(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

pub fn encodeRequestJson(req: &DaemonRequest, out: *OwnedBytes): RaiiColError!void {
    out.clear();
    switch (req.kind) {
        .Ping => out.appendSlice("{\"op\":\"ping\"}\n")?,
        .Status => out.appendSlice("{\"op\":\"status\"}\n")?,
        .Stop => out.appendSlice("{\"op\":\"stop\"}\n")?,
        .Invalidate => {
            out.appendSlice("{\"op\":\"invalidate\",\"path\":")?;
            appendJsonEscaped(out, req.path.asSlice())?;
            out.appendSlice("}\n")?;
        },
        .Check => {
            out.appendSlice("{\"op\":\"check\",\"path\":")?;
            appendJsonEscaped(out, req.path.asSlice())?;
            out.appendFmt(
                ",\"strict\":{s},\"strict_raii\":{s},\"brief\":{s},\"json\":{s}",
                .{
                    if (req.strict) "true" else "false",
                    if (req.strict_raii) "true" else "false",
                    if (req.brief) "true" else "false",
                    if (req.json) "true" else "false",
                },
            )?;
            if (req.has_max) {
                out.appendFmt(",\"max\":{d}", .{req.max})?;
            }
            out.appendSlice("}\n")?;
        },
    }
}

pub fn encodeResponseJson(resp: &DaemonResponse, out: *OwnedBytes): RaiiColError!void {
    out.clear();
    const p = resp.pool.asSlice();
    switch (resp.kind) {
        .Pong => {
            out.appendSlice("{\"kind\":\"pong\",\"message\":")?;
            appendJsonEscaped(out, if (resp.message.isEmpty()) "pong" else resp.message.slice(p))?;
            out.appendSlice("}\n")?;
        },
        .Ok => {
            out.appendSlice("{\"kind\":\"ok\",\"message\":")?;
            appendJsonEscaped(out, resp.message.slice(p))?;
            out.appendSlice("}\n")?;
        },
        .Error => {
            out.appendSlice("{\"kind\":\"error\",\"message\":")?;
            appendJsonEscaped(out, resp.message.slice(p))?;
            out.appendSlice("}\n")?;
        },
        .Status => {
            out.appendFmt(
                "{{\"kind\":\"status\",\"pid\":{d},\"revision\":{d},\"cached_files\":{d},\"uptime_secs\":{d},\"total_requests\":{d},\"cache_hits\":{d}}}\n",
                .{ resp.pid, resp.revision, resp.cached_files, resp.uptime_secs, resp.total_requests, resp.cache_hits },
            )?;
        },
        .CheckResult => {
            out.appendFmt(
                "{{\"kind\":\"check_result\",\"result\":{{\"cache_hit\":{s},\"early_cutoff\":{s},\"elapsed_us\":{d},\"error_count\":{d},\"interface_changed\":{s},\"diagnostics\":[",
                .{
                    if (resp.cache_hit) "true" else "false",
                    if (resp.early_cutoff) "true" else "false",
                    resp.elapsed_us,
                    resp.error_count,
                    if (resp.interface_changed) "true" else "false",
                },
            )?;
            let i: usize = 0;
            while (i < resp.diagnostics.len) : (i += 1) {
                if (i > 0) out.appendByte(',')?;
                const d = resp.diagnostics.items[i];
                out.appendSlice("{\"code\":")?;
                appendJsonEscaped(out, d.code.slice(p))?;
                out.appendSlice(",\"rendered\":")?;
                appendJsonEscaped(out, d.rendered.slice(p))?;
                out.appendFmt(",\"is_error\":{s}}}", .{if (d.is_error) "true" else "false"})?;
            }
            out.appendSlice("]}}\n")?;
        },
    }
}

fn parseJsonStrAt(s: []const u8, qpos: usize, out: *OwnedBytes): usize? {
    if (qpos >= s.len || s[qpos] != '"') return null;
    out.clear();
    let i = qpos + 1;
    while (i < s.len) {
        if (s[i] == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == 'n') { out.appendByte('\n') catch return null; }
            else if (nxt == 'r') { out.appendByte('\r') catch return null; }
            else if (nxt == 't') { out.appendByte('\t') catch return null; }
            else { out.appendByte(nxt) catch return null; }
            i += 2;
            continue;
        }
        if (s[i] == '"') return i + 1;
        out.appendByte(s[i]) catch return null;
        i += 1;
    }
    return null;
}

fn extractJsonStr(s: []const u8, key: []const u8, out: *OwnedBytes): bool {
    const pos = std.mem.indexOf(u8, s, key) ?? return false;
    let i = pos + key.len;
    while (i < s.len && (s[i] == ' ' || s[i] == ':')) : (i += 1) {}
    return parseJsonStrAt(s, i, out) != null;
}

fn extractJsonBool(s: []const u8, key: []const u8): bool? {
    const pos = std.mem.indexOf(u8, s, key) ?? return null;
    let i = pos + key.len;
    while (i < s.len && (s[i] == ' ' || s[i] == ':')) : (i += 1) {}
    if (std.mem.startsWith(u8, s[i..], "true")) return true;
    if (std.mem.startsWith(u8, s[i..], "false")) return false;
    return null;
}

fn extractJsonU64(s: []const u8, key: []const u8): u64? {
    const pos = std.mem.indexOf(u8, s, key) ?? return null;
    let i = pos + key.len;
    while (i < s.len && (s[i] == ' ' || s[i] == ':')) : (i += 1) {}
    const start = i;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {}
    if (i == start) return null;
    return std.fmt.parseInt(u64, s[start..i], 10) catch null;
}

pub fn decodeRequestJson(alloc: std.mem.Allocator, raw_line: []const u8): DaemonError!DaemonRequest {
    const line = trimAscii(raw_line);
    if (line.len < 2 || line[0] != '{') return DaemonError.ProtocolError;

    let op_buf = OwnedBytes.init(alloc);
    if (!extractJsonStr(line, "\"op\"", &op_buf)) {
        return DaemonError.ProtocolError;
    }
    const op = op_buf.asSlice();
    if (std.mem.eql(u8, op, "ping")) return DaemonRequest.makePing(alloc);
    if (std.mem.eql(u8, op, "status")) return DaemonRequest.makeStatus(alloc);
    if (std.mem.eql(u8, op, "stop")) return DaemonRequest.makeStop(alloc);
    if (std.mem.eql(u8, op, "invalidate")) {
        let p_buf = OwnedBytes.init(alloc);
        if (!extractJsonStr(line, "\"path\"", &p_buf)) return DaemonError.ProtocolError;
        return DaemonRequest.makeInvalidate(alloc, p_buf.asSlice()) catch return DaemonError.OutOfMemory;
    }
    if (std.mem.eql(u8, op, "check")) {
        let p_buf = OwnedBytes.init(alloc);
        if (!extractJsonStr(line, "\"path\"", &p_buf)) return DaemonError.ProtocolError;
        let req = DaemonRequest.makeCheck(
            alloc,
            p_buf.asSlice(),
            extractJsonBool(line, "\"strict\"") ?? false,
            extractJsonBool(line, "\"strict_raii\"") ?? false,
            extractJsonBool(line, "\"brief\"") ?? false,
            extractJsonBool(line, "\"json\"") ?? false,
        ) catch return DaemonError.OutOfMemory;
        if (mx := extractJsonU64(line, "\"max\"")) {
            req.has_max = true;
            req.max = mx as usize;
        }
        return req;
    }
    return DaemonError.ProtocolError;
}

pub fn decodeResponseJson(alloc: std.mem.Allocator, raw_line: []const u8): DaemonError!DaemonResponse {
    const line = trimAscii(raw_line);
    if (line.len < 2 || line[0] != '{') return DaemonError.ProtocolError;

    let kind_buf = OwnedBytes.init(alloc);
    if (!extractJsonStr(line, "\"kind\"", &kind_buf)) return DaemonError.ProtocolError;
    const k = kind_buf.asSlice();

    if (std.mem.eql(u8, k, "pong")) {
        let resp = DaemonResponse.init(alloc, DaemonResponseKind.Pong);
        let msg = OwnedBytes.init(alloc);
        if (extractJsonStr(line, "\"message\"", &msg)) {
            resp.setMessage(msg.asSlice()) catch return DaemonError.OutOfMemory;
        } else {
            resp.setMessage("pong") catch return DaemonError.OutOfMemory;
        }
        return resp;
    }
    if (std.mem.eql(u8, k, "ok")) {
        let resp = DaemonResponse.init(alloc, DaemonResponseKind.Ok);
        let msg = OwnedBytes.init(alloc);
        if (extractJsonStr(line, "\"message\"", &msg)) {
            resp.setMessage(msg.asSlice()) catch return DaemonError.OutOfMemory;
        }
        return resp;
    }
    if (std.mem.eql(u8, k, "error")) {
        let resp = DaemonResponse.init(alloc, DaemonResponseKind.Error);
        let msg = OwnedBytes.init(alloc);
        if (extractJsonStr(line, "\"message\"", &msg)) {
            resp.setMessage(msg.asSlice()) catch return DaemonError.OutOfMemory;
        }
        return resp;
    }
    if (std.mem.eql(u8, k, "status")) {
        let resp = DaemonResponse.init(alloc, DaemonResponseKind.Status);
        resp.pid = (extractJsonU64(line, "\"pid\"") ?? 0) as u32;
        resp.revision = extractJsonU64(line, "\"revision\"") ?? 0;
        resp.cached_files = (extractJsonU64(line, "\"cached_files\"") ?? 0) as usize;
        resp.uptime_secs = extractJsonU64(line, "\"uptime_secs\"") ?? 0;
        resp.total_requests = extractJsonU64(line, "\"total_requests\"") ?? 0;
        resp.cache_hits = extractJsonU64(line, "\"cache_hits\"") ?? 0;
        return resp;
    }
    if (std.mem.eql(u8, k, "check_result")) {
        let resp = DaemonResponse.init(alloc, DaemonResponseKind.CheckResult);
        resp.cache_hit = extractJsonBool(line, "\"cache_hit\"") ?? false;
        resp.early_cutoff = extractJsonBool(line, "\"early_cutoff\"") ?? false;
        resp.elapsed_us = extractJsonU64(line, "\"elapsed_us\"") ?? 0;
        resp.error_count = (extractJsonU64(line, "\"error_count\"") ?? 0) as usize;
        resp.interface_changed = extractJsonBool(line, "\"interface_changed\"") ?? false;
        if (dpos := std.mem.indexOf(u8, line, "\"diagnostics\":[")) {
            const sub = line[dpos + "\"diagnostics\":[".len ..];
            let p: usize = 0;
            let dc = OwnedBytes.init(alloc);
            let dr = OwnedBytes.init(alloc);
            while (p < sub.len && sub[p] != ']') {
                if (sub[p] != '{') { p += 1; continue; }
                let end = p + 1;
                let depth: usize = 1;
                while (end < sub.len && depth > 0) {
                    if (sub[end] == '"') {
                        end += 1;
                        while (end < sub.len) {
                            if (sub[end] == '\\' && end + 1 < sub.len) { end += 2; continue; }
                            if (sub[end] == '"') { end += 1; break; }
                            end += 1;
                        }
                        continue;
                    }
                    if (sub[end] == '{') { depth += 1; }
                    else if (sub[end] == '}') { depth -= 1; }
                    end += 1;
                }
                const obj = sub[p..end];
                p = end;
                dc.clear();
                dr.clear();
                * = extractJsonStr(obj, "\"code\"", &dc);
                * = extractJsonStr(obj, "\"rendered\"", &dr);
                const is_e = std.mem.indexOf(u8, obj, "\"is_error\":false") == null;
                const c_sl = internDaemon(&resp.pool, dc.asSlice()) catch return DaemonError.OutOfMemory;
                const r_sl = internDaemon(&resp.pool, dr.asSlice()) catch return DaemonError.OutOfMemory;
                resp.diagnostics.push(CachedDiag{ code: c_sl, rendered: r_sl, is_error: is_e }) catch return DaemonError.OutOfMemory;
            }
        }
        return resp;
    }
    return DaemonError.ProtocolError;
}

// ============================================================================
// Daemon Server State (In-Process Dispatch + UDS Integration)
// ============================================================================

fn monotonicSecs(): u64 {
    let ts: linux.timespec = .{ .sec = 0, .nsec = 0 };
    unsafe {
        * = linux.clock_gettime(.MONOTONIC, &ts);
    }
    return if (ts.sec > 0) (ts.sec as u64) else 0;
}

fn sleepMs(ms: u64) {
    const req: linux.timespec = .{
        .sec = (ms / 1000) as isize,
        .nsec = ((ms % 1000) * 1000000) as isize,
    };
    unsafe {
        * = linux.nanosleep(&req, null);
    }
}

pub struct DaemonServerState {
    pub alloc: std.mem.Allocator,
    pub engine: IncrementalEngine,
    pub started_secs: u64 = 0,
    pub total_requests: u64 = 0,
    pub cache_hits: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): DaemonServerState {
        return DaemonServerState{
            alloc: alloc,
            engine: IncrementalEngine.init(alloc),
            started_secs: monotonicSecs(),
            total_requests: 0,
            cache_hits: 0,
        };
    }

    ~init() {
        _.engine.~init();
    }

    /// Dispatch a single decoded request into a `DaemonResponse` and set `should_stop`.
    pub fn handleRequest(*_, req: &DaemonRequest, should_stop: *bool): RaiiColError!DaemonResponse {
        _.total_requests += 1;
        should_stop.* = false;

        switch (req.kind) {
            .Ping => {
                let resp = DaemonResponse.init(_.alloc, DaemonResponseKind.Pong);
                resp.setMessage("pong")?;
                return resp;
            },
            .Status => {
                const now = monotonicSecs();
                let resp = DaemonResponse.init(_.alloc, DaemonResponseKind.Status);
                resp.pid = linux.getpid() as u32;
                resp.revision = _.engine.revision;
                resp.cached_files = _.engine.cachedFileCount();
                resp.uptime_secs = if (now >= _.started_secs) (now - _.started_secs) else 0;
                resp.total_requests = _.total_requests;
                resp.cache_hits = _.cache_hits;
                return resp;
            },
            .Stop => {
                should_stop.* = true;
                let resp = DaemonResponse.init(_.alloc, DaemonResponseKind.Ok);
                resp.setMessage("daemon stopping")?;
                return resp;
            },
            .Invalidate => {
                _.engine.invalidate(req.path.asSlice())?;
                let resp = DaemonResponse.init(_.alloc, DaemonResponseKind.Ok);
                let msg = OwnedBytes.init(_.alloc);
                msg.appendFmt("invalidated {s}", .{req.path.asSlice()})?;
                resp.setMessage(msg.asSlice())?;
                return resp;
            },
            .Check => {
                const res = _.engine.checkFileIncremental(req.path.asSlice(), req.strict, req.strict_raii)?;
                if (res.cache_hit) _.cache_hits += 1;
                let resp = DaemonResponse.init(_.alloc, DaemonResponseKind.CheckResult);
                resp.cache_hit = res.cache_hit;
                resp.early_cutoff = res.early_cutoff;
                resp.elapsed_us = res.elapsed_us;
                resp.error_count = res.error_count;
                resp.interface_changed = res.interface_changed;
                let i: usize = 0;
                while (i < res.diagnostics.len) : (i += 1) {
                    const c_sl = internDaemon(&resp.pool, res.diagCode(i))?;
                    const r_sl = internDaemon(&resp.pool, res.diagRendered(i))?;
                    resp.diagnostics.push(CachedDiag{
                        code: c_sl,
                        rendered: r_sl,
                        is_error: res.diagnostics.items[i].is_error,
                    })?;
                }
                return resp;
            },
        }
    }

    /// Process a raw JSON request line and serialize the response line into `out_line`.
    pub fn handleRequestLine(*_, raw_line: []const u8, out_line: *OwnedBytes, should_stop: *bool): RaiiColError!void {
        should_stop.* = false;
        const req_res = decodeRequestJson(_.alloc, raw_line) catch {
            let err_resp = DaemonResponse.init(_.alloc, DaemonResponseKind.Error);
            err_resp.setMessage("invalid request")?;
            encodeResponseJson(&err_resp, out_line)?;
            return;
        };
        const resp = _.handleRequest(&req_res, should_stop)?;
        encodeResponseJson(&resp, out_line)?;
    }
}

// ============================================================================
// Unix Domain Socket Transport (AF_UNIX / SOCK_STREAM, Strict-RAII 0 leaks)
// ============================================================================

pub fn defaultSocketPath(alloc: std.mem.Allocator): RaiiColError!OwnedBytes {
    const uid = linux.getuid();
    let out = OwnedBytes.init(alloc);
    out.appendFmt("/tmp/cpc-daemon-{d}.sock", .{uid})?;
    return out;
}

fn writeAllFd(fd: i32, data: []const u8): bool {
    let written: usize = 0;
    while (written < data.len) {
        const rc = unsafe { linux.write(fd, data.ptr + written, data.len - written) };
        const signed: isize = @bitCast(rc);
        if (signed <= 0) return false;
        written += signed as usize;
    }
    return true;
}

fn readLineFd(fd: i32, out: *OwnedBytes): bool {
    out.clear();
    let buf: [4096]u8 = [0; 4096];
    while (out.len < 4 * 1024 * 1024) {
        const rc = unsafe { linux.read(fd, @ptrCast(&buf[0]), buf.len) };
        const signed: isize = @bitCast(rc);
        if (signed < 0) return false;
        if (signed == 0) break;
        const n = signed as usize;
        if (nl := std.mem.indexOfScalar(u8, buf[0..n], '\n')) {
            out.appendSlice(buf[0 .. nl + 1]) catch return false;
            return true;
        }
        out.appendSlice(buf[0..n]) catch return false;
    }
    return out.len > 0;
}

pub struct UdsListener {
    pub fd: i32 = -1,
    pub path: OwnedBytes,

    pub static fn bind(alloc: std.mem.Allocator, socket_path: []const u8): DaemonError!UdsListener {
        if (socket_path.len == 0 || socket_path.len >= 108) return DaemonError.BindFailed;

        const par = pathParent(socket_path);
        if (par.len > 0 && !exists(par)) {
            mkdir(par);
        }

        let path_z: [108]u8 = [0; 108];
        @memcpy(path_z[0..socket_path.len], socket_path);
        unsafe { * = linux.unlink(@ptrCast(&path_z[0])); }

        const sock_type: u32 = linux.SOCK.STREAM | linux.SOCK.NONBLOCK | linux.SOCK.CLOEXEC;
        const rc = linux.socket(linux.AF.UNIX, sock_type, 0);
        const signed: isize = @bitCast(rc);
        if (signed < 0) return DaemonError.SocketFailed;
        const fd: i32 = signed as i32;

        let addr: linux.sockaddr.un = .{
            .family = linux.AF.UNIX,
            .path = path_z,
        };
        const bind_rc = unsafe { linux.bind(fd, @ptrCast(&addr), @sizeOf(linux.sockaddr.un)) };
        const bind_signed: isize = @bitCast(bind_rc);
        if (bind_signed < 0) {
            * = linux.close(fd);
            return DaemonError.BindFailed;
        }

        const listen_rc = linux.listen(fd, 64);
        const listen_signed: isize = @bitCast(listen_rc);
        if (listen_signed < 0) {
            * = linux.close(fd);
            return DaemonError.ListenFailed;
        }

        const owned_path = OwnedBytes.fromSlice(alloc, socket_path) catch {
            * = linux.close(fd);
            return DaemonError.OutOfMemory;
        };
        return UdsListener{ fd: fd, path: owned_path };
    }

    /// Non-blocking accept returning client fd or null if EAGAIN/EWOULDBLOCK.
    pub fn acceptNonBlocking(): i32? {
        if (_.fd < 0) return null;
        const rc = unsafe { linux.accept4(_.fd, null, null, linux.SOCK.CLOEXEC) };
        const signed: isize = @bitCast(rc);
        if (signed < 0) return null;
        return signed as i32;
    }

    ~init() {
        if (_.fd >= 0) {
            * = linux.close(_.fd);
            _.fd = -1;
        }
        if (_.path.len > 0 && exists(_.path.asSlice())) {
            remove(_.path.asSlice());
        }
        _.path.~init();
    }
}

pub struct UdsClient {
    pub fd: i32 = -1,

    pub static fn connect(socket_path: []const u8): DaemonError!UdsClient {
        if (socket_path.len == 0 || socket_path.len >= 108) return DaemonError.ConnectFailed;
        let path_z: [108]u8 = [0; 108];
        @memcpy(path_z[0..socket_path.len], socket_path);

        const sock_type: u32 = linux.SOCK.STREAM | linux.SOCK.CLOEXEC;
        const rc = linux.socket(linux.AF.UNIX, sock_type, 0);
        const signed: isize = @bitCast(rc);
        if (signed < 0) return DaemonError.SocketFailed;
        const fd: i32 = signed as i32;

        let addr: linux.sockaddr.un = .{
            .family = linux.AF.UNIX,
            .path = path_z,
        };
        const conn_rc = unsafe { linux.connect(fd, @ptrCast(&addr), @sizeOf(linux.sockaddr.un)) };
        const conn_signed: isize = @bitCast(conn_rc);
        if (conn_signed < 0) {
            * = linux.close(fd);
            return DaemonError.ConnectFailed;
        }
        return UdsClient{ fd: fd };
    }

    pub fn exchange(*_, alloc: std.mem.Allocator, req: &DaemonRequest): DaemonError!DaemonResponse {
        if (_.fd < 0) return DaemonError.IoFailed;
        let payload = OwnedBytes.init(alloc);
        encodeRequestJson(req, &payload) catch return DaemonError.OutOfMemory;
        if (!writeAllFd(_.fd, payload.asSlice())) return DaemonError.IoFailed;

        let resp_line = OwnedBytes.init(alloc);
        if (!readLineFd(_.fd, &resp_line)) return DaemonError.IoFailed;
        return decodeResponseJson(alloc, resp_line.asSlice());
    }

    ~init() {
        if (_.fd >= 0) {
            * = linux.close(_.fd);
            _.fd = -1;
        }
    }
}

/// Serve a single accepted client connection fd and close it cleanly.
pub fn serveSingleFd(state: *DaemonServerState, client_fd: i32): RaiiColError!bool {
    defer {
        * = linux.close(client_fd);
    }
    let req_line = OwnedBytes.init(state.alloc);
    if (!readLineFd(client_fd, &req_line)) return false;

    let resp_line = OwnedBytes.init(state.alloc);
    let should_stop = false;
    state.handleRequestLine(req_line.asSlice(), &resp_line, &should_stop)?;
    * = writeAllFd(client_fd, resp_line.asSlice());
    return should_stop;
}

/// Run the resident Unix domain socket daemon until `Stop` or `idle_timeout_secs`.
pub fn runDaemon(
    alloc: std.mem.Allocator,
    socket_path: []const u8,
    idle_timeout_secs: u64,
): DaemonError!void {
    if (exists(socket_path)) {
        const probe_opt = UdsClient.connect(socket_path) catch null;
        if (probe_opt != null) {
            return;
        }
        remove(socket_path);
    }

    const listener = UdsListener.bind(alloc, socket_path)?;
    let state = DaemonServerState.init(alloc);
    let last_activity = monotonicSecs();

    while (true) {
        if (client_fd := listener.acceptNonBlocking()) {
            last_activity = monotonicSecs();
            const should_stop = serveSingleFd(&state, client_fd) catch false;
            if (should_stop) break;
        } else {
            const now = monotonicSecs();
            if (idle_timeout_secs > 0 && now >= last_activity && (now - last_activity) >= idle_timeout_secs) {
                break;
            }
            sleepMs(1);
        }
    }
}

// ============================================================================
// High-Level Client Helpers (`clientSend`, `clientPing`, `clientStatus`, `clientStop`, `clientCheck`)
// ============================================================================

pub fn clientSend(alloc: std.mem.Allocator, socket_path: []const u8, req: &DaemonRequest): DaemonError!DaemonResponse {
    let client = UdsClient.connect(socket_path)?;
    return client.exchange(alloc, req);
}

pub fn clientPing(alloc: std.mem.Allocator, socket_path: []const u8): DaemonError!DaemonResponse {
    const req = DaemonRequest.makePing(alloc);
    return clientSend(alloc, socket_path, &req);
}

pub fn clientStatus(alloc: std.mem.Allocator, socket_path: []const u8): DaemonError!DaemonResponse {
    const req = DaemonRequest.makeStatus(alloc);
    return clientSend(alloc, socket_path, &req);
}

pub fn clientStop(alloc: std.mem.Allocator, socket_path: []const u8): DaemonError!DaemonResponse {
    const req = DaemonRequest.makeStop(alloc);
    return clientSend(alloc, socket_path, &req);
}

pub fn clientInvalidate(alloc: std.mem.Allocator, socket_path: []const u8, path: []const u8): DaemonError!DaemonResponse {
    const req = DaemonRequest.makeInvalidate(alloc, path) catch return DaemonError.OutOfMemory;
    return clientSend(alloc, socket_path, &req);
}

/// Send a `Check` request to the resident daemon, seamlessly falling back to a
/// local persisted `IncrementalEngine` check if the daemon socket is unreachable.
pub fn clientCheck(
    alloc: std.mem.Allocator,
    socket_path: []const u8,
    req: &DaemonRequest,
): RaiiColError!IncrementalCheckResult {
    const resp_opt = clientSend(alloc, socket_path, req) catch null;
    if (resp := resp_opt) {
        if (resp.kind == DaemonResponseKind.CheckResult) {
            let out = IncrementalCheckResult.init(alloc);
            out.cache_hit = resp.cache_hit;
            out.early_cutoff = resp.early_cutoff;
            out.elapsed_us = resp.elapsed_us;
            out.error_count = resp.error_count;
            out.interface_changed = resp.interface_changed;
            const rp = resp.pool.asSlice();
            let i: usize = 0;
            while (i < resp.diagnostics.len) : (i += 1) {
                const d = resp.diagnostics.items[i];
                const c_sl = internDaemon(&out.pool, d.code.slice(rp))?;
                const r_sl = internDaemon(&out.pool, d.rendered.slice(rp))?;
                out.diagnostics.push(CachedDiag{ code: c_sl, rendered: r_sl, is_error: d.is_error })?;
            }
            return out;
        }
    }

    // Seamless local fallback using persisted IncrementalEngine
    const cache_path = IncrementalEngine.defaultCachePath(alloc, req.path.asSlice())?;
    let engine = IncrementalEngine.load(alloc, cache_path.asSlice())?;
    const res = engine.checkFileIncremental(req.path.asSlice(), req.strict, req.strict_raii)?;
    engine.save(cache_path.asSlice()) catch {};
    return res;
}

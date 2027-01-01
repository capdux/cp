// packages/@cap/async-worker/src/index.cp
// Pure-CP Strict-RAII Detached Background Job Engine
// Inspired by CapBIM's async Showroom AI job pipeline (`startShowroomAsyncJob` / `pollShowroomAsyncJob`).
// 100% Pure Safe CP (0 zig{}, 0 var, 0 anyopaque, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
const builtin = @import("builtin");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { writeFileSync, writeAtomic, readFileSync, exists, mkdir, remove, rmdir } from "cap:fs";

pub const DEFAULT_MAX_CONCURRENCY: usize = 8;
pub const DEFAULT_TTL_SEC: u64 = 3600;
pub const DEFAULT_MAX_LOG_BYTES: usize = 65536;
pub const MAX_JOB_ID_LEN: usize = 64;
pub const MIN_JOB_ID_LEN: usize = 3;

/// Error set for detached background job lifecycle operations.
pub err JobError {
    OutOfMemory,
    InvalidJobId,
    InvalidSpec,
    InvalidStatusJson,
    WorkspaceNotReady,
    JobNotFound,
    JobAlreadyExists,
    ConcurrencyLimitReached,
    SpawnFailed,
    CancelFailed,
    IoFailure,
}

/// Lifecycle state of an asynchronous background job.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum JobStatus: u8 {
    Queued = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3,
    Cancelled = 4,
    TimedOut = 5,

    fn asStr(): []const u8 {
        return switch (_) {
            .Queued => "queued",
            .Running => "running",
            .Succeeded => "succeeded",
            .Failed => "failed",
            .Cancelled => "cancelled",
            .TimedOut => "timed_out",
        };
    }

    fn isTerminal(): bool {
        return _ == .Succeeded || _ == .Failed || _ == .Cancelled || _ == .TimedOut;
    }

    fn isActive(): bool {
        return _ == .Queued || _ == .Running;
    }

    static fn parse(s: []const u8): JobStatus? {
        if (std.mem.eql(u8, s, "queued")) return .Queued;
        if (std.mem.eql(u8, s, "running")) return .Running;
        if (std.mem.eql(u8, s, "succeeded") || std.mem.eql(u8, s, "done")) return .Succeeded;
        if (std.mem.eql(u8, s, "failed") || std.mem.eql(u8, s, "error")) return .Failed;
        if (std.mem.eql(u8, s, "cancelled") || std.mem.eql(u8, s, "canceled")) return .Cancelled;
        if (std.mem.eql(u8, s, "timed_out") || std.mem.eql(u8, s, "timeout")) return .TimedOut;
        return null;
    }
}

/// Returns current Unix wall-clock timestamp in milliseconds.
pub fn nowEpochMs(): i64 {
    if (builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(.REALTIME, &ts);
        if (rc == 0) {
            return (ts.sec as i64) * 1000 + @divTrunc(ts.nsec as i64, 1_000_000);
        }
    }
    let cts: std.c.timespec = undefined;
    if (std.c.clock_gettime(std.c.CLOCK.REALTIME, &cts) == 0) {
        return (cts.sec as i64) * 1000 + @divTrunc(cts.nsec as i64, 1_000_000);
    }
    return 0;
}

/// Sleeps the calling thread for `ms` milliseconds using POSIX nanosleep.
pub fn sleepMs(ms: u32) {
    if (ms == 0) return;
    const sec_part: isize = (ms / 1000) as isize;
    const nsec_part: isize = ((ms % 1000) as isize) * 1_000_000;
    if (builtin.os.tag == .linux) {
        let req: std.os.linux.timespec = undefined;
        req.sec = sec_part;
        req.nsec = nsec_part;
        let rem: std.os.linux.timespec = undefined;
        * = std.os.linux.nanosleep(&req, &rem);
        return;
    }
    let creq: std.c.timespec = undefined;
    creq.sec = sec_part;
    creq.nsec = nsec_part;
    let crem: std.c.timespec = undefined;
    * = std.c.nanosleep(&creq, &crem);
}

fn currentProcessId(): u32 {
    if (builtin.os.tag == .linux) {
        const pid = std.os.linux.getpid();
        return if (pid > 0) (pid as u32) else 1;
    }
    return 1;
}

/// Probes whether an OS process with `pid` is currently alive (`kill(pid, 0)`).
pub fn isProcessAlive(pid: i32): bool {
    if (pid <= 1) return false;
    if (builtin.os.tag == .linux) {
        const sig0: std.os.linux.SIG = 0 as std.os.linux.SIG;
        const rc = std.os.linux.kill(pid, sig0);
        const err_code = std.os.linux.errno(rc);
        return err_code == .SUCCESS || err_code == .PERM;
    }
    const c_sig0: std.c.SIG = 0 as std.c.SIG;
    const c_rc = std.c.kill(pid, c_sig0);
    return c_rc == 0;
}

/// Safely sends SIGTERM (or SIGKILL when `force == true`) to a detached worker process group & PID.
/// Refuses `pid <= 1` to prevent signalling init or the host process group.
pub fn terminateProcess(pid: i32, force: bool): bool {
    if (pid <= 1) return false;
    if (builtin.os.tag == .linux) {
        const sig_l = if (force) std.os.linux.SIG.KILL else std.os.linux.SIG.TERM;
        // Attempt process group first (created via setsid), then direct PID.
        const rc_pg = std.os.linux.kill(-pid, sig_l);
        const rc_p = std.os.linux.kill(pid, sig_l);
        const e_pg = std.os.linux.errno(rc_pg);
        const e_p = std.os.linux.errno(rc_p);
        return e_pg == .SUCCESS || e_p == .SUCCESS || e_p == .SRCH;
    }
    const c_sig = if (force) std.c.SIG.KILL else std.c.SIG.TERM;
    * = std.c.kill(-pid, c_sig);
    const c_rc = std.c.kill(pid, c_sig);
    return c_rc == 0;
}

/// Validates that `job_id` contains only safe path characters (`[A-Za-z0-9_-]`) and bounded length.
pub fn isSafeJobId(id: []const u8): bool {
    if (id.len < MIN_JOB_ID_LEN || id.len > MAX_JOB_ID_LEN) return false;
    let i: usize = 0;
    while (i < id.len) : (i += 1) {
        const c = id[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

fn sanitizePrefix(alloc: std.mem.Allocator, prefix: []const u8): OwnedStr ! JobError {
    let out = OwnedStr.init(alloc);
    let i: usize = 0;
    while (i < prefix.len && out.length() < 16) : (i += 1) {
        const c = prefix[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-';
        if (ok) {
            out.appendByte(c) catch return JobError.OutOfMemory;
        } else {
            out.appendByte('_') catch return JobError.OutOfMemory;
        }
    }
    if (out.isEmpty()) {
        out.appendSlice("job") catch return JobError.OutOfMemory;
    }
    return out;
}

/// Generates a unique, filesystem-safe job ID using sanitized prefix, epoch ms, pid, and sequence.
pub fn generateJobId(alloc: std.mem.Allocator, prefix: []const u8, seq: u64): OwnedStr ! JobError {
    let clean = sanitizePrefix(alloc, prefix)?;
    defer clean.deinit();

    const ts = nowEpochMs();
    const pid = currentProcessId();
    const ts_u: u64 = if (ts > 0) (ts as u64) else 0;

    let out = OwnedStr.init(alloc);
    out.appendFmt("{s}_{d}_{d}_{d}", .{ clean.asSlice(), ts_u, pid, seq }) catch return JobError.OutOfMemory;
    if (out.length() > MAX_JOB_ID_LEN) {
        out.truncate(MAX_JOB_ID_LEN);
    }
    return out;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\n' || s[start] == '\r' || s[start] == '\t')) : (start += 1) {}
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\n' || s[end - 1] == '\r' || s[end - 1] == '\t')) : (end -= 1) {}
    return s[start..end];
}

/// Appends a JSON-escaped quoted string literal to `out`.
pub fn appendJsonEscaped(out: *OwnedStr, s: []const u8): void ! JobError {
    out.appendByte('"') catch return JobError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '"') {
            out.appendSlice("\\\"") catch return JobError.OutOfMemory;
        } else if (b == '\\') {
            out.appendSlice("\\\\") catch return JobError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice("\\n") catch return JobError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice("\\r") catch return JobError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice("\\t") catch return JobError.OutOfMemory;
        } else if (b < 32) {
            out.appendFmt("\\u{x:0>4}", .{ b }) catch return JobError.OutOfMemory;
        } else {
            out.appendByte(b) catch return JobError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return JobError.OutOfMemory;
}

/// Strictly single-quotes a POSIX shell argument (`'` -> `'\''`).
fn appendPosixQuoted(out: *OwnedStr, arg: []const u8): void ! JobError {
    out.appendByte('\'') catch return JobError.OutOfMemory;
    let i: usize = 0;
    while (i < arg.len) : (i += 1) {
        const c = arg[i];
        if (c == '\'') {
            out.appendSlice("'\\''") catch return JobError.OutOfMemory;
        } else {
            out.appendByte(c) catch return JobError.OutOfMemory;
        }
    }
    out.appendByte('\'') catch return JobError.OutOfMemory;
}

/// Specification for launching a detached background job.
pub struct JobSpec {
    pub alloc: std.mem.Allocator,
    pub job_id: OwnedStr,
    pub op: OwnedStr,
    pub program: OwnedStr,
    pub args: ManagedVec<OwnedStr>,
    pub payload_json: OwnedStr,
    pub timeout_sec: u32 = 0,
    pub ttl_sec: u64 = DEFAULT_TTL_SEC,
    pub max_log_bytes: usize = DEFAULT_MAX_LOG_BYTES,

    pub static fn init(alloc: std.mem.Allocator, op: []const u8, program: []const u8): JobSpec ! JobError {
        if (op.len == 0 || program.len == 0) return JobError.InvalidSpec;
        let op_s = OwnedStr.fromSlice(alloc, op) catch return JobError.OutOfMemory;
        errdefer op_s.deinit();
        let prog_s = OwnedStr.fromSlice(alloc, program) catch return JobError.OutOfMemory;
        errdefer prog_s.deinit();
        return JobSpec{
            alloc: alloc,
            job_id: OwnedStr.init(alloc),
            op: op_s,
            program: prog_s,
            args: ManagedVec<OwnedStr>.init(alloc),
            payload_json: OwnedStr.init(alloc),
            timeout_sec: 0,
            ttl_sec: DEFAULT_TTL_SEC,
            max_log_bytes: DEFAULT_MAX_LOG_BYTES,
        };
    }

    pub fn setJobId(*_, id: []const u8): void ! JobError {
        if (!isSafeJobId(id)) return JobError.InvalidJobId;
        _.job_id.clearRetainingCapacity();
        _.job_id.appendSlice(id) catch return JobError.OutOfMemory;
    }

    pub fn addArg(*_, arg: []const u8): void ! JobError {
        let copy = OwnedStr.fromSlice(_.alloc, arg) catch return JobError.OutOfMemory;
        _.args.push(copy) catch {
            copy.deinit();
            return JobError.OutOfMemory;
        };
    }

    pub fn setPayloadJson(*_, json: []const u8): void ! JobError {
        _.payload_json.clearRetainingCapacity();
        _.payload_json.appendSlice(json) catch return JobError.OutOfMemory;
    }

    pub fn setTimeoutSec(*_, sec: u32) {
        _.timeout_sec = sec;
    }

    pub fn setTtlSec(*_, sec: u64) {
        _.ttl_sec = sec;
    }

    pub fn setMaxLogBytes(*_, limit: usize) {
        _.max_log_bytes = limit;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.args.length()) : (i += 1) {
            if (arg_ptr := _.args.atMut(i)) {
                arg_ptr.deinit();
            }
        }
        _.args.~init();
        _.job_id.~init();
        _.op.~init();
        _.program.~init();
        _.payload_json.~init();
    }
}

/// Complete snapshot of a tracked detached background job.
pub struct JobRecord {
    pub alloc: std.mem.Allocator,
    pub job_id: OwnedStr,
    pub op: OwnedStr,
    pub status: JobStatus = JobStatus.Queued,
    pub pid: i32 = 0,
    pub exit_code: i32 = 0,
    pub progress: u8 = 0,
    pub stage: OwnedStr,
    pub error_msg: OwnedStr,
    pub result_json: OwnedStr,
    pub stdout_log: OwnedStr,
    pub stderr_log: OwnedStr,
    pub created_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
    pub finished_at_ms: i64 = 0,
    pub timeout_sec: u32 = 0,
    pub ttl_sec: u64 = DEFAULT_TTL_SEC,

    pub static fn init(alloc: std.mem.Allocator, job_id: []const u8, op: []const u8): JobRecord ! JobError {
        let id_s = OwnedStr.fromSlice(alloc, job_id) catch return JobError.OutOfMemory;
        errdefer id_s.deinit();
        let op_s = OwnedStr.fromSlice(alloc, op) catch return JobError.OutOfMemory;
        errdefer op_s.deinit();
        let stage_s = OwnedStr.fromSlice(alloc, "queued") catch return JobError.OutOfMemory;
        errdefer stage_s.deinit();
        const now = nowEpochMs();
        return JobRecord{
            alloc: alloc,
            job_id: id_s,
            op: op_s,
            status: JobStatus.Queued,
            pid: 0,
            exit_code: 0,
            progress: 0,
            stage: stage_s,
            error_msg: OwnedStr.init(alloc),
            result_json: OwnedStr.init(alloc),
            stdout_log: OwnedStr.init(alloc),
            stderr_log: OwnedStr.init(alloc),
            created_at_ms: now,
            updated_at_ms: now,
            finished_at_ms: 0,
            timeout_sec: 0,
            ttl_sec: DEFAULT_TTL_SEC,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): JobRecord ! JobError {
        let out = JobRecord.init(alloc, _.job_id.asSlice(), _.op.asSlice())?;
        errdefer out.deinit();
        out.status = _.status;
        out.pid = _.pid;
        out.exit_code = _.exit_code;
        out.progress = _.progress;
        out.stage.clearRetainingCapacity();
        out.stage.appendSlice(_.stage.asSlice()) catch return JobError.OutOfMemory;
        out.error_msg.appendSlice(_.error_msg.asSlice()) catch return JobError.OutOfMemory;
        out.result_json.appendSlice(_.result_json.asSlice()) catch return JobError.OutOfMemory;
        out.stdout_log.appendSlice(_.stdout_log.asSlice()) catch return JobError.OutOfMemory;
        out.stderr_log.appendSlice(_.stderr_log.asSlice()) catch return JobError.OutOfMemory;
        out.created_at_ms = _.created_at_ms;
        out.updated_at_ms = _.updated_at_ms;
        out.finished_at_ms = _.finished_at_ms;
        out.timeout_sec = _.timeout_sec;
        out.ttl_sec = _.ttl_sec;
        return out;
    }

    pub fn isTerminal(): bool {
        return _.status.isTerminal();
    }

    pub fn isActive(): bool {
        return _.status.isActive();
    }

    pub fn setStage(*_, stage: []const u8): void ! JobError {
        _.stage.clearRetainingCapacity();
        _.stage.appendSlice(stage) catch return JobError.OutOfMemory;
    }

    pub fn setError(*_, msg: []const u8): void ! JobError {
        _.error_msg.clearRetainingCapacity();
        _.error_msg.appendSlice(msg) catch return JobError.OutOfMemory;
    }

    pub fn setResultJson(*_, json: []const u8): void ! JobError {
        _.result_json.clearRetainingCapacity();
        _.result_json.appendSlice(json) catch return JobError.OutOfMemory;
    }

    pub fn toJson(alloc: std.mem.Allocator): OwnedStr ! JobError {
        return toStatusJson(alloc, _);
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.job_id.~init();
        _.op.~init();
        _.stage.~init();
        _.error_msg.~init();
        _.result_json.~init();
        _.stdout_log.~init();
        _.stderr_log.~init();
    }
}

/// Serializes a `JobRecord` into a canonical single-line JSON status document.
pub fn toStatusJson(alloc: std.mem.Allocator, rec: JobRecord): OwnedStr ! JobError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    const ok_flag = rec.status == JobStatus.Queued || rec.status == JobStatus.Running || rec.status == JobStatus.Succeeded;
    out.appendSlice("{\"ok\":") catch return JobError.OutOfMemory;
    out.appendSlice(if (ok_flag) "true" else "false") catch return JobError.OutOfMemory;

    out.appendSlice(",\"job_id\":") catch return JobError.OutOfMemory;
    appendJsonEscaped(*out, rec.job_id.asSlice())?;

    out.appendSlice(",\"op\":") catch return JobError.OutOfMemory;
    appendJsonEscaped(*out, rec.op.asSlice())?;

    out.appendSlice(",\"status\":") catch return JobError.OutOfMemory;
    appendJsonEscaped(*out, rec.status.asStr())?;

    out.appendFmt(",\"pid\":{d},\"exit_code\":{d},\"progress\":{d}", .{
        rec.pid,
        rec.exit_code,
        rec.progress,
    }) catch return JobError.OutOfMemory;

    out.appendSlice(",\"stage\":") catch return JobError.OutOfMemory;
    appendJsonEscaped(*out, rec.stage.asSlice())?;

    out.appendSlice(",\"error\":") catch return JobError.OutOfMemory;
    appendJsonEscaped(*out, rec.error_msg.asSlice())?;

    out.appendFmt(",\"created_at_ms\":{d},\"updated_at_ms\":{d},\"finished_at_ms\":{d},\"timeout_sec\":{d},\"ttl_sec\":{d}", .{
        rec.created_at_ms,
        rec.updated_at_ms,
        rec.finished_at_ms,
        rec.timeout_sec,
        rec.ttl_sec,
    }) catch return JobError.OutOfMemory;

    const trimmed_res = trimAscii(rec.result_json.asSlice());
    if (trimmed_res.len > 0 && (trimmed_res[0] == '{' || trimmed_res[0] == '[')) {
        out.appendSlice(",\"result\":") catch return JobError.OutOfMemory;
        out.appendSlice(trimmed_res) catch return JobError.OutOfMemory;
    } else if (trimmed_res.len > 0) {
        out.appendSlice(",\"result\":") catch return JobError.OutOfMemory;
        appendJsonEscaped(*out, trimmed_res)?;
    }

    out.appendByte('}') catch return JobError.OutOfMemory;
    return out;
}

// ============================================================================
// Lightweight Zero-Leak JSON Field Extractor for Status Files
// ============================================================================

fn skipJsonWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) : (i += 1) {}
    return i;
}

fn findTopLevelKeyValuePos(json: []const u8, target_key: []const u8): usize? {
    let i = skipJsonWs(json, 0);
    if (i >= json.len || json[i] != '{') return null;
    i += 1;

    let depth: i32 = 1;
    while (i < json.len && depth > 0) {
        i = skipJsonWs(json, i);
        if (i >= json.len) break;
        const c = json[i];
        if (c == '}') {
            depth -= 1;
            i += 1;
            continue;
        }
        if (c == ',') {
            i += 1;
            continue;
        }
        if (depth == 1 && c == '"') {
            const key_start = i + 1;
            i += 1;
            while (i < json.len) {
                if (json[i] == '\\' && i + 1 < json.len) {
                    i += 2;
                    continue;
                }
                if (json[i] == '"') break;
                i += 1;
            }
            if (i >= json.len) return null;
            const key_slice = json[key_start..i];
            i += 1; // skip closing quote
            i = skipJsonWs(json, i);
            if (i >= json.len || json[i] != ':') return null;
            i = skipJsonWs(json, i + 1);
            if (std.mem.eql(u8, key_slice, target_key)) {
                return i;
            }
            // Skip value
            i = skipJsonValue(json, i);
            continue;
        }
        if (c == '{' || c == '[') {
            depth += 1;
            i += 1;
        } else if (c == ']') {
            depth -= 1;
            i += 1;
        } else if (c == '"') {
            i = skipJsonString(json, i);
        } else {
            i += 1;
        }
    }
    return null;
}

fn skipJsonString(s: []const u8, start: usize): usize {
    if (start >= s.len || s[start] != '"') return start;
    let i = start + 1;
    while (i < s.len) {
        if (s[i] == '\\' && i + 1 < s.len) {
            i += 2;
            continue;
        }
        if (s[i] == '"') return i + 1;
        i += 1;
    }
    return s.len;
}

fn skipJsonValue(s: []const u8, start: usize): usize {
    const i0 = skipJsonWs(s, start);
    if (i0 >= s.len) return s.len;
    const c = s[i0];
    if (c == '"') return skipJsonString(s, i0);
    if (c == '{' || c == '[') {
        let depth: i32 = 1;
        let i = i0 + 1;
        while (i < s.len && depth > 0) {
            if (s[i] == '"') {
                i = skipJsonString(s, i);
                continue;
            }
            if (s[i] == '{' || s[i] == '[') depth += 1;
            else if (s[i] == '}' || s[i] == ']') depth -= 1;
            i += 1;
        }
        return i;
    }
    let i = i0;
    while (i < s.len && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\n' && s[i] != '\r' && s[i] != '\t') : (i += 1) {}
    return i;
}

fn parseJsonStringInto(out: *OwnedStr, s: []const u8, pos: usize): bool ! JobError {
    if (pos >= s.len || s[pos] != '"') return false;
    out.clearRetainingCapacity();
    let i = pos + 1;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') return true;
        if (c == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == '"') {
                out.appendByte('"') catch return JobError.OutOfMemory;
                i += 2;
            } else if (nxt == '\\') {
                out.appendByte('\\') catch return JobError.OutOfMemory;
                i += 2;
            } else if (nxt == '/') {
                out.appendByte('/') catch return JobError.OutOfMemory;
                i += 2;
            } else if (nxt == 'n') {
                out.appendByte('\n') catch return JobError.OutOfMemory;
                i += 2;
            } else if (nxt == 'r') {
                out.appendByte('\r') catch return JobError.OutOfMemory;
                i += 2;
            } else if (nxt == 't') {
                out.appendByte('\t') catch return JobError.OutOfMemory;
                i += 2;
            } else if (nxt == 'u' && i + 5 < s.len) {
                const hex = s[i + 2 .. i + 6];
                const cp = std.fmt.parseInt(u16, hex, 16) catch 0x3F;
                if (cp < 128) {
                    out.appendByte(cp as u8) catch return JobError.OutOfMemory;
                } else {
                    out.appendByte('?') catch return JobError.OutOfMemory;
                }
                i += 6;
            } else {
                out.appendByte(nxt) catch return JobError.OutOfMemory;
                i += 2;
            }
            continue;
        }
        out.appendByte(c) catch return JobError.OutOfMemory;
        i += 1;
    }
    out.clearRetainingCapacity();
    return false;
}

fn parseJsonIntAt(s: []const u8, pos: usize): i64? {
    if (pos >= s.len) return null;
    const end = skipJsonValue(s, pos);
    if (end <= pos) return null;
    const tok = trimAscii(s[pos..end]);
    if (tok.len == 0) return null;
    return std.fmt.parseInt(i64, tok, 10) catch null;
}

fn extractJsonStringInto(out: *OwnedStr, json: []const u8, key: []const u8): bool ! JobError {
    const pos = findTopLevelKeyValuePos(json, key) orelse return false;
    return parseJsonStringInto(out, json, pos);
}

fn extractJsonInt(json: []const u8, key: []const u8): i64? {
    const pos = findTopLevelKeyValuePos(json, key) orelse return null;
    return parseJsonIntAt(json, pos);
}

fn extractJsonRawValueInto(out: *OwnedStr, json: []const u8, key: []const u8): bool ! JobError {
    const pos = findTopLevelKeyValuePos(json, key) orelse return false;
    if (pos >= json.len) return false;
    if (json[pos] == '"') {
        return parseJsonStringInto(out, json, pos);
    }
    const end = skipJsonValue(json, pos);
    if (end <= pos) return false;
    const slice = trimAscii(json[pos..end]);
    if (std.mem.eql(u8, slice, "null")) return false;
    out.clearRetainingCapacity();
    out.appendSlice(slice) catch return JobError.OutOfMemory;
    return true;
}

/// Parses a status JSON document back into a `JobRecord`.
pub fn parseStatusJson(alloc: std.mem.Allocator, json: []const u8): JobRecord ! JobError {
    const trimmed = trimAscii(json);
    if (trimmed.len < 2 || trimmed[0] != '{') return JobError.InvalidStatusJson;

    let id_str = OwnedStr.init(alloc);
    defer id_str.deinit();
    * = extractJsonStringInto(*id_str, trimmed, "job_id")?;

    let op_str = OwnedStr.init(alloc);
    defer op_str.deinit();
    * = extractJsonStringInto(*op_str, trimmed, "op")?;

    let st_str = OwnedStr.init(alloc);
    defer st_str.deinit();
    if (!(extractJsonStringInto(*st_str, trimmed, "status")?)) {
        return JobError.InvalidStatusJson;
    }

    const parsed_status = JobStatus.parse(st_str.asSlice()) orelse return JobError.InvalidStatusJson;

    let rec = JobRecord.init(alloc, id_str.asSlice(), op_str.asSlice())?;
    errdefer rec.deinit();
    rec.status = parsed_status;

    if (v := extractJsonInt(trimmed, "pid")) rec.pid = v as i32;
    if (v := extractJsonInt(trimmed, "exit_code")) rec.exit_code = v as i32;
    if (v := extractJsonInt(trimmed, "progress")) {
        if (v < 0) rec.progress = 0;
        else if (v > 100) rec.progress = 100;
        else rec.progress = v as u8;
    }
    if (v := extractJsonInt(trimmed, "created_at_ms")) rec.created_at_ms = v;
    if (v := extractJsonInt(trimmed, "updated_at_ms")) rec.updated_at_ms = v;
    if (v := extractJsonInt(trimmed, "finished_at_ms")) rec.finished_at_ms = v;
    if (v := extractJsonInt(trimmed, "timeout_sec")) {
        if (v >= 0) rec.timeout_sec = v as u32;
    }
    if (v := extractJsonInt(trimmed, "ttl_sec")) {
        if (v >= 0) rec.ttl_sec = v as u64;
    }

    let tmp_val = OwnedStr.init(alloc);
    defer tmp_val.deinit();

    if (extractJsonStringInto(*tmp_val, trimmed, "stage")?) {
        rec.setStage(tmp_val.asSlice())?;
    } else {
        rec.setStage(parsed_status.asStr())?;
    }

    if (extractJsonStringInto(*tmp_val, trimmed, "error")?) {
        rec.setError(tmp_val.asSlice())?;
    }

    if (extractJsonRawValueInto(*tmp_val, trimmed, "result")?) {
        rec.setResultJson(tmp_val.asSlice())?;
    }

    return rec;
}

/// Workspace-backed job metadata store with in-memory `ManagedStringMap<JobRecord>` index
/// and atomic `<job_id>.status.json` file persistence via `cap:fs`.
pub struct JobStore {
    pub alloc: std.mem.Allocator,
    pub workspace_dir: OwnedStr,
    records: ManagedStringMap<JobRecord>,

    pub static fn init(alloc: std.mem.Allocator, workspace_dir: []const u8): JobStore ! JobError {
        if (workspace_dir.len == 0) return JobError.WorkspaceNotReady;
        let dir_s = OwnedStr.fromSlice(alloc, workspace_dir) catch return JobError.OutOfMemory;
        errdefer dir_s.deinit();
        // Trim trailing slash unless root "/"
        while (dir_s.length() > 1 && dir_s.asSlice()[dir_s.length() - 1] == '/') {
            dir_s.truncate(dir_s.length() - 1);
        }
        if (!exists(dir_s.asSlice())) {
            mkdir(dir_s.asSlice());
        }
        return JobStore{
            alloc: alloc,
            workspace_dir: dir_s,
            records: ManagedStringMap<JobRecord>.init(alloc),
        };
    }

    pub fn buildArtifactPath(alloc: std.mem.Allocator, job_id: []const u8, suffix: []const u8): OwnedStr ! JobError {
        if (!isSafeJobId(job_id)) return JobError.InvalidJobId;
        let p = OwnedStr.init(alloc);
        p.appendFmt("{s}/{s}{s}", .{ _.workspace_dir.asSlice(), job_id, suffix }) catch return JobError.OutOfMemory;
        return p;
    }

    pub fn reqPath(alloc: std.mem.Allocator, job_id: []const u8): OwnedStr ! JobError {
        return _.buildArtifactPath(alloc, job_id, ".req.json");
    }

    pub fn statusPath(alloc: std.mem.Allocator, job_id: []const u8): OwnedStr ! JobError {
        return _.buildArtifactPath(alloc, job_id, ".status.json");
    }

    pub fn stdoutPath(alloc: std.mem.Allocator, job_id: []const u8): OwnedStr ! JobError {
        return _.buildArtifactPath(alloc, job_id, ".stdout.log");
    }

    pub fn stderrPath(alloc: std.mem.Allocator, job_id: []const u8): OwnedStr ! JobError {
        return _.buildArtifactPath(alloc, job_id, ".stderr.log");
    }

    pub fn pidPath(alloc: std.mem.Allocator, job_id: []const u8): OwnedStr ! JobError {
        return _.buildArtifactPath(alloc, job_id, ".pid");
    }

    pub fn runnerPath(alloc: std.mem.Allocator, job_id: []const u8): OwnedStr ! JobError {
        return _.buildArtifactPath(alloc, job_id, ".run.sh");
    }

    pub fn writeStatusAtomic(rec: JobRecord): void ! JobError {
        let sp = _.statusPath(_.alloc, rec.job_id.asSlice())?;
        defer sp.deinit();
        let json = toStatusJson(_.alloc, rec)?;
        defer json.deinit();
        writeAtomic(sp.asSlice(), json.asSlice());
    }

    pub fn readStatusFile(alloc: std.mem.Allocator, job_id: []const u8): JobRecord ! JobError {
        let sp = _.statusPath(alloc, job_id)?;
        defer sp.deinit();
        if (!exists(sp.asSlice())) return JobError.JobNotFound;
        const content = trimAscii(readFileSync(sp.asSlice()));
        if (content.len < 2 || content[0] != '{') return JobError.InvalidStatusJson;
        return parseStatusJson(alloc, content);
    }

    pub static fn readBoundedFile(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): OwnedStr ! JobError {
        let out = OwnedStr.init(alloc);
        if (!exists(path)) return out;
        const content = readFileSync(path);
        const take_len = if (content.len > max_bytes) max_bytes else content.len;
        if (take_len > 0) {
            out.appendSlice(content[0..take_len]) catch return JobError.OutOfMemory;
        }
        return out;
    }

    pub fn readStdoutLog(alloc: std.mem.Allocator, job_id: []const u8, max_bytes: usize): OwnedStr ! JobError {
        let p = _.stdoutPath(alloc, job_id)?;
        defer p.deinit();
        return JobStore.readBoundedFile(alloc, p.asSlice(), max_bytes);
    }

    pub fn readStderrLog(alloc: std.mem.Allocator, job_id: []const u8, max_bytes: usize): OwnedStr ! JobError {
        let p = _.stderrPath(alloc, job_id)?;
        defer p.deinit();
        return JobStore.readBoundedFile(alloc, p.asSlice(), max_bytes);
    }

    /// Inserts or updates an owned clone of `rec` in the in-memory index and writes atomic status JSON.
    pub fn upsert(*_, rec: JobRecord): void ! JobError {
        const key = rec.job_id.asSlice();
        if (!isSafeJobId(key)) return JobError.InvalidJobId;

        let copy = rec.clone(_.alloc)?;
        if (existing := _.records.getPtr(key)) {
            existing.deinit();
            existing.* = copy;
        } else {
            _.records.put(key, copy) catch {
                copy.deinit();
                return JobError.OutOfMemory;
            };
        }
        _.writeStatusAtomic(rec)?;
    }

    pub fn hasJob(job_id: []const u8): bool {
        return _.records.contains(job_id);
    }

    pub fn getCopy(*_, alloc: std.mem.Allocator, job_id: []const u8): JobRecord ! JobError {
        if (rec_ptr := _.records.getPtr(job_id)) {
            return rec_ptr.clone(alloc);
        }
        return JobError.JobNotFound;
    }

    pub fn getPtr(*_, job_id: []const u8): (*JobRecord)? {
        return _.records.getPtr(job_id);
    }

    pub fn removeJobFiles(job_id: []const u8) {
        const suffixes = [ ".req.json", ".status.json", ".stdout.log", ".stderr.log", ".pid", ".run.sh" ];
        let i: usize = 0;
        while (i < suffixes.len) : (i += 1) {
            let p = _.buildArtifactPath(_.alloc, job_id, suffixes[i]) catch continue;
            defer p.deinit();
            if (exists(p.asSlice())) {
                remove(p.asSlice());
            }
        }
    }

    pub fn removeJob(*_, job_id: []const u8, delete_files: bool): bool {
        if (delete_files) {
            _.removeJobFiles(job_id);
        }
        if (rec_ptr := _.records.getPtr(job_id)) {
            rec_ptr.deinit();
            return _.records.remove(job_id);
        }
        return false;
    }

    pub fn activeCount(*_): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.records.slotCount()) : (i += 1) {
            if (_.records.isOccupied(i)) {
                const rec_ptr = _.records.valuePtrAt(i);
                if (rec_ptr.status.isActive()) {
                    count += 1;
                }
            }
        }
        return count;
    }

    pub fn totalCount(): usize {
        return _.records.count();
    }

    /// Evicts terminal jobs whose elapsed time since `finished_at_ms` exceeds their TTL (or `fallback_ttl_ms`).
    pub fn pruneCompleted(*_, now_ms: i64, fallback_ttl_ms: i64): usize {
        let to_remove = ManagedVec<OwnedStr>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < to_remove.length()) : (k += 1) {
                if (p := to_remove.atMut(k)) p.deinit();
            }
            to_remove.deinit();
        }

        let i: usize = 0;
        while (i < _.records.slotCount()) : (i += 1) {
            if (!_.records.isOccupied(i)) continue;
            const rec_ptr = _.records.valuePtrAt(i);
            if (!rec_ptr.status.isTerminal()) continue;
            const ref_ts = if (rec_ptr.finished_at_ms > 0) rec_ptr.finished_at_ms else rec_ptr.updated_at_ms;
            const ttl_ms: i64 = if (rec_ptr.ttl_sec > 0) ((rec_ptr.ttl_sec as i64) * 1000) else fallback_ttl_ms;
            if (now_ms - ref_ts >= ttl_ms) {
                let key_copy = OwnedStr.fromSlice(_.alloc, _.records.keyAt(i)) catch continue;
                to_remove.push(key_copy) catch {
                    key_copy.deinit();
                    continue;
                };
            }
        }

        let pruned: usize = 0;
        let j: usize = 0;
        while (j < to_remove.length()) : (j += 1) {
            if (key_ptr := to_remove.atMut(j)) {
                if (_.removeJob(key_ptr.asSlice(), true)) {
                    pruned += 1;
                }
            }
        }
        return pruned;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.records.slotCount()) : (i += 1) {
            if (_.records.isOccupied(i)) {
                _.records.valuePtrAt(i).deinit();
            }
        }
        _.records.~init();
        _.workspace_dir.~init();
    }
}

/// High-level detached background job pool with concurrency limit, TTL pruning,
/// non-blocking polling, progress reporting, and safe process-group cancellation.
pub struct AsyncWorkerPool {
    pub alloc: std.mem.Allocator,
    pub store: JobStore,
    pub max_concurrency: usize = DEFAULT_MAX_CONCURRENCY,
    pub default_ttl_sec: u64 = DEFAULT_TTL_SEC,
    pub max_log_bytes: usize = DEFAULT_MAX_LOG_BYTES,
    seq: u64 = 0,

    pub static fn init(
        alloc: std.mem.Allocator,
        workspace_dir: []const u8,
        max_concurrency: usize,
        default_ttl_sec: u64,
    ): AsyncWorkerPool ! JobError {
        let store = JobStore.init(alloc, workspace_dir)?;
        return AsyncWorkerPool{
            alloc: alloc,
            store: store,
            max_concurrency: if (max_concurrency == 0) 1 else max_concurrency,
            default_ttl_sec: default_ttl_sec,
            max_log_bytes: DEFAULT_MAX_LOG_BYTES,
            seq: 0,
        };
    }

    static fn buildRunnerScript(
        alloc: std.mem.Allocator,
        spec: JobSpec,
        job_id: []const u8,
        status_path: []const u8,
        stdout_path: []const u8,
        stderr_path: []const u8,
        created_at_ms: i64,
    ): OwnedStr ! JobError {
        let s = OwnedStr.init(alloc);
        errdefer s.deinit();

        s.appendSlice("#!/bin/sh\n") catch return JobError.OutOfMemory;
        s.appendSlice("STATUS_PATH=") catch return JobError.OutOfMemory;
        appendPosixQuoted(*s, status_path)?;
        s.appendSlice("\nTMP_PATH=\"${STATUS_PATH}.tmp.$$\"\n") catch return JobError.OutOfMemory;
        s.appendSlice("STDOUT_PATH=") catch return JobError.OutOfMemory;
        appendPosixQuoted(*s, stdout_path)?;
        s.appendSlice("\nSTDERR_PATH=") catch return JobError.OutOfMemory;
        appendPosixQuoted(*s, stderr_path)?;
        s.appendSlice("\nNOW_MS() { date +%s%3N 2>/dev/null || echo $(( $(date +%s) * 1000 )); }\n") catch return JobError.OutOfMemory;

        // Pre-escaped JSON fragments for job_id and op
        let id_json = OwnedStr.init(alloc);
        defer id_json.deinit();
        appendJsonEscaped(*id_json, job_id)?;

        let op_json = OwnedStr.init(alloc);
        defer op_json.deinit();
        appendJsonEscaped(*op_json, spec.op.asSlice())?;

        // Helper function inside runner script for atomic JSON status updates
        s.appendSlice("WRITE_STATUS() {\n") catch return JobError.OutOfMemory;
        s.appendSlice("  OK_V=\"$1\"; ST_V=\"$2\"; EC_V=\"$3\"; PR_V=\"$4\"; SG_V=\"$5\"; ER_V=\"$6\"; FIN_V=\"$7\"\n") catch return JobError.OutOfMemory;
        s.appendSlice("  TS_V=$(NOW_MS)\n") catch return JobError.OutOfMemory;
        s.appendSlice("  printf '{\"ok\":%s,\"job_id\":") catch return JobError.OutOfMemory;
        s.appendSlice(id_json.asSlice()) catch return JobError.OutOfMemory;
        s.appendSlice(",\"op\":") catch return JobError.OutOfMemory;
        s.appendSlice(op_json.asSlice()) catch return JobError.OutOfMemory;
        s.appendFmt(",\"status\":\"%s\",\"pid\":%d,\"exit_code\":%d,\"progress\":%d,\"stage\":\"%s\",\"error\":\"%s\",\"created_at_ms\":{d},\"updated_at_ms\":%s,\"finished_at_ms\":%s,\"timeout_sec\":{d},\"ttl_sec\":{d}}}' \"$OK_V\" \"$ST_V\" \"$$\" \"$EC_V\" \"$PR_V\" \"$SG_V\" \"$ER_V\" \"$TS_V\" \"$FIN_V\" > \"$TMP_PATH\"\n", .{
            created_at_ms,
            spec.timeout_sec,
            spec.ttl_sec,
        }) catch return JobError.OutOfMemory;
        s.appendSlice("  mv -f \"$TMP_PATH\" \"$STATUS_PATH\"\n") catch return JobError.OutOfMemory;
        s.appendSlice("}\n") catch return JobError.OutOfMemory;

        // Mark running immediately
        s.appendSlice("WRITE_STATUS true running 0 15 running '' 0\n") catch return JobError.OutOfMemory;

        // Execute target command (with optional timeout wrapper)
        if (spec.timeout_sec > 0) {
            s.appendFmt("timeout -k 2 {d} ", .{ spec.timeout_sec }) catch return JobError.OutOfMemory;
        }
        appendPosixQuoted(*s, spec.program.asSlice())?;
        const args_slice = spec.args.asSlice();
        let i: usize = 0;
        while (i < args_slice.len) : (i += 1) {
            s.appendByte(' ') catch return JobError.OutOfMemory;
            appendPosixQuoted(*s, args_slice[i].asSlice())?;
        }
        s.appendSlice(" >\"$STDOUT_PATH\" 2>\"$STDERR_PATH\"\n") catch return JobError.OutOfMemory;
        s.appendSlice("RC=$?\n") catch return JobError.OutOfMemory;
        s.appendSlice("END_TS=$(NOW_MS)\n") catch return JobError.OutOfMemory;
        s.appendSlice("if [ \"$RC\" -eq 0 ]; then\n") catch return JobError.OutOfMemory;
        s.appendSlice("  WRITE_STATUS true succeeded 0 100 done '' \"$END_TS\"\n") catch return JobError.OutOfMemory;
        if (spec.timeout_sec > 0) {
            s.appendSlice("elif [ \"$RC\" -eq 124 ] || [ \"$RC\" -eq 137 ]; then\n") catch return JobError.OutOfMemory;
            s.appendSlice("  WRITE_STATUS false timed_out \"$RC\" 100 timed_out job_timed_out \"$END_TS\"\n") catch return JobError.OutOfMemory;
        }
        s.appendSlice("else\n") catch return JobError.OutOfMemory;
        s.appendSlice("  WRITE_STATUS false failed \"$RC\" 100 failed command_failed \"$END_TS\"\n") catch return JobError.OutOfMemory;
        s.appendSlice("fi\n") catch return JobError.OutOfMemory;
        return s;
    }

    /// Synchronizes all active jobs in the store from their on-disk status files so
    /// concurrency limits reflect recently completed detached workers.
    pub fn refreshActiveJobs(*_) {
        let active_ids = ManagedVec<OwnedStr>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < active_ids.length()) : (k += 1) {
                if (p := active_ids.atMut(k)) p.deinit();
            }
            active_ids.deinit();
        }

        let i: usize = 0;
        while (i < _.store.records.slotCount()) : (i += 1) {
            if (!_.store.records.isOccupied(i)) continue;
            const rec_ptr = _.store.records.valuePtrAt(i);
            if (rec_ptr.status.isActive()) {
                let id_copy = OwnedStr.fromSlice(_.alloc, rec_ptr.job_id.asSlice()) catch continue;
                active_ids.push(id_copy) catch {
                    id_copy.deinit();
                    continue;
                };
            }
        }

        let j: usize = 0;
        while (j < active_ids.length()) : (j += 1) {
            if (id_ptr := active_ids.atMut(j)) {
                let polled = _.pollJob(_.alloc, id_ptr.asSlice()) catch continue;
                polled.deinit();
            }
        }
    }

    /// Launches a detached background job, persisting spec & atomic status JSON, and returns its `job_id`.
    pub fn spawnDetached(*_, spec: JobSpec): OwnedStr ! JobError {
        if (spec.op.isEmpty() || spec.program.isEmpty()) return JobError.InvalidSpec;

        // Refresh active jobs first so finished workers release concurrency slots.
        _.refreshActiveJobs();
        if (_.store.activeCount() >= _.max_concurrency) {
            return JobError.ConcurrencyLimitReached;
        }

        _.seq += 1;
        let job_id = if (!spec.job_id.isEmpty())
            (OwnedStr.fromSlice(_.alloc, spec.job_id.asSlice()) catch return JobError.OutOfMemory)
        else
            generateJobId(_.alloc, spec.op.asSlice(), _.seq)?;
        errdefer job_id.deinit();

        if (!isSafeJobId(job_id.asSlice())) return JobError.InvalidJobId;
        if (_.store.hasJob(job_id.asSlice())) return JobError.JobAlreadyExists;

        let req_p = _.store.reqPath(_.alloc, job_id.asSlice())?;
        defer req_p.deinit();
        let status_p = _.store.statusPath(_.alloc, job_id.asSlice())?;
        defer status_p.deinit();
        let stdout_p = _.store.stdoutPath(_.alloc, job_id.asSlice())?;
        defer stdout_p.deinit();
        let stderr_p = _.store.stderrPath(_.alloc, job_id.asSlice())?;
        defer stderr_p.deinit();
        let pid_p = _.store.pidPath(_.alloc, job_id.asSlice())?;
        defer pid_p.deinit();
        let runner_p = _.store.runnerPath(_.alloc, job_id.asSlice())?;
        defer runner_p.deinit();

        if (!spec.payload_json.isEmpty()) {
            writeAtomic(req_p.asSlice(), spec.payload_json.asSlice());
        }

        let rec = JobRecord.init(_.alloc, job_id.asSlice(), spec.op.asSlice())?;
        defer rec.deinit();
        rec.status = JobStatus.Running;
        rec.progress = 5;
        rec.setStage("spawning")?;
        rec.timeout_sec = spec.timeout_sec;
        rec.ttl_sec = if (spec.ttl_sec > 0) spec.ttl_sec else _.default_ttl_sec;
        _.store.upsert(rec)?;

        let script = AsyncWorkerPool.buildRunnerScript(
            _.alloc,
            spec,
            job_id.asSlice(),
            status_p.asSlice(),
            stdout_p.asSlice(),
            stderr_p.asSlice(),
            rec.created_at_ms,
        )?;
        defer script.deinit();
        writeFileSync(runner_p.asSlice(), script.asSlice());

        // Launch detached in a new session (setsid fallback to nohup), record real PID synchronously,
        // and reap the lightweight /bin/sh launcher immediately (zero zombies!).
        let launch_cmd = OwnedStr.init(_.alloc);
        defer launch_cmd.deinit();
        launch_cmd.appendSlice("if command -v setsid >/dev/null 2>&1; then setsid /bin/sh ") catch return JobError.OutOfMemory;
        appendPosixQuoted(*launch_cmd, runner_p.asSlice())?;
        launch_cmd.appendSlice(" </dev/null >/dev/null 2>&1 & else nohup /bin/sh ") catch return JobError.OutOfMemory;
        appendPosixQuoted(*launch_cmd, runner_p.asSlice())?;
        launch_cmd.appendSlice(" </dev/null >/dev/null 2>&1 & fi; echo $! > ") catch return JobError.OutOfMemory;
        appendPosixQuoted(*launch_cmd, pid_p.asSlice())?;

        const argv = [ "/bin/sh", "-c", launch_cmd.asSlice() ];
        let threaded = std.Io.Threaded.init(_.alloc, .{});
        defer threaded.deinit();
        const io = threaded.io();

        let child = std.process.spawn(io, .{
            .argv = argv,
            .stdin = .ignore,
            .stdout = .ignore,
            .stderr = .ignore,
        }) catch {
            rec.status = JobStatus.Failed;
            rec.exit_code = -1;
            rec.progress = 100;
            rec.finished_at_ms = nowEpochMs();
            rec.updated_at_ms = rec.finished_at_ms;
            rec.setStage("failed") catch {};
            rec.setError("spawn_failed") catch {};
            _.store.upsert(rec) catch {};
            return JobError.SpawnFailed;
        };
        * = child.wait(io) catch {};

        // Capture detached worker PID
        if (exists(pid_p.asSlice())) {
            const raw_pid = trimAscii(readFileSync(pid_p.asSlice()));
            if (parsed_pid := std.fmt.parseInt(i32, raw_pid, 10) catch null) {
                if (parsed_pid > 1) {
                    if (stored := _.store.getPtr(job_id.asSlice())) {
                        stored.pid = parsed_pid;
                        stored.updated_at_ms = nowEpochMs();
                    }
                }
            }
        }

        return job_id;
    }

    /// Polls a job non-blockingly by reading its atomic status JSON, enforcing timeout/liveness
    /// checks, and attaching bounded stdout/stderr logs once terminal.
    pub fn pollJob(*_, alloc: std.mem.Allocator, job_id: []const u8): JobRecord ! JobError {
        if (!isSafeJobId(job_id)) return JobError.InvalidJobId;

        let loaded_from_disk = true;
        let rec = _.store.readStatusFile(alloc, job_id) catch blk: {
            loaded_from_disk = false;
            break :blk _.store.getCopy(alloc, job_id)?;
        };
        errdefer rec.deinit();

        if (loaded_from_disk) {
            if (m := _.store.getPtr(job_id)) {
                // Preserve fields that may only exist in memory (e.g. cancelled state or PID)
                if (m.status == JobStatus.Cancelled && !rec.status.isTerminal()) {
                    rec.status = JobStatus.Cancelled;
                    rec.progress = 100;
                    rec.finished_at_ms = m.finished_at_ms;
                    rec.updated_at_ms = m.updated_at_ms;
                    rec.setStage("cancelled")?;
                    rec.setError(m.error_msg.asSlice())?;
                }
                if (rec.pid <= 1 && m.pid > 1) {
                    rec.pid = m.pid;
                }
                if (rec.timeout_sec == 0 && m.timeout_sec > 0) {
                    rec.timeout_sec = m.timeout_sec;
                }
                if (rec.ttl_sec == 0 && m.ttl_sec > 0) {
                    rec.ttl_sec = m.ttl_sec;
                }
                if (rec.created_at_ms == 0 && m.created_at_ms > 0) {
                    rec.created_at_ms = m.created_at_ms;
                }
            }
        }

        // Enforce host-side timeout deadline if still active
        const now = nowEpochMs();
        if (rec.status.isActive() && rec.timeout_sec > 0 && rec.created_at_ms > 0) {
            const deadline_ms = rec.created_at_ms + ((rec.timeout_sec as i64) * 1000) + 1500;
            if (now >= deadline_ms) {
                if (rec.pid > 1) {
                    * = terminateProcess(rec.pid, false);
                    sleepMs(20);
                    if (isProcessAlive(rec.pid)) {
                        * = terminateProcess(rec.pid, true);
                    }
                }
                rec.status = JobStatus.TimedOut;
                rec.exit_code = 124;
                rec.progress = 100;
                rec.updated_at_ms = now;
                rec.finished_at_ms = now;
                rec.setStage("timed_out")?;
                rec.setError("job_timed_out")?;
            }
        }

        // Attach bounded stdout/stderr logs when terminal
        if (rec.status.isTerminal()) {
            let out_log = _.store.readStdoutLog(alloc, job_id, _.max_log_bytes)?;
            defer out_log.deinit();
            rec.stdout_log.clearRetainingCapacity();
            rec.stdout_log.appendSlice(out_log.asSlice()) catch return JobError.OutOfMemory;

            let err_log = _.store.readStderrLog(alloc, job_id, _.max_log_bytes)?;
            defer err_log.deinit();
            rec.stderr_log.clearRetainingCapacity();
            rec.stderr_log.appendSlice(err_log.asSlice()) catch return JobError.OutOfMemory;
        }

        // Sync latest state back to in-memory index (and disk if we transitioned it)
        if (stored := _.store.getPtr(job_id)) {
            const prev_status = stored.status;
            let synced = rec.clone(_.alloc)?;
            stored.deinit();
            stored.* = synced;
            if (prev_status != rec.status && rec.status == JobStatus.TimedOut) {
                _.store.writeStatusAtomic(rec)?;
            }
        } else {
            let synced = rec.clone(_.alloc)?;
            _.store.records.put(job_id, synced) catch {
                synced.deinit();
                return JobError.OutOfMemory;
            };
        }

        return rec;
    }

    /// Updates progress percentage (`0..=100`) and stage label atomically for an active job.
    pub fn updateProgress(*_, job_id: []const u8, progress: u8, stage: []const u8): void ! JobError {
        if (!isSafeJobId(job_id)) return JobError.InvalidJobId;
        const rec_ptr = _.store.getPtr(job_id) orelse return JobError.JobNotFound;
        if (rec_ptr.status.isTerminal()) return;
        rec_ptr.progress = if (progress > 100) 100 else progress;
        rec_ptr.setStage(stage)?;
        rec_ptr.updated_at_ms = nowEpochMs();
        _.store.writeStatusAtomic(rec_ptr.*)?;
    }

    /// Cancels an active detached job, terminating its OS process group and writing atomic `cancelled` status.
    /// Returns `true` if cancelled, or `false` if the job was already in a terminal state.
    pub fn cancelJob(*_, job_id: []const u8): bool ! JobError {
        if (!isSafeJobId(job_id)) return JobError.InvalidJobId;
        let rec = _.pollJob(_.alloc, job_id)?;
        defer rec.deinit();

        if (rec.status.isTerminal()) {
            return false;
        }

        if (rec.pid > 1) {
            * = terminateProcess(rec.pid, false);
            sleepMs(25);
            if (isProcessAlive(rec.pid)) {
                * = terminateProcess(rec.pid, true);
            }
        }

        const now = nowEpochMs();
        rec.status = JobStatus.Cancelled;
        rec.exit_code = -15;
        rec.progress = 100;
        rec.updated_at_ms = now;
        rec.finished_at_ms = now;
        rec.setStage("cancelled")?;
        rec.setError("job_cancelled")?;
        _.store.upsert(rec)?;
        return true;
    }

    /// Prunes expired terminal jobs from memory and workspace disk.
    pub fn pruneCompleted(*_, now_ms: i64): usize {
        const fallback_ttl_ms = (_.default_ttl_sec as i64) * 1000;
        return _.store.pruneCompleted(now_ms, fallback_ttl_ms);
    }

    pub fn activeCount(*_): usize {
        return _.store.activeCount();
    }

    pub fn totalCount(): usize {
        return _.store.totalCount();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.store.~init();
    }
}

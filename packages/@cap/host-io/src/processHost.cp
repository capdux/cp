// Origin: _ref/orca/src/packages/process-host/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/host-io/processHost — Pure Safe Strict-RAII CP Process-Tree Execution,
// Bounded Output Accumulation (KeepHead / KeepTail), Safe POSIX & Win32 Argument
// Quoting, Process-Tree Kill Safety Gate, and LIFO Child Lifecycle Registry.
// 100% Pure Safe CP (0 FFI, 0 unsafe, 0 var, 0 zig{}, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

pub const DEFAULT_MAX_OUTPUT_BYTES: usize = 2 * 1024 * 1024;
pub const DEFAULT_GRACE_KILL_MS: u32 = 300;
pub const DEFAULT_EXEC_TIMEOUT_MS: u64 = 60_000;

pub const MAX_ALLOWED_OUTPUT_BYTES: usize = 256 * 1024 * 1024;
pub const MAX_ALLOWED_TIMEOUT_MS: u64 = 24 * 60 * 60 * 1000;
pub const MAX_ALLOWED_GRACE_KILL_MS: u32 = 60_000;
pub const MAX_RECORD_LABEL_BYTES: usize = 256;

pub err ProcessHostError {
    OutOfMemory,
    InvalidArgument,
    UnsafePidTarget,
    CommandDenied,
    Timeout,
    OutputLimitExceeded,
    SpawnFailed,
    NotFound,
}

/// Output retention strategy when captured stdout/stderr exceeds `max_bytes`.
pub enum TruncationMode: u8 {
    /// Retain the first `max_bytes` bytes and drop subsequent output.
    KeepHead = 0,
    /// Retain the most recent `max_bytes` bytes (ring-like suffix retention for build/test logs).
    KeepTail = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            TruncationMode.KeepHead => "keep_head",
            TruncationMode.KeepTail => "keep_tail",
        };
    }
}

/// Deterministic RAII bounded byte accumulator supporting both head and tail retention.
/// Guarantees peak buffer residency stays O(max_bytes) with zero manual heap management.
pub struct BoundedOutputBuffer {
    buf: OwnedBytes,
    head_offset: usize = 0,
    pub max_bytes: usize = DEFAULT_MAX_OUTPUT_BYTES,
    pub mode: TruncationMode = TruncationMode.KeepHead,
    pub total_seen_bytes: u64 = 0,
    pub dropped_bytes: u64 = 0,
    pub truncated: bool = false,

    pub static fn init(alloc: std.mem.Allocator, max_bytes: usize, mode: TruncationMode): BoundedOutputBuffer {
        return BoundedOutputBuffer{
            buf: OwnedBytes.init(alloc),
            head_offset: 0,
            max_bytes: max_bytes,
            mode: mode,
            total_seen_bytes: 0,
            dropped_bytes: 0,
            truncated: false,
        };
    }

    pub fn append(*_, chunk: []const u8): void ! ProcessHostError {
        if (chunk.len == 0) return;
        _.total_seen_bytes += chunk.len as u64;

        if (_.max_bytes == 0) {
            _.dropped_bytes += chunk.len as u64;
            _.truncated = true;
            _.buf.clearRetainingCapacity();
            _.head_offset = 0;
            return;
        }

        switch (_.mode) {
            TruncationMode.KeepHead => {
                const cur_len = _.buf.length();
                if (cur_len >= _.max_bytes) {
                    _.dropped_bytes += chunk.len as u64;
                    _.truncated = true;
                    return;
                }
                const remaining = _.max_bytes - cur_len;
                if (chunk.len <= remaining) {
                    _.buf.appendSlice(chunk) catch return ProcessHostError.OutOfMemory;
                } else {
                    _.buf.appendSlice(chunk[0..remaining]) catch return ProcessHostError.OutOfMemory;
                    _.dropped_bytes += (chunk.len - remaining) as u64;
                    _.truncated = true;
                }
            },
            TruncationMode.KeepTail => {
                const cur_len = _.length();
                if (chunk.len >= _.max_bytes) {
                    const skip = chunk.len - _.max_bytes;
                    _.dropped_bytes += (cur_len as u64) + (skip as u64);
                    if (cur_len > 0 || skip > 0) {
                        _.truncated = true;
                    }
                    _.buf.clearRetainingCapacity();
                    _.head_offset = 0;
                    _.buf.appendSlice(chunk[skip..]) catch return ProcessHostError.OutOfMemory;
                    return;
                }

                const combined = cur_len + chunk.len;
                if (combined > _.max_bytes) {
                    const excess = combined - _.max_bytes;
                    _.dropped_bytes += excess as u64;
                    _.truncated = true;
                    _.head_offset += excess;
                }

                const keep_len = _.length();
                const compact_limit = std.math.mul(usize, _.max_bytes, 2) catch _.max_bytes;
                if (_.head_offset > 0 && (_.head_offset >= _.max_bytes || _.buf.length() + chunk.len > compact_limit)) {
                    if (keep_len > 0) {
                        let mut_buf = _.buf.asMutSlice();
                        std.mem.copyForwards(
                            u8,
                            mut_buf[0..keep_len],
                            mut_buf[_.head_offset .. _.head_offset + keep_len],
                        );
                    }
                    _.buf.truncate(keep_len);
                    _.head_offset = 0;
                }

                _.buf.appendSlice(chunk) catch return ProcessHostError.OutOfMemory;
            },
        }
    }

    pub fn asSlice(): []const u8 {
        const raw = _.buf.asSlice();
        if (_.head_offset >= raw.len) return &.{};
        return raw[_.head_offset..];
    }

    pub fn length(): usize {
        const raw = _.buf.asSlice();
        if (_.head_offset >= raw.len) return 0;
        return raw.len - _.head_offset;
    }

    pub fn isTruncated(): bool {
        return _.truncated;
    }

    pub fn droppedBytes(): u64 {
        return _.dropped_bytes;
    }

    pub fn totalSeenBytes(): u64 {
        return _.total_seen_bytes;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.head_offset = 0;
        _.total_seen_bytes = 0;
        _.dropped_bytes = 0;
        _.truncated = false;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.buf.~init();
        _.head_offset = 0;
        _.total_seen_bytes = 0;
        _.dropped_bytes = 0;
        _.truncated = false;
    }
}

/// Strictly single-quotes an argument for POSIX shells (`sh`/`bash`/`zsh`):
/// wraps in `'...'` and encodes any embedded `'` as `'\''`.
pub fn quotePosixShellArg(alloc: std.mem.Allocator, arg: []const u8): OwnedBytes ! ProcessHostError {
    let out = OwnedBytes.init(alloc);
    const est = std.math.add(usize, arg.len, 2) catch return ProcessHostError.OutOfMemory;
    out.reserve(est) catch return ProcessHostError.OutOfMemory;
    out.appendByte('\'') catch return ProcessHostError.OutOfMemory;
    for (c of arg) {
        if (c == '\'') {
            out.appendSlice("'\\''") catch return ProcessHostError.OutOfMemory;
        } else {
            out.appendByte(c) catch return ProcessHostError.OutOfMemory;
        }
    }
    out.appendByte('\'') catch return ProcessHostError.OutOfMemory;
    return out;
}

/// Quotes an argument using exact Win32 `CommandLineToArgvW` (libuv `quote_cmd_arg`) rules:
/// - Empty string -> `""`
/// - Arguments with no whitespace/tabs/quotes are returned verbatim
/// - Backslashes immediately preceding `"` are doubled plus one escaping backslash (`2*n + 1`)
/// - Trailing backslashes immediately preceding the closing `"` are doubled (`2*n`)
pub fn quoteWindowsArg(alloc: std.mem.Allocator, arg: []const u8): OwnedBytes ! ProcessHostError {
    let out = OwnedBytes.init(alloc);
    if (arg.len == 0) {
        out.appendSlice("\"\"") catch return ProcessHostError.OutOfMemory;
        return out;
    }

    let needs_quote = false;
    for (c of arg) {
        if (c == ' ' || c == '\t' || c == '"' || c == '\n' || c == '\r' || c == 0x0b) {
            needs_quote = true;
            break;
        }
    }

    if (!needs_quote) {
        out.appendSlice(arg) catch return ProcessHostError.OutOfMemory;
        return out;
    }

    const est = std.math.add(usize, arg.len, 2) catch return ProcessHostError.OutOfMemory;
    out.reserve(est) catch return ProcessHostError.OutOfMemory;
    out.appendByte('"') catch return ProcessHostError.OutOfMemory;

    let backslashes: usize = 0;
    for (c of arg) {
        if (c == '\\') {
            backslashes += 1;
            continue;
        }
        if (c == '"') {
            let k: usize = 0;
            const total_bs = backslashes * 2 + 1;
            while (k < total_bs) : (k += 1) {
                out.appendByte('\\') catch return ProcessHostError.OutOfMemory;
            }
            out.appendByte('"') catch return ProcessHostError.OutOfMemory;
            backslashes = 0;
            continue;
        }
        if (backslashes > 0) {
            let k: usize = 0;
            while (k < backslashes) : (k += 1) {
                out.appendByte('\\') catch return ProcessHostError.OutOfMemory;
            }
            backslashes = 0;
        }
        out.appendByte(c) catch return ProcessHostError.OutOfMemory;
    }

    if (backslashes > 0) {
        let k: usize = 0;
        const total_bs = backslashes * 2;
        while (k < total_bs) : (k += 1) {
            out.appendByte('\\') catch return ProcessHostError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return ProcessHostError.OutOfMemory;
    return out;
}

/// Joins a program and argument list into a safely quoted POSIX command line.
pub fn buildPosixCommandLine(
    alloc: std.mem.Allocator,
    program: []const u8,
    args: []const []const u8,
): OwnedStr ! ProcessHostError {
    if (!isSafeExecutableName(program)) return ProcessHostError.CommandDenied;
    let out = quotePosixShellArg(alloc, program)?;
    for (arg of args) {
        out.appendByte(' ') catch return ProcessHostError.OutOfMemory;
        const quoted = quotePosixShellArg(alloc, arg)?;
        out.appendSlice(quoted.asSlice()) catch return ProcessHostError.OutOfMemory;
    }
    return out;
}

/// Joins a program and argument list into a safely quoted Win32 `CommandLineToArgvW` command line.
pub fn buildWindowsCommandLine(
    alloc: std.mem.Allocator,
    program: []const u8,
    args: []const []const u8,
): OwnedStr ! ProcessHostError {
    if (!isSafeExecutableName(program)) return ProcessHostError.CommandDenied;
    let out = quoteWindowsArg(alloc, program)?;
    for (arg of args) {
        out.appendByte(' ') catch return ProcessHostError.OutOfMemory;
        const quoted = quoteWindowsArg(alloc, arg)?;
        out.appendSlice(quoted.asSlice()) catch return ProcessHostError.OutOfMemory;
    }
    return out;
}

/// Validates an executable name or path before spawning:
/// rejects empty strings, leading/trailing spaces, NUL/newline/control characters,
/// `.` / `..` bare entries, and shell / Windows `PATHEXT` injection metacharacters.
pub fn isSafeExecutableName(prog: []const u8): bool {
    if (prog.len == 0) return false;
    if (prog[0] == ' ' || prog[prog.len - 1] == ' ') return false;
    if (std.mem.eql(u8, prog, ".") || std.mem.eql(u8, prog, "..")) return false;

    let i: usize = 0;
    while (i < prog.len) : (i += 1) {
        const c = prog[i];
        // Reject NUL, newlines, tabs, C0 control chars, and DEL.
        if (c < 0x20 || c == 0x7f) return false;

        // Allow Windows drive-letter colon strictly at index 1 (e.g. `C:\bin\tool.exe` or `C:/bin/tool.exe`).
        if (c == ':') {
            if (i != 1 || prog.len < 3) return false;
            const drive = prog[0];
            const is_alpha = (drive >= 'A' && drive <= 'Z') || (drive >= 'a' && drive <= 'z');
            if (!is_alpha) return false;
            if (prog[2] != '\\' && prog[2] != '/') return false;
            continue;
        }

        // Reject shell chaining, redirection, quote, wildcard, and Windows PATHEXT/env expansion chars.
        switch (c) {
            ';', '%', '!', '^', '&', '|', '<', '>', '"', '\'', '`', '$', '*', '?' => return false,
            else => {},
        }
    }
    return true;
}

/// Validates a process termination target against catastrophic system-wide or self-termination errors.
/// Refuses `pid <= 1`, `pid == self_pid`, `pgid <= 1`, and `pgid == self_pid`.
pub fn validateKillTarget(pid: i32, pgid: i32, self_pid: i32): void ! ProcessHostError {
    if (pid <= 1 || pgid <= 1) return ProcessHostError.UnsafePidTarget;
    if (pid == self_pid || pgid == self_pid) return ProcessHostError.UnsafePidTarget;
}

/// Phase decision for graceful-then-forced process-tree termination.
pub enum TerminationPhase: u8 {
    GracefulSigTerm = 0,
    EscalateSigKill = 1,
    AlreadyExited = 2,
    RefusedUnsafeTarget = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            TerminationPhase.GracefulSigTerm => "graceful_sigterm",
            TerminationPhase.EscalateSigKill => "escalate_sigkill",
            TerminationPhase.AlreadyExited => "already_exited",
            TerminationPhase.RefusedUnsafeTarget => "refused_unsafe_target",
        };
    }
}

/// Computes the next termination phase for a child process / process group.
pub fn computeTerminationPhase(
    alive: bool,
    elapsed_since_term_ms: u64,
    grace_ms: u32,
    pid: i32,
    pgid: i32,
    self_pid: i32,
): TerminationPhase {
    if (!alive) return TerminationPhase.AlreadyExited;
    validateKillTarget(pid, pgid, self_pid) catch return TerminationPhase.RefusedUnsafeTarget;
    if (elapsed_since_term_ms >= (grace_ms as u64)) {
        return TerminationPhase.EscalateSigKill;
    }
    return TerminationPhase.GracefulSigTerm;
}

/// Target scope for an individual termination action.
pub enum TerminationScope: u8 {
    SingleProcess = 0,
    PosixProcessGroup = 1,
    WindowsProcessTree = 2,
}

/// A single validated step in a process-tree shutdown plan.
pub struct TerminationAction {
    pub pid: i32,
    pub pgid: i32,
    pub scope: TerminationScope = TerminationScope.PosixProcessGroup,
    pub phase: TerminationPhase = TerminationPhase.GracefulSigTerm,
    pub grace_ms: u32 = DEFAULT_GRACE_KILL_MS,
    pub workspace_hash: u64 = 0,
}

/// RAII ordered sequence of termination actions (LIFO teardown order).
pub struct TerminationPlan {
    actions: ManagedVec<TerminationAction>,

    pub static fn init(alloc: std.mem.Allocator): TerminationPlan {
        return TerminationPlan{
            actions: ManagedVec<TerminationAction>.init(alloc),
        };
    }

    pub fn addAction(*_, action: TerminationAction): void ! ProcessHostError {
        _.actions.push(action) catch return ProcessHostError.OutOfMemory;
    }

    pub fn asSlice(): []const TerminationAction {
        return _.actions.asSlice();
    }

    pub fn length(): usize {
        return _.actions.length();
    }

    pub fn isEmpty(): bool {
        return _.actions.isEmpty();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.actions.~init();
    }
}

fn hashLabelFnv1a(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of data) {
        h ^= b as u64;
        h *%= 0x100000001b3;
    }
    return h;
}

/// POD lifecycle record for a managed child process (zero inner heap pointers).
pub struct ManagedChildRecord {
    pub pid: i32,
    pub pgid: i32,
    pub started_at_ms: u64 = 0,
    pub grace_kill_ms: u32 = DEFAULT_GRACE_KILL_MS,
    pub use_process_group: bool = true,
    pub alive: bool = true,
    pub exit_code: i32 = 0,
    pub workspace_hash: u64 = 0,
    pub workspace_len: u16 = 0,
    pub workspace_buf: [MAX_RECORD_LABEL_BYTES]u8 = [0; MAX_RECORD_LABEL_BYTES],
    pub program_len: u16 = 0,
    pub program_buf: [MAX_RECORD_LABEL_BYTES]u8 = [0; MAX_RECORD_LABEL_BYTES],

    pub fn workspaceSlice(): []const u8 {
        return _.workspace_buf[0..(_.workspace_len as usize)];
    }

    pub fn programSlice(): []const u8 {
        return _.program_buf[0..(_.program_len as usize)];
    }

    pub fn matchesWorkspace(workspace_id: []const u8): bool {
        if (_.workspace_hash != hashLabelFnv1a(workspace_id)) return false;
        const expected_len = if (workspace_id.len < MAX_RECORD_LABEL_BYTES) workspace_id.len else MAX_RECORD_LABEL_BYTES;
        if ((_.workspace_len as usize) != expected_len) return false;
        return std.mem.eql(u8, _.workspace_buf[0..expected_len], workspace_id[0..expected_len]);
    }
}

/// RAII registry tracking live managed child processes with safety-gated LIFO teardown planning.
pub struct ProcessTreeGuard {
    pub self_pid: i32,
    records: ManagedVec<ManagedChildRecord>,

    pub static fn init(alloc: std.mem.Allocator, self_pid: i32): ProcessTreeGuard {
        return ProcessTreeGuard{
            self_pid: self_pid,
            records: ManagedVec<ManagedChildRecord>.init(alloc),
        };
    }

    pub fn registerChild(
        *_,
        pid: i32,
        pgid: i32,
        workspace_id: []const u8,
        program: []const u8,
        started_at_ms: u64,
        grace_kill_ms: u32,
        use_process_group: bool,
    ): void ! ProcessHostError {
        validateKillTarget(pid, pgid, _.self_pid)?;
        if (!isSafeExecutableName(program)) return ProcessHostError.CommandDenied;
        if (grace_kill_ms > MAX_ALLOWED_GRACE_KILL_MS) return ProcessHostError.InvalidArgument;

        // Prevent duplicate active PID registration.
        for (existing of _.records.asSlice()) {
            if (existing.alive && existing.pid == pid) {
                return ProcessHostError.InvalidArgument;
            }
        }

        let rec = ManagedChildRecord{
            pid: pid,
            pgid: pgid,
            started_at_ms: started_at_ms,
            grace_kill_ms: grace_kill_ms,
            use_process_group: use_process_group,
            alive: true,
            exit_code: 0,
            workspace_hash: hashLabelFnv1a(workspace_id),
        };

        const ws_copy_len = if (workspace_id.len < MAX_RECORD_LABEL_BYTES) workspace_id.len else MAX_RECORD_LABEL_BYTES;
        if (ws_copy_len > 0) {
            @memcpy(rec.workspace_buf[0..ws_copy_len], workspace_id[0..ws_copy_len]);
            rec.workspace_len = ws_copy_len as u16;
        }

        const prog_copy_len = if (program.len < MAX_RECORD_LABEL_BYTES) program.len else MAX_RECORD_LABEL_BYTES;
        if (prog_copy_len > 0) {
            @memcpy(rec.program_buf[0..prog_copy_len], program[0..prog_copy_len]);
            rec.program_len = prog_copy_len as u16;
        }

        _.records.push(rec) catch return ProcessHostError.OutOfMemory;
    }

    pub fn markExited(*_, pid: i32, exit_code: i32): bool {
        let items = _.records.asMutSlice();
        let idx = items.len;
        while (idx > 0) {
            idx -= 1;
            if (items[idx].pid == pid && items[idx].alive) {
                items[idx].alive = false;
                items[idx].exit_code = exit_code;
                return true;
            }
        }
        return false;
    }

    pub fn activeChildCount(): usize {
        let count: usize = 0;
        for (rec of _.records.asSlice()) {
            if (rec.alive) count += 1;
        }
        return count;
    }

    pub fn totalRecordedCount(): usize {
        return _.records.length();
    }

    pub fn childrenForWorkspace(
        alloc: std.mem.Allocator,
        workspace_id: []const u8,
    ): ManagedVec<ManagedChildRecord> ! ProcessHostError {
        let out = ManagedVec<ManagedChildRecord>.init(alloc);
        for (rec of _.records.asSlice()) {
            if (rec.alive && rec.matchesWorkspace(workspace_id)) {
                out.push(rec) catch return ProcessHostError.OutOfMemory;
            }
        }
        return out;
    }

    /// Builds a LIFO (newest-first) shutdown plan covering all currently active children.
    pub fn buildShutdownOrder(alloc: std.mem.Allocator): TerminationPlan ! ProcessHostError {
        let plan = TerminationPlan.init(alloc);
        const items = _.records.asSlice();
        let idx = items.len;
        while (idx > 0) {
            idx -= 1;
            const rec = items[idx];
            if (!rec.alive) continue;
            const phase = computeTerminationPhase(true, 0, rec.grace_kill_ms, rec.pid, rec.pgid, _.self_pid);
            const scope = if (rec.use_process_group) TerminationScope.PosixProcessGroup else TerminationScope.SingleProcess;
            plan.addAction(TerminationAction{
                pid: rec.pid,
                pgid: rec.pgid,
                scope: scope,
                phase: phase,
                grace_ms: rec.grace_kill_ms,
                workspace_hash: rec.workspace_hash,
            })?;
        }
        return plan;
    }

    /// Builds a LIFO (newest-first) shutdown plan scoped to a single workspace.
    pub fn buildWorkspaceShutdownOrder(
        alloc: std.mem.Allocator,
        workspace_id: []const u8,
    ): TerminationPlan ! ProcessHostError {
        let plan = TerminationPlan.init(alloc);
        const items = _.records.asSlice();
        let idx = items.len;
        while (idx > 0) {
            idx -= 1;
            const rec = items[idx];
            if (!rec.alive || !rec.matchesWorkspace(workspace_id)) continue;
            const phase = computeTerminationPhase(true, 0, rec.grace_kill_ms, rec.pid, rec.pgid, _.self_pid);
            const scope = if (rec.use_process_group) TerminationScope.PosixProcessGroup else TerminationScope.SingleProcess;
            plan.addAction(TerminationAction{
                pid: rec.pid,
                pgid: rec.pgid,
                scope: scope,
                phase: phase,
                grace_ms: rec.grace_kill_ms,
                workspace_hash: rec.workspace_hash,
            })?;
        }
        return plan;
    }

    /// Compacts exited records out of the registry while preserving live registration order.
    pub fn pruneExited(*_): usize {
        let items = _.records.asMutSlice();
        let write_idx: usize = 0;
        let pruned: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < items.len) : (read_idx += 1) {
            if (items[read_idx].alive) {
                if (write_idx != read_idx) {
                    items[write_idx] = items[read_idx];
                }
                write_idx += 1;
            } else {
                pruned += 1;
            }
        }
        _.records.truncate(write_idx);
        return pruned;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.records.~init();
    }
}

/// Declarative specification for spawning a bounded, process-group-isolated child process.
pub struct ProcessSpec {
    pub program: []const u8,
    pub cwd: []const u8 = "",
    pub timeout_ms: u64 = DEFAULT_EXEC_TIMEOUT_MS,
    pub max_stdout_bytes: usize = DEFAULT_MAX_OUTPUT_BYTES,
    pub max_stderr_bytes: usize = DEFAULT_MAX_OUTPUT_BYTES,
    pub grace_kill_ms: u32 = DEFAULT_GRACE_KILL_MS,
    pub use_process_group: bool = true,
    pub truncation_mode: TruncationMode = TruncationMode.KeepHead,
}

/// Validates a `ProcessSpec` before execution.
pub fn validateProcessSpec(spec: ProcessSpec): void ! ProcessHostError {
    if (spec.program.len == 0) return ProcessHostError.InvalidArgument;
    if (!isSafeExecutableName(spec.program)) return ProcessHostError.CommandDenied;

    for (c of spec.cwd) {
        if (c == 0 || c == '\r' || c == '\n') {
            return ProcessHostError.InvalidArgument;
        }
    }

    if (spec.timeout_ms > MAX_ALLOWED_TIMEOUT_MS) {
        return ProcessHostError.InvalidArgument;
    }
    if (spec.grace_kill_ms > MAX_ALLOWED_GRACE_KILL_MS) {
        return ProcessHostError.InvalidArgument;
    }
    if (spec.max_stdout_bytes > MAX_ALLOWED_OUTPUT_BYTES || spec.max_stderr_bytes > MAX_ALLOWED_OUTPUT_BYTES) {
        return ProcessHostError.OutputLimitExceeded;
    }
}

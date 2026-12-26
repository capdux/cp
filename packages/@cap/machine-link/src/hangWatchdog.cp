// Origin: _ref/orca/src/main/hang-watchdog/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/machine-link/hangWatchdog — Pure-CP Strict-RAII Zero-False-Kill Agent & Daemon Hang Watchdog.
// Multi-tier silence classifier (Healthy -> Slow -> SuspectedHang -> ConfirmedStalled),
// HITL approval suppression (WaitingForHuman), long-running tool threshold scaling,
// OS sleep-gap resume protection, cooldown-throttled escalation alerts, and JSON serialization.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// Constants & Errors
// ============================================================================

pub const DEFAULT_SLOW_THRESHOLD_MS: i64 = 60_000;
pub const DEFAULT_SUSPECTED_HANG_MS: i64 = 180_000;
pub const DEFAULT_CONFIRMED_STALL_MS: i64 = 600_000;
pub const DEFAULT_LONG_TOOL_MULTIPLIER: u32 = 3;
pub const DEFAULT_ALERT_COOLDOWN_MS: i64 = 60_000;

pub err HangWatchdogError {
    OutOfMemory,
    InvalidArgument,
    InvalidConfig,
    DuplicateSession,
    SessionNotFound,
}

// ============================================================================
// Core Enums & Configuration
// ============================================================================

pub enum HangSeverity: u8 {
    Healthy = 0,
    WaitingForHuman = 1,
    Slow = 2,
    SuspectedHang = 3,
    ConfirmedStalled = 4,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Healthy => "healthy",
            .WaitingForHuman => "waiting_for_human",
            .Slow => "slow",
            .SuspectedHang => "suspected_hang",
            .ConfirmedStalled => "confirmed_stalled",
        };
    }

    pub fn isAlertable(): bool {
        return switch (_) {
            .Slow, .SuspectedHang, .ConfirmedStalled => true,
            .Healthy, .WaitingForHuman => false,
        };
    }

    pub fn isStalled(): bool {
        return switch (_) {
            .SuspectedHang, .ConfirmedStalled => true,
            .Healthy, .WaitingForHuman, .Slow => false,
        };
    }

    pub fn rank(): u8 {
        return switch (_) {
            .Healthy => 0,
            .WaitingForHuman => 0,
            .Slow => 1,
            .SuspectedHang => 2,
            .ConfirmedStalled => 3,
        };
    }
}

/// Human-safe action recommendation. The watchdog NEVER auto-kills sessions blindly.
pub enum HangActionHint: u8 {
    None = 0,
    InspectLogs = 1,
    NotifyUser = 2,
    OfferRestart = 3,

    pub fn asName(): []const u8 {
        return switch (_) {
            .None => "none",
            .InspectLogs => "inspect_logs",
            .NotifyUser => "notify_user",
            .OfferRestart => "offer_restart",
        };
    }
}

pub fn actionHintForSeverity(severity: HangSeverity): HangActionHint {
    return switch (severity) {
        .Healthy => HangActionHint.None,
        .WaitingForHuman => HangActionHint.None,
        .Slow => HangActionHint.InspectLogs,
        .SuspectedHang => HangActionHint.NotifyUser,
        .ConfirmedStalled => HangActionHint.OfferRestart,
    };
}

pub struct HangWatchConfig {
    pub slow_ms: i64 = DEFAULT_SLOW_THRESHOLD_MS,
    pub suspected_ms: i64 = DEFAULT_SUSPECTED_HANG_MS,
    pub confirmed_ms: i64 = DEFAULT_CONFIRMED_STALL_MS,
    pub long_tool_multiplier: u32 = DEFAULT_LONG_TOOL_MULTIPLIER,
    pub alert_cooldown_ms: i64 = DEFAULT_ALERT_COOLDOWN_MS,

    pub static fn defaultConfig(): HangWatchConfig {
        return HangWatchConfig {};
    }

    pub fn isValid(): bool {
        if (_.slow_ms <= 0) return false;
        if (_.suspected_ms < _.slow_ms) return false;
        if (_.confirmed_ms < _.suspected_ms) return false;
        if (_.long_tool_multiplier == 0) return false;
        if (_.alert_cooldown_ms < 0) return false;
        return true;
    }
}

// ============================================================================
// Pure Safe Zero-Allocation Arithmetic & Formatting Helpers
// ============================================================================

fn saturatingMulI64(base: i64, mult: u32): i64 {
    const factor: i64 = mult as i64;
    return std.math.mul(i64, base, factor) catch std.math.maxInt(i64);
}

fn saturatingAddU64(lhs: u64, rhs: u64): u64 {
    return std.math.add(u64, lhs, rhs) catch std.math.maxInt(u64);
}

fn saturatingAddU32(lhs: u32, rhs: u32): u32 {
    return std.math.add(u32, lhs, rhs) catch std.math.maxInt(u32);
}

fn maxI64(a: i64, b: i64): i64 {
    return if (a >= b) a else b;
}

fn writeU64DecimalBuf(dst: []u8, num: u64): usize {
    if (dst.len == 0) return 0;
    if (num == 0) {
        dst[0] = '0';
        return 1;
    }
    let tmp: [24]u8 = [0; 24];
    let n = num;
    let pos: usize = 0;
    while (n > 0 && pos < tmp.len) {
        tmp[pos] = ('0' + ((n % 10) as u8));
        n = n / 10;
        pos += 1;
    }
    let written: usize = 0;
    while (pos > 0 && written < dst.len) {
        pos -= 1;
        dst[written] = tmp[pos];
        written += 1;
    }
    return written;
}

fn appendU64Decimal(out: *OwnedBytes, num: u64): void ! HangWatchdogError {
    let buf: [24]u8 = [0; 24];
    const n = writeU64DecimalBuf(buf[0..], num);
    out.appendSlice(buf[0..n]) catch return HangWatchdogError.OutOfMemory;
}

fn appendI64Decimal(out: *OwnedBytes, num: i64): void ! HangWatchdogError {
    if (num < 0) {
        out.appendByte('-') catch return HangWatchdogError.OutOfMemory;
        if (num == std.math.minInt(i64)) {
            out.appendSlice("9223372036854775808") catch return HangWatchdogError.OutOfMemory;
            return;
        }
        const pos_val: i64 = -num;
        appendU64Decimal(out, pos_val as u64)?;
    } else {
        appendU64Decimal(out, num as u64)?;
    }
}

fn appendJsonEscapedString(out: *OwnedBytes, text: []const u8): void ! HangWatchdogError {
    out.appendByte('"') catch return HangWatchdogError.OutOfMemory;
    const hex_chars = "0123456789abcdef";
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return HangWatchdogError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return HangWatchdogError.OutOfMemory;
        } else if (c == '\b') {
            out.appendSlice("\\b") catch return HangWatchdogError.OutOfMemory;
        } else if (c == '\x0c') {
            out.appendSlice("\\f") catch return HangWatchdogError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return HangWatchdogError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return HangWatchdogError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return HangWatchdogError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = [
                '\\',
                'u',
                '0',
                '0',
                hex_chars[((c >> 4) & 0x0f) as usize],
                hex_chars[(c & 0x0f) as usize],
            ];
            out.appendSlice(esc[0..]) catch return HangWatchdogError.OutOfMemory;
        } else {
            out.appendByte(c) catch return HangWatchdogError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return HangWatchdogError.OutOfMemory;
}

// ============================================================================
// RAII Alert & Watched Session Types
// ============================================================================

pub struct HangAlert {
    pub session_id: OwnedStr,
    pub host_id: OwnedStr,
    pub severity: HangSeverity = HangSeverity.Healthy,
    pub action_hint: HangActionHint = HangActionHint.None,
    pub silent_ms: i64 = 0,
    pub detail: OwnedStr,
    pub detected_at_ms: i64 = 0,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        session_id: []const u8,
        host_id: []const u8,
        severity: HangSeverity,
        action_hint: HangActionHint,
        silent_ms: i64,
        detail: []const u8,
        detected_at_ms: i64,
    ): HangAlert ! HangWatchdogError {
        let sid = OwnedStr.fromSlice(alloc, session_id) catch return HangWatchdogError.OutOfMemory;
        errdefer sid.deinit();
        let hid = OwnedStr.fromSlice(alloc, host_id) catch return HangWatchdogError.OutOfMemory;
        errdefer hid.deinit();
        let det = OwnedStr.fromSlice(alloc, detail) catch return HangWatchdogError.OutOfMemory;
        errdefer det.deinit();

        return HangAlert {
            session_id: move sid,
            host_id: move hid,
            severity: severity,
            action_hint: action_hint,
            silent_ms: silent_ms,
            detail: move det,
            detected_at_ms: detected_at_ms,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.detail.deinit();
            _.host_id.deinit();
            _.session_id.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn sessionIdSlice(): []const u8 {
        return _.session_id.asSlice();
    }

    pub fn hostIdSlice(): []const u8 {
        return _.host_id.asSlice();
    }

    pub fn detailSlice(): []const u8 {
        return _.detail.asSlice();
    }
}

/// Deterministic cleanup helper for a `ManagedVec<HangAlert>` returned by `evaluateAll`.
pub fn deinitHangAlerts(alerts: *ManagedVec<HangAlert>) {
    let i: usize = 0;
    while (i < alerts.length()) : (i += 1) {
        if (item := alerts.atMut(i)) {
            item.deinit();
        }
    }
    alerts.deinit();
}

pub struct WatchedSession {
    pub session_id: OwnedStr,
    pub host_id: OwnedStr,
    pub last_output_ms: i64 = 0,
    pub last_heartbeat_ms: i64 = 0,
    pub waiting_for_approval: bool = false,
    pub long_running_tool: bool = false,
    pub last_severity: HangSeverity = HangSeverity.Healthy,
    pub last_alert_ms: i64 = 0,
    pub consecutive_stalls: u32 = 0,
    pub total_bytes_seen: u64 = 0,
    last_alerted_severity: HangSeverity = HangSeverity.Healthy,
    has_alerted: bool = false,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        session_id: []const u8,
        host_id: []const u8,
        now_ms: i64,
    ): WatchedSession ! HangWatchdogError {
        let sid = OwnedStr.fromSlice(alloc, session_id) catch return HangWatchdogError.OutOfMemory;
        errdefer sid.deinit();
        let hid = OwnedStr.fromSlice(alloc, host_id) catch return HangWatchdogError.OutOfMemory;
        errdefer hid.deinit();

        return WatchedSession {
            session_id: move sid,
            host_id: move hid,
            last_output_ms: now_ms,
            last_heartbeat_ms: now_ms,
            waiting_for_approval: false,
            long_running_tool: false,
            last_severity: HangSeverity.Healthy,
            last_alert_ms: 0,
            consecutive_stalls: 0,
            total_bytes_seen: 0,
            last_alerted_severity: HangSeverity.Healthy,
            has_alerted: false,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.host_id.deinit();
            _.session_id.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn sessionIdSlice(): []const u8 {
        return _.session_id.asSlice();
    }

    pub fn hostIdSlice(): []const u8 {
        return _.host_id.asSlice();
    }
}

/// Non-owning POD telemetry snapshot of a single watched session.
pub struct WatchedSessionSnapshot {
    pub last_output_ms: i64 = 0,
    pub last_heartbeat_ms: i64 = 0,
    pub waiting_for_approval: bool = false,
    pub long_running_tool: bool = false,
    pub last_severity: HangSeverity = HangSeverity.Healthy,
    pub last_alert_ms: i64 = 0,
    pub consecutive_stalls: u32 = 0,
    pub total_bytes_seen: u64 = 0,
}

// ============================================================================
// Pure Evaluation & Detail Builders
// ============================================================================

fn computeSilentMs(last_output_ms: i64, last_heartbeat_ms: i64, now_ms: i64): i64 {
    const last_alive = maxI64(last_output_ms, last_heartbeat_ms);
    if (now_ms <= last_alive) return 0;
    return std.math.sub(i64, now_ms, last_alive) catch std.math.maxInt(i64);
}

fn classifySeverity(
    silent_ms: i64,
    waiting_for_approval: bool,
    long_running_tool: bool,
    cfg: HangWatchConfig,
): HangSeverity {
    if (waiting_for_approval) {
        return HangSeverity.WaitingForHuman;
    }

    const mult: u32 = if (long_running_tool) cfg.long_tool_multiplier else 1;
    const slow_thr = saturatingMulI64(cfg.slow_ms, mult);
    const suspected_thr = saturatingMulI64(cfg.suspected_ms, mult);
    const confirmed_thr = saturatingMulI64(cfg.confirmed_ms, mult);

    if (silent_ms >= confirmed_thr) return HangSeverity.ConfirmedStalled;
    if (silent_ms >= suspected_thr) return HangSeverity.SuspectedHang;
    if (silent_ms >= slow_thr) return HangSeverity.Slow;
    return HangSeverity.Healthy;
}

fn buildAlertDetail(
    alloc: std.mem.Allocator,
    severity: HangSeverity,
    action_hint: HangActionHint,
    silent_ms: i64,
    long_running_tool: bool,
    consecutive_stalls: u32,
): OwnedStr ! HangWatchdogError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    out.appendSlice("Session silent for ") catch return HangWatchdogError.OutOfMemory;
    appendI64Decimal(*out, silent_ms)?;
    out.appendSlice("ms (severity=") catch return HangWatchdogError.OutOfMemory;
    out.appendSlice(severity.asName()) catch return HangWatchdogError.OutOfMemory;
    out.appendSlice(", long_tool=") catch return HangWatchdogError.OutOfMemory;
    out.appendSlice(if (long_running_tool) "true" else "false") catch return HangWatchdogError.OutOfMemory;
    out.appendSlice(", consecutive_stalls=") catch return HangWatchdogError.OutOfMemory;
    appendU64Decimal(*out, consecutive_stalls as u64)?;
    out.appendSlice("); recommended action: ") catch return HangWatchdogError.OutOfMemory;
    out.appendSlice(action_hint.asName()) catch return HangWatchdogError.OutOfMemory;
    return out;
}

fn serializeAlertsJsonImpl(
    alloc: std.mem.Allocator,
    alerts: []const HangAlert,
): OwnedBytes ! HangWatchdogError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendSlice("{\"count\":") catch return HangWatchdogError.OutOfMemory;
    appendU64Decimal(*out, alerts.len as u64)?;
    out.appendSlice(",\"alerts\":[") catch return HangWatchdogError.OutOfMemory;

    let i: usize = 0;
    while (i < alerts.len) : (i += 1) {
        if (i > 0) {
            out.appendByte(',') catch return HangWatchdogError.OutOfMemory;
        }
        out.appendSlice("{\"session_id\":") catch return HangWatchdogError.OutOfMemory;
        appendJsonEscapedString(*out, alerts[i].session_id.asSlice())?;
        out.appendSlice(",\"host_id\":") catch return HangWatchdogError.OutOfMemory;
        appendJsonEscapedString(*out, alerts[i].host_id.asSlice())?;
        out.appendSlice(",\"severity\":") catch return HangWatchdogError.OutOfMemory;
        appendJsonEscapedString(*out, alerts[i].severity.asName())?;
        out.appendSlice(",\"action_hint\":") catch return HangWatchdogError.OutOfMemory;
        appendJsonEscapedString(*out, alerts[i].action_hint.asName())?;
        out.appendSlice(",\"silent_ms\":") catch return HangWatchdogError.OutOfMemory;
        appendI64Decimal(*out, alerts[i].silent_ms)?;
        out.appendSlice(",\"detected_at_ms\":") catch return HangWatchdogError.OutOfMemory;
        appendI64Decimal(*out, alerts[i].detected_at_ms)?;
        out.appendSlice(",\"detail\":") catch return HangWatchdogError.OutOfMemory;
        appendJsonEscapedString(*out, alerts[i].detail.asSlice())?;
        out.appendByte('}') catch return HangWatchdogError.OutOfMemory;
    }

    out.appendSlice("]}") catch return HangWatchdogError.OutOfMemory;
    return out;
}

/// Top-level JSON serializer for a slice of `HangAlert` items.
pub fn serializeAlertsJson(
    alloc: std.mem.Allocator,
    alerts: []const HangAlert,
): OwnedBytes ! HangWatchdogError {
    return serializeAlertsJsonImpl(alloc, alerts);
}

// ============================================================================
// HangWatchdog RAII Engine
// ============================================================================

pub struct HangWatchdog {
    alloc: std.mem.Allocator,
    pub cfg: HangWatchConfig = HangWatchConfig {},
    sessions: ManagedVec<WatchedSession>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        cfg: HangWatchConfig,
    ): HangWatchdog ! HangWatchdogError {
        if (!cfg.isValid()) return HangWatchdogError.InvalidConfig;
        return HangWatchdog {
            alloc: alloc,
            cfg: cfg,
            sessions: ManagedVec<WatchedSession>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.sessions.length()) : (i += 1) {
                if (sess := _.sessions.atMut(i)) {
                    sess.deinit();
                }
            }
            _.sessions.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn findIndex(session_id: []const u8): usize? {
        const list = _.sessions.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].session_id.asSlice(), session_id)) {
                return i;
            }
        }
        return null;
    }

    /// Registers a new agent or daemon session for zero-false-kill hang monitoring.
    pub fn registerSession(
        *_,
        session_id: []const u8,
        host_id: []const u8,
        now_ms: i64,
    ): void ! HangWatchdogError {
        if (session_id.len == 0 || host_id.len == 0) {
            return HangWatchdogError.InvalidArgument;
        }
        if (_.findIndex(session_id) != null) {
            return HangWatchdogError.DuplicateSession;
        }

        _.sessions.reserve(1) catch return HangWatchdogError.OutOfMemory;
        let sess = WatchedSession.init(_.alloc, session_id, host_id, now_ms)?;
        _.sessions.appendAssumeCapacity(move sess);
    }

    /// Removes a watched session and deterministically frees its owned identifiers.
    pub fn unregisterSession(*_, session_id: []const u8): bool {
        const idx = _.findIndex(session_id) orelse return false;
        if (removed := _.sessions.orderedRemove(idx)) {
            let owned = removed;
            owned.deinit();
            return true;
        }
        return false;
    }

    /// Records output activity for `session_id`, immediately resetting the silent timer
    /// and clearing any active stall severity or cooldown latch.
    pub fn recordActivity(
        *_,
        session_id: []const u8,
        bytes_delta: u64,
        now_ms: i64,
    ): bool {
        const idx = _.findIndex(session_id) orelse return false;
        if (sess := _.sessions.atMut(idx)) {
            sess.last_output_ms = maxI64(sess.last_output_ms, now_ms);
            sess.total_bytes_seen = saturatingAddU64(sess.total_bytes_seen, bytes_delta);
            sess.consecutive_stalls = 0;
            sess.has_alerted = false;
            sess.last_alerted_severity = HangSeverity.Healthy;
            sess.last_severity = if (sess.waiting_for_approval)
                HangSeverity.WaitingForHuman
            else
                HangSeverity.Healthy;
            return true;
        }
        return false;
    }

    /// Records a liveness heartbeat for `session_id`, resetting the silent timer
    /// and clearing stall state immediately.
    pub fn recordHeartbeat(*_, session_id: []const u8, now_ms: i64): bool {
        const idx = _.findIndex(session_id) orelse return false;
        if (sess := _.sessions.atMut(idx)) {
            sess.last_heartbeat_ms = maxI64(sess.last_heartbeat_ms, now_ms);
            sess.consecutive_stalls = 0;
            sess.has_alerted = false;
            sess.last_alerted_severity = HangSeverity.Healthy;
            sess.last_severity = if (sess.waiting_for_approval)
                HangSeverity.WaitingForHuman
            else
                HangSeverity.Healthy;
            return true;
        }
        return false;
    }

    /// Marks whether a session is legitimately blocked on human-in-the-loop (HITL) approval.
    /// While `waiting == true`, hang alarms are cleanly suppressed (`WaitingForHuman`).
    /// When `waiting` transitions `true -> false`, the silence clock refreshes to `now_ms`
    /// so resuming after a long human wait never causes an immediate false hang alert.
    pub fn setWaitingForApproval(
        *_,
        session_id: []const u8,
        waiting: bool,
        now_ms: i64,
    ): bool {
        const idx = _.findIndex(session_id) orelse return false;
        if (sess := _.sessions.atMut(idx)) {
            if (waiting) {
                sess.waiting_for_approval = true;
                sess.last_severity = HangSeverity.WaitingForHuman;
                sess.consecutive_stalls = 0;
                sess.has_alerted = false;
                sess.last_alerted_severity = HangSeverity.Healthy;
            } else {
                const was_waiting = sess.waiting_for_approval;
                sess.waiting_for_approval = false;
                if (was_waiting) {
                    sess.last_output_ms = maxI64(sess.last_output_ms, now_ms);
                    sess.last_heartbeat_ms = maxI64(sess.last_heartbeat_ms, now_ms);
                    sess.last_severity = HangSeverity.Healthy;
                    sess.consecutive_stalls = 0;
                    sess.has_alerted = false;
                    sess.last_alerted_severity = HangSeverity.Healthy;
                } else {
                    const silent = computeSilentMs(sess.last_output_ms, sess.last_heartbeat_ms, now_ms);
                    sess.last_severity = classifySeverity(
                        silent,
                        sess.waiting_for_approval,
                        sess.long_running_tool,
                        _.cfg,
                    );
                }
            }
            return true;
        }
        return false;
    }

    /// Enables or disables long-running tool mode (e.g. `cargo build` / `zig build`),
    /// scaling all silence thresholds by `cfg.long_tool_multiplier` to eliminate false alarms.
    pub fn setLongRunningTool(
        *_,
        session_id: []const u8,
        active: bool,
        now_ms: i64,
    ): bool {
        const idx = _.findIndex(session_id) orelse return false;
        if (sess := _.sessions.atMut(idx)) {
            const was_active = sess.long_running_tool;
            sess.long_running_tool = active;
            if (was_active && !active) {
                // Tool completion is itself a liveness boundary; refresh heartbeat to avoid a cliff.
                sess.last_heartbeat_ms = maxI64(sess.last_heartbeat_ms, now_ms);
                sess.consecutive_stalls = 0;
                sess.has_alerted = false;
                sess.last_alerted_severity = HangSeverity.Healthy;
            }
            const silent = computeSilentMs(sess.last_output_ms, sess.last_heartbeat_ms, now_ms);
            const sev = classifySeverity(
                silent,
                sess.waiting_for_approval,
                sess.long_running_tool,
                _.cfg,
            );
            sess.last_severity = sev;
            if (!sev.isAlertable()) {
                sess.consecutive_stalls = 0;
                sess.has_alerted = false;
                sess.last_alerted_severity = HangSeverity.Healthy;
            }
            return true;
        }
        return false;
    }

    /// Orca sleep-gap safeguard: notifies the watchdog that the host resumed from OS suspend,
    /// refreshing all sessions' heartbeat clocks so machine sleep never triggers false hang alerts.
    pub fn recordSystemResume(*_, now_ms: i64) {
        let i: usize = 0;
        while (i < _.sessions.length()) : (i += 1) {
            if (sess := _.sessions.atMut(i)) {
                sess.last_heartbeat_ms = maxI64(sess.last_heartbeat_ms, now_ms);
                sess.consecutive_stalls = 0;
                sess.has_alerted = false;
                sess.last_alerted_severity = HangSeverity.Healthy;
                sess.last_severity = if (sess.waiting_for_approval)
                    HangSeverity.WaitingForHuman
                else
                    HangSeverity.Healthy;
            }
        }
    }

    /// Evaluates a single session at `now_ms`, updating `last_severity` without modifying alert cooldown latches.
    pub fn evaluateSession(*_, session_id: []const u8, now_ms: i64): HangSeverity {
        const idx = _.findIndex(session_id) orelse return HangSeverity.Healthy;
        if (sess := _.sessions.atMut(idx)) {
            const silent = computeSilentMs(sess.last_output_ms, sess.last_heartbeat_ms, now_ms);
            const sev = classifySeverity(
                silent,
                sess.waiting_for_approval,
                sess.long_running_tool,
                _.cfg,
            );
            sess.last_severity = sev;
            if (!sev.isAlertable()) {
                sess.consecutive_stalls = 0;
                sess.has_alerted = false;
                sess.last_alerted_severity = HangSeverity.Healthy;
            }
            return sev;
        }
        return HangSeverity.Healthy;
    }

    /// Evaluates all watched sessions at `now_ms` and emits `HangAlert` items on severity
    /// escalations or after `cfg.alert_cooldown_ms` expires. Caller owns the returned vector
    /// and should clean it up with `deinitHangAlerts(*alerts)`.
    pub fn evaluateAll(
        *_,
        alloc: std.mem.Allocator,
        now_ms: i64,
    ): ManagedVec<HangAlert> ! HangWatchdogError {
        let alerts = ManagedVec<HangAlert>.init(alloc);
        errdefer deinitHangAlerts(*alerts);

        let i: usize = 0;
        while (i < _.sessions.length()) : (i += 1) {
            if (sess := _.sessions.atMut(i)) {
                const silent = computeSilentMs(sess.last_output_ms, sess.last_heartbeat_ms, now_ms);
                const sev = classifySeverity(
                    silent,
                    sess.waiting_for_approval,
                    sess.long_running_tool,
                    _.cfg,
                );
                sess.last_severity = sev;

                if (!sev.isAlertable()) {
                    sess.consecutive_stalls = 0;
                    sess.has_alerted = false;
                    sess.last_alerted_severity = HangSeverity.Healthy;
                    continue;
                }

                sess.consecutive_stalls = saturatingAddU32(sess.consecutive_stalls, 1);

                const is_escalation = !sess.has_alerted ||
                    (sev.rank() > sess.last_alerted_severity.rank());
                const elapsed_since_alert: i64 = if (sess.has_alerted && now_ms >= sess.last_alert_ms)
                    (std.math.sub(i64, now_ms, sess.last_alert_ms) catch std.math.maxInt(i64))
                else
                    0;
                const cooldown_elapsed = sess.has_alerted &&
                    now_ms >= sess.last_alert_ms &&
                    elapsed_since_alert >= _.cfg.alert_cooldown_ms;

                if (!is_escalation && !cooldown_elapsed) {
                    continue;
                }

                const hint = actionHintForSeverity(sev);
                let detail = buildAlertDetail(
                    alloc,
                    sev,
                    hint,
                    silent,
                    sess.long_running_tool,
                    sess.consecutive_stalls,
                )?;
                errdefer detail.deinit();

                let sid = OwnedStr.fromSlice(alloc, sess.session_id.asSlice()) catch return HangWatchdogError.OutOfMemory;
                errdefer sid.deinit();
                let hid = OwnedStr.fromSlice(alloc, sess.host_id.asSlice()) catch return HangWatchdogError.OutOfMemory;
                errdefer hid.deinit();

                alerts.reserve(1) catch return HangWatchdogError.OutOfMemory;
                let alert = HangAlert {
                    session_id: move sid,
                    host_id: move hid,
                    severity: sev,
                    action_hint: hint,
                    silent_ms: silent,
                    detail: move detail,
                    detected_at_ms: now_ms,
                    active: true,
                };
                alerts.appendAssumeCapacity(move alert);

                sess.has_alerted = true;
                sess.last_alert_ms = now_ms;
                sess.last_alerted_severity = sev;
            }
        }

        return alerts;
    }

    pub fn sessionCount(): usize {
        return _.sessions.length();
    }

    /// Counts sessions currently classified as `SuspectedHang` or `ConfirmedStalled` at `now_ms`.
    pub fn stalledCount(now_ms: i64): usize {
        let count: usize = 0;
        const list = _.sessions.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            const silent = computeSilentMs(list[i].last_output_ms, list[i].last_heartbeat_ms, now_ms);
            const sev = classifySeverity(
                silent,
                list[i].waiting_for_approval,
                list[i].long_running_tool,
                _.cfg,
            );
            if (sev.isStalled()) {
                count += 1;
            }
        }
        return count;
    }

    /// Counts all sessions currently in any alertable severity (`Slow`, `SuspectedHang`, `ConfirmedStalled`).
    pub fn alertingCount(now_ms: i64): usize {
        let count: usize = 0;
        const list = _.sessions.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            const silent = computeSilentMs(list[i].last_output_ms, list[i].last_heartbeat_ms, now_ms);
            const sev = classifySeverity(
                silent,
                list[i].waiting_for_approval,
                list[i].long_running_tool,
                _.cfg,
            );
            if (sev.isAlertable()) {
                count += 1;
            }
        }
        return count;
    }

    /// Counts sessions currently waiting on human approval (`waiting_for_approval == true`).
    pub fn waitingForHumanCount(): usize {
        let count: usize = 0;
        const list = _.sessions.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].waiting_for_approval) {
                count += 1;
            }
        }
        return count;
    }

    /// Returns a safe non-owning POD telemetry snapshot for `session_id`, if registered.
    pub fn sessionSnapshot(session_id: []const u8): WatchedSessionSnapshot? {
        const idx = _.findIndex(session_id) orelse return null;
        const list = _.sessions.asSlice();
        return WatchedSessionSnapshot {
            last_output_ms: list[idx].last_output_ms,
            last_heartbeat_ms: list[idx].last_heartbeat_ms,
            waiting_for_approval: list[idx].waiting_for_approval,
            long_running_tool: list[idx].long_running_tool,
            last_severity: list[idx].last_severity,
            last_alert_ms: list[idx].last_alert_ms,
            consecutive_stalls: list[idx].consecutive_stalls,
            total_bytes_seen: list[idx].total_bytes_seen,
        };
    }

    /// Serializes a slice of `HangAlert` items into a compact UTF-8 JSON payload.
    pub static fn serializeAlertsJson(
        alloc: std.mem.Allocator,
        alerts: []const HangAlert,
    ): OwnedBytes ! HangWatchdogError {
        return serializeAlertsJsonImpl(alloc, alerts);
    }
}

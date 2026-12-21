// Syslog RFC 3164 and RFC 5424 formatting support for `fern`.
// Ported from Rust `fern` v0.7.1 (`src/syslog.rs` and syslog output adapters in `src/log_impl.rs`).

const std = @import("std");
import { Level, Record } from "./log_types";

/// Standard BSD / RFC 5424 syslog facility codes (0..23).
pub enum SyslogFacility: u8 {
    kern = 0,
    user = 1,
    mail = 2,
    daemon = 3,
    auth = 4,
    syslog = 5,
    lpr = 6,
    news = 7,
    uucp = 8,
    cron = 9,
    authpriv = 10,
    ftp = 11,
    ntp = 12,
    security = 13,
    console = 14,
    clock = 15,
    local0 = 16,
    local1 = 17,
    local2 = 18,
    local3 = 19,
    local4 = 20,
    local5 = 21,
    local6 = 22,
    local7 = 23,

    /// Return the integer facility code shifted left by 3 (`facility * 8`).
    pub fn shiftedCode(): u16 {
        return @as(u16, @intFromEnum(_)) << 3;
    }

    /// Return the integer facility number (0..23).
    pub fn code(): u8 {
        return @intFromEnum(_);
    }

    /// Return the canonical lowercase facility name.
    pub fn asStr(): []const u8 {
        switch (_) {
            .kern => return "kern",
            .user => return "user",
            .mail => return "mail",
            .daemon => return "daemon",
            .auth => return "auth",
            .syslog => return "syslog",
            .lpr => return "lpr",
            .news => return "news",
            .uucp => return "uucp",
            .cron => return "cron",
            .authpriv => return "authpriv",
            .ftp => return "ftp",
            .ntp => return "ntp",
            .security => return "security",
            .console => return "console",
            .clock => return "clock",
            .local0 => return "local0",
            .local1 => return "local1",
            .local2 => return "local2",
            .local3 => return "local3",
            .local4 => return "local4",
            .local5 => return "local5",
            .local6 => return "local6",
            .local7 => return "local7",
        }
    }
}

/// RFC 5424 syslog severity levels (0 = Emergency .. 7 = Debug).
pub enum SyslogSeverity: u8 {
    emerg = 0,
    alert = 1,
    crit = 2,
    err = 3,
    warning = 4,
    notice = 5,
    info = 6,
    debug = 7,

    /// Map a `fern` `Level` to its standard syslog severity, matching upstream
    /// `fern`'s `Syslog3`/`Syslog4`/`Syslog6`/`Syslog7` dispatch:
    /// - `err`   -> `.err` (3)
    /// - `warn`  -> `.warning` (4)
    /// - `info`  -> `.info` (6)
    /// - `debug` -> `.debug` (7)
    /// - `trace` -> `.debug` (7)
    pub static fn fromLevel(level: Level): SyslogSeverity {
        switch (level) {
            .err => return .err,
            .warn => return .warning,
            .info => return .info,
            .debug => return .debug,
            .trace => return .debug,
        }
    }

    /// Return the numeric severity value (0..7).
    pub fn code(): u8 {
        return @intFromEnum(_);
    }
}

/// Compute the combined RFC 3164 / RFC 5424 PRI value: `(facility * 8) + severity`.
pub fn computePriority(facility: SyslogFacility, severity: SyslogSeverity): u16 {
    return facility.shiftedCode() + @as(u16, severity.code());
}

/// Syslog wire protocol format variant.
pub enum SyslogFormat: u8 {
    rfc3164,
    rfc5424,
}

/// Configuration for RFC 3164 BSD syslog formatting (mirrors `syslog::Formatter3164`).
pub struct Formatter3164 {
    facility: SyslogFacility = .user,
    hostname: ([]const u8)? = null,
    process: []const u8 = "app",
    pid: u32 = 0,

    /// Format a `Record` into an RFC 3164 syslog line:
    /// `<PRI>process[pid]: message` or `<PRI>hostname process[pid]: message`.
    pub fn formatRecord(alloc: std.mem.Allocator, record: Record): ![]u8 {
        const sev = SyslogSeverity.fromLevel(record.level());
        const pri = computePriority(_.facility, sev);
        if (host := _.hostname) {
            if (_.pid > 0) {
                return std.fmt.allocPrint(
                    alloc,
                    "<{d}>{s} {s}[{d}]: {s}",
                    .{ pri, host, _.process, _.pid, record.args() },
                );
            }
            return std.fmt.allocPrint(
                alloc,
                "<{d}>{s} {s}: {s}",
                .{ pri, host, _.process, record.args() },
            );
        }
        if (_.pid > 0) {
            return std.fmt.allocPrint(
                alloc,
                "<{d}>{s}[{d}]: {s}",
                .{ pri, _.process, _.pid, record.args() },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "<{d}>{s}: {s}",
            .{ pri, _.process, record.args() },
        );
    }
}

/// Configuration for RFC 5424 structured syslog formatting (mirrors `syslog::Formatter5424`).
pub struct Formatter5424 {
    facility: SyslogFacility = .user,
    hostname: ([]const u8)? = null,
    process: []const u8 = "app",
    pid: u32 = 0,
    msg_id: ([]const u8)? = null,
    structured_data: ([]const u8)? = null,

    /// Format a `Record` into an RFC 5424 syslog frame:
    /// `<PRI>1 - HOST APP PID MSGID SD MESSAGE`.
    pub fn formatRecord(alloc: std.mem.Allocator, record: Record): ![]u8 {
        const sev = SyslogSeverity.fromLevel(record.level());
        const pri = computePriority(_.facility, sev);
        const host = _.hostname orelse "-";
        const msgid = _.msg_id orelse "-";
        const sd = _.structured_data orelse "-";
        if (_.pid > 0) {
            return std.fmt.allocPrint(
                alloc,
                "<{d}>1 - {s} {s} {d} {s} {s} {s}",
                .{ pri, host, _.process, _.pid, msgid, sd, record.args() },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "<{d}>1 - {s} {s} - {s} {s} {s}",
            .{ pri, host, _.process, msgid, sd, record.args() },
        );
    }
}

/// Callback invoked for each formatted syslog packet.
pub type SyslogEmitFn = *const fn (*anyopaque, []const u8) void;

/// Syslog output backend supporting both RFC 3164 and RFC 5424 formatting.
///
/// Can emit formatted syslog packets to a user-provided sink callback or store
/// them in an internal `ArrayList([]u8)` capture buffer when `emit_fn == null`.
pub struct SyslogOutput {
    alloc: std.mem.Allocator,
    format_kind: SyslogFormat,
    fmt3164: Formatter3164,
    fmt5424: Formatter5424,
    emit_ctx: (*anyopaque)? = null,
    emit_fn: SyslogEmitFn? = null,
    captured: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    /// Construct an RFC 3164 syslog output.
    pub static fn init3164(alloc: std.mem.Allocator, formatter: Formatter3164): SyslogOutput {
        return SyslogOutput {
            alloc: alloc,
            format_kind: .rfc3164,
            fmt3164: formatter,
            fmt5424: Formatter5424 {},
        };
    }

    /// Construct an RFC 5424 syslog output.
    pub static fn init5424(alloc: std.mem.Allocator, formatter: Formatter5424): SyslogOutput {
        return SyslogOutput {
            alloc: alloc,
            format_kind: .rfc5424,
            fmt3164: Formatter3164 {},
            fmt5424: formatter,
        };
    }

    /// Attach a custom sink callback for emitted syslog lines.
    pub fn withEmitter(ctx: *anyopaque, callback: SyslogEmitFn): SyslogOutput {
        return SyslogOutput {
            alloc: _.alloc,
            format_kind: _.format_kind,
            fmt3164: _.fmt3164,
            fmt5424: _.fmt5424,
            emit_ctx: ctx,
            emit_fn: callback,
            captured: _.captured,
        };
    }

    /// Format and emit `record`.
    pub fn logRecord(*_, record: Record) {
        const line = switch (_.format_kind) {
            .rfc3164 => _.fmt3164.formatRecord(_.alloc, record) catch return,
            .rfc5424 => _.fmt5424.formatRecord(_.alloc, record) catch return,
        };
        if (cb := _.emit_fn) {
            if (ctx := _.emit_ctx) {
                cb(ctx, line);
                unsafe { _.alloc.free(line); }
                return;
            }
        }
        _.captured.append(_.alloc, line) catch {
            unsafe { _.alloc.free(line); }
        };
    }

    /// Return captured syslog lines (when no external emitter was attached).
    pub fn messages(): []const []u8 {
        return _.captured.items;
    }

    /// Release all captured syslog lines.
    pub fn deinit(*_) {
        for (msg of _.captured.items) {
            unsafe { _.alloc.free(msg); }
        }
        _.captured.deinit(_.alloc);
    }
}

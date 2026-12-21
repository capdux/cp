// Tracing target/level filter parser and evaluator for console-subscriber (src/builder.rs).

const std = @import("std");
import { strEq, startsWith, eqIgnoreCase } from "cap:ascii";

/// Tracing verbosity level filter matching `tracing_core::LevelFilter`.
pub enum LevelFilter: u8 {
    Off = 0,
    Error = 1,
    Warn = 2,
    Info = 3,
    Debug = 4,
    Trace = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Off => "off",
            .Error => "error",
            .Warn => "warn",
            .Info => "info",
            .Debug => "debug",
            .Trace => "trace",
        };
    }

    pub static fn parse(s: []const u8): LevelFilter? {
        if (eqIgnoreCase(s, "off")) return .Off;
        if (eqIgnoreCase(s, "error")) return .Error;
        if (eqIgnoreCase(s, "warn")) return .Warn;
        if (eqIgnoreCase(s, "info")) return .Info;
        if (eqIgnoreCase(s, "debug")) return .Debug;
        if (eqIgnoreCase(s, "trace")) return .Trace;
        return null;
    }

    pub fn allows(event_level: LevelFilter): bool {
        return @intFromEnum(event_level) <= @intFromEnum(_) && _ != .Off;
    }
}

/// Single filter directive such as `tokio=trace`, `runtime=trace`, or global `info`.
pub struct FilterDirective {
    target: []u8 = [],
    level: LevelFilter = .Info,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target.len > 0) { unsafe { alloc.free(_.target); } _.target = []; }
    }

    /// Check if this directive matches a tracing target string (exact match or `target::...` prefix).
    pub fn matchesTarget(target: []const u8): bool {
        if (_.target.len == 0) return true;
        if (strEq(target, _.target)) return true;
        if (target.len > _.target.len + 2 && startsWith(target, _.target)) {
            return target[_.target.len] == ':' && target[_.target.len + 1] == ':';
        }
        return false;
    }
}

/// Parsed `RUST_LOG` / console instrumentation filter specification.
/// Mirrors `console_filter()` in upstream `console-subscriber/src/builder.rs`,
/// automatically ensuring `tokio=trace` and `runtime=trace` directives are enabled.
pub struct ConsoleFilter {
    directives: std.ArrayList(FilterDirective) = std.ArrayList(FilterDirective).empty,
    default_level: LevelFilter = .Error,

    pub static fn init(): ConsoleFilter {
        return ConsoleFilter{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
    }

    /// Build the default console filter (`tokio=trace,runtime=trace`).
    pub static fn defaultConsole(alloc: std.mem.Allocator): ConsoleFilter! {
        let f = ConsoleFilter.init();
        errdefer f.deinit(alloc);
        f.addDirective(alloc, "tokio", .Trace)?;
        f.addDirective(alloc, "runtime", .Trace)?;
        return f;
    }

    /// Parse a comma-separated directive string like `"info,tokio=trace,runtime=trace,hyper=warn"`.
    pub static fn parse(alloc: std.mem.Allocator, spec: []const u8): ConsoleFilter! {
        let f = ConsoleFilter.init();
        errdefer f.deinit(alloc);

        let start: usize = 0;
        while (start <= spec.len) {
            let end = start;
            while (end < spec.len && spec[end] != ',') : (end += 1) {}
            const part = std.mem.trim(u8, spec[start..end], " \t\r\n");
            if (part.len > 0) {
                if (eq_idx := std.mem.indexOfScalar(u8, part, '=')) {
                    const target = std.mem.trim(u8, part[0..eq_idx], " \t");
                    const lvl_str = std.mem.trim(u8, part[eq_idx + 1 ..], " \t");
                    if (lvl := LevelFilter.parse(lvl_str)) {
                        f.addDirective(alloc, target, lvl)?;
                    }
                } else {
                    if (lvl := LevelFilter.parse(part)) {
                        f.default_level = lvl;
                    } else {
                        // Target without explicit level defaults to Trace
                        f.addDirective(alloc, part, .Trace)?;
                    }
                }
            }
            if (end >= spec.len) break;
            start = end + 1;
        }
        return f;
    }

    pub fn addDirective(*_, alloc: std.mem.Allocator, target: []const u8, level: LevelFilter): !void {
        if (target.len == 0) {
            _.default_level = level;
            return;
        }
        for (*d of _.directives.items) {
            if (strEq(d.target, target)) {
                d.level = level;
                return;
            }
        }
        _.directives.append(alloc, FilterDirective{
            target: unsafe { alloc.dupe(u8, target) }?,
            level: level,
        })?;
    }

    /// Ensure `tokio=trace` and `runtime=trace` are present for console instrumentation.
    pub fn ensureTokioTrace(*_, alloc: std.mem.Allocator): !void {
        _.addDirective(alloc, "tokio", .Trace)?;
        _.addDirective(alloc, "runtime", .Trace)?;
    }

    /// Evaluate whether an event/span at `(target, level)` is enabled.
    /// Longest matching target prefix wins; falls back to `default_level`.
    pub fn isEnabled(target: []const u8, level: LevelFilter): bool {
        let best_len: usize = 0;
        let best_level: LevelFilter = _.default_level;
        let matched = false;
        for (d of _.directives.items) {
            if (d.matchesTarget(target)) {
                if (!matched || d.target.len >= best_len) {
                    matched = true;
                    best_len = d.target.len;
                    best_level = d.level;
                }
            }
        }
        return best_level.allows(level);
    }

    pub fn directiveCount(): usize {
        return _.directives.items.len;
    }

    /// Format the filter back into a comma-separated directive string.
    pub fn toSpecString(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        buf.appendSlice(alloc, _.default_level.asStr())?;
        for (d of _.directives.items) {
            buf.append(alloc, ',')?;
            buf.appendSlice(alloc, d.target)?;
            buf.append(alloc, '=')?;
            buf.appendSlice(alloc, d.level.asStr())?;
        }
        return buf.toOwnedSlice(alloc);
    }
}

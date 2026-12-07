// gix-trace/src/env_filter.cp — `GIX_TRACE` / `RUST_LOG` directive parser and target/level matcher.
// Supports comma-separated directives like `gix_pack=detail,gix_odb=coarse,warn`.

import { Level, EventLevel } from "./level.cp";
import { LayerFilter } from "./processor.cp";

const std = @import("std");
const builtin = @import("builtin");

/// Maximum number of parsed filter directives stored inline.
pub const MAX_DIRECTIVES: usize = 32;

/// Single parsed filter directive (`target=level` or global `level`).
pub struct EnvDirective {
    target_prefix: []const u8 = "",
    span_level: Level = Level.Detail,
    event_level: EventLevel = EventLevel.Trace,
    has_span_level: bool = false,
    has_event_level: bool = false,
    disabled: bool = false,

    /// Parse a single directive token (e.g. `"gix_pack=detail"`, `"warn"`, `"off"`, `"gix::odb=off"`).
    pub static fn parse(raw: []const u8): EnvDirective? {
        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (trimmed.len == 0) return null;

        let target: []const u8 = "";
        let level_part: []const u8 = trimmed;
        if (eq_idx := std.mem.indexOfScalar(u8, trimmed, '=')) {
            target = std.mem.trim(u8, trimmed[0..eq_idx], " \t");
            level_part = std.mem.trim(u8, trimmed[eq_idx + 1 ..], " \t");
        }

        if (std.ascii.eqlIgnoreCase(level_part, "off") || std.ascii.eqlIgnoreCase(level_part, "none")) {
            return EnvDirective {
                target_prefix: target,
                disabled: true,
            };
        }
        if (sl := Level.fromStr(level_part)) {
            return EnvDirective {
                target_prefix: target,
                span_level: sl,
                event_level: if (sl == Level.Coarse) EventLevel.Info else EventLevel.Trace,
                has_span_level: true,
                has_event_level: true,
            };
        }
        if (el := EventLevel.fromStr(level_part)) {
            return EnvDirective {
                target_prefix: target,
                span_level: if (@intFromEnum(el) <= @intFromEnum(EventLevel.Info)) Level.Coarse else Level.Detail,
                event_level: el,
                has_span_level: true,
                has_event_level: true,
            };
        }
        // Bare target without `=level` enables Detail + Trace for that target.
        if (target.len == 0) {
            return EnvDirective {
                target_prefix: trimmed,
                span_level: Level.Detail,
                event_level: EventLevel.Trace,
                has_span_level: true,
                has_event_level: true,
            };
        }
        return null;
    }

    /// Return `true` if this directive applies to `target`.
    pub fn matchesTarget(target: []const u8): bool {
        if (_.target_prefix.len == 0) return true;
        return std.mem.startsWith(u8, target, _.target_prefix);
    }
}

/// Multi-directive environment filter parsed from `GIX_TRACE` or `RUST_LOG`.
pub struct EnvFilter {
    directives: [MAX_DIRECTIVES]EnvDirective = std.mem.zeroes([MAX_DIRECTIVES]EnvDirective),
    count: usize = 0,
    default_span_level: Level = Level.Coarse,
    default_event_level: EventLevel = EventLevel.Info,

    pub static fn default(): EnvFilter {
        return EnvFilter {};
    }

    /// Parse a comma-separated filter specification string.
    pub static fn parse(spec: []const u8): EnvFilter {
        let f = EnvFilter {};
        let start: usize = 0;
        let i: usize = 0;
        while (i <= spec.len) {
            if (i == spec.len || spec[i] == ',') {
                const seg = spec[start..i];
                if (dir := EnvDirective.parse(seg)) {
                    if (dir.target_prefix.len == 0) {
                        if (dir.disabled) {
                            f.default_span_level = Level.Coarse;
                            f.default_event_level = EventLevel.Error;
                        } else {
                            f.default_span_level = dir.span_level;
                            f.default_event_level = dir.event_level;
                        }
                    }
                    if (f.count < MAX_DIRECTIVES) {
                        f.directives[f.count] = dir;
                        f.count += 1;
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        return f;
    }

    /// Load filter from environment variable `GIX_TRACE` (falling back to `RUST_LOG`).
    pub static fn fromEnv(): EnvFilter {
        if (builtin.os.tag == .windows || builtin.os.tag == .wasi) {
            return EnvFilter.default();
        }
        if (raw := std.c.getenv("GIX_TRACE")) {
            return EnvFilter.parse(std.mem.span(raw));
        }
        if (raw := std.c.getenv("RUST_LOG")) {
            return EnvFilter.parse(std.mem.span(raw));
        }
        return EnvFilter.default();
    }

    pub fn len(): usize {
        return _.count;
    }

    /// Find the most specific matching directive (longest `target_prefix`) for `target`.
    fn bestMatch(target: []const u8): EnvDirective? {
        let best: EnvDirective? = null;
        let best_len: usize = 0;
        let matched_any = false;
        for (i of 0.._.count) {
            const d = _.directives[i];
            if (d.matchesTarget(target)) {
                if (!matched_any || d.target_prefix.len >= best_len) {
                    best = d;
                    best_len = d.target_prefix.len;
                    matched_any = true;
                }
            }
        }
        return best;
    }

    /// Return `true` if a span of `(lvl, target)` is permitted by this `EnvFilter`.
    pub fn allowsSpan(lvl: Level, target: []const u8): bool {
        if (d := _.bestMatch(target)) {
            if (d.disabled) return false;
            return lvl.isEnabledUnder(d.span_level);
        }
        return lvl.isEnabledUnder(_.default_span_level);
    }

    /// Return `true` if an event of `(lvl, target)` is permitted by this `EnvFilter`.
    pub fn allowsEvent(lvl: EventLevel, target: []const u8): bool {
        if (d := _.bestMatch(target)) {
            if (d.disabled) return false;
            return lvl.isEnabledUnder(d.event_level);
        }
        return lvl.isEnabledUnder(_.default_event_level);
    }

    /// Convert default thresholds into a coarse `LayerFilter`.
    pub fn toLayerFilter(): LayerFilter {
        return LayerFilter {
            max_level: _.default_span_level,
            max_event_level: _.default_event_level,
            target_prefix: "",
            enabled: true,
        };
    }
}

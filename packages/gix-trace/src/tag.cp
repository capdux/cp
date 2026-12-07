// gix-trace/src/tag.cp — Event/span visual tags, icons, suffixes, and tag builders.
// Mirrors upstream `gix-trace/src/forest/tag.rs`.

import { Level, EventLevel } from "./level.cp";

const std = @import("std");

/// Prefix/suffix tag metadata attached to a formatted tree node (`gix_trace::forest::Tag`).
pub struct Tag {
    prefix: []const u8 = "",
    suffix: []const u8 = "",
    icon: []const u8 = "",
    ansi_color: []const u8 = "",

    pub static fn empty(): Tag {
        return Tag {};
    }

    pub static fn init(prefix: []const u8, suffix: []const u8, icon: []const u8): Tag {
        return Tag {
            prefix: prefix,
            suffix: suffix,
            icon: icon,
            ansi_color: "",
        };
    }

    pub fn isEmpty(): bool {
        return _.prefix.len == 0 && _.suffix.len == 0 && _.icon.len == 0;
    }

    pub fn eql(other: Tag): bool {
        return std.mem.eql(u8, _.prefix, other.prefix) &&
            std.mem.eql(u8, _.suffix, other.suffix) &&
            std.mem.eql(u8, _.icon, other.icon);
    }

    /// Format tag badge into `buf` (e.g. `"[INFO] "` or `"! ERROR "` when icons enabled).
    pub fn formatBadge(buf: []u8, use_icons: bool, use_ansi: bool): []const u8 {
        if (_.isEmpty()) return buf[0..0];
        let pos: usize = 0;

        if (use_ansi && _.ansi_color.len > 0) {
            if (pos + _.ansi_color.len <= buf.len) {
                @memcpy(buf[pos .. pos + _.ansi_color.len], _.ansi_color);
                pos += _.ansi_color.len;
            }
        }
        if (use_icons && _.icon.len > 0) {
            if (pos + _.icon.len <= buf.len) {
                @memcpy(buf[pos .. pos + _.icon.len], _.icon);
                pos += _.icon.len;
            }
            if (pos < buf.len) {
                buf[pos] = ' ';
                pos += 1;
            }
        }
        if (_.prefix.len > 0) {
            if (pos + _.prefix.len <= buf.len) {
                @memcpy(buf[pos .. pos + _.prefix.len], _.prefix);
                pos += _.prefix.len;
            }
        }
        if (_.suffix.len > 0) {
            if (_.prefix.len > 0 && pos < buf.len) {
                buf[pos] = '.';
                pos += 1;
            }
            if (pos + _.suffix.len <= buf.len) {
                @memcpy(buf[pos .. pos + _.suffix.len], _.suffix);
                pos += _.suffix.len;
            }
        }
        if (use_ansi && _.ansi_color.len > 0) {
            const reset = "\x1b[0m";
            if (pos + reset.len <= buf.len) {
                @memcpy(buf[pos .. pos + reset.len], reset);
                pos += reset.len;
            }
        }
        return buf[0..pos];
    }
}

/// Fluent builder for constructing a `Tag` (`gix_trace::forest::tag::Builder`).
pub struct TagBuilder {
    prefix_str: []const u8 = "",
    suffix_str: []const u8 = "",
    icon_str: []const u8 = "",
    ansi_str: []const u8 = "",

    pub static fn init(): TagBuilder {
        return TagBuilder {};
    }

    pub fn withPrefix(*_, p: []const u8): *TagBuilder {
        _.prefix_str = p;
        return _;
    }

    pub fn withSuffix(*_, s: []const u8): *TagBuilder {
        _.suffix_str = s;
        return _;
    }

    pub fn withIcon(*_, ic: []const u8): *TagBuilder {
        _.icon_str = ic;
        return _;
    }

    pub fn withAnsiColor(*_, code: []const u8): *TagBuilder {
        _.ansi_str = code;
        return _;
    }

    pub fn build(): Tag {
        return Tag {
            prefix: _.prefix_str,
            suffix: _.suffix_str,
            icon: _.icon_str,
            ansi_color: _.ansi_str,
        };
    }
}

/// No-op tag parser returning `null` for all events (`gix_trace::forest::NoTag`).
pub struct NoTag {
    pub static fn init(): NoTag {
        return NoTag {};
    }

    pub fn parseEvent(lvl: EventLevel, target: []const u8): Tag? {
        * = _;
        * = lvl;
        * = target;
        return null;
    }

    pub fn parseSpan(lvl: Level, target: []const u8): Tag? {
        * = _;
        * = lvl;
        * = target;
        return null;
    }
}

/// Default tag parser mapping `EventLevel` and `Level` to readable icons, suffixes, and ANSI colors.
pub struct DefaultTagParser {
    include_target_prefix: bool = false,

    pub static fn init(): DefaultTagParser {
        return DefaultTagParser { include_target_prefix: false };
    }

    pub static fn withTargetPrefix(): DefaultTagParser {
        return DefaultTagParser { include_target_prefix: true };
    }

    pub fn parseEvent(lvl: EventLevel, target: []const u8): Tag {
        const pfx: []const u8 = if (_.include_target_prefix) target else "";
        return switch (lvl) {
            .Error => Tag { prefix: pfx, suffix: "ERROR", icon: "x", ansi_color: "\x1b[31m" },
            .Warn => Tag { prefix: pfx, suffix: "WARN", icon: "!", ansi_color: "\x1b[33m" },
            .Info => Tag { prefix: pfx, suffix: "INFO", icon: "i", ansi_color: "\x1b[32m" },
            .Debug => Tag { prefix: pfx, suffix: "DEBUG", icon: "d", ansi_color: "\x1b[34m" },
            .Trace => Tag { prefix: pfx, suffix: "TRACE", icon: "t", ansi_color: "\x1b[35m" },
        };
    }

    pub fn parseSpan(lvl: Level, target: []const u8): Tag {
        const pfx: []const u8 = if (_.include_target_prefix) target else "";
        return switch (lvl) {
            .Coarse => Tag { prefix: pfx, suffix: "COARSE", icon: "*", ansi_color: "\x1b[36m" },
            .Detail => Tag { prefix: pfx, suffix: "DETAIL", icon: "-", ansi_color: "\x1b[90m" },
        };
    }
}

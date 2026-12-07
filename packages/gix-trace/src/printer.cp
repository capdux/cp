// gix-trace/src/printer.cp — Forest tree pretty-printer, FilteredPretty, and TestCapturePrinter.
// Mirrors upstream `gix-trace/src/forest/printer/mod.rs` and `forest/printer/pretty.rs`.

import { Vec } from "cap:collections";
import { Level, EventLevel } from "./level.cp";
import { formatDurationNs, selfPercent } from "./cpu.cp";
import { TreeArena, TreeNodeKind, NO_PARENT } from "./tree.cp";

const std = @import("std");

/// Indentation glyph styles for tree branches.
pub enum IndentKind: u8 {
    /// Continuation vertical line (`│  ` or `|  `)
    Pipe = 0,
    /// Blank continuation (`   `)
    Space = 1,
    /// Mid-sibling branch (`├─ ` or `+- `)
    Tee = 2,
    /// Final-sibling branch (`└─ ` or `\- `)
    Corner = 3,
}

/// Configuration controlling forest pretty-printing (`gix_trace::forest::printer::Pretty`).
pub struct PrettyConfig {
    /// Use ASCII connectors (`|`, `+-`, `\-`) instead of UTF-8 box-drawing (`│`, `├─`, `└─`).
    ascii_only: bool = false,
    /// Include formatted wall-clock duration on spans.
    show_wall_time: bool = true,
    /// Include CPU time / utilization when non-zero.
    show_cpu_time: bool = true,
    /// Include span self-time percentage when a span has child spans.
    show_self_percent: bool = true,
    /// Include target module name (e.g. `gix::pack`).
    show_target: bool = false,
    /// Include structured key=value fields.
    show_fields: bool = true,
    /// Include tag icons and badges.
    show_tags: bool = true,
    /// Emit ANSI escape sequences for colored tags.
    use_ansi: bool = false,
    /// Maximum nesting depth to render (`0` = unlimited).
    max_depth: usize = 0,
    /// Minimum span duration in nanoseconds to display (`0` = display all).
    min_duration_ns: u64 = 0,
    /// Optional target prefix filter (empty = accept all targets).
    target_prefix: []const u8 = "",
    /// Maximum event severity to display.
    max_event_level: EventLevel = EventLevel.Trace,
    /// Maximum span granularity level to display.
    max_span_level: Level = Level.Detail,

    pub static fn default(): PrettyConfig {
        return PrettyConfig {};
    }

    pub static fn compactAscii(): PrettyConfig {
        return PrettyConfig {
            ascii_only: true,
            show_wall_time: true,
            show_cpu_time: false,
            show_self_percent: false,
            show_target: false,
            show_fields: true,
            show_tags: true,
            use_ansi: false,
        };
    }

    pub static fn filtered(min_ns: u64, target_pfx: []const u8): PrettyConfig {
        return PrettyConfig {
            min_duration_ns: min_ns,
            target_prefix: target_pfx,
        };
    }
}

/// Helper to append strings into a `Vec<u8>` output buffer.
fn pushSlice(out: *Vec<u8>, s: []const u8) {
    for (i of 0..s.len) {
        out.push(s[i]);
    }
}

/// Forest tree formatter rendering a `TreeArena` into indented multi-line text.
pub struct PrettyFormatter {
    config: PrettyConfig = PrettyConfig.default(),

    pub static fn init(): PrettyFormatter {
        return PrettyFormatter { config: PrettyConfig.default() };
    }

    pub static fn withConfig(cfg: PrettyConfig): PrettyFormatter {
        return PrettyFormatter { config: cfg };
    }

    fn glyph(kind: IndentKind): []const u8 {
        if (_.config.ascii_only) {
            return switch (kind) {
                .Pipe => "|  ",
                .Space => "   ",
                .Tee => "+- ",
                .Corner => "\\- ",
            };
        }
        return switch (kind) {
            .Pipe => "│  ",
            .Space => "   ",
            .Tee => "├─ ",
            .Corner => "└─ ",
        };
    }

    fn matchesTarget(tgt: []const u8): bool {
        if (_.config.target_prefix.len == 0) return true;
        return std.mem.startsWith(u8, tgt, _.config.target_prefix);
    }

    fn shouldIncludeNode(arena: *const TreeArena, node_id: usize): bool {
        const node = arena.getNode(node_id) orelse return false;
        if (!_.matchesTarget(node.target())) return false;
        if (node.kind == TreeNodeKind.Span) {
            if (!node.span.level.isEnabledUnder(_.config.max_span_level)) return false;
            if (_.config.min_duration_ns > 0 && node.span.total_duration_ns < _.config.min_duration_ns) {
                return false;
            }
            return true;
        }
        return node.event.level.isEnabledUnder(_.config.max_event_level);
    }

    fn writeIndent(out: *Vec<u8>, ancestors: []const bool, is_last: bool) {
        for (i of 0..ancestors.len) {
            pushSlice(out, if (ancestors[i]) _.glyph(IndentKind.Space) else _.glyph(IndentKind.Pipe));
        }
        if (ancestors.len > 0 || is_last) {
            // Root nodes have no leading connector; child nodes get Tee or Corner.
            if (ancestors.len > 0) {
                pushSlice(out, if (is_last) _.glyph(IndentKind.Corner) else _.glyph(IndentKind.Tee));
            }
        }
    }

    fn formatNode(
        arena: *const TreeArena,
        node_id: usize,
        ancestors: *Vec<bool>,
        is_last: bool,
        depth: usize,
        out: *Vec<u8>,
    ) {
        if (_.config.max_depth > 0 && depth >= _.config.max_depth) return;
        if (!_.shouldIncludeNode(arena, node_id)) return;
        const node = arena.getNode(node_id) orelse return;

        // Indentation prefix
        for (i of 0..ancestors.len) {
            const anc_last = ancestors.asSlice()[i];
            if (i + 1 == ancestors.len) {
                pushSlice(out, if (anc_last) _.glyph(IndentKind.Corner) else _.glyph(IndentKind.Tee));
            } else {
                pushSlice(out, if (anc_last) _.glyph(IndentKind.Space) else _.glyph(IndentKind.Pipe));
            }
        }

        if (node.kind == TreeNodeKind.Span) {
            const sp = node.span;
            // Optional tag badge
            if (_.config.show_tags) {
                if (t := sp.tag) {
                    let tbuf: [64]u8 = undefined;
                    const badge = t.formatBadge(&tbuf, true, _.config.use_ansi);
                    if (badge.len > 0) {
                        pushSlice(out, "[");
                        pushSlice(out, badge);
                        pushSlice(out, "] ");
                    }
                }
            }
            if (_.config.show_target && sp.target.len > 0) {
                pushSlice(out, sp.target);
                pushSlice(out, "::");
            }
            pushSlice(out, sp.name);

            // Duration & CPU metrics
            if (_.config.show_wall_time) {
                let dbuf: [32]u8 = undefined;
                const dstr = formatDurationNs(sp.total_duration_ns, &dbuf);
                pushSlice(out, " [ ");
                pushSlice(out, dstr);
                if (_.config.show_self_percent && sp.child_count > 0 && sp.total_duration_ns > 0) {
                    const pct = selfPercent(sp.baseDurationNs(), sp.total_duration_ns);
                    let pbuf: [24]u8 = undefined;
                    const pstr = std.fmt.bufPrint(&pbuf, " | {d:.1}%", .{pct}) catch "";
                    pushSlice(out, pstr);
                }
                if (_.config.show_cpu_time && !sp.cpu_time.isZero()) {
                    let cbuf: [32]u8 = undefined;
                    const cstr = formatDurationNs(sp.cpu_time.total_ns, &cbuf);
                    pushSlice(out, " | cpu=");
                    pushSlice(out, cstr);
                }
                pushSlice(out, " ]");
            }

            // Fields
            if (_.config.show_fields && !sp.fields.isEmpty()) {
                let fbuf: [512]u8 = undefined;
                const fstr = sp.fields.formatAll(&fbuf, ", ");
                if (fstr.len > 0) {
                    pushSlice(out, " { ");
                    pushSlice(out, fstr);
                    pushSlice(out, " }");
                }
            }
            pushSlice(out, "\n");

            // Recurse into children
            let child = sp.first_child;
            while (child != NO_PARENT) {
                const cnode = arena.getNode(child) orelse break;
                const next = cnode.next_sibling;
                ancestors.push(next == NO_PARENT);
                _.formatNode(arena, child, ancestors, next == NO_PARENT, depth + 1, out);
                * = ancestors.pop();
                child = next;
            }
        } else {
            const ev = node.event;
            if (_.config.show_tags) {
                if (t := ev.tag) {
                    let tbuf: [64]u8 = undefined;
                    const badge = t.formatBadge(&tbuf, true, _.config.use_ansi);
                    if (badge.len > 0) {
                        pushSlice(out, "[");
                        pushSlice(out, badge);
                        pushSlice(out, "] ");
                    }
                } else {
                    pushSlice(out, "[");
                    pushSlice(out, ev.level.toStr());
                    pushSlice(out, "] ");
                }
            }
            if (_.config.show_target && ev.target.len > 0) {
                pushSlice(out, ev.target);
                pushSlice(out, "::");
            }
            pushSlice(out, ev.msg);
            if (_.config.show_fields && !ev.fields.isEmpty()) {
                let fbuf: [512]u8 = undefined;
                const fstr = ev.fields.formatAll(&fbuf, ", ");
                if (fstr.len > 0) {
                    pushSlice(out, " { ");
                    pushSlice(out, fstr);
                    pushSlice(out, " }");
                }
            }
            pushSlice(out, "\n");
        }
        * = is_last;
    }

    /// Format the entire `TreeArena` into a `Vec<u8>` buffer.
    pub fn formatArena(arena: *const TreeArena, out: *Vec<u8>) {
        let ancestors = Vec<bool>.init();
        defer ancestors.deinit();
        const roots = arena.rootIds();
        for (i of 0..roots.len) {
            _.formatNode(arena, roots[i], &ancestors, i + 1 == roots.len, 0, out);
        }
    }
}

/// Filtered pretty-printer wrapping `PrettyFormatter` with duration/level/target predicates.
pub struct FilteredPretty {
    formatter: PrettyFormatter,

    pub static fn init(min_duration_ns: u64, target_prefix: []const u8): FilteredPretty {
        return FilteredPretty {
            formatter: PrettyFormatter.withConfig(PrettyConfig.filtered(min_duration_ns, target_prefix)),
        };
    }

    pub fn formatArena(arena: *const TreeArena, out: *Vec<u8>) {
        _.formatter.formatArena(arena, out);
    }
}

/// Capturing printer for tests (`gix_trace::forest::TestCapturePrinter`).
pub struct TestCapturePrinter {
    formatter: PrettyFormatter,
    buffer: Vec<u8>,
    tree_count: usize = 0,

    pub static fn init(): TestCapturePrinter {
        return TestCapturePrinter {
            formatter: PrettyFormatter.withConfig(PrettyConfig.compactAscii()),
            buffer: Vec<u8>.init(),
            tree_count: 0,
        };
    }

    pub static fn withConfig(cfg: PrettyConfig): TestCapturePrinter {
        return TestCapturePrinter {
            formatter: PrettyFormatter.withConfig(cfg),
            buffer: Vec<u8>.init(),
            tree_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit();
    }

    pub fn printArena(*_, arena: *const TreeArena) {
        _.formatter.formatArena(arena, &_.buffer);
        _.tree_count += 1;
    }

    pub fn output(): []const u8 {
        return _.buffer.asSlice();
    }

    pub fn clear(*_) {
        _.buffer.clearRetainingCapacity();
        _.tree_count = 0;
    }
}

/// Output stream target for `StreamPrinter`.
pub enum OutputStream: u8 {
    Stdout = 1,
    Stderr = 2,
}

/// Printer writing formatted trees to stdout or stderr (`MakeStdout` / `MakeStderr`).
pub struct StreamPrinter {
    formatter: PrettyFormatter,
    stream: OutputStream = OutputStream.Stderr,

    pub static fn stdout(): StreamPrinter {
        return StreamPrinter {
            formatter: PrettyFormatter.init(),
            stream: OutputStream.Stdout,
        };
    }

    pub static fn stderr(): StreamPrinter {
        return StreamPrinter {
            formatter: PrettyFormatter.init(),
            stream: OutputStream.Stderr,
        };
    }

    pub fn printArena(arena: *const TreeArena) {
        let buf = Vec<u8>.init();
        defer buf.deinit();
        _.formatter.formatArena(arena, &buf);
        const bytes = buf.asSlice();
        if (bytes.len == 0) return;
        const fd: i32 = if (_.stream == OutputStream.Stdout) 1 else 2;
        * = std.posix.system.write(fd, bytes.ptr, bytes.len);
    }
}

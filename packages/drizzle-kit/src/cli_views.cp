// Terminal UI rendering, box-drawn banners, ASCII migration status tables,
// interactive rename selector models, and diagnostic formatters.
// Ported from drizzle-kit@0.31.11 (src/cli/views.ts, src/cli/selector-ui.ts).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    DRIZZLE_KIT_VERSION,
    Dialect,
    Journal,
    Diagnostic,
    DiagnosticLevel,
    SqlBuilder,
} from "./types.cp";
import { JsonStatement } from "./json_statements.cp";

// ============================================================================
// ANSI Color Helpers (optional, clean plain-text fallback when use_color = false)
// ============================================================================

pub const ANSI_RESET: []const u8 = "\x1b[0m";
pub const ANSI_BOLD: []const u8 = "\x1b[1m";
pub const ANSI_DIM: []const u8 = "\x1b[2m";
pub const ANSI_RED: []const u8 = "\x1b[31m";
pub const ANSI_GREEN: []const u8 = "\x1b[32m";
pub const ANSI_YELLOW: []const u8 = "\x1b[33m";
pub const ANSI_BLUE: []const u8 = "\x1b[34m";
pub const ANSI_CYAN: []const u8 = "\x1b[36m";

/// Wraps `text` in an ANSI escape code if `use_color` is true.
pub fn styleText(allocator: std.mem.Allocator, text: []const u8, ansi_code: []const u8, use_color: bool): ![]u8 {
    if (!use_color) return try unsafe { allocator.dupe(u8, text) };
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ ansi_code, text, ANSI_RESET });
}

// ============================================================================
// Rename Selector UI Model (create vs rename prompt)
// ============================================================================

pub enum SelectorChoiceKind {
    create_new,
    rename_existing,
}

pub struct SelectorOption {
    pub kind: SelectorChoiceKind = .create_new,
    pub old_name: []const u8 = "",
    pub new_name: []const u8 = "",
    pub label: []const u8 = "",
}

pub struct RenameSelectorPrompt {
    pub entity_type: []const u8 = "table",
    pub target_name: []const u8 = "",
    pub selected_index: usize = 0,
    pub options: ManagedVec<SelectorOption> = ManagedVec<SelectorOption>.init(std.heap.smp_allocator),

    pub static fn init(entity_type: []const u8, target_name: []const u8): RenameSelectorPrompt {
        return RenameSelectorPrompt{
            .entity_type = entity_type,
            .target_name = target_name,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.options.deinit();
    }

    pub fn addCreateOption(*_, allocator: std.mem.Allocator): !void {
        if (_.options.buf.len == 0) _.options.alloc = allocator;
        try _.options.push(SelectorOption{
            .kind = .create_new,
            .new_name = _.target_name,
            .label = "create",
        });
    }

    pub fn addRenameOption(*_, allocator: std.mem.Allocator, old_name: []const u8): !void {
        if (_.options.buf.len == 0) _.options.alloc = allocator;
        try _.options.push(SelectorOption{
            .kind = .rename_existing,
            .old_name = old_name,
            .new_name = _.target_name,
            .label = "rename",
        });
    }

    pub fn moveUp(*_) {
        if (_.selected_index > 0) _.selected_index -= 1;
    }

    pub fn moveDown(*_) {
        if (_.selected_index + 1 < _.options.items.len) _.selected_index += 1;
    }

    pub fn currentChoice(): SelectorOption? {
        if (_.selected_index < _.options.items.len) return _.options.items[_.selected_index];
        return null;
    }

    /// Renders the interactive rename/create prompt menu as text.
    pub fn render(allocator: std.mem.Allocator): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "? Is ");
        try sb.append(allocator, _.target_name);
        try sb.appendByte(allocator, ' ');
        try sb.append(allocator, _.entity_type);
        try sb.append(allocator, " created or renamed from another ");
        try sb.append(allocator, _.entity_type);
        try sb.append(allocator, "?\n");

        let i: usize = 0;
        while (i < _.options.items.len) {
            const opt = _.options.items[i];
            const cursor = if (i == _.selected_index) "> " else "  ";
            try sb.append(allocator, cursor);
            if (opt.kind == .create_new) {
                try sb.append(allocator, "+ ");
                try sb.append(allocator, opt.new_name);
                try sb.append(allocator, " (create ");
                try sb.append(allocator, _.entity_type);
                try sb.append(allocator, ")\n");
            } else {
                try sb.append(allocator, "~ ");
                try sb.append(allocator, opt.old_name);
                try sb.append(allocator, " -> ");
                try sb.append(allocator, opt.new_name);
                try sb.append(allocator, " (rename ");
                try sb.append(allocator, _.entity_type);
                try sb.append(allocator, ")\n");
            }
            i += 1;
        }
        return try sb.toOwnedSlice(allocator);
    }
}

// ============================================================================
// Box Banner, Diff Tree, Migration Table, and Diagnostic Renderers
// ============================================================================

/// Renders a box-drawn header banner (e.g., for `drizzle-kit studio` or `generate`).
pub fn renderBoxBanner(allocator: std.mem.Allocator, title: []const u8, subtitle: []const u8): ![]u8 {
    let width = title.len;
    if (subtitle.len > width) width = subtitle.len;
    width += 4;

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.appendByte(allocator, '+');
    try appendRepeat(allocator, &sb, '-', width);
    try sb.append(allocator, "+\n");

    try sb.append(allocator, "|  ");
    try sb.append(allocator, title);
    try appendRepeat(allocator, &sb, ' ', width - 2 - title.len);
    try sb.append(allocator, "|\n");

    if (subtitle.len > 0) {
        try sb.append(allocator, "|  ");
        try sb.append(allocator, subtitle);
        try appendRepeat(allocator, &sb, ' ', width - 2 - subtitle.len);
        try sb.append(allocator, "|\n");
    }

    try sb.appendByte(allocator, '+');
    try appendRepeat(allocator, &sb, '-', width);
    try sb.append(allocator, "+\n");

    return try sb.toOwnedSlice(allocator);
}

/// Renders an ASCII table of all entries in a migration `Journal`.
pub fn renderJournalTable(allocator: std.mem.Allocator, journal: Journal): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "IDX  | VERSION | BREAKPOINTS | TAG\n");
    try sb.append(allocator, "-----+---------+-------------+------------------------------------\n");
    for (e of journal.entries.items) {
        let idx_buf: [16]u8 = undefined;
        const idx_s = std.fmt.bufPrint(&idx_buf, "{d:0>4}", .{e.idx}) catch "0000";
        try sb.append(allocator, idx_s);
        try sb.append(allocator, " | ");
        try sb.append(allocator, e.version);
        if (e.version.len < 7) {
            try appendRepeat(allocator, &sb, ' ', 7 - e.version.len);
        }
        try sb.append(allocator, " | ");
        try sb.append(allocator, if (e.breakpoints) "true       " else "false      ");
        try sb.append(allocator, " | ");
        try sb.append(allocator, e.tag);
        try sb.appendByte(allocator, '\n');
    }
    return try sb.toOwnedSlice(allocator);
}

/// Renders a concise diff tree summarizing a list of `JsonStatement` changes.
pub fn renderStatementsTree(allocator: std.mem.Allocator, stmts: []const JsonStatement): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    if (stmts.len == 0) {
        try sb.append(allocator, "No schema changes detected.\n");
        return try sb.toOwnedSlice(allocator);
    }
    try sb.append(allocator, "Schema changes (");
    try sb.appendUsize(allocator, stmts.len);
    try sb.append(allocator, "):\n");
    for (st of stmts) {
        const prefix = if (st.isDestructive()) "  [-] " else "  [+] ";
        try sb.append(allocator, prefix);
        try sb.append(allocator, st.kind.asStr());
        if (st.table_name.len > 0) {
            try sb.append(allocator, " -> ");
            try sb.append(allocator, st.table_name);
        } else if (st.name.len > 0) {
            try sb.append(allocator, " -> ");
            try sb.append(allocator, st.name);
        }
        if (st.column.name.len > 0) {
            try sb.appendByte(allocator, '.');
            try sb.append(allocator, st.column.name);
        }
        try sb.appendByte(allocator, '\n');
    }
    return try sb.toOwnedSlice(allocator);
}

/// Renders a list of `Diagnostic` items with severity prefixes.
pub fn renderDiagnostics(allocator: std.mem.Allocator, diags: []const Diagnostic, use_color: bool): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    for (d of diags) {
        const tag = switch (d.level) {
            .info => "[INFO]",
            .warning => "[WARN]",
            .err => "[ERR ]",
        };
        const color = switch (d.level) {
            .info => ANSI_CYAN,
            .warning => ANSI_YELLOW,
            .err => ANSI_RED,
        };
        const styled = try styleText(allocator, tag, color, use_color);
        defer { unsafe { allocator.free(styled); } }
        try sb.append(allocator, styled);
        try sb.appendByte(allocator, ' ');
        if (d.code.len > 0) {
            try sb.append(allocator, d.code);
            try sb.append(allocator, ": ");
        }
        try sb.append(allocator, d.message);
        try sb.appendByte(allocator, '\n');
    }
    return try sb.toOwnedSlice(allocator);
}

fn appendRepeat(allocator: std.mem.Allocator, sb: *SqlBuilder, ch: u8, count: usize): !void {
    let i: usize = 0;
    while (i < count) {
        try sb.appendByte(allocator, ch);
        i += 1;
    }
}

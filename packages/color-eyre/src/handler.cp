// Eyre Report, SpanTrace, Handler, and rich multi-cause error formatting.
// Mirrors crates.io/color-eyre/src/handler.rs and lib.rs.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { Style, ThemeColor, EnvSection, IndentedWriter } from "./writers.cp";
import { HelpSection, SectionList } from "./section_help.cp";
import { Theme, Verbosity, Backtrace, EyreHook, HookBuilder, HooksPair } from "./config.cp";

/// A single span entry in a captured `SpanTrace` (mirrors `tracing_error::SpanTrace`).
pub struct SpanEntry {
    target: []u8,
    name: []u8,
    fields: []u8,
    file: ([]u8)?,
    line: u32?,

    pub static fn init(
        alloc: std.mem.Allocator,
        target: []const u8,
        name: []const u8,
        fields: []const u8,
        file: ([]const u8)?,
        line: u32?,
    ): !SpanEntry {
        const t_copy = try unsafe { alloc.dupe(u8, target) };
        errdefer { unsafe { alloc.free(t_copy); } }
        const n_copy = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(n_copy); } }
        const fld_copy = try unsafe { alloc.dupe(u8, fields) };
        errdefer { unsafe { alloc.free(fld_copy); } }
        let f_copy: ([]u8)? = null;
        if (fp := file) {
            f_copy = try unsafe { alloc.dupe(u8, fp) };
        }
        return SpanEntry {
            target: t_copy,
            name: n_copy,
            fields: fld_copy,
            file: f_copy,
            line: line,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !SpanEntry {
        let f_opt: ([]const u8)? = null;
        if (fp := _.file) {
            f_opt = fp;
        }
        return try SpanEntry.init(alloc, _.target, _.name, _.fields, f_opt, _.line);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target.len > 0) { unsafe { alloc.free(_.target); } _.target = &.{}; }
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
        if (_.fields.len > 0) { unsafe { alloc.free(_.fields); } _.fields = &.{}; }
        if (fp := _.file) { unsafe { alloc.free(fp); } _.file = null; }
    }
}

/// Captured span trace attached to a color-eyre Handler.
pub struct SpanTrace {
    spans: std.ArrayListUnmanaged(SpanEntry),

    pub static fn empty(): SpanTrace {
        return SpanTrace {
            spans: std.ArrayListUnmanaged(SpanEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.spans.items) {
            s.deinit(alloc);
        }
        _.spans.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !SpanTrace {
        let out = SpanTrace.empty();
        errdefer out.deinit(alloc);
        for (s of _.spans.items) {
            const c = try s.clone(alloc);
            try out.spans.append(alloc, c);
        }
        return out;
    }

    pub fn push(
        *_,
        alloc: std.mem.Allocator,
        target: []const u8,
        name: []const u8,
        fields: []const u8,
        file: ([]const u8)?,
        line: u32?,
    ): !void {
        const e = try SpanEntry.init(alloc, target, name, fields, file, line);
        try _.spans.append(alloc, e);
    }

    pub fn len(): usize {
        return _.spans.items.len;
    }

    pub fn isEmpty(): bool {
        return _.spans.items.len == 0;
    }

    /// Format the SpanTrace block with theme colors.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), theme: Theme, use_color: bool): !void {
        if (_.spans.items.len == 0) {
            return;
        }
        try out.appendSlice(alloc, "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ SPANTRACE ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");
        let num_buf: [32]u8 = undefined;
        let idx: usize = 0;
        for (s of _.spans.items) {
            const idx_s = std.fmt.bufPrint(&num_buf, "  {d:>2}: ", .{idx}) catch "   ?: ";
            try out.appendSlice(alloc, idx_s);
            try theme.spantrace_target.writeStyled(alloc, out, s.target, use_color);
            try out.appendSlice(alloc, "::");
            try theme.spantrace_target.writeStyled(alloc, out, s.name, use_color);
            if (s.fields.len > 0) {
                try out.appendSlice(alloc, " with ");
                try theme.spantrace_fields.writeStyled(alloc, out, s.fields, use_color);
            }
            try out.append(alloc, '\n');
            if (fp := s.file) {
                try out.appendSlice(alloc, "      at ");
                try theme.file.writeStyled(alloc, out, fp, use_color);
                if (ln := s.line) {
                    try out.append(alloc, ':');
                    const ln_s = std.fmt.bufPrint(&num_buf, "{d}", .{ln}) catch "?";
                    try theme.line_number.writeStyled(alloc, out, ln_s, use_color);
                }
                try out.append(alloc, '\n');
            }
            idx += 1;
        }
    }
}

/// Source code location where an error Report was created.
pub struct Location {
    file: []const u8,
    line: u32,
    column: u32,

    pub static fn init(file: []const u8, line: u32, column: u32): Location {
        return Location { file: file, line: line, column: column };
    }
}

/// Eyre-compatible colorized error Handler holding backtrace, spantrace, location, and sections.
pub struct Handler {
    sections: SectionList,
    backtrace: Backtrace?,
    span_trace: SpanTrace?,
    location: Location?,

    pub static fn empty(): Handler {
        return Handler {
            sections: SectionList.empty(),
            backtrace: null,
            span_trace: null,
            location: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sections.deinit(alloc);
        if (_.backtrace != null) {
            _.backtrace.?.deinit(alloc);
            _.backtrace = null;
        }
        if (_.span_trace != null) {
            _.span_trace.?.deinit(alloc);
            _.span_trace = null;
        }
    }

    pub fn setLocation(*_, loc: Location) {
        _.location = loc;
    }

    pub fn setBacktrace(*_, alloc: std.mem.Allocator, bt: Backtrace) {
        if (_.backtrace != null) {
            _.backtrace.?.deinit(alloc);
        }
        _.backtrace = bt;
    }

    pub fn setSpanTrace(*_, alloc: std.mem.Allocator, st: SpanTrace) {
        if (_.span_trace != null) {
            _.span_trace.?.deinit(alloc);
        }
        _.span_trace = st;
    }

    pub fn addNote(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.sections.addNote(alloc, text);
    }

    pub fn addWarning(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.sections.addWarning(alloc, text);
    }

    pub fn addSuggestion(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.sections.addSuggestion(alloc, text);
    }

    pub fn addErrorSection(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.sections.addError(alloc, text);
    }

    pub fn addCustomSection(*_, alloc: std.mem.Allocator, header: []const u8, body: []const u8): !void {
        try _.sections.addCustom(alloc, header, body);
    }

    pub fn sectionCount(): usize {
        return _.sections.len();
    }

    pub fn getLocation(): Location? {
        return _.location;
    }
}

/// Rich error Report with cause chain (outermost -> root cause) and attached `Handler`.
/// Mirrors `eyre::Report` backed by `color_eyre::Handler`.
pub struct Report {
    causes: std.ArrayListUnmanaged([]u8),
    handler: Handler,

    /// Create a new Report from a root error message.
    pub static fn init(alloc: std.mem.Allocator, message: []const u8): !Report {
        let list = ManagedVec<[]u8>.init(alloc);
        const msg_copy = try unsafe { alloc.dupe(u8, message) };
        errdefer { unsafe { alloc.free(msg_copy); } }
        try list.push(msg_copy);
        return Report {
            causes: list,
            handler: Handler.empty(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.causes.items) {
            unsafe { alloc.free(c); }
        }
        _.causes.deinit(alloc);
        _.handler.deinit(alloc);
    }

    /// Wrap this error with a higher-level context message (prepended to the cause chain).
    pub fn wrapErr(*_, alloc: std.mem.Allocator, context: []const u8): !*Report {
        const ctx_copy = try unsafe { alloc.dupe(u8, context) };
        errdefer { unsafe { alloc.free(ctx_copy); } }
        try _.causes.insert(alloc, 0, ctx_copy);
        return _;
    }

    /// Attach a `Note:` section to this report.
    pub fn note(*_, alloc: std.mem.Allocator, text: []const u8): !*Report {
        try _.handler.addNote(alloc, text);
        return _;
    }

    /// Attach a `Warning:` section to this report.
    pub fn warning(*_, alloc: std.mem.Allocator, text: []const u8): !*Report {
        try _.handler.addWarning(alloc, text);
        return _;
    }

    /// Attach a `Suggestion:` section to this report.
    pub fn suggestion(*_, alloc: std.mem.Allocator, text: []const u8): !*Report {
        try _.handler.addSuggestion(alloc, text);
        return _;
    }

    /// Attach a custom header+body section to this report.
    pub fn section(*_, alloc: std.mem.Allocator, header: []const u8, body: []const u8): !*Report {
        try _.handler.addCustomSection(alloc, header, body);
        return _;
    }

    /// Attach an extra `Error:` section to this report.
    pub fn errorSection(*_, alloc: std.mem.Allocator, text: []const u8): !*Report {
        try _.handler.addErrorSection(alloc, text);
        return _;
    }

    /// Record the source file/line/column where this error occurred.
    pub fn trackLocation(*_, file: []const u8, line: u32, column: u32): *Report {
        _.handler.setLocation(Location.init(file, line, column));
        return _;
    }

    /// Attach a captured Backtrace to this report.
    pub fn withBacktrace(*_, alloc: std.mem.Allocator, bt: Backtrace): *Report {
        _.handler.setBacktrace(alloc, bt);
        return _;
    }

    /// Attach a captured SpanTrace to this report.
    pub fn withSpanTrace(*_, alloc: std.mem.Allocator, st: SpanTrace): *Report {
        _.handler.setSpanTrace(alloc, st);
        return _;
    }

    /// Return the outermost error message.
    pub fn topMessage(): []const u8 {
        if (_.causes.items.len == 0) {
            return "";
        }
        return _.causes.items[0];
    }

    /// Return the root (deepest) cause message.
    pub fn rootCause(): []const u8 {
        if (_.causes.items.len == 0) {
            return "";
        }
        return _.causes.items[_.causes.items.len - 1];
    }

    /// Number of errors in the cause chain.
    pub fn chainLen(): usize {
        return _.causes.items.len;
    }

    /// Number of attached diagnostic sections.
    pub fn sectionCount(): usize {
        return _.handler.sectionCount();
    }

    /// Format compact single-line display (`Display` / `{}`): outermost message only.
    pub fn formatDisplay(alloc: std.mem.Allocator): ![]u8 {
        return try unsafe { alloc.dupe(u8, _.topMessage()) };
    }

    /// Format alternate single-line display (`{:#}`): `outer: middle: root`.
    pub fn formatAlternate(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.causes.items.len) {
            if (i > 0) {
                try out.appendSlice(": ");
            }
            try out.appendSlice(_.causes.items[i]);
            i += 1;
        }
        return try out.toOwnedSlice();
    }

    /// Format full color-eyre debug report (`{:?}`) using the given `EyreHook`.
    pub fn formatDebug(alloc: std.mem.Allocator, hook: *const EyreHook): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        const theme = hook.getTheme();
        const use_color = hook.isColorEnabled();
        let num_buf: [32]u8 = undefined;

        try out.appendSlice(alloc, "Error: \n");
        let i: usize = 0;
        while (i < _.causes.items.len) {
            const idx_s = std.fmt.bufPrint(&num_buf, "   {d}: ", .{i}) catch "   ?: ";
            try out.appendSlice(alloc, idx_s);
            let ind = IndentedWriter.initSkipFirst(&out, "      ");
            try ind.writeStyled(alloc, theme.error_style, _.causes.items[i], use_color);
            try out.append(alloc, '\n');
            i += 1;
        }

        if (hook.shouldDisplayLocation()) {
            if (loc := _.handler.location) {
                try out.appendSlice(alloc, "\nLocation:\n   ");
                try theme.file.writeStyled(alloc, &out, loc.file, use_color);
                try out.append(alloc, ':');
                const ln_s = std.fmt.bufPrint(&num_buf, "{d}", .{loc.line}) catch "?";
                try theme.line_number.writeStyled(alloc, &out, ln_s, use_color);
                if (loc.column > 0) {
                    try out.append(alloc, ':');
                    const cn_s = std.fmt.bufPrint(&num_buf, "{d}", .{loc.column}) catch "?";
                    try theme.line_number.writeStyled(alloc, &out, cn_s, use_color);
                }
                try out.append(alloc, '\n');
            }
        }

        if (!_.handler.sections.isEmpty()) {
            try _.handler.sections.writeAll(
                alloc,
                &out,
                theme.help_info_note,
                theme.help_info_warning,
                theme.help_info_suggestion,
                theme.help_info_error,
                use_color,
            );
        }

        if (hook.shouldCaptureSpanTrace()) {
            if (st := _.handler.span_trace) {
                if (!st.isEmpty()) {
                    try out.append(alloc, '\n');
                    try st.writeTo(alloc, &out, theme, use_color);
                }
            }
        }

        let bt_buf = std.ArrayListUnmanaged(u8).empty;
        defer bt_buf.deinit(alloc);
        if (bt := _.handler.backtrace) {
            let bt_copy = try bt.clone(alloc);
            defer bt_copy.deinit(alloc);
            hook.applyFilters(&bt_copy);
            try bt_copy.writeTo(alloc, &bt_buf, theme, hook.getVerbosity(), use_color);
            if (bt_buf.items.len > 0) {
                try out.append(alloc, '\n');
                try out.appendSlice(alloc, bt_buf.items);
            }
        }

        if (hook.shouldDisplayEnv()) {
            try out.append(alloc, '\n');
            const env_sec = EnvSection.custom(
                hook.getVerbosity() != Verbosity.minimal,
                hook.getVerbosity() == Verbosity.full,
                hook.shouldCaptureSpanTrace(),
                use_color,
            );
            try env_sec.writeTo(alloc, &out, theme.help_info_note, use_color);
        }

        if (hook.shouldEmitIssue(_.topMessage())) {
            if (gh := hook.github) {
                try gh.writeIssueSection(alloc, &out, _.topMessage(), bt_buf.items, theme.url_style, use_color);
            }
        }

        return try out.toOwnedSlice(alloc);
    }
}

// ============================================================================
// Global Hook Installation State
// ============================================================================

let g_installed: bool = false;

/// Install the default color-eyre hooks (mirrors `color_eyre::install()`).
/// Returns `error.AlreadyInstalled` if called more than once without `resetInstalled()`.
pub fn install(): !void {
    if (g_installed) {
        return error.AlreadyInstalled;
    }
    g_installed = true;
}

/// Check whether `color_eyre::install()` has been called.
pub fn isInstalled(): bool {
    return g_installed;
}

/// Reset installation flag (primarily for unit tests).
pub fn resetInstalled() {
    g_installed = false;
}

// Theme, Frame, Backtrace, PanicReport, PanicHook, EyreHook, and HookBuilder.
// Mirrors crates.io/color-eyre/src/config.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { startsWith } from "cap:ascii";
import { Style, ThemeColor, EnvSection, writeSourceSnippet } from "./writers.cp";
import { GithubIssueConfig } from "./section_github.cp";

// ============================================================================
// Theme
// ============================================================================

/// Color and style theme for rendering color-eyre error reports and backtraces.
pub struct Theme {
    file: Style,
    line_number: Style,
    spantrace_target: Style,
    spantrace_fields: Style,
    active_line: Style,
    error_style: Style,
    help_info_note: Style,
    help_info_warning: Style,
    help_info_suggestion: Style,
    help_info_error: Style,
    dependency_code: Style,
    crate_code: Style,
    code_hash: Style,
    panic_header: Style,
    panic_message: Style,
    panic_file: Style,
    panic_line_number: Style,
    hidden_frames: Style,
    url_style: Style,

    /// Default dark terminal theme (mirrors `Theme::dark`).
    pub static fn dark(): Theme {
        return Theme {
            file: Style.fgColor(ThemeColor.magenta),
            line_number: Style.fgColor(ThemeColor.magenta),
            spantrace_target: Style.fgColor(ThemeColor.bright_red),
            spantrace_fields: Style.fgColor(ThemeColor.bright_cyan),
            active_line: Style.fgColor(ThemeColor.white).withBold(),
            error_style: Style.fgColor(ThemeColor.bright_red),
            help_info_note: Style.fgColor(ThemeColor.bright_cyan),
            help_info_warning: Style.fgColor(ThemeColor.bright_yellow),
            help_info_suggestion: Style.fgColor(ThemeColor.bright_cyan),
            help_info_error: Style.fgColor(ThemeColor.bright_red),
            dependency_code: Style.fgColor(ThemeColor.green),
            crate_code: Style.fgColor(ThemeColor.bright_red),
            code_hash: Style.fgColor(ThemeColor.bright_black),
            panic_header: Style.fgColor(ThemeColor.red),
            panic_message: Style.fgColor(ThemeColor.cyan),
            panic_file: Style.fgColor(ThemeColor.magenta),
            panic_line_number: Style.fgColor(ThemeColor.magenta),
            hidden_frames: Style.fgColor(ThemeColor.bright_cyan),
            url_style: Style.fgColor(ThemeColor.cyan).withUnderline(),
        };
    }

    /// Light terminal theme (mirrors `Theme::light`).
    pub static fn light(): Theme {
        return Theme {
            file: Style.fgColor(ThemeColor.blue),
            line_number: Style.fgColor(ThemeColor.blue),
            spantrace_target: Style.fgColor(ThemeColor.red),
            spantrace_fields: Style.fgColor(ThemeColor.blue),
            active_line: Style.fgColor(ThemeColor.black).withBold(),
            error_style: Style.fgColor(ThemeColor.red),
            help_info_note: Style.fgColor(ThemeColor.blue),
            help_info_warning: Style.fgColor(ThemeColor.yellow),
            help_info_suggestion: Style.fgColor(ThemeColor.cyan),
            help_info_error: Style.fgColor(ThemeColor.red),
            dependency_code: Style.fgColor(ThemeColor.green),
            crate_code: Style.fgColor(ThemeColor.red),
            code_hash: Style.fgColor(ThemeColor.bright_black),
            panic_header: Style.fgColor(ThemeColor.red),
            panic_message: Style.fgColor(ThemeColor.blue),
            panic_file: Style.fgColor(ThemeColor.magenta),
            panic_line_number: Style.fgColor(ThemeColor.magenta),
            hidden_frames: Style.fgColor(ThemeColor.blue),
            url_style: Style.fgColor(ThemeColor.blue).withUnderline(),
        };
    }

    /// Unstyled / blank theme (mirrors `Theme::new`).
    pub static fn blank(): Theme {
        const p = Style.plain();
        return Theme {
            file: p,
            line_number: p,
            spantrace_target: p,
            spantrace_fields: p,
            active_line: p,
            error_style: p,
            help_info_note: p,
            help_info_warning: p,
            help_info_suggestion: p,
            help_info_error: p,
            dependency_code: p,
            crate_code: p,
            code_hash: p,
            panic_header: p,
            panic_message: p,
            panic_file: p,
            panic_line_number: p,
            hidden_frames: p,
            url_style: p,
        };
    }

    pub fn withFile(s: Style): Theme {
        let t = _.copySelf();
        t.file = s;
        return t;
    }

    pub fn withLineNumber(s: Style): Theme {
        let t = _.copySelf();
        t.line_number = s;
        return t;
    }

    pub fn withError(s: Style): Theme {
        let t = _.copySelf();
        t.error_style = s;
        return t;
    }

    pub fn withPanicHeader(s: Style): Theme {
        let t = _.copySelf();
        t.panic_header = s;
        return t;
    }

    pub fn withPanicMessage(s: Style): Theme {
        let t = _.copySelf();
        t.panic_message = s;
        return t;
    }

    pub fn withCrateCode(s: Style): Theme {
        let t = _.copySelf();
        t.crate_code = s;
        return t;
    }

    pub fn withDependencyCode(s: Style): Theme {
        let t = _.copySelf();
        t.dependency_code = s;
        return t;
    }

    pub fn withSpantraceTarget(s: Style): Theme {
        let t = _.copySelf();
        t.spantrace_target = s;
        return t;
    }

    pub fn withSpantraceFields(s: Style): Theme {
        let t = _.copySelf();
        t.spantrace_fields = s;
        return t;
    }

    pub fn withActiveLine(s: Style): Theme {
        let t = _.copySelf();
        t.active_line = s;
        return t;
    }

    pub fn withHelpInfoNote(s: Style): Theme {
        let t = _.copySelf();
        t.help_info_note = s;
        return t;
    }

    pub fn withHelpInfoWarning(s: Style): Theme {
        let t = _.copySelf();
        t.help_info_warning = s;
        return t;
    }

    pub fn withHelpInfoSuggestion(s: Style): Theme {
        let t = _.copySelf();
        t.help_info_suggestion = s;
        return t;
    }

    pub fn withHelpInfoError(s: Style): Theme {
        let t = _.copySelf();
        t.help_info_error = s;
        return t;
    }

    pub fn withCodeHash(s: Style): Theme {
        let t = _.copySelf();
        t.code_hash = s;
        return t;
    }

    pub fn withPanicFile(s: Style): Theme {
        let t = _.copySelf();
        t.panic_file = s;
        return t;
    }

    pub fn withPanicLineNumber(s: Style): Theme {
        let t = _.copySelf();
        t.panic_line_number = s;
        return t;
    }

    pub fn withHiddenFrames(s: Style): Theme {
        let t = _.copySelf();
        t.hidden_frames = s;
        return t;
    }

    pub fn withUrlStyle(s: Style): Theme {
        let t = _.copySelf();
        t.url_style = s;
        return t;
    }

    fn copySelf(): Theme {
        return Theme {
            file: _.file,
            line_number: _.line_number,
            spantrace_target: _.spantrace_target,
            spantrace_fields: _.spantrace_fields,
            active_line: _.active_line,
            error_style: _.error_style,
            help_info_note: _.help_info_note,
            help_info_warning: _.help_info_warning,
            help_info_suggestion: _.help_info_suggestion,
            help_info_error: _.help_info_error,
            dependency_code: _.dependency_code,
            crate_code: _.crate_code,
            code_hash: _.code_hash,
            panic_header: _.panic_header,
            panic_message: _.panic_message,
            panic_file: _.panic_file,
            panic_line_number: _.panic_line_number,
            hidden_frames: _.hidden_frames,
            url_style: _.url_style,
        };
    }
}

// ============================================================================
// Backtrace Verbosity & Frame
// ============================================================================

/// Controls how much backtrace detail is printed.
pub enum Verbosity: u8 {
    minimal,
    short,
    full,
}

/// A single stack frame in a captured backtrace.
pub struct Frame {
    name: ([]u8)?,
    lineno: u32?,
    colno: u32?,
    filename: ([]u8)?,
    frame_index: usize,
    hidden: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: ([]const u8)?,
        filename: ([]const u8)?,
        lineno: u32?,
        colno: u32?,
        frame_index: usize,
    ): !Frame {
        let n_copy: ([]u8)? = null;
        if (n := name) {
            n_copy = try unsafe { alloc.dupe(u8, n) };
        }
        errdefer {
            if (nc := n_copy) { unsafe { alloc.free(nc); } }
        }
        let f_copy: ([]u8)? = null;
        if (f := filename) {
            f_copy = try unsafe { alloc.dupe(u8, f) };
        }
        return Frame {
            name: n_copy,
            lineno: lineno,
            colno: colno,
            filename: f_copy,
            frame_index: frame_index,
            hidden: false,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !Frame {
        let f = try Frame.init(alloc, _.nameSlice(), _.filenameSlice(), _.lineno, _.colno, _.frame_index);
        f.hidden = _.hidden;
        return f;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.name) {
            unsafe { alloc.free(n); }
            _.name = null;
        }
        if (f := _.filename) {
            unsafe { alloc.free(f); }
            _.filename = null;
        }
    }

    pub fn nameSlice(): ([]const u8)? {
        if (n := _.name) {
            return n;
        }
        return null;
    }

    pub fn filenameSlice(): ([]const u8)? {
        if (f := _.filename) {
            return f;
        }
        return null;
    }

    /// Returns true if this frame appears to come from external dependency/stdlib code.
    pub fn isDependencyCode(): bool {
        if (f := _.filename) {
            if (std.mem.indexOf(u8, f, "/.cargo/") != null or
                std.mem.indexOf(u8, f, "/rustc/") != null or
                std.mem.indexOf(u8, f, "/rustlib/") != null or
                std.mem.indexOf(u8, f, "/cap_modules/") != null or
                std.mem.indexOf(u8, f, "/lib/std/") != null)
            {
                return true;
            }
        }
        if (n := _.name) {
            if (startsWith(n, "std::") or startsWith(n, "core::") or startsWith(n, "alloc::")) {
                return true;
            }
        }
        return false;
    }

    /// Returns true if this frame is inside panic-handling machinery (post-panic).
    pub fn isPostPanicCode(): bool {
        if (n := _.name) {
            const post_panic_prefixes: [7][]const u8 = [
                "_rust_begin_unwind",
                "rust_begin_unwind",
                "core::panicking::",
                "std::panicking::",
                "color_eyre::",
                "backtrace::",
                "__rg_",
            ];
            for (pfx of post_panic_prefixes) {
                if (startsWith(n, pfx)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Returns true if this frame is runtime/CRT startup code before `main`.
    pub fn isRuntimeInitCode(): bool {
        if (n := _.name) {
            const init_prefixes: [6][]const u8 = [
                "std::rt::lang_start",
                "std::sys::backtrace::",
                "__libc_start_main",
                "_start",
                "start_thread",
                "clone",
            ];
            for (pfx of init_prefixes) {
                if (startsWith(n, pfx)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Render this frame in color-eyre format, optionally with a source snippet.
    pub fn writeTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        theme: Theme,
        show_source: bool,
        use_color: bool,
    ): !void {
        let num_buf: [32]u8 = undefined;
        const idx_str = std.fmt.bufPrint(&num_buf, "  {d:>2}: ", .{_.frame_index}) catch "   ?: ";
        try out.appendSlice(alloc, idx_str);

        const sym_style = if (_.isDependencyCode()) theme.dependency_code else theme.crate_code;
        if (n := _.name) {
            // Split trailing Rust hash `::h<16hex>` to dim it with `theme.code_hash`
            if (n.len > 19 and std.mem.eql(u8, n[n.len - 19..n.len - 16], "::h")) {
                try sym_style.writeStyled(alloc, out, n[0..n.len - 19], use_color);
                try theme.code_hash.writeStyled(alloc, out, n[n.len - 19..], use_color);
            } else {
                try sym_style.writeStyled(alloc, out, n, use_color);
            }
        } else {
            try theme.code_hash.writeStyled(alloc, out, "<unknown>", use_color);
        }
        try out.append(alloc, '\n');

        if (f := _.filename) {
            try out.appendSlice(alloc, "      at ");
            try theme.file.writeStyled(alloc, out, f, use_color);
            if (ln := _.lineno) {
                try out.append(alloc, ':');
                const ln_str = std.fmt.bufPrint(&num_buf, "{d}", .{ln}) catch "?";
                try theme.line_number.writeStyled(alloc, out, ln_str, use_color);
                if (cn := _.colno) {
                    try out.append(alloc, ':');
                    const cn_str = std.fmt.bufPrint(&num_buf, "{d}", .{cn}) catch "?";
                    try theme.line_number.writeStyled(alloc, out, cn_str, use_color);
                }
            }
            try out.append(alloc, '\n');

            if (show_source) {
                if (ln := _.lineno) {
                    * = try writeSourceSnippet(
                        alloc,
                        out,
                        f,
                        ln,
                        2,
                        theme.line_number,
                        Style.plain(),
                        theme.active_line,
                        use_color,
                    );
                }
            }
        }
    }
}

/// Callback that can mark frames as hidden (`frame.hidden = true`).
pub type FrameFilterFn = *const fn (frames: *std.ArrayListUnmanaged(Frame)) void;

/// Default frame filter: hides post-panic and runtime-init frames (mirrors color-eyre default filters).
pub fn defaultFrameFilter(frames: *std.ArrayListUnmanaged(Frame)) {
    let i: usize = 0;
    while (i < frames.items.len) {
        if (frames.items[i].isPostPanicCode() or frames.items[i].isRuntimeInitCode()) {
            frames.items[i].hidden = true;
        }
        i += 1;
    }
}

/// Filter that hides dependency/stdlib frames as well.
pub fn dependencyFrameFilter(frames: *std.ArrayListUnmanaged(Frame)) {
    let i: usize = 0;
    while (i < frames.items.len) {
        if (frames.items[i].isDependencyCode()) {
            frames.items[i].hidden = true;
        }
        i += 1;
    }
}

/// A captured stack backtrace consisting of ordered Frames.
pub struct Backtrace {
    frames: std.ArrayListUnmanaged(Frame),

    pub static fn empty(): Backtrace {
        return Backtrace {
            frames: std.ArrayListUnmanaged(Frame).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.frames.items) {
            f.deinit(alloc);
        }
        _.frames.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Backtrace {
        let out = Backtrace.empty();
        errdefer out.deinit(alloc);
        for (f of _.frames.items) {
            const c = try f.clone(alloc);
            try out.frames.append(alloc, c);
        }
        return out;
    }

    pub fn pushFrame(
        *_,
        alloc: std.mem.Allocator,
        name: ([]const u8)?,
        filename: ([]const u8)?,
        lineno: u32?,
        colno: u32?,
    ): !void {
        const idx = _.frames.items.len;
        const f = try Frame.init(alloc, name, filename, lineno, colno, idx);
        try _.frames.append(alloc, f);
    }

    pub fn frameCount(): usize {
        return _.frames.items.len;
    }

    pub fn visibleCount(): usize {
        let n: usize = 0;
        for (f of _.frames.items) {
            if (!f.hidden) {
                n += 1;
            }
        }
        return n;
    }

    pub fn hiddenCount(): usize {
        return _.frameCount() - _.visibleCount();
    }

    pub fn applyFilter(*_, filter_fn: FrameFilterFn) {
        filter_fn(&_.frames);
    }

    pub fn showAll(*_) {
        for (*f of _.frames.items) {
            f.hidden = false;
        }
    }

    /// Format the backtrace with frame hiding, theme colors, and optional source snippets.
    pub fn writeTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        theme: Theme,
        verbosity: Verbosity,
        use_color: bool,
    ): !void {
        if (verbosity == Verbosity.minimal or _.frames.items.len == 0) {
            return;
        }
        const show_source = (verbosity == Verbosity.full);
        try out.appendSlice(alloc, "Backtrace omitted? No — captured frames:\n");
        try out.appendSlice(alloc, "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ BACKTRACE ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n");

        let omitted: usize = 0;
        let num_buf: [64]u8 = undefined;

        for (f of _.frames.items) {
            if (f.hidden) {
                omitted += 1;
                continue;
            }
            if (omitted > 0) {
                const msg = std.fmt.bufPrint(&num_buf, "  ⋮ {d} frame(s) hidden ⋮\n", .{omitted}) catch "  ⋮ hidden ⋮\n";
                try theme.hidden_frames.writeStyled(alloc, out, msg, use_color);
                omitted = 0;
            }
            try f.writeTo(alloc, out, theme, show_source, use_color);
        }
        if (omitted > 0) {
            const msg = std.fmt.bufPrint(&num_buf, "  ⋮ {d} frame(s) hidden ⋮\n", .{omitted}) catch "  ⋮ hidden ⋮\n";
            try theme.hidden_frames.writeStyled(alloc, out, msg, use_color);
        }
    }
}

// ============================================================================
// PanicInfo, PanicReport, PanicHook, EyreHook, HookBuilder
// ============================================================================

/// Error category passed to issue filter callbacks (mirrors `color_eyre::ErrorKind`).
pub enum ErrorKindTag: u8 {
    non_recoverable_panic,
    recoverable_error,
}

/// Callback determining whether a GitHub issue link should be shown for a given error/panic.
pub type IssueFilterFn = *const fn (kind: ErrorKindTag, message: []const u8) bool;

/// Information describing a panic event (location + message).
pub struct PanicInfo {
    message: []const u8,
    file: ([]const u8)?,
    line: u32?,
    column: u32?,
    thread_name: ([]const u8)?,

    pub static fn init(message: []const u8): PanicInfo {
        return PanicInfo {
            message: message,
            file: null,
            line: null,
            column: null,
            thread_name: null,
        };
    }

    pub fn withLocation(file: []const u8, line: u32, column: u32): PanicInfo {
        return PanicInfo {
            message: _.message,
            file: file,
            line: line,
            column: column,
            thread_name: _.thread_name,
        };
    }

    pub fn withThread(name: []const u8): PanicInfo {
        return PanicInfo {
            message: _.message,
            file: _.file,
            line: _.line,
            column: _.column,
            thread_name: name,
        };
    }
}

/// Formatted panic report created by `PanicHook.panicReport`.
pub struct PanicReport {
    info: PanicInfo,
    panic_section: ([]u8)?,
    theme: Theme,
    display_env: bool,
    display_location: bool,
    use_color: bool,
    verbosity: Verbosity,
    backtrace: Backtrace?,
    github: GithubIssueConfig?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ps := _.panic_section) {
            unsafe { alloc.free(ps); }
            _.panic_section = null;
        }
        if (_.backtrace != null) {
            _.backtrace.?.deinit(alloc);
            _.backtrace = null;
        }
        if (_.github != null) {
            _.github.?.deinit(alloc);
            _.github = null;
        }
    }

    /// Format the full colorized panic report into an owned buffer.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        if (ps := _.panic_section) {
            try out.appendSlice(alloc, ps);
            if (ps.len > 0 and ps[ps.len - 1] != '\n') {
                try out.append(alloc, '\n');
            }
        }

        try _.theme.panic_header.writeStyled(alloc, &out, "The application panicked (crashed).", _.use_color);
        try out.append(alloc, '\n');

        try out.appendSlice(alloc, "Message:  ");
        try _.theme.panic_message.writeStyled(alloc, &out, _.info.message, _.use_color);
        try out.append(alloc, '\n');

        if (_.display_location) {
            if (f := _.info.file) {
                let num_buf: [32]u8 = undefined;
                try out.appendSlice(alloc, "Location: ");
                try _.theme.panic_file.writeStyled(alloc, &out, f, _.use_color);
                if (ln := _.info.line) {
                    try out.append(alloc, ':');
                    const ln_s = std.fmt.bufPrint(&num_buf, "{d}", .{ln}) catch "?";
                    try _.theme.panic_line_number.writeStyled(alloc, &out, ln_s, _.use_color);
                    if (cn := _.info.column) {
                        try out.append(alloc, ':');
                        const cn_s = std.fmt.bufPrint(&num_buf, "{d}", .{cn}) catch "?";
                        try _.theme.panic_line_number.writeStyled(alloc, &out, cn_s, _.use_color);
                    }
                }
                try out.append(alloc, '\n');
            }
        }

        if (tn := _.info.thread_name) {
            try out.appendSlice(alloc, "Thread:   ");
            try out.appendSlice(alloc, tn);
            try out.append(alloc, '\n');
        }

        let bt_buf = std.ArrayListUnmanaged(u8).empty;
        defer bt_buf.deinit(alloc);
        if (bt := _.backtrace) {
            try bt.writeTo(alloc, &bt_buf, _.theme, _.verbosity, _.use_color);
            if (bt_buf.items.len > 0) {
                try out.append(alloc, '\n');
                try out.appendSlice(alloc, bt_buf.items);
            }
        }

        if (_.display_env) {
            try out.append(alloc, '\n');
            const env_sec = EnvSection.custom(
                _.verbosity != Verbosity.minimal,
                _.verbosity == Verbosity.full,
                true,
                _.use_color,
            );
            try env_sec.writeTo(alloc, &out, _.theme.help_info_note, _.use_color);
        }

        if (gh := _.github) {
            try gh.writeIssueSection(alloc, &out, _.info.message, bt_buf.items, _.theme.url_style, _.use_color);
        }

        return try out.toOwnedSlice(alloc);
    }
}

/// Configured panic hook produced by `HookBuilder.intoHooks()`.
pub struct PanicHook {
    panic_section: ([]u8)?,
    theme: Theme,
    display_env: bool,
    display_location: bool,
    use_color: bool,
    verbosity: Verbosity,
    filters: std.ArrayListUnmanaged(FrameFilterFn),
    github: GithubIssueConfig?,
    issue_filter: IssueFilterFn?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ps := _.panic_section) {
            unsafe { alloc.free(ps); }
            _.panic_section = null;
        }
        _.filters.deinit(alloc);
        if (_.github != null) {
            _.github.?.deinit(alloc);
            _.github = null;
        }
    }

    /// Construct a `PanicReport` from a `PanicInfo` and optional `Backtrace`.
    pub fn panicReport(alloc: std.mem.Allocator, info: PanicInfo, bt_opt: Backtrace?): !PanicReport {
        let ps_copy: ([]u8)? = null;
        if (ps := _.panic_section) {
            ps_copy = try unsafe { alloc.dupe(u8, ps) };
        }
        errdefer {
            if (p := ps_copy) { unsafe { alloc.free(p); } }
        }

        let bt_copy: Backtrace? = null;
        if (bt := bt_opt) {
            let c = try bt.clone(alloc);
            for (flt of _.filters.items) {
                c.applyFilter(flt);
            }
            bt_copy = c;
        }
        errdefer {
            if (bt_copy != null) { bt_copy.?.deinit(alloc); }
        }

        let gh_copy: GithubIssueConfig? = null;
        if (gh := _.github) {
            let allow_issue = true;
            if (flt := _.issue_filter) {
                allow_issue = flt(ErrorKindTag.non_recoverable_panic, info.message);
            }
            if (allow_issue) {
                gh_copy = try gh.clone(alloc);
            }
        }

        return PanicReport {
            info: info,
            panic_section: ps_copy,
            theme: _.theme,
            display_env: _.display_env,
            display_location: _.display_location,
            use_color: _.use_color,
            verbosity: _.verbosity,
            backtrace: bt_copy,
            github: gh_copy,
        };
    }
}

/// Configured eyre error-report hook produced by `HookBuilder.intoHooks()`.
pub struct EyreHook {
    theme: Theme,
    display_env: bool,
    display_location: bool,
    capture_span_trace: bool,
    use_color: bool,
    verbosity: Verbosity,
    filters: std.ArrayListUnmanaged(FrameFilterFn),
    github: GithubIssueConfig?,
    issue_filter: IssueFilterFn?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.filters.deinit(alloc);
        if (_.github != null) {
            _.github.?.deinit(alloc);
            _.github = null;
        }
    }

    pub fn getTheme(): Theme {
        return _.theme;
    }

    pub fn shouldDisplayEnv(): bool {
        return _.display_env;
    }

    pub fn shouldDisplayLocation(): bool {
        return _.display_location;
    }

    pub fn shouldCaptureSpanTrace(): bool {
        return _.capture_span_trace;
    }

    pub fn getVerbosity(): Verbosity {
        return _.verbosity;
    }

    pub fn isColorEnabled(): bool {
        return _.use_color;
    }

    pub fn filterCount(): usize {
        return _.filters.items.len;
    }

    pub fn applyFilters(bt: *Backtrace) {
        for (flt of _.filters.items) {
            bt.applyFilter(flt);
        }
    }

    pub fn shouldEmitIssue(msg: []const u8): bool {
        if (_.github == null) {
            return false;
        }
        if (flt := _.issue_filter) {
            return flt(ErrorKindTag.recoverable_error, msg);
        }
        return true;
    }
}

/// Pair of hooks returned by `HookBuilder.intoHooks()`.
pub struct HooksPair {
    panic_hook: PanicHook,
    eyre_hook: EyreHook,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.panic_hook.deinit(alloc);
        _.eyre_hook.deinit(alloc);
    }
}

/// Fluent builder for customizing color-eyre panic and error hooks.
pub struct HookBuilder {
    theme_val: Theme,
    panic_section_val: ([]u8)?,
    display_env_val: bool,
    display_location_val: bool,
    capture_span_trace_val: bool,
    use_color_val: bool,
    verbosity_val: Verbosity,
    filters: std.ArrayListUnmanaged(FrameFilterFn),
    use_default_filters: bool,
    github_val: GithubIssueConfig?,
    issue_filter_val: IssueFilterFn?,

    /// Create a new HookBuilder with default dark theme and default frame filters.
    pub static fn init(): HookBuilder {
        const env_sec = EnvSection.detect();
        const verb = if (env_sec.full_bt) Verbosity.full else if (env_sec.bt_enabled) Verbosity.short else Verbosity.minimal;
        return HookBuilder {
            theme_val: Theme.dark(),
            panic_section_val: null,
            display_env_val: true,
            display_location_val: true,
            capture_span_trace_val: true,
            use_color_val: env_sec.color_enabled,
            verbosity_val: verb,
            filters: std.ArrayListUnmanaged(FrameFilterFn).empty,
            use_default_filters: true,
            github_val: null,
            issue_filter_val: null,
        };
    }

    /// Create a HookBuilder with no default filters and blank theme.
    pub static fn blank(): HookBuilder {
        let hb = HookBuilder.init();
        hb.theme_val = Theme.blank();
        hb.use_default_filters = false;
        return hb;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ps := _.panic_section_val) {
            unsafe { alloc.free(ps); }
            _.panic_section_val = null;
        }
        _.filters.deinit(alloc);
        if (_.github_val != null) {
            _.github_val.?.deinit(alloc);
            _.github_val = null;
        }
    }

    pub fn theme(*_, t: Theme): *HookBuilder {
        _.theme_val = t;
        return _;
    }

    pub fn panicSection(*_, alloc: std.mem.Allocator, text: []const u8): !*HookBuilder {
        if (prev := _.panic_section_val) {
            unsafe { alloc.free(prev); }
        }
        _.panic_section_val = try unsafe { alloc.dupe(u8, text) };
        return _;
    }

    pub fn displayEnvSection(*_, enable: bool): *HookBuilder {
        _.display_env_val = enable;
        return _;
    }

    pub fn displayLocationSection(*_, enable: bool): *HookBuilder {
        _.display_location_val = enable;
        return _;
    }

    pub fn captureSpanTraceByDefault(*_, enable: bool): *HookBuilder {
        _.capture_span_trace_val = enable;
        return _;
    }

    pub fn useColor(*_, enable: bool): *HookBuilder {
        _.use_color_val = enable;
        return _;
    }

    pub fn verbosity(*_, v: Verbosity): *HookBuilder {
        _.verbosity_val = v;
        return _;
    }

    pub fn issueUrl(*_, alloc: std.mem.Allocator, url: []const u8): !*HookBuilder {
        if (_.github_val != null) {
            _.github_val.?.deinit(alloc);
        }
        _.github_val = try GithubIssueConfig.init(alloc, url);
        return _;
    }

    pub fn addIssueMetadata(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !*HookBuilder {
        if (_.github_val == null) {
            _.github_val = try GithubIssueConfig.init(alloc, "");
        }
        try _.github_val.?.addMetadata(alloc, key, value);
        return _;
    }

    pub fn issueFilter(*_, flt: IssueFilterFn): *HookBuilder {
        _.issue_filter_val = flt;
        return _;
    }

    pub fn addFrameFilter(*_, alloc: std.mem.Allocator, flt: FrameFilterFn): !*HookBuilder {
        try _.filters.append(alloc, flt);
        return _;
    }

    pub fn addDefaultFilters(*_): *HookBuilder {
        _.use_default_filters = true;
        return _;
    }

    /// Build both `PanicHook` and `EyreHook` from this builder's configuration.
    pub fn intoHooks(alloc: std.mem.Allocator): !HooksPair {
        let panic_filters = ManagedVec<FrameFilterFn>.init(alloc);
        let eyre_filters = ManagedVec<FrameFilterFn>.init(alloc);

        if (_.use_default_filters) {
            try panic_filters.push(defaultFrameFilter);
            try eyre_filters.push(defaultFrameFilter);
        }
        for (flt of _.filters.items) {
            try panic_filters.push(flt);
            try eyre_filters.push(flt);
        }

        let ps_copy: ([]u8)? = null;
        if (ps := _.panic_section_val) {
            ps_copy = try unsafe { alloc.dupe(u8, ps) };
        }
        errdefer {
            if (p := ps_copy) { unsafe { alloc.free(p); } }
        }

        let gh_panic: GithubIssueConfig? = null;
        let gh_eyre: GithubIssueConfig? = null;
        if (gh := _.github_val) {
            gh_panic = try gh.clone(alloc);
            gh_eyre = try gh.clone(alloc);
        }

        const ph = PanicHook {
            panic_section: ps_copy,
            theme: _.theme_val,
            display_env: _.display_env_val,
            display_location: _.display_location_val,
            use_color: _.use_color_val,
            verbosity: _.verbosity_val,
            filters: panic_filters,
            github: gh_panic,
            issue_filter: _.issue_filter_val,
        };
        const eh = EyreHook {
            theme: _.theme_val,
            display_env: _.display_env_val,
            display_location: _.display_location_val,
            capture_span_trace: _.capture_span_trace_val,
            use_color: _.use_color_val,
            verbosity: _.verbosity_val,
            filters: eyre_filters,
            github: gh_eyre,
            issue_filter: _.issue_filter_val,
        };
        return HooksPair { panic_hook: ph, eyre_hook: eh };
    }
}

// Core Report wrapper, MietteHandler, MietteHandlerOpts, global hook installation,
// WrapErr/Context/IntoDiagnostic helpers, and PanicHook.
// Ported from crates.io/miette@7.6.0 (src/eyreish/*, src/handler.rs, src/panic.rs).

const std = @import("std");
import {
    Severity,
    SourceSpan,
    LabeledSpan,
    MietteError,
} from "./protocol.cp";
import { SourceCode, NamedSource } from "./source.cp";
import {
    MietteDiagnostic,
    DiagnosticChain,
    Chain,
    RelatedIter,
} from "./diagnostic.cp";
import {
    GraphicalTheme,
    ThemeCharacters,
    ThemeStyles,
    RgbColors,
} from "./theme.cp";
import { Highlighter, HighlightTheme } from "./highlighter.cp";
import {
    GraphicalReportHandler,
    WordSeparator,
    WordSplitter,
} from "./graphical.cp";
import {
    NarratableReportHandler,
    JSONReportHandler,
    DebugReportHandler,
} from "./handlers.cp";

// ============================================================================
// ReportHandlerKind & MietteHandler
// ============================================================================

/// Active backend renderer wrapped by `MietteHandler`.
pub enum ReportHandlerKind {
    Graphical,
    Narratable,
    Json,
    Debug,
}

/// Default unified report handler bundled with `miette`.
/// Can render via `GraphicalReportHandler`, `NarratableReportHandler`,
/// `JSONReportHandler`, or `DebugReportHandler`.
pub struct MietteHandler {
    pub kind: ReportHandlerKind,
    pub graphical: GraphicalReportHandler,
    pub narratable: NarratableReportHandler,
    pub json: JSONReportHandler,
    pub debug_handler: DebugReportHandler,

    /// Create a new `MietteHandler` with default settings (from `MietteHandlerOpts.new().build()`).
    pub static fn new(): MietteHandler {
        return MietteHandlerOpts.new().build();
    }

    /// Create a `MietteHandler` wrapping a `GraphicalReportHandler`.
    pub static fn fromGraphical(h: GraphicalReportHandler): MietteHandler {
        return MietteHandler {
            kind: ReportHandlerKind.Graphical,
            graphical: h,
            narratable: NarratableReportHandler.new(),
            json: JSONReportHandler.new(),
            debug_handler: DebugReportHandler.new(),
        };
    }

    /// Create a `MietteHandler` wrapping a `NarratableReportHandler`.
    pub static fn fromNarratable(h: NarratableReportHandler): MietteHandler {
        return MietteHandler {
            kind: ReportHandlerKind.Narratable,
            graphical: GraphicalReportHandler.new(),
            narratable: h,
            json: JSONReportHandler.new(),
            debug_handler: DebugReportHandler.new(),
        };
    }

    /// Create a `MietteHandler` wrapping a `JSONReportHandler`.
    pub static fn fromJson(h: JSONReportHandler): MietteHandler {
        return MietteHandler {
            kind: ReportHandlerKind.Json,
            graphical: GraphicalReportHandler.new(),
            narratable: NarratableReportHandler.new(),
            json: h,
            debug_handler: DebugReportHandler.new(),
        };
    }

    /// Create a `MietteHandler` wrapping a `DebugReportHandler`.
    pub static fn fromDebug(h: DebugReportHandler): MietteHandler {
        return MietteHandler {
            kind: ReportHandlerKind.Debug,
            graphical: GraphicalReportHandler.new(),
            narratable: NarratableReportHandler.new(),
            json: JSONReportHandler.new(),
            debug_handler: h,
        };
    }

    /// Render a `MietteDiagnostic` into a newly allocated UTF-8 string.
    pub fn renderReport(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
        switch (_.kind) {
            .Graphical => return _.graphical.renderReport(alloc, diag),
            .Narratable => return _.narratable.renderReport(alloc, diag),
            .Json => return _.json.renderReport(alloc, diag),
            .Debug => return _.debug_handler.renderReport(alloc, diag),
        }
    }

    /// Render a `MietteDiagnostic` by appending to `out`.
    pub fn renderReportTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
    ): !void {
        switch (_.kind) {
            .Graphical => try _.graphical.renderReportTo(alloc, out, diag),
            .Narratable => try _.narratable.renderReportTo(alloc, out, diag),
            .Json => try _.json.renderReportTo(alloc, out, diag),
            .Debug => try _.debug_handler.renderReportTo(alloc, out, diag),
        }
    }
}

// ============================================================================
// MietteHandlerOpts (fluent builder matching src/handler.rs)
// ============================================================================

/// Options builder for creating a customized `MietteHandler`.
pub struct MietteHandlerOpts {
    pub linkify: bool?,
    pub term_width: usize?,
    pub theme_opt: GraphicalTheme?,
    pub force_graphical_flag: bool?,
    pub force_narrated_flag: bool?,
    pub rgb_colors_mode: RgbColors,
    pub color_flag: bool?,
    pub unicode_flag: bool?,
    pub footer_str: ([]const u8)?,
    pub context_lines_opt: usize?,
    pub tab_width_opt: usize?,
    pub cause_chain_opt: bool?,
    pub break_words_opt: bool?,
    pub wrap_lines_opt: bool?,
    pub word_separator_opt: WordSeparator?,
    pub word_splitter_opt: WordSplitter?,
    pub highlighter_opt: Highlighter?,
    pub show_related_as_nested_opt: bool?,

    /// Create a new `MietteHandlerOpts` with all fields unset (default).
    pub static fn new(): MietteHandlerOpts {
        return MietteHandlerOpts {
            linkify: null,
            term_width: null,
            theme_opt: null,
            force_graphical_flag: null,
            force_narrated_flag: null,
            rgb_colors_mode: RgbColors.Never,
            color_flag: null,
            unicode_flag: null,
            footer_str: null,
            context_lines_opt: null,
            tab_width_opt: null,
            cause_chain_opt: null,
            break_words_opt: null,
            wrap_lines_opt: null,
            word_separator_opt: null,
            word_splitter_opt: null,
            highlighter_opt: null,
            show_related_as_nested_opt: null,
        };
    }

    /// Enable or disable clickable OSC-8 terminal links for diagnostic URLs.
    pub fn terminalLinks(enable: bool): MietteHandlerOpts {
        let res = _.*;
        res.linkify = enable;
        return res;
    }

    /// Set a custom `GraphicalTheme` (overrides `color` and `unicode` when graphical).
    pub fn graphicalTheme(theme_val: GraphicalTheme): MietteHandlerOpts {
        let res = _.*;
        res.theme_opt = theme_val;
        return res;
    }

    /// Enable syntax highlighting with a custom `Highlighter`.
    pub fn withSyntaxHighlighting(hl: Highlighter): MietteHandlerOpts {
        let res = _.*;
        res.highlighter_opt = hl;
        return res;
    }

    /// Disable syntax highlighting completely.
    pub fn withoutSyntaxHighlighting(): MietteHandlerOpts {
        let res = _.*;
        res.highlighter_opt = Highlighter.blank();
        return res;
    }

    /// Set the terminal wrap width in columns (defaults to 80).
    pub fn width(cols: usize): MietteHandlerOpts {
        let res = _.*;
        res.term_width = cols;
        return res;
    }

    /// Enable or disable line wrapping (defaults to true).
    pub fn wrapLines(flag: bool): MietteHandlerOpts {
        let res = _.*;
        res.wrap_lines_opt = flag;
        return res;
    }

    /// Enable or disable breaking long words when wrapping (defaults to true).
    pub fn breakWords(flag: bool): MietteHandlerOpts {
        let res = _.*;
        res.break_words_opt = flag;
        return res;
    }

    /// Set the `WordSeparator` used during wrapping.
    pub fn wordSeparator(sep: WordSeparator): MietteHandlerOpts {
        let res = _.*;
        res.word_separator_opt = sep;
        return res;
    }

    /// Set the `WordSplitter` used during wrapping.
    pub fn wordSplitter(splitter: WordSplitter): MietteHandlerOpts {
        let res = _.*;
        res.word_splitter_opt = splitter;
        return res;
    }

    /// Include the cause chain in rendered reports.
    pub fn withCauseChain(): MietteHandlerOpts {
        let res = _.*;
        res.cause_chain_opt = true;
        return res;
    }

    /// Omit the cause chain in rendered reports.
    pub fn withoutCauseChain(): MietteHandlerOpts {
        let res = _.*;
        res.cause_chain_opt = false;
        return res;
    }

    /// Render related errors as top-level sibling sections.
    pub fn showRelatedErrorsAsSiblings(): MietteHandlerOpts {
        let res = _.*;
        res.show_related_as_nested_opt = false;
        return res;
    }

    /// Render related errors as nested tree branches.
    pub fn showRelatedErrorsAsNested(): MietteHandlerOpts {
        let res = _.*;
        res.show_related_as_nested_opt = true;
        return res;
    }

    /// Force colors on (`true`) or off (`false`).
    pub fn color(enable: bool): MietteHandlerOpts {
        let res = _.*;
        res.color_flag = enable;
        return res;
    }

    /// Control whether ANSI 16-color or 24-bit RGB styles are used.
    pub fn rgbColors(mode: RgbColors): MietteHandlerOpts {
        let res = _.*;
        res.rgb_colors_mode = mode;
        return res;
    }

    /// Force Unicode box-drawing (`true`) or ASCII art (`false`).
    pub fn unicode(enable: bool): MietteHandlerOpts {
        let res = _.*;
        res.unicode_flag = enable;
        return res;
    }

    /// Force graphical mode regardless of environment heuristics.
    pub fn forceGraphical(enable: bool): MietteHandlerOpts {
        let res = _.*;
        res.force_graphical_flag = enable;
        return res;
    }

    /// Force screen-reader narrated mode.
    pub fn forceNarrated(enable: bool): MietteHandlerOpts {
        let res = _.*;
        res.force_narrated_flag = enable;
        return res;
    }

    /// Set a global footer string displayed at the end of the report.
    pub fn footer(text: []const u8): MietteHandlerOpts {
        let res = _.*;
        res.footer_str = text;
        return res;
    }

    /// Set the number of context lines before and after each highlighted span.
    pub fn contextLines(lines: usize): MietteHandlerOpts {
        let res = _.*;
        res.context_lines_opt = lines;
        return res;
    }

    /// Set displayed tab width in spaces.
    pub fn tabWidth(cols: usize): MietteHandlerOpts {
        let res = _.*;
        res.tab_width_opt = cols;
        return res;
    }

    /// Resolve whether graphical mode should be used.
    pub fn isGraphical(): bool {
        if (fn_flag := _.force_narrated_flag) {
            return !fn_flag;
        }
        if (fg_flag := _.force_graphical_flag) {
            return fg_flag;
        }
        return true;
    }

    /// Resolve whether clickable OSC-8 hyperlinks should be enabled.
    pub fn useLinks(): bool {
        return _.linkify orelse false;
    }

    /// Resolve effective wrap width (defaults to 80).
    pub fn getWidth(): usize {
        return _.term_width orelse 80;
    }

    /// Build a configured `MietteHandler` from these options.
    pub fn build(): MietteHandler {
        const graphical_mode = _.isGraphical();
        const w = _.getWidth();

        if (!graphical_mode) {
            let nh = NarratableReportHandler.new();
            if (ftr := _.footer_str) {
                nh = nh.withFooter(ftr);
            }
            if (cl := _.context_lines_opt) {
                nh = nh.withContextLines(cl);
            }
            if (cc := _.cause_chain_opt) {
                nh = if (cc) nh.withCauseChain() else nh.withoutCauseChain();
            }
            return MietteHandler.fromNarratable(nh);
        }

        const linkify_val = _.useLinks();
        const chars = if (u := _.unicode_flag) (if (u) ThemeCharacters.unicode() else ThemeCharacters.ascii()) else ThemeCharacters.unicode();

        let styles = ThemeStyles.none();
        if (c := _.color_flag) {
            if (c) {
                styles = switch (_.rgb_colors_mode) {
                    .Always, .Preferred => ThemeStyles.rgb(),
                    .Never => ThemeStyles.ansi(),
                };
            } else {
                styles = ThemeStyles.none();
            }
        } else {
            styles = switch (_.rgb_colors_mode) {
                .Always => ThemeStyles.rgb(),
                .Preferred, .Never => ThemeStyles.ansi(),
            };
        }

        const resolved_theme = _.theme_opt orelse GraphicalTheme.new(chars, styles);
        let gh = GraphicalReportHandler.newThemed(resolved_theme)
            .withWidth(w)
            .withLinks(linkify_val);

        // Select syntax highlighter: disabled if color explicitly false.
        if (c := _.color_flag) {
            if (!c) {
                gh = gh.withoutSyntaxHighlighting();
            } else if (hl := _.highlighter_opt) {
                gh = gh.withSyntaxHighlighting(hl);
            }
        } else if (hl := _.highlighter_opt) {
            gh = gh.withSyntaxHighlighting(hl);
        }

        if (cc := _.cause_chain_opt) {
            gh = if (cc) gh.withCauseChain() else gh.withoutCauseChain();
        }
        if (ftr := _.footer_str) {
            gh = gh.withFooter(ftr);
        }
        if (cl := _.context_lines_opt) {
            gh = gh.withContextLines(cl);
        }
        if (tw := _.tab_width_opt) {
            gh = gh.tabWidth(tw);
        }
        if (bw := _.break_words_opt) {
            gh = gh.withBreakWords(bw);
        }
        if (wl := _.wrap_lines_opt) {
            gh = gh.withWrapLines(wl);
        }
        if (ws := _.word_separator_opt) {
            gh = gh.withWordSeparator(ws);
        }
        if (wsp := _.word_splitter_opt) {
            gh = gh.withWordSplitter(wsp);
        }
        if (nested := _.show_related_as_nested_opt) {
            gh = gh.withShowRelatedAsNested(nested);
        }

        return MietteHandler.fromGraphical(gh);
    }
}

// ============================================================================
// Global ErrorHook & InstallError (setHook / getHook / resetHook)
// ============================================================================

/// Error returned when `setHook` is called after a hook is already installed.
pub err InstallError {
    AlreadyInstalled,
}

/// Descriptive message for `InstallError.AlreadyInstalled`.
pub const INSTALL_ERROR_MSG: []const u8 = "cannot install provided ErrorHook, a hook has already been installed";

/// Function pointer type for custom global report handler factories.
pub type ErrorHookFn = fn (*const MietteDiagnostic) MietteHandler;

let g_hook_installed: bool = false;
let g_hook_fn: ErrorHookFn? = null;
let g_hook_handler: MietteHandler? = null;

/// Install a global error hook factory. Fails with `InstallError.AlreadyInstalled`
/// if a hook has already been installed.
pub fn setHook(hook_fn: ErrorHookFn): InstallError!void {
    if (g_hook_installed) {
        return InstallError.AlreadyInstalled;
    }
    g_hook_fn = hook_fn;
    g_hook_handler = null;
    g_hook_installed = true;
}

/// Install a concrete `MietteHandler` as the global default report handler.
/// Fails with `InstallError.AlreadyInstalled` if a hook has already been installed.
pub fn setHandlerHook(handler: MietteHandler): InstallError!void {
    if (g_hook_installed) {
        return InstallError.AlreadyInstalled;
    }
    g_hook_handler = handler;
    g_hook_fn = null;
    g_hook_installed = true;
}

/// Returns true if a global report hook has been installed.
pub fn isHookInstalled(): bool {
    return g_hook_installed;
}

/// Reset the global report hook (useful in tests).
pub fn resetHook() {
    g_hook_installed = false;
    g_hook_fn = null;
    g_hook_handler = null;
}

/// Capture the active `MietteHandler` for `diag` from the installed hook or default.
pub fn captureHandler(diag: *const MietteDiagnostic): MietteHandler {
    if (f := g_hook_fn) {
        return f(diag);
    }
    if (h := g_hook_handler) {
        return h;
    }
    return MietteHandler.new();
}

// ============================================================================
// PanicHook & PanicDiagnostic (ported from src/panic.rs)
// ============================================================================

/// Source location metadata for a panic event.
pub struct PanicLocation {
    pub file: []const u8,
    pub line: usize,
    pub column: usize,

    pub static fn new(file: []const u8, line: usize, column: usize): PanicLocation {
        return PanicLocation { file: file, line: line, column: column };
    }
}

/// Structured panic payload that converts into a `MietteDiagnostic` or `Report`.
pub struct PanicHook {
    pub installed: bool,
    pub show_backtrace_hint: bool,

    pub static fn new(): PanicHook {
        return PanicHook {
            installed: false,
            show_backtrace_hint: true,
        };
    }

    /// Build a `MietteDiagnostic` representing a panic with optional source location.
    pub fn buildDiagnostic(
        alloc: std.mem.Allocator,
        panic_msg: []const u8,
        location: PanicLocation?,
    ): MietteDiagnostic! {
        let inner = MietteDiagnostic.new(panic_msg).withSeverity(Severity.Error);
        if (_.show_backtrace_hint) {
            inner = inner.withHelp("set the `RUST_BACKTRACE=1` environment variable to display a backtrace.");
        }
        let outer = MietteDiagnostic.new("Main thread panicked.").withSeverity(Severity.Error);
        if (loc := location) {
            let loc_buf: [256]u8 = undefined;
            const loc_str = std.fmt.bufPrint(&loc_buf, "at {s}:{d}:{d}", .{ loc.file, loc.line, loc.column }) catch "at <unknown>";
            let mid = MietteDiagnostic.new(loc_str).withSeverity(Severity.Error);
            try mid.setCause(alloc, inner);
            try outer.setCause(alloc, mid);
            return outer;
        }
        try outer.setCause(alloc, inner);
        return outer;
    }

    /// Render a formatted panic report string using the active global hook handler.
    pub fn formatPanic(
        alloc: std.mem.Allocator,
        panic_msg: []const u8,
        location: PanicLocation?,
    ): ([]u8)! {
        let diag = try _.buildDiagnostic(alloc, panic_msg, location);
        defer diag.deinit(alloc);
        const handler = captureHandler(&diag);
        return handler.renderReport(alloc, &diag);
    }
}

let g_panic_hook_installed: bool = false;

/// Enable miette's panic reporting hook flag.
pub fn setPanicHook() {
    g_panic_hook_installed = true;
}

/// Returns true if `setPanicHook()` has been called.
pub fn isPanicHookInstalled(): bool {
    return g_panic_hook_installed;
}

// ============================================================================
// Report (core eyreish diagnostic wrapper)
// ============================================================================

/// Core Diagnostic wrapper type matching `miette::Report` (and `eyre::Report`).
/// Wraps a `MietteDiagnostic` along with its captured `MietteHandler` and
/// supports context wrapping (`wrapErr` / `context`), source code attachment,
/// cause chain traversal, and rendering in graphical, narrated, JSON, or debug formats.
pub struct Report {
    pub inner: MietteDiagnostic,
    pub handler: MietteHandler,

    /// Create a new `Report` from a `MietteDiagnostic`, capturing the active global handler.
    pub static fn new(diag: MietteDiagnostic): Report {
        const h = captureHandler(&diag);
        return Report {
            inner: diag,
            handler: h,
        };
    }

    /// Create a new `Report` from a plain message string (matching `miette!("...")`).
    pub static fn msg(message_str: []const u8): Report {
        const diag = MietteDiagnostic.new(message_str);
        return Report.new(diag);
    }

    /// Create a new `Report` from a `MietteDiagnostic` with an explicit `MietteHandler`.
    pub static fn withHandler(diag: MietteDiagnostic, h: MietteHandler): Report {
        return Report {
            inner: diag,
            handler: h,
        };
    }

    /// Create a new `Report` from a `MietteError`.
    pub static fn fromMietteError(err_val: MietteError): Report {
        return Report.new(MietteDiagnostic.fromMietteError(err_val));
    }

    /// Create a new `Report` wrapping an outer context message around a cause diagnostic.
    pub static fn fromMsg(
        alloc: std.mem.Allocator,
        outer_msg: []const u8,
        cause_diag: MietteDiagnostic,
    ): Report! {
        let diag = MietteDiagnostic.new(outer_msg);
        try diag.setCause(alloc, cause_diag);
        return Report.new(diag);
    }

    /// Release all heap memory owned by this `Report`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Attach a `SourceCode` to the underlying diagnostic (delayed source code attachment).
    pub fn withSourceCode(source: SourceCode): Report {
        let res = _.*;
        res.inner = res.inner.withSourceCode(source);
        return res;
    }

    /// Attach a `NamedSource` to the underlying diagnostic.
    pub fn withNamedSource(named_src: NamedSource): Report {
        let res = _.*;
        res.inner = res.inner.withNamedSource(named_src);
        return res;
    }

    /// Wrap this `Report` with a higher-level error context message, preserving
    /// the previous diagnostic as the immediate cause in the chain.
    pub fn wrapErr(*_, alloc: std.mem.Allocator, context_msg: []const u8): Report! {
        const cloned_inner = try _.inner.clone(alloc);
        let wrapped = MietteDiagnostic.new(context_msg);
        // Preserve source code on the outer wrapper if not overridden
        if (src := cloned_inner.sourceCode()) {
            wrapped = wrapped.withSourceCode(src);
        }
        try wrapped.setCause(alloc, cloned_inner);
        return Report {
            inner: wrapped,
            handler: _.handler,
        };
    }

    /// Alias for `wrapErr` matching `anyhow::Context::context`.
    pub fn context(*_, alloc: std.mem.Allocator, context_msg: []const u8): Report! {
        return _.wrapErr(alloc, context_msg);
    }

    /// Access the underlying `MietteDiagnostic`.
    pub fn diagnostic(*_): *const MietteDiagnostic {
        return &_.inner;
    }

    /// Top-level diagnostic message.
    pub fn message(): []const u8 {
        return _.inner.message();
    }

    /// Optional diagnostic code.
    pub fn code(): ([]const u8)? {
        return _.inner.code();
    }

    /// Optional diagnostic severity.
    pub fn severity(): Severity? {
        return _.inner.severity();
    }

    /// Optional help text.
    pub fn help(): ([]const u8)? {
        return _.inner.help();
    }

    /// Optional documentation URL.
    pub fn url(): ([]const u8)? {
        return _.inner.url();
    }

    /// Optional source code.
    pub fn sourceCode(): SourceCode? {
        return _.inner.sourceCode();
    }

    /// Return a `Chain` iterator starting at the top-level diagnostic.
    pub fn chain(*_): Chain {
        return _.inner.chain();
    }

    /// Return a `DiagnosticChain` over this report's causes (excluding top-level).
    pub fn causes(*_): DiagnosticChain {
        return _.inner.causes();
    }

    /// Return the deepest root-cause message in this report's cause chain.
    pub fn rootCause(*_): []const u8 {
        let ch = _.inner.chain();
        let last_msg = _.inner.message();
        while (entry := ch.next()) {
            last_msg = entry.message();
        }
        return last_msg;
    }

    /// Render this `Report` using its captured `MietteHandler`.
    pub fn render(*_, alloc: std.mem.Allocator): ([]u8)! {
        return _.handler.renderReport(alloc, &_.inner);
    }

    /// Render this `Report` using an explicit `MietteHandler`.
    pub fn renderWith(*_, alloc: std.mem.Allocator, h: MietteHandler): ([]u8)! {
        return h.renderReport(alloc, &_.inner);
    }

    /// Render this `Report` using a `GraphicalReportHandler`.
    pub fn renderGraphical(*_, alloc: std.mem.Allocator, gh: GraphicalReportHandler): ([]u8)! {
        return gh.renderReport(alloc, &_.inner);
    }

    /// Render this `Report` using a `NarratableReportHandler`.
    pub fn renderNarratable(*_, alloc: std.mem.Allocator, nh: NarratableReportHandler): ([]u8)! {
        return nh.renderReport(alloc, &_.inner);
    }

    /// Render this `Report` using a `JSONReportHandler`.
    pub fn renderJson(*_, alloc: std.mem.Allocator): ([]u8)! {
        const jh = JSONReportHandler.new();
        return jh.renderReport(alloc, &_.inner);
    }

    /// Render this `Report` using a `DebugReportHandler`.
    pub fn renderDebug(*_, alloc: std.mem.Allocator): ([]u8)! {
        const dh = DebugReportHandler.new();
        return dh.renderReport(alloc, &_.inner);
    }
}

/// Compatibility alias matching upstream `miette::ErrReport`.
pub type ErrReport = Report;

// ============================================================================
// WrapErr, Context, and IntoDiagnostic helpers
// ============================================================================

/// Helper namespace for wrapping errors with contextual messages (`WrapErr` / `Context`).
pub struct WrapErr {
    /// Wrap an existing `MietteDiagnostic` with a context message into a `Report`.
    pub static fn wrapDiagnostic(
        alloc: std.mem.Allocator,
        diag: MietteDiagnostic,
        context_msg: []const u8,
    ): Report! {
        return Report.fromMsg(alloc, context_msg, diag);
    }

    /// Wrap an existing `Report` with a context message.
    pub static fn wrapReport(
        alloc: std.mem.Allocator,
        rep: *Report,
        context_msg: []const u8,
    ): Report! {
        return rep.wrapErr(alloc, context_msg);
    }

    /// Wrap a plain error message string with a higher-level context message.
    pub static fn wrapMessage(
        alloc: std.mem.Allocator,
        inner_msg: []const u8,
        context_msg: []const u8,
    ): Report! {
        let diag = MietteDiagnostic.new(context_msg);
        try diag.addCauseMessage(alloc, inner_msg);
        return Report.new(diag);
    }
}

/// Compatibility alias matching `miette::Context` (interop with `anyhow::Context`).
pub type Context = WrapErr;

/// Helper namespace for converting standard errors or messages into `Report`s.
pub struct IntoDiagnostic {
    /// Convert a plain error message into a `Report`.
    pub static fn fromMessage(err_msg: []const u8): Report {
        return Report.msg(err_msg);
    }

    /// Convert a `MietteError` into a `Report`.
    pub static fn fromMietteError(err_val: MietteError): Report {
        return Report.fromMietteError(err_val);
    }

    /// Convert a `MietteDiagnostic` into a `Report`.
    pub static fn fromDiagnostic(diag: MietteDiagnostic): Report {
        return Report.new(diag);
    }
}

/// Top-level helper matching `miette::miette!("...")`: creates a `Report` from a message.
pub fn miette(message_str: []const u8): Report {
    return Report.msg(message_str);
}

/// Top-level helper matching `miette::bail!("...")`: creates an error `Report` with severity Error.
pub fn bail(message_str: []const u8): Report {
    return Report.new(MietteDiagnostic.new(message_str).withSeverity(Severity.Error));
}

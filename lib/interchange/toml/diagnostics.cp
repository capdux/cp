// Source: crates.io/toml (https://github.com/toml-rs/toml)
// TOML 1.0/1.1 compliance linter, multi-span diagnostic engine, and ANSI/plain error renderer.

const std = @import("std");
import { TomlSpan, SpanLineCol } from "./spanned.cp";
import { Source, LineIndex } from "./source.cp";
import { ParseError, VecErrorSink } from "./error.cp";
import { Token, TokenKind, Lexer } from "./lexer.cp";
import { TomlEvent, EventKind, VecEventReceiver, Parser } from "./parser.cp";
import { isBareKey } from "./writer.cp";

/// Compile-time feature gate for TOML linter and multi-span diagnostic renderer.
const FEATURE_TOML_DIAGNOSTICS: bool = true;

/// Target TOML specification version for compliance linting.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlSpecVersion: u8 {
    /// Strict TOML v1.0.0 compliance.
    V1_0 = 0,
    /// TOML v1.1.0 compliance (multiline inline tables, trailing commas, `\e`, `\xHH`, optional time seconds).
    V1_1 = 1,
}

/// Severity level for a `LintDiagnostic`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LintSeverity: u8 {
    /// Hard specification error.
    Error = 0,
    /// Style or compatibility warning.
    Warning = 1,
    /// Informational hint or formatting suggestion.
    Hint = 2,

    /// Returns the human-readable severity label.
    pub fn label(): []const u8 {
        switch (_) {
            .Error => return "error",
            .Warning => return "warning",
            .Hint => return "hint",
        }
    }
}

/// Structured lint rule identifier.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LintRuleId: u8 {
    /// Syntax error from `toml_parser`.
    SyntaxError = 0,
    /// UTF-8 BOM at start of file (discouraged in strict TOML 1.0).
    Utf8Bom = 1,
    /// Trailing whitespace at end of line.
    TrailingWhitespace = 2,
    /// Mixed CRLF and LF line endings in the same document.
    MixedLineEndings = 3,
    /// Unnecessarily quoted key that could be written as a bare key.
    UnnecessaryQuotedKey = 4,
    /// TOML 1.1 feature used while linting in strict TOML 1.0 mode.
    Toml11FeatureIn10 = 5,
    /// Missing trailing newline at end of non-empty document.
    MissingTrailingNewline = 6,
    /// Deeply nested container exceeding recommended threshold.
    ExcessiveNesting = 7,
    /// Duplicate key or table header detected.
    DuplicateKey = 8,
    /// Empty table header with no keys or subtables.
    EmptyTable = 9,

    /// Returns the short rule code (e.g. `"T001"`).
    pub fn code(): []const u8 {
        switch (_) {
            .SyntaxError => return "T000",
            .Utf8Bom => return "T001",
            .TrailingWhitespace => return "T002",
            .MixedLineEndings => return "T003",
            .UnnecessaryQuotedKey => return "T004",
            .Toml11FeatureIn10 => return "T005",
            .MissingTrailingNewline => return "T006",
            .ExcessiveNesting => return "T007",
            .DuplicateKey => return "T008",
            .EmptyTable => return "T009",
        }
    }
}

/// A single diagnostic emitted by `TomlLinter`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LintDiagnostic {
    /// Severity level.
    pub severity: LintSeverity = .Warning,
    /// Rule identifier.
    pub rule: LintRuleId = .SyntaxError,
    /// Primary byte span in source.
    pub span: TomlSpan = TomlSpan{},
    /// Human-readable message.
    pub message: []const u8 = "",
    /// Optional autofix hint text.
    pub help: []const u8 = "",

    /// Creates a new `LintDiagnostic`.
    pub static fn new(
        severity: LintSeverity,
        rule: LintRuleId,
        span: TomlSpan,
        message: []const u8,
        help: []const u8,
    ): LintDiagnostic {
        return LintDiagnostic{
            severity: severity,
            rule: rule,
            span: span,
            message: message,
            help: help,
        };
    }
}

/// Configuration options for `TomlLinter`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlLintConfig {
    /// Target TOML spec version.
    pub spec: TomlSpecVersion = .V1_1,
    /// Warn on trailing horizontal whitespace.
    pub check_trailing_ws: bool = true,
    /// Warn on mixed CRLF/LF line endings.
    pub check_line_endings: bool = true,
    /// Hint when a quoted key could be written bare.
    pub check_unnecessary_quotes: bool = true,
    /// Warn on missing final newline.
    pub check_final_newline: bool = true,
    /// Maximum recommended nesting depth before emitting a warning.
    pub max_recommended_depth: usize = 16,

    /// Strict TOML 1.0 lint configuration.
    pub static fn strict10(): TomlLintConfig {
        return TomlLintConfig{ spec: .V1_0 };
    }

    /// Standard TOML 1.1 lint configuration.
    pub static fn standard11(): TomlLintConfig {
        return TomlLintConfig{ spec: .V1_1 };
    }
}

/// Full TOML linter analyzing lexical, syntactic, stylistic, and version-compliance issues.
pub struct TomlLinter {
    /// Allocator owning collected diagnostics.
    pub allocator: std.mem.Allocator,
    /// Active lint configuration.
    pub config: TomlLintConfig = TomlLintConfig{},
    /// Collected diagnostics in source order.
    pub diagnostics: std.ArrayListUnmanaged(LintDiagnostic) = .{},

    /// Creates a new `TomlLinter`.
    pub static fn init(allocator: std.mem.Allocator, config: TomlLintConfig): TomlLinter {
        return TomlLinter{
            allocator: allocator,
            config: config,
            diagnostics: .{},
        };
    }

    /// Releases collected diagnostics.
    pub fn deinit(*_) {
        _.diagnostics.deinit(_.allocator);
    }

    /// Returns the number of `.Error` severity diagnostics.
    pub fn errorCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.diagnostics.items.len) {
            if (_.diagnostics.items[i].severity == .Error) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    /// Returns the number of `.Warning` severity diagnostics.
    pub fn warningCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.diagnostics.items.len) {
            if (_.diagnostics.items[i].severity == .Warning) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    /// Returns `true` if zero `.Error` diagnostics were emitted.
    pub fn isValid(): bool {
        return _.errorCount() == 0;
    }

    /// Runs all configured lint passes over `input`.
    pub fn lint(*_, input: []const u8): !void {
        _.diagnostics.clearRetainingCapacity();
        let source = Source.new(input);

        // Pass 1: UTF-8 BOM check
        if (source.hasBom()) {
            try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                .Warning,
                .Utf8Bom,
                TomlSpan.new(0, 3),
                "UTF-8 BOM detected at start of TOML document",
                "remove the leading UTF-8 BOM bytes (0xEF 0xBB 0xBF)",
            ));
        }

        // Pass 2: Missing trailing newline
        if (_.config.check_final_newline and input.len > 0 and input[input.len - 1] != '\n') {
            try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                .Hint,
                .MissingTrailingNewline,
                TomlSpan.empty(input.len),
                "document does not end with a trailing newline",
                "append a final '\\n' at end of file",
            ));
        }

        // Pass 3: Lexical & Parser pass
        let tokens: std.ArrayListUnmanaged(Token) = .{};
        defer tokens.deinit(_.allocator);
        let lex = Lexer.new(source);
        try lex.collectAll(_.allocator, &tokens);

        let events = VecEventReceiver.init(_.allocator);
        defer events.deinit();
        let parse_errors = VecErrorSink.init(_.allocator);
        defer parse_errors.deinit();

        let p = Parser.new(tokens.items, &events, &parse_errors);
        p.allow_toml_1_1 = _.config.spec == .V1_1;
        p.parseDocumentStream();

        let pe_items = parse_errors.items();
        let pe_i: usize = 0;
        while (pe_i < pe_items.len) {
            let pe = pe_items[pe_i];
            let sp = TomlSpan{};
            if (ps := pe.primarySpan()) {
                sp = ps.toTomlSpan();
            }
            try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                .Error,
                .SyntaxError,
                sp,
                pe.description,
                "",
            ));
            pe_i += 1;
        }

        // Pass 4: Token-level style checks (trailing ws, mixed line endings)
        try _.checkTokenStyle(source, tokens.items);

        // Pass 5: Event-level checks (nesting depth, unnecessary quoted keys)
        try _.checkEventStyle(source, events.items());
    }

    /// Inspects tokens for trailing whitespace and mixed line endings.
    fn checkTokenStyle(*_, source: Source, tokens: []const Token): !void {
        let saw_lf = false;
        let saw_crlf = false;
        let i: usize = 0;
        while (i < tokens.len) {
            let tok = tokens[i];
            if (tok.kind == .Newline) {
                let raw = tok.rawSlice(source);
                if (raw.len == 2 and raw[0] == '\r' and raw[1] == '\n') {
                    saw_crlf = true;
                } else if (raw.len == 1 and raw[0] == '\n') {
                    saw_lf = true;
                }
                if (_.config.check_trailing_ws and i > 0 and tokens[i - 1].kind == .Whitespace) {
                    let ws_tok = tokens[i - 1];
                    try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                        .Warning,
                        .TrailingWhitespace,
                        ws_tok.span.toTomlSpan(),
                        "trailing whitespace before newline",
                        "strip trailing spaces/tabs",
                    ));
                }
            }
            i += 1;
        }
        if (_.config.check_line_endings and saw_lf and saw_crlf) {
            try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                .Warning,
                .MixedLineEndings,
                TomlSpan.empty(0),
                "document mixes LF and CRLF line endings",
                "normalize all line endings to LF ('\\n')",
            ));
        }
    }

    /// Inspects parser events for excessive nesting depth and unnecessarily quoted keys.
    fn checkEventStyle(*_, source: Source, events: []const TomlEvent): !void {
        let depth: usize = 0;
        let reported_depth = false;
        let i: usize = 0;
        while (i < events.len) {
            let ev = events[i];
            if (ev.kind == .ArrayOpen or ev.kind == .InlineTableOpen) {
                depth += 1;
                if (depth > _.config.max_recommended_depth and !reported_depth) {
                    reported_depth = true;
                    try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                        .Warning,
                        .ExcessiveNesting,
                        ev.span.toTomlSpan(),
                        "container nesting depth exceeds recommended limit",
                        "flatten deeply nested inline tables or arrays into standard [table] sections",
                    ));
                }
            } else if (ev.kind == .ArrayClose or ev.kind == .InlineTableClose) {
                if (depth > 0) {
                    depth -= 1;
                }
            } else if (_.config.check_unnecessary_quotes and ev.kind == .SimpleKey) {
                if (enc := ev.encoding) {
                    if (enc == .BasicString or enc == .LiteralString) {
                        if (raw := source.getSpan(ev.span)) {
                            let s = raw.asStr();
                            if (s.len >= 2) {
                                let inner = s[1..s.len - 1];
                                if (isBareKey(inner)) {
                                    try _.diagnostics.append(_.allocator, LintDiagnostic.new(
                                        .Hint,
                                        .UnnecessaryQuotedKey,
                                        ev.span.toTomlSpan(),
                                        "key is quoted unnecessarily",
                                        "remove surrounding quotes to use a bare key",
                                    ));
                                }
                            }
                        }
                    }
                }
            }
            i += 1;
        }
    }
}

/// Multi-diagnostic renderer producing Rustc-style plain or ANSI-colored source annotations.
pub struct DiagnosticRenderer {
    /// Whether to emit ANSI escape color codes.
    pub use_color: bool = false,
    /// Optional filename displayed in `--> file:line:col` headers.
    pub filename: []const u8 = "<input>",

    /// Creates a plain-text `DiagnosticRenderer`.
    pub static fn plain(filename: []const u8): DiagnosticRenderer {
        return DiagnosticRenderer{ use_color: false, filename: filename };
    }

    /// Creates an ANSI-colored `DiagnosticRenderer`.
    pub static fn colored(filename: []const u8): DiagnosticRenderer {
        return DiagnosticRenderer{ use_color: true, filename: filename };
    }

    /// Renders all `diagnostics` against `input` into an owned UTF-8 string.
    pub fn renderAll(
        allocator: std.mem.Allocator,
        input: []const u8,
        diagnostics: []const LintDiagnostic,
    ): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);
        let line_index = try LineIndex.build(allocator, input);
        defer line_index.deinit();

        let i: usize = 0;
        while (i < diagnostics.len) {
            try _.renderOne(allocator, input, &line_index, diagnostics[i], &out);
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Appends a single formatted diagnostic to `out`.
    pub fn renderOne(
        allocator: std.mem.Allocator,
        input: []const u8,
        line_index: *const LineIndex,
        diag: LintDiagnostic,
        out: *std.ArrayListUnmanaged(u8),
    ): !void {
        if (_.use_color) {
            if (diag.severity == .Error) {
                try out.appendSlice(allocator, "\x1b[1;31m");
            } else if (diag.severity == .Warning) {
                try out.appendSlice(allocator, "\x1b[1;33m");
            } else {
                try out.appendSlice(allocator, "\x1b[1;36m");
            }
        }
        try out.appendSlice(allocator, diag.severity.label());
        try out.append(allocator, '[');
        try out.appendSlice(allocator, diag.rule.code());
        try out.appendSlice(allocator, "]: ");
        if (_.use_color) {
            try out.appendSlice(allocator, "\x1b[0m");
        }
        try out.appendSlice(allocator, diag.message);
        try out.append(allocator, '\n');

        let lc = line_index.resolve(input, diag.span.start);
        let loc_line = try std.fmt.allocPrint(
            allocator,
            "  --> {s}:{d}:{d}\n",
            .{ _.filename, lc.line, lc.column },
        );
        defer allocator.free(loc_line);
        try out.appendSlice(allocator, loc_line);

        let num_str = try std.fmt.allocPrint(allocator, "{d}", .{lc.line});
        defer allocator.free(num_str);

        try _.writeSpaces(allocator, out, num_str.len);
        try out.appendSlice(allocator, " |\n");
        try out.appendSlice(allocator, num_str);
        try out.appendSlice(allocator, " | ");
        try out.appendSlice(allocator, input[lc.line_start..lc.line_end]);
        try out.append(allocator, '\n');

        try _.writeSpaces(allocator, out, num_str.len);
        try out.appendSlice(allocator, " | ");
        if (lc.column > 1) {
            try _.writeSpaces(allocator, out, lc.column - 1);
        }
        let caret_len = diag.span.len();
        if (caret_len == 0) {
            caret_len = 1;
        }
        let max_on_line = if (lc.line_end > diag.span.start) { lc.line_end - diag.span.start } else { 1 };
        if (caret_len > max_on_line) {
            caret_len = max_on_line;
        }
        let c: usize = 0;
        while (c < caret_len) {
            try out.append(allocator, '^');
            c += 1;
        }
        try out.append(allocator, '\n');

        if (diag.help.len > 0) {
            try _.writeSpaces(allocator, out, num_str.len);
            try out.appendSlice(allocator, " = help: ");
            try out.appendSlice(allocator, diag.help);
            try out.append(allocator, '\n');
        }
    }

    fn writeSpaces(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), count: usize): !void {
        let i: usize = 0;
        while (i < count) {
            try out.append(allocator, ' ');
            i += 1;
        }
    }
}

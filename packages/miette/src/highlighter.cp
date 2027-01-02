// Syntax highlighting protocol & built-in highlighters for miette:
// Highlighter, BlankHighlighter, StyledSpan, HighlightTheme, LanguageKind,
// and SyntectHighlighter (token-based multi-language syntax highlighter).
// Ported from crates.io/miette@7.6.0 (src/highlighters/mod.rs, blank.rs, syntect.rs).

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { isAlpha, isAlnum, isDigit, isHexDigit, isSpace } from "cap:ascii";
import { MietteSpanContents } from "./protocol.cp";
import { Style, RgbColor } from "./theme.cp";

fn hlOutAppendSlice(alloc: std.mem.Allocator, out: auto, data: []const u8): !void {
    if (@TypeOf(out.*) == OwnedBytes) {
        try out.appendSlice(data);
    } else {
        try out.appendSlice(alloc, data);
    }
}

/// Owned list of `StyledSpan` tokens backed by `ManagedVec<StyledSpan>`.
pub struct StyledSpanList {
    pub inner: ManagedVec<StyledSpan>,
    pub items: []const StyledSpan,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
        _.items = &.{};
    }
}

/// Semantic token category produced by the built-in syntax highlighter.
pub enum TokenKind {
    Plain,
    Keyword,
    TypeName,
    StringLit,
    NumberLit,
    Comment,
    Operator,
    Punctuation,
    Function,
    Attribute,
    Constant,
    Macro,
    Key,
    Tag,
    Escape,
}

/// A single styled slice of a source line produced by a `HighlighterState`.
pub struct StyledSpan {
    /// Original source text slice.
    pub text: []const u8,
    /// Terminal style to apply when rendering `text`.
    pub style: Style,
    /// Semantic token category.
    pub token_kind: TokenKind,
    /// Byte start offset within the line.
    pub start: usize,
    /// Byte end offset within the line.
    pub end: usize,

    pub static fn plain(text: []const u8, start: usize, end: usize): StyledSpan {
        return StyledSpan {
            text: text,
            style: Style.new(),
            token_kind: TokenKind.Plain,
            start: start,
            end: end,
        };
    }

    pub static fn new(
        text: []const u8,
        style: Style,
        token_kind: TokenKind,
        start: usize,
        end: usize,
    ): StyledSpan {
        return StyledSpan {
            text: text,
            style: style,
            token_kind: token_kind,
            start: start,
            end: end,
        };
    }

    /// Append this styled span (with ANSI escapes if non-plain) to `out`.
    pub fn renderTo(alloc: std.mem.Allocator, out: auto): !void {
        try _.style.appendStyled(alloc, out, _.text);
    }
}

/// Supported programming and data languages for `SyntectHighlighter`.
pub enum LanguageKind {
    Plain,
    Rust,
    Cp,
    Zig,
    JavaScript,
    TypeScript,
    Json,
    Toml,
    Yaml,
    Python,
    C,
    Shell,
    Sql,

    /// Detect language from an explicit language name (case-insensitive).
    pub static fn fromName(lang_name: []const u8): LanguageKind {
        if (eqlAsciiIgnoreCase(lang_name, "rust") || eqlAsciiIgnoreCase(lang_name, "rs")) return LanguageKind.Rust;
        if (eqlAsciiIgnoreCase(lang_name, "cp") || eqlAsciiIgnoreCase(lang_name, "cap")) return LanguageKind.Cp;
        if (eqlAsciiIgnoreCase(lang_name, "zig")) return LanguageKind.Zig;
        if (eqlAsciiIgnoreCase(lang_name, "javascript") || eqlAsciiIgnoreCase(lang_name, "js") || eqlAsciiIgnoreCase(lang_name, "jsx")) return LanguageKind.JavaScript;
        if (eqlAsciiIgnoreCase(lang_name, "typescript") || eqlAsciiIgnoreCase(lang_name, "ts") || eqlAsciiIgnoreCase(lang_name, "tsx")) return LanguageKind.TypeScript;
        if (eqlAsciiIgnoreCase(lang_name, "json") || eqlAsciiIgnoreCase(lang_name, "jsonc")) return LanguageKind.Json;
        if (eqlAsciiIgnoreCase(lang_name, "toml")) return LanguageKind.Toml;
        if (eqlAsciiIgnoreCase(lang_name, "yaml") || eqlAsciiIgnoreCase(lang_name, "yml")) return LanguageKind.Yaml;
        if (eqlAsciiIgnoreCase(lang_name, "python") || eqlAsciiIgnoreCase(lang_name, "py")) return LanguageKind.Python;
        if (eqlAsciiIgnoreCase(lang_name, "c") || eqlAsciiIgnoreCase(lang_name, "cpp") || eqlAsciiIgnoreCase(lang_name, "c++") || eqlAsciiIgnoreCase(lang_name, "h")) return LanguageKind.C;
        if (eqlAsciiIgnoreCase(lang_name, "sh") || eqlAsciiIgnoreCase(lang_name, "bash") || eqlAsciiIgnoreCase(lang_name, "shell") || eqlAsciiIgnoreCase(lang_name, "zsh")) return LanguageKind.Shell;
        if (eqlAsciiIgnoreCase(lang_name, "sql")) return LanguageKind.Sql;
        return LanguageKind.Plain;
    }

    /// Detect language from a filename's extension (e.g. `"src/main.rs"` -> `Rust`).
    pub static fn fromFilename(filename: []const u8): LanguageKind {
        // Find last '.' after last '/' or '\\'
        let dot_pos: usize? = null;
        let i: usize = filename.len;
        while (i > 0) {
            i -= 1;
            const c = filename[i];
            if (c == '/' || c == '\\') break;
            if (c == '.') {
                dot_pos = i;
                break;
            }
        }
        if (pos := dot_pos) {
            if (pos + 1 < filename.len) {
                return LanguageKind.fromName(filename[pos + 1 .. filename.len]);
            }
        }
        return LanguageKind.Plain;
    }

    /// Attempt to guess language from the first line (e.g. shebangs or JSON braces).
    pub static fn fromFirstLine(first_line: []const u8): LanguageKind {
        const trimmed = std.mem.trim(u8, first_line, " \t\r\n");
        if (trimmed.len == 0) return LanguageKind.Plain;
        if (std.mem.startsWith(u8, trimmed, "#!")) {
            if (std.mem.indexOf(u8, trimmed, "python") != null) return LanguageKind.Python;
            if (std.mem.indexOf(u8, trimmed, "node") != null) return LanguageKind.JavaScript;
            if (std.mem.indexOf(u8, trimmed, "bash") != null || std.mem.indexOf(u8, trimmed, "sh") != null) return LanguageKind.Shell;
        }
        if (trimmed[0] == '{' && std.mem.indexOf(u8, trimmed, "\"") != null) {
            return LanguageKind.Json;
        }
        return LanguageKind.Plain;
    }

    /// Detect language from a `MietteSpanContents` using explicit language, filename, or first line.
    pub static fn detect(contents: MietteSpanContents): LanguageKind {
        if (lang_str := contents.language()) {
            const by_name = LanguageKind.fromName(lang_str);
            if (by_name != LanguageKind.Plain) return by_name;
        }
        if (fname := contents.name()) {
            const by_ext = LanguageKind.fromFilename(fname);
            if (by_ext != LanguageKind.Plain) return by_ext;
        }
        const raw = contents.data();
        let line_end: usize = 0;
        while (line_end < raw.len && raw[line_end] != '\n' && raw[line_end] != '\r') {
            line_end += 1;
        }
        return LanguageKind.fromFirstLine(raw[0..line_end]);
    }

    /// Returns true if `#` starts a line comment in this language.
    pub fn usesHashComments(): bool {
        switch (_) {
            .Python, .Toml, .Yaml, .Shell => return true,
            else => return false,
        }
    }

    /// Returns true if `//` starts a line comment in this language.
    pub fn usesSlashComments(): bool {
        switch (_) {
            .Rust, .Cp, .Zig, .JavaScript, .TypeScript, .C, .Json => return true,
            else => return false,
        }
    }

    /// Returns true if `/* ... */` block comments are supported in this language.
    pub fn usesBlockComments(): bool {
        switch (_) {
            .Rust, .Cp, .JavaScript, .TypeScript, .C, .Sql => return true,
            else => return false,
        }
    }

    /// Returns true if `--` starts a line comment in this language.
    pub fn usesDashComments(): bool {
        return _ == LanguageKind.Sql;
    }
}

/// Color palette for `SyntectHighlighter` (supports 24-bit TrueColor RGB and ANSI 16-color).
pub struct HighlightTheme {
    pub name: []const u8,
    pub background: RgbColor,
    pub plain: Style,
    pub keyword: Style,
    pub type_name: Style,
    pub string_lit: Style,
    pub number_lit: Style,
    pub comment: Style,
    pub operator: Style,
    pub punctuation: Style,
    pub function_name: Style,
    pub attribute: Style,
    pub constant: Style,
    pub macro_name: Style,
    pub key: Style,
    pub escape: Style,

    /// Base16 Ocean Dark truecolor theme (upstream miette default syntect theme).
    pub static fn base16OceanDark(): HighlightTheme {
        return HighlightTheme {
            name: "base16-ocean.dark",
            background: RgbColor.new(43, 48, 59),
            plain: Style.new().fgRgb(192, 197, 206),
            keyword: Style.new().fgRgb(180, 142, 173),
            type_name: Style.new().fgRgb(235, 203, 139),
            string_lit: Style.new().fgRgb(163, 190, 140),
            number_lit: Style.new().fgRgb(208, 135, 112),
            comment: Style.new().fgRgb(101, 115, 126).italic(),
            operator: Style.new().fgRgb(192, 197, 206),
            punctuation: Style.new().fgRgb(192, 197, 206),
            function_name: Style.new().fgRgb(143, 161, 179),
            attribute: Style.new().fgRgb(150, 181, 180),
            constant: Style.new().fgRgb(208, 135, 112),
            macro_name: Style.new().fgRgb(150, 181, 180).bold(),
            key: Style.new().fgRgb(191, 97, 106),
            escape: Style.new().fgRgb(150, 181, 180),
        };
    }

    /// Monokai Dark truecolor theme.
    pub static fn monokai(): HighlightTheme {
        return HighlightTheme {
            name: "Monokai",
            background: RgbColor.new(39, 40, 34),
            plain: Style.new().fgRgb(248, 248, 242),
            keyword: Style.new().fgRgb(249, 38, 114),
            type_name: Style.new().fgRgb(102, 217, 239).italic(),
            string_lit: Style.new().fgRgb(230, 219, 116),
            number_lit: Style.new().fgRgb(174, 129, 255),
            comment: Style.new().fgRgb(117, 113, 94).italic(),
            operator: Style.new().fgRgb(249, 38, 114),
            punctuation: Style.new().fgRgb(248, 248, 242),
            function_name: Style.new().fgRgb(166, 226, 46),
            attribute: Style.new().fgRgb(166, 226, 46),
            constant: Style.new().fgRgb(174, 129, 255),
            macro_name: Style.new().fgRgb(102, 217, 239).bold(),
            key: Style.new().fgRgb(249, 38, 114),
            escape: Style.new().fgRgb(174, 129, 255),
        };
    }

    /// Standard ANSI 16-color theme for terminals without 24-bit TrueColor.
    pub static fn ansiDefault(): HighlightTheme {
        return HighlightTheme {
            name: "ansi-default",
            background: RgbColor.new(0, 0, 0),
            plain: Style.new(),
            keyword: Style.new().magenta(),
            type_name: Style.new().yellow(),
            string_lit: Style.new().green(),
            number_lit: Style.new().brightYellow(),
            comment: Style.new().dimmed(),
            operator: Style.new().cyan(),
            punctuation: Style.new(),
            function_name: Style.new().blue(),
            attribute: Style.new().cyan(),
            constant: Style.new().brightRed(),
            macro_name: Style.new().cyan().bold(),
            key: Style.new().red(),
            escape: Style.new().brightCyan(),
        };
    }

    /// Resolve `Style` for a `TokenKind`, optionally applying theme background color.
    pub fn styleForToken(kind: TokenKind, use_bg_color: bool): Style {
        let base = switch (kind) {
            .Plain => _.plain,
            .Keyword => _.keyword,
            .TypeName => _.type_name,
            .StringLit => _.string_lit,
            .NumberLit => _.number_lit,
            .Comment => _.comment,
            .Operator => _.operator,
            .Punctuation => _.punctuation,
            .Function => _.function_name,
            .Attribute => _.attribute,
            .Constant => _.constant,
            .Macro => _.macro_name,
            .Key => _.key,
            .Tag => _.keyword,
            .Escape => _.escape,
        };
        if (use_bg_color) {
            return base.onColor(_.background);
        }
        return base;
    }
}

/// No-op highlighter that returns each line unstyled.
/// Ported from `miette::highlighters::BlankHighlighter`.
pub struct BlankHighlighter {
    pub static fn new(): BlankHighlighter {
        return BlankHighlighter {};
    }

    pub fn highlightLine(alloc: std.mem.Allocator, line: []const u8): StyledSpanList! {
        let spans = ManagedVec<StyledSpan>.init(alloc);
        if (line.len > 0) {
            try spans.push(StyledSpan.plain(line, 0, line.len));
        }
        const sl = spans.asSlice();
        return StyledSpanList { inner: spans, items: sl };
    }
}

/// Token-based multi-language syntax highlighter modeled after `miette::SyntectHighlighter`.
/// Supports Rust, CP, Zig, JS/TS, JSON, TOML, YAML, Python, C/C++, Shell, and SQL.
pub struct SyntectHighlighter {
    pub theme: HighlightTheme,
    pub use_bg_color: bool,

    /// Default `SyntectHighlighter` using `base16-ocean.dark` without background fill.
    pub static fn defaultHighlighter(): SyntectHighlighter {
        return SyntectHighlighter {
            theme: HighlightTheme.base16OceanDark(),
            use_bg_color: false,
        };
    }

    /// Create a `SyntectHighlighter` with a custom `HighlightTheme` and background flag.
    pub static fn newThemed(theme: HighlightTheme, use_bg_color: bool): SyntectHighlighter {
        return SyntectHighlighter {
            theme: theme,
            use_bg_color: use_bg_color,
        };
    }

    /// Create an ANSI 16-color `SyntectHighlighter`.
    pub static fn ansi(): SyntectHighlighter {
        return SyntectHighlighter {
            theme: HighlightTheme.ansiDefault(),
            use_bg_color: false,
        };
    }

    /// Detect the `LanguageKind` for `contents`.
    pub fn detectSyntax(contents: MietteSpanContents): LanguageKind {
        return LanguageKind.detect(contents);
    }

    /// Start a stateful `SyntectHighlighterState` for incrementally highlighting lines.
    pub fn startState(contents: MietteSpanContents): SyntectHighlighterState {
        const lang = _.detectSyntax(contents);
        return SyntectHighlighterState {
            theme: _.theme,
            lang: lang,
            use_bg_color: _.use_bg_color,
            in_block_comment: false,
            block_comment_depth: 0,
        };
    }
}

/// Stateful per-snippet syntax highlighting cursor.
pub struct SyntectHighlighterState {
    pub theme: HighlightTheme,
    pub lang: LanguageKind,
    pub use_bg_color: bool,
    pub in_block_comment: bool,
    pub block_comment_depth: usize,

    /// Highlight a single source line into a sequence of `StyledSpan`s.
    pub fn highlightLine(*_, alloc: std.mem.Allocator, line: []const u8): StyledSpanList! {
        let spans = ManagedVec<StyledSpan>.init(alloc);
        if (line.len == 0) {
            const sl = spans.asSlice();
            return StyledSpanList { inner: spans, items: sl };
        }
        if (_.lang == LanguageKind.Plain) {
            try spans.push(StyledSpan.plain(line, 0, line.len));
            const sl = spans.asSlice();
            return StyledSpanList { inner: spans, items: sl };
        }

        let i: usize = 0;
        while (i < line.len) {
            // 1. Continuation of multi-line block comment
            if (_.in_block_comment) {
                const start = i;
                while (i < line.len) {
                    if (_.lang == LanguageKind.Rust && i + 1 < line.len && line[i] == '/' && line[i + 1] == '*') {
                        _.block_comment_depth += 1;
                        i += 2;
                    } else if (i + 1 < line.len && line[i] == '*' && line[i + 1] == '/') {
                        i += 2;
                        if (_.block_comment_depth > 1) {
                            _.block_comment_depth -= 1;
                        } else {
                            _.block_comment_depth = 0;
                            _.in_block_comment = false;
                            break;
                        }
                    } else {
                        i += 1;
                    }
                }
                try _.pushToken(alloc, &spans, line, start, i, TokenKind.Comment);
                continue;
            }

            const b = line[i];

            // 2. Whitespace run
            if (isSpace(b)) {
                const start = i;
                while (i < line.len && isSpace(line[i])) {
                    i += 1;
                }
                try _.pushToken(alloc, &spans, line, start, i, TokenKind.Plain);
                continue;
            }

            // 3. Block comment start `/*`
            if (_.lang.usesBlockComments() && b == '/' && i + 1 < line.len && line[i + 1] == '*') {
                const start = i;
                i += 2;
                _.in_block_comment = true;
                _.block_comment_depth = 1;
                while (i < line.len) {
                    if (_.lang == LanguageKind.Rust && i + 1 < line.len && line[i] == '/' && line[i + 1] == '*') {
                        _.block_comment_depth += 1;
                        i += 2;
                    } else if (i + 1 < line.len && line[i] == '*' && line[i + 1] == '/') {
                        i += 2;
                        if (_.block_comment_depth > 1) {
                            _.block_comment_depth -= 1;
                        } else {
                            _.block_comment_depth = 0;
                            _.in_block_comment = false;
                            break;
                        }
                    } else {
                        i += 1;
                    }
                }
                try _.pushToken(alloc, &spans, line, start, i, TokenKind.Comment);
                continue;
            }

            // 4. Line comments: `//`, `#`, `--`
            if (_.lang.usesSlashComments() && b == '/' && i + 1 < line.len && line[i + 1] == '/') {
                try _.pushToken(alloc, &spans, line, i, line.len, TokenKind.Comment);
                break;
            }
            if (_.lang.usesHashComments() && b == '#') {
                try _.pushToken(alloc, &spans, line, i, line.len, TokenKind.Comment);
                break;
            }
            if (_.lang.usesDashComments() && b == '-' && i + 1 < line.len && line[i + 1] == '-') {
                try _.pushToken(alloc, &spans, line, i, line.len, TokenKind.Comment);
                break;
            }

            // 5. Rust / CP / Python attributes (`#[...]`, `@[...]`, `@decorator`)
            if ((_.lang == LanguageKind.Rust && b == '#' && i + 1 < line.len && (line[i + 1] == '[' || line[i + 1] == '!')) ||
                ((_.lang == LanguageKind.Cp || _.lang == LanguageKind.Zig || _.lang == LanguageKind.Python) && b == '@'))
            {
                const start = i;
                i += 1;
                if (_.lang == LanguageKind.Rust) {
                    let depth: usize = 0;
                    while (i < line.len) {
                        if (line[i] == '[') depth += 1;
                        if (line[i] == ']') {
                            i += 1;
                            if (depth <= 1) break;
                            depth -= 1;
                            continue;
                        }
                        i += 1;
                    }
                } else {
                    while (i < line.len && (isAlnum(line[i]) || line[i] == '_')) {
                        i += 1;
                    }
                }
                try _.pushToken(alloc, &spans, line, start, i, TokenKind.Attribute);
                continue;
            }

            // 6. Double-quoted or single-quoted string / char literals (and JSON keys)
            if (b == '"' || b == '\'' || (b == '`' && (_.lang == LanguageKind.JavaScript || _.lang == LanguageKind.TypeScript))) {
                const quote = b;
                const start = i;
                i += 1;
                while (i < line.len) {
                    if (line[i] == '\\' && i + 1 < line.len) {
                        i += 2;
                        continue;
                    }
                    if (line[i] == quote) {
                        i += 1;
                        break;
                    }
                    i += 1;
                }
                // In JSON, a double-quoted string followed by `:` is an object key
                let kind = TokenKind.StringLit;
                if (_.lang == LanguageKind.Json && quote == '"') {
                    let look = i;
                    while (look < line.len && isSpace(line[look])) look += 1;
                    if (look < line.len && line[look] == ':') {
                        kind = TokenKind.Key;
                    }
                }
                try _.pushToken(alloc, &spans, line, start, i, kind);
                continue;
            }

            // 7. Numeric literals (decimal, hex 0x, bin 0b, oct 0o, floats, underscores)
            if (isDigit(b)) {
                const start = i;
                if (b == '0' && i + 1 < line.len && (line[i + 1] == 'x' || line[i + 1] == 'X')) {
                    i += 2;
                    while (i < line.len && (isHexDigit(line[i]) || line[i] == '_')) i += 1;
                } else if (b == '0' && i + 1 < line.len && (line[i + 1] == 'b' || line[i + 1] == 'B' || line[i + 1] == 'o' || line[i + 1] == 'O')) {
                    i += 2;
                    while (i < line.len && (isAlnum(line[i]) || line[i] == '_')) i += 1;
                } else {
                    while (i < line.len && (isDigit(line[i]) || line[i] == '_')) i += 1;
                    if (i < line.len && line[i] == '.' && i + 1 < line.len && isDigit(line[i + 1])) {
                        i += 1;
                        while (i < line.len && (isDigit(line[i]) || line[i] == '_')) i += 1;
                    }
                    if (i < line.len && (line[i] == 'e' || line[i] == 'E')) {
                        i += 1;
                        if (i < line.len && (line[i] == '+' || line[i] == '-')) i += 1;
                        while (i < line.len && (isDigit(line[i]) || line[i] == '_')) i += 1;
                    }
                }
                // Optional type suffix (e.g. u32, usize, f64)
                while (i < line.len && isAlnum(line[i])) i += 1;
                try _.pushToken(alloc, &spans, line, start, i, TokenKind.NumberLit);
                continue;
            }

            // 8. Identifiers, keywords, types, functions, macros, constants, TOML/YAML keys
            if (isAlpha(b) || b == '_') {
                const start = i;
                while (i < line.len && (isAlnum(line[i]) || line[i] == '_')) {
                    i += 1;
                }
                const ident = line[start..i];
                const kind = classifyIdentifier(_.lang, ident, line, i);
                // Include trailing `!` for Rust macros
                if (kind == TokenKind.Macro && i < line.len && line[i] == '!') {
                    i += 1;
                }
                try _.pushToken(alloc, &spans, line, start, i, kind);
                continue;
            }

            // 9. Operators & punctuation
            const start = i;
            i += 1;
            const kind: TokenKind = if (isOperatorByte(b)) TokenKind.Operator else TokenKind.Punctuation;
            try _.pushToken(alloc, &spans, line, start, i, kind);
        }

        const sl = spans.asSlice();
        return StyledSpanList { inner: spans, items: sl };
    }

    fn pushToken(
        *_,
        alloc: std.mem.Allocator,
        spans: *ManagedVec<StyledSpan>,
        line: []const u8,
        start: usize,
        end: usize,
        kind: TokenKind,
    ): !void {
        * = alloc;
        const st = _.theme.styleForToken(kind, _.use_bg_color);
        try spans.push(StyledSpan.new(line[start..end], st, kind, start, end));
    }
}

/// Discriminant for `Highlighter` unified facade.
pub enum HighlighterKind {
    Blank,
    Syntect,
}

/// Unified syntax highlighter used by `GraphicalReportHandler`.
pub struct Highlighter {
    pub kind: HighlighterKind,
    pub syntect_hl: SyntectHighlighter,

    /// Create a no-op `BlankHighlighter` (monochrome).
    pub static fn blank(): Highlighter {
        return Highlighter {
            kind: HighlighterKind.Blank,
            syntect_hl: SyntectHighlighter.defaultHighlighter(),
        };
    }

    /// Create a default `SyntectHighlighter` (Base16 Ocean Dark truecolor).
    pub static fn syntect(): Highlighter {
        return Highlighter {
            kind: HighlighterKind.Syntect,
            syntect_hl: SyntectHighlighter.defaultHighlighter(),
        };
    }

    /// Create a `SyntectHighlighter` with a custom `HighlightTheme`.
    pub static fn syntectThemed(theme: HighlightTheme, use_bg_color: bool): Highlighter {
        return Highlighter {
            kind: HighlighterKind.Syntect,
            syntect_hl: SyntectHighlighter.newThemed(theme, use_bg_color),
        };
    }

    /// Create an ANSI 16-color `SyntectHighlighter`.
    pub static fn syntectAnsi(): Highlighter {
        return Highlighter {
            kind: HighlighterKind.Syntect,
            syntect_hl: SyntectHighlighter.ansi(),
        };
    }

    /// Returns true if syntax highlighting is enabled (not `Blank`).
    pub fn isEnabled(): bool {
        return _.kind != HighlighterKind.Blank;
    }

    /// Start a `HighlighterState` for `contents`.
    pub fn startState(contents: MietteSpanContents): HighlighterState {
        switch (_.kind) {
            .Blank => return HighlighterState {
                kind: HighlighterKind.Blank,
                syntect_state: SyntectHighlighterState {
                    theme: HighlightTheme.ansiDefault(),
                    lang: LanguageKind.Plain,
                    use_bg_color: false,
                    in_block_comment: false,
                    block_comment_depth: 0,
                },
            },
            .Syntect => return HighlighterState {
                kind: HighlighterKind.Syntect,
                syntect_state: _.syntect_hl.startState(contents),
            },
        }
    }
}

/// Unified stateful highlighter cursor.
pub struct HighlighterState {
    pub kind: HighlighterKind,
    pub syntect_state: SyntectHighlighterState,

    /// Highlight a single line into `StyledSpan`s.
    pub fn highlightLine(*_, alloc: std.mem.Allocator, line: []const u8): StyledSpanList! {
        switch (_.kind) {
            .Blank => {
                let b = BlankHighlighter.new();
                return b.highlightLine(alloc, line);
            },
            .Syntect => return _.syntect_state.highlightLine(alloc, line),
        }
    }

    /// Highlight a single line directly into a rendered ANSI string buffer.
    pub fn renderLineTo(*_, alloc: std.mem.Allocator, out: auto, line: []const u8): !void {
        if (_.kind == HighlighterKind.Blank) {
            try hlOutAppendSlice(alloc, out, line);
            return;
        }
        let spans = try _.highlightLine(alloc, line);
        defer spans.deinit(alloc);
        for (i of 0..spans.items.len) {
            try spans.items[i].renderTo(alloc, out);
        }
    }
}

// ============================================================================
// Internal classification helpers
// ============================================================================

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        const ca: u8 = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb: u8 = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

fn isOperatorByte(b: u8): bool {
    return b == '+' || b == '-' || b == '*' || b == '/' || b == '%' ||
        b == '=' || b == '!' || b == '<' || b == '>' || b == '&' ||
        b == '|' || b == '^' || b == '~' || b == '?';
}

fn classifyIdentifier(lang: LanguageKind, ident: []const u8, line: []const u8, after_pos: usize): TokenKind {
    // Boolean & null constants across languages
    if (std.mem.eql(u8, ident, "true") || std.mem.eql(u8, ident, "false") ||
        std.mem.eql(u8, ident, "null") || std.mem.eql(u8, ident, "nil") ||
        std.mem.eql(u8, ident, "None") || std.mem.eql(u8, ident, "True") ||
        std.mem.eql(u8, ident, "False") || std.mem.eql(u8, ident, "undefined"))
    {
        return TokenKind.Constant;
    }

    // TOML / YAML keys: `ident =` or `ident:`
    if (lang == LanguageKind.Toml || lang == LanguageKind.Yaml) {
        let look = after_pos;
        while (look < line.len && isSpace(line[look])) look += 1;
        if (look < line.len && ((lang == LanguageKind.Toml && line[look] == '=') || (lang == LanguageKind.Yaml && line[look] == ':'))) {
            return TokenKind.Key;
        }
    }

    // Language keywords
    if (isKeyword(lang, ident)) {
        return TokenKind.Keyword;
    }

    // Built-in primitive types
    if (isBuiltinType(lang, ident)) {
        return TokenKind.TypeName;
    }

    // Rust macros (`foo!`)
    if (lang == LanguageKind.Rust && after_pos < line.len && line[after_pos] == '!') {
        return TokenKind.Macro;
    }

    // Function calls (`ident(`)
    if (after_pos < line.len && line[after_pos] == '(') {
        return TokenKind.Function;
    }

    // PascalCase identifiers are typically types
    if (ident.len > 0 && ident[0] >= 'A' && ident[0] <= 'Z') {
        // ALL_CAPS constants
        let all_upper = true;
        for (i of 0..ident.len) {
            if (ident[i] >= 'a' && ident[i] <= 'z') {
                all_upper = false;
                break;
            }
        }
        if (all_upper && ident.len > 1) return TokenKind.Constant;
        return TokenKind.TypeName;
    }

    return TokenKind.Plain;
}

fn isKeyword(lang: LanguageKind, ident: []const u8): bool {
    switch (lang) {
        .Rust => {
            return std.mem.eql(u8, ident, "fn") || std.mem.eql(u8, ident, "let") ||
                std.mem.eql(u8, ident, "mut") || std.mem.eql(u8, ident, "pub") ||
                std.mem.eql(u8, ident, "struct") || std.mem.eql(u8, ident, "enum") ||
                std.mem.eql(u8, ident, "impl") || std.mem.eql(u8, ident, "trait") ||
                std.mem.eql(u8, ident, "use") || std.mem.eql(u8, ident, "mod") ||
                std.mem.eql(u8, ident, "if") || std.mem.eql(u8, ident, "else") ||
                std.mem.eql(u8, ident, "for") || std.mem.eql(u8, ident, "while") ||
                std.mem.eql(u8, ident, "loop") || std.mem.eql(u8, ident, "return") ||
                std.mem.eql(u8, ident, "break") || std.mem.eql(u8, ident, "continue") ||
                std.mem.eql(u8, ident, "where") || std.mem.eql(u8, ident, "const") ||
                std.mem.eql(u8, ident, "static") || std.mem.eql(u8, ident, "type") ||
                std.mem.eql(u8, ident, "async") || std.mem.eql(u8, ident, "await") ||
                std.mem.eql(u8, ident, "move") || std.mem.eql(u8, ident, "ref") ||
                std.mem.eql(u8, ident, "self") || std.mem.eql(u8, ident, "Self") ||
                std.mem.eql(u8, ident, "crate") || std.mem.eql(u8, ident, "super") ||
                std.mem.eql(u8, ident, "as") || std.mem.eql(u8, ident, "in") ||
                std.mem.eql(u8, ident, "unsafe") || std.mem.eql(u8, ident, "extern");
        },
        .Cp, .Zig => {
            return std.mem.eql(u8, ident, "fn") || std.mem.eql(u8, ident, "pub") ||
                std.mem.eql(u8, ident, "const") || std.mem.eql(u8, ident, "let") ||
                std.mem.eql(u8, ident, "struct") || std.mem.eql(u8, ident, "class") ||
                std.mem.eql(u8, ident, "enum") || std.mem.eql(u8, ident, "trait") ||
                std.mem.eql(u8, ident, "err") || std.mem.eql(u8, ident, "type") ||
                std.mem.eql(u8, ident, "import") || std.mem.eql(u8, ident, "export") ||
                std.mem.eql(u8, ident, "from") || std.mem.eql(u8, ident, "static") ||
                std.mem.eql(u8, ident, "if") || std.mem.eql(u8, ident, "else") ||
                std.mem.eql(u8, ident, "while") || std.mem.eql(u8, ident, "for") ||
                std.mem.eql(u8, ident, "switch") || std.mem.eql(u8, ident, "return") ||
                std.mem.eql(u8, ident, "break") || std.mem.eql(u8, ident, "continue") ||
                std.mem.eql(u8, ident, "defer") || std.mem.eql(u8, ident, "errdefer") ||
                std.mem.eql(u8, ident, "try") || std.mem.eql(u8, ident, "catch") ||
                std.mem.eql(u8, ident, "orelse") || std.mem.eql(u8, ident, "of") ||
                std.mem.eql(u8, ident, "as") || std.mem.eql(u8, ident, "move") ||
                std.mem.eql(u8, ident, "async") || std.mem.eql(u8, ident, "await");
        },
        .JavaScript, .TypeScript => {
            return std.mem.eql(u8, ident, "function") || std.mem.eql(u8, ident, "const") ||
                std.mem.eql(u8, ident, "let") || std.mem.eql(u8, ident, "return") ||
                std.mem.eql(u8, ident, "if") || std.mem.eql(u8, ident, "else") ||
                std.mem.eql(u8, ident, "for") || std.mem.eql(u8, ident, "while") ||
                std.mem.eql(u8, ident, "switch") || std.mem.eql(u8, ident, "case") ||
                std.mem.eql(u8, ident, "class") || std.mem.eql(u8, ident, "new") ||
                std.mem.eql(u8, ident, "import") || std.mem.eql(u8, ident, "export") ||
                std.mem.eql(u8, ident, "from") || std.mem.eql(u8, ident, "async") ||
                std.mem.eql(u8, ident, "await") || std.mem.eql(u8, ident, "try") ||
                std.mem.eql(u8, ident, "catch") || std.mem.eql(u8, ident, "throw") ||
                std.mem.eql(u8, ident, "type") || std.mem.eql(u8, ident, "interface");
        },
        .Python => {
            return std.mem.eql(u8, ident, "def") || std.mem.eql(u8, ident, "class") ||
                std.mem.eql(u8, ident, "import") || std.mem.eql(u8, ident, "from") ||
                std.mem.eql(u8, ident, "as") || std.mem.eql(u8, ident, "if") ||
                std.mem.eql(u8, ident, "elif") || std.mem.eql(u8, ident, "else") ||
                std.mem.eql(u8, ident, "for") || std.mem.eql(u8, ident, "while") ||
                std.mem.eql(u8, ident, "return") || std.mem.eql(u8, ident, "yield") ||
                std.mem.eql(u8, ident, "with") || std.mem.eql(u8, ident, "try") ||
                std.mem.eql(u8, ident, "except") || std.mem.eql(u8, ident, "finally") ||
                std.mem.eql(u8, ident, "in") || std.mem.eql(u8, ident, "not") ||
                std.mem.eql(u8, ident, "and") || std.mem.eql(u8, ident, "or") ||
                std.mem.eql(u8, ident, "lambda") || std.mem.eql(u8, ident, "pass");
        },
        .C => {
            return std.mem.eql(u8, ident, "int") || std.mem.eql(u8, ident, "void") ||
                std.mem.eql(u8, ident, "char") || std.mem.eql(u8, ident, "struct") ||
                std.mem.eql(u8, ident, "enum") || std.mem.eql(u8, ident, "typedef") ||
                std.mem.eql(u8, ident, "const") || std.mem.eql(u8, ident, "static") ||
                std.mem.eql(u8, ident, "return") || std.mem.eql(u8, ident, "if") ||
                std.mem.eql(u8, ident, "else") || std.mem.eql(u8, ident, "for") ||
                std.mem.eql(u8, ident, "while") || std.mem.eql(u8, ident, "switch") ||
                std.mem.eql(u8, ident, "case") || std.mem.eql(u8, ident, "break");
        },
        .Shell => {
            return std.mem.eql(u8, ident, "if") || std.mem.eql(u8, ident, "then") ||
                std.mem.eql(u8, ident, "else") || std.mem.eql(u8, ident, "fi") ||
                std.mem.eql(u8, ident, "for") || std.mem.eql(u8, ident, "do") ||
                std.mem.eql(u8, ident, "done") || std.mem.eql(u8, ident, "while") ||
                std.mem.eql(u8, ident, "case") || std.mem.eql(u8, ident, "esac") ||
                std.mem.eql(u8, ident, "function") || std.mem.eql(u8, ident, "export") ||
                std.mem.eql(u8, ident, "local");
        },
        .Sql => {
            return eqlAsciiIgnoreCase(ident, "SELECT") || eqlAsciiIgnoreCase(ident, "FROM") ||
                eqlAsciiIgnoreCase(ident, "WHERE") || eqlAsciiIgnoreCase(ident, "INSERT") ||
                eqlAsciiIgnoreCase(ident, "INTO") || eqlAsciiIgnoreCase(ident, "UPDATE") ||
                eqlAsciiIgnoreCase(ident, "DELETE") || eqlAsciiIgnoreCase(ident, "CREATE") ||
                eqlAsciiIgnoreCase(ident, "TABLE") || eqlAsciiIgnoreCase(ident, "JOIN") ||
                eqlAsciiIgnoreCase(ident, "ORDER") || eqlAsciiIgnoreCase(ident, "GROUP") ||
                eqlAsciiIgnoreCase(ident, "BY") || eqlAsciiIgnoreCase(ident, "AND") ||
                eqlAsciiIgnoreCase(ident, "OR") || eqlAsciiIgnoreCase(ident, "AS");
        },
        else => return false,
    }
}

fn isBuiltinType(lang: LanguageKind, ident: []const u8): bool {
    if (lang == LanguageKind.Rust || lang == LanguageKind.Cp || lang == LanguageKind.Zig) {
        return std.mem.eql(u8, ident, "u8") || std.mem.eql(u8, ident, "u16") ||
            std.mem.eql(u8, ident, "u32") || std.mem.eql(u8, ident, "u64") ||
            std.mem.eql(u8, ident, "u128") || std.mem.eql(u8, ident, "usize") ||
            std.mem.eql(u8, ident, "i8") || std.mem.eql(u8, ident, "i16") ||
            std.mem.eql(u8, ident, "i32") || std.mem.eql(u8, ident, "i64") ||
            std.mem.eql(u8, ident, "i128") || std.mem.eql(u8, ident, "isize") ||
            std.mem.eql(u8, ident, "f32") || std.mem.eql(u8, ident, "f64") ||
            std.mem.eql(u8, ident, "bool") || std.mem.eql(u8, ident, "char") ||
            std.mem.eql(u8, ident, "str") || std.mem.eql(u8, ident, "void") ||
            std.mem.eql(u8, ident, "string");
    }
    if (lang == LanguageKind.TypeScript) {
        return std.mem.eql(u8, ident, "number") || std.mem.eql(u8, ident, "boolean") ||
            std.mem.eql(u8, ident, "string") || std.mem.eql(u8, ident, "void") ||
            std.mem.eql(u8, ident, "never") || std.mem.eql(u8, ident, "unknown");
    }
    return false;
}

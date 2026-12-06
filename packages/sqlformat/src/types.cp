// types.cp — Public configuration types, dialects, query parameters, and token definitions
// 1:1 port of `crates.io/sqlformat@0.5.1/src/lib.rs` and `src/tokenizer.rs` types.

const std = @import("std");

/// The SQL dialect to use. This affects parsing of special characters.
pub enum Dialect {
    /// Generic SQL syntax; most dialect-specific constructs are disabled.
    Generic,
    /// Enables array syntax (`[`, `]`) and PostgreSQL operators.
    PostgreSql,
    /// Enables `[bracketed identifiers]` and `@variables`.
    SQLServer,
}

/// Kind of indentation (`Spaces` or `Tabs`).
pub enum IndentKind {
    Spaces,
    Tabs,
}

/// Indentation configuration matching `sqlformat::Indent`.
pub struct Indent {
    pub kind: IndentKind,
    pub count: u8,

    /// Indent using `n` spaces per level.
    pub static fn spaces(n: u8): Indent {
        return Indent { kind: IndentKind.Spaces, count: n };
    }

    /// Indent using a single `\t` per level.
    pub static fn tabs(): Indent {
        return Indent { kind: IndentKind.Tabs, count: 1 };
    }

    pub fn eql(other: Indent): bool {
        if (_.kind != other.kind) { return false; }
        if (_.kind == IndentKind.Tabs) { return true; }
        return _.count == other.count;
    }
}

/// A named parameter `(key, value)` for `QueryParams.named(...)`.
pub struct NamedParam {
    pub key: []const u8,
    pub value: []const u8,

    pub static fn new(key: []const u8, value: []const u8): NamedParam {
        return NamedParam { key: key, value: value };
    }
}

/// Discriminant for `QueryParams`.
pub enum QueryParamsKind {
    None,
    Named,
    Indexed,
}

const EMPTY_NAMED_ARR: [0]NamedParam = [];
const EMPTY_INDEXED_ARR: [0][]const u8 = [];

/// Parameter values used to substitute SQL placeholders (`?`, `$1`, `:name`, `@name`, `{name}`).
pub struct QueryParams {
    pub kind: QueryParamsKind,
    pub named_items: []const NamedParam,
    pub indexed_items: []const []const u8,

    /// No parameter substitution.
    pub static fn none(): QueryParams {
        return QueryParams {
            kind: QueryParamsKind.None,
            named_items: EMPTY_NAMED_ARR[0..0],
            indexed_items: EMPTY_INDEXED_ARR[0..0],
        };
    }

    /// Named parameter substitution (`:key`, `@key`, `$key`, `{key}`).
    pub static fn named(items: []const NamedParam): QueryParams {
        return QueryParams {
            kind: QueryParamsKind.Named,
            named_items: items,
            indexed_items: EMPTY_INDEXED_ARR[0..0],
        };
    }

    /// Positional / indexed parameter substitution (`?`, `?0`, `$1`).
    pub static fn indexed(items: []const []const u8): QueryParams {
        return QueryParams {
            kind: QueryParamsKind.Indexed,
            named_items: EMPTY_NAMED_ARR[0..0],
            indexed_items: items,
        };
    }

    pub fn isNamed(): bool {
        return _.kind == QueryParamsKind.Named;
    }

    pub fn isIndexed(): bool {
        return _.kind == QueryParamsKind.Indexed;
    }

    pub fn isNone(): bool {
        return _.kind == QueryParamsKind.None;
    }
}

/// Options for controlling how `sqlformat` formats SQL queries.
pub struct FormatOptions {
    /// Controls the type and length of indentation to use. Default: 2 spaces.
    pub indent: Indent,
    /// When set to `true`, changes reserved keywords to ALL CAPS; when `false`, lowercase.
    /// Default: `null` (preserve original casing).
    pub uppercase: bool?,
    /// Controls the number of line breaks after a query separator (`;`). Default: 1.
    pub lines_between_queries: u8,
    /// Ignore case conversion for specified strings in the slice. Default: `null`.
    pub ignore_case_convert: ([]const []const u8)?,
    /// Keep the query on a single line. Default: `false`.
    pub inline_mode: bool,
    /// Maximum length of an inline parenthesized block. Default: 50.
    pub max_inline_block: usize,
    /// Maximum length of inline arguments. Default: `null`.
    pub max_inline_arguments: usize?,
    /// Inline arguments at the top level if they fit within this length. Default: `null`.
    pub max_inline_top_level: usize?,
    /// Consider any `JOIN` statement as a top-level keyword instead of newline-reserved.
    /// Default: `false`.
    pub joins_as_top_level: bool,
    /// SQL dialect to use (`Generic`, `PostgreSql`, `SQLServer`). Default: `Generic`.
    pub dialect: Dialect,

    pub static fn default(): FormatOptions {
        return FormatOptions {
            indent: Indent.spaces(2),
            uppercase: null,
            lines_between_queries: 1,
            ignore_case_convert: null,
            inline_mode: false,
            max_inline_block: 50,
            max_inline_arguments: null,
            max_inline_top_level: null,
            joins_as_top_level: false,
            dialect: Dialect.Generic,
        };
    }

    pub fn withIndent(*_, ind: Indent): *FormatOptions {
        _.indent = ind;
        return _;
    }

    pub fn withUppercase(*_, up: bool?): *FormatOptions {
        _.uppercase = up;
        return _;
    }

    pub fn withLinesBetweenQueries(*_, n: u8): *FormatOptions {
        _.lines_between_queries = n;
        return _;
    }

    pub fn withInline(*_, is_inline: bool): *FormatOptions {
        _.inline_mode = is_inline;
        return _;
    }

    pub fn withMaxInlineBlock(*_, max_len: usize): *FormatOptions {
        _.max_inline_block = max_len;
        return _;
    }

    pub fn withMaxInlineArguments(*_, max_args: usize?): *FormatOptions {
        _.max_inline_arguments = max_args;
        return _;
    }

    pub fn withMaxInlineTopLevel(*_, max_top: usize?): *FormatOptions {
        _.max_inline_top_level = max_top;
        return _;
    }

    pub fn withJoinsAsTopLevel(*_, flag: bool): *FormatOptions {
        _.joins_as_top_level = flag;
        return _;
    }

    pub fn withDialect(*_, d: Dialect): *FormatOptions {
        _.dialect = d;
        return _;
    }
}

/// Span metadata computed between consecutive top-level SQL clauses.
pub struct SpanInfo {
    pub full_span: usize,
    pub blocks: usize,
    pub newline_before: bool,
    pub newline_after: bool,
    pub arguments: usize,

    pub static fn default(): SpanInfo {
        return SpanInfo {
            full_span: 0,
            blocks: 0,
            newline_before: false,
            newline_after: false,
            arguments: 0,
        };
    }
}

/// Lexical category of a SQL token.
pub enum TokenKind {
    TypeSpecifier,
    Whitespace,
    String,
    Reserved,
    ReservedTopLevel,
    ReservedTopLevelNoIndent,
    ReservedNewline,
    ReservedNewlineAfter,
    Operator,
    OpenParen,
    CloseParen,
    LineComment,
    BlockComment,
    Number,
    Placeholder,
    Word,
    Join,
}

/// Kind of placeholder key attached to a `TokenKind.Placeholder` token.
pub enum PlaceholderKindTag {
    Named,
    ZeroIndexed,
    OneIndexed,
}

/// Parsed placeholder key (named string, 0-based index, or 1-based index).
pub struct PlaceholderKey {
    pub tag: PlaceholderKindTag,
    pub name: []const u8,
    pub owned_name: bool,
    pub index: usize,

    pub static fn namedBorrowed(name: []const u8): PlaceholderKey {
        return PlaceholderKey {
            tag: PlaceholderKindTag.Named,
            name: name,
            owned_name: false,
            index: 0,
        };
    }

    pub static fn namedOwned(name: []const u8): PlaceholderKey {
        return PlaceholderKey {
            tag: PlaceholderKindTag.Named,
            name: name,
            owned_name: true,
            index: 0,
        };
    }

    pub static fn zeroIndexed(idx: usize): PlaceholderKey {
        return PlaceholderKey {
            tag: PlaceholderKindTag.ZeroIndexed,
            name: "",
            owned_name: false,
            index: idx,
        };
    }

    pub static fn oneIndexed(idx: usize): PlaceholderKey {
        return PlaceholderKey {
            tag: PlaceholderKindTag.OneIndexed,
            name: "",
            owned_name: false,
            index: idx,
        };
    }

    /// Return the named key string, or `""` for indexed placeholders.
    pub fn named(): []const u8 {
        if (_.tag == PlaceholderKindTag.Named) {
            return _.name;
        }
        return "";
    }

    /// Return the 0-based parameter index for indexed placeholders, or `null` for named ones.
    pub fn indexed(): usize? {
        if (_.tag == PlaceholderKindTag.ZeroIndexed) {
            return _.index;
        }
        if (_.tag == PlaceholderKindTag.OneIndexed) {
            if (_.index == 0) { return 0; }
            return _.index - 1;
        }
        return null;
    }
}

/// A single lexical token produced by the SQL tokenizer.
pub struct Token {
    pub kind: TokenKind,
    pub value: []const u8,
    pub key: PlaceholderKey?,
    /// Normalized grouping alias (e.g. `"CREATE"` or `"SELECT"`).
    pub alias: []const u8,

    pub static fn simple(kind: TokenKind, value: []const u8): Token {
        return Token {
            kind: kind,
            value: value,
            key: null,
            alias: value,
        };
    }

    pub static fn withAlias(kind: TokenKind, value: []const u8, alias: []const u8): Token {
        return Token {
            kind: kind,
            value: value,
            key: null,
            alias: alias,
        };
    }

    pub static fn placeholder(value: []const u8, key: PlaceholderKey?): Token {
        return Token {
            kind: TokenKind.Placeholder,
            value: value,
            key: key,
            alias: value,
        };
    }
}

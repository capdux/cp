// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Defines an abstract syntax tree (AST) for regular expressions.
///
/// The AST preserves concrete syntactic details (spans, comments, flag items,
/// literal escape kinds, character class set operations) with arena-indexed
/// nodes for stack-safe, zero-GC traversal and printing.
/// 1:1 port of upstream `regex_syntax::ast`.

const FEATURE_STD: bool = true;

/// Sentinel index indicating an absent AST/ClassSet node.
pub const AST_NONE: u32 = 0xFFFFFFFF;

/// An error that occurred while parsing a regular expression into an abstract syntax tree.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstError {
    /// The kind of error.
    pub kind: AstErrorKind,
    /// The original pattern string that the parser received.
    pub pattern: string,
    /// The primary span of this error.
    pub span: Span,
    /// Optional auxiliary span (e.g. duplicate flag or capture name).
    pub aux_span: Span?,
    /// Optional nest limit value when `kind == AstErrorKind.NestLimitExceeded`.
    pub nest_limit: u32,

    /// Creates a new `AstError`.
    pub static fn new(kind: AstErrorKind, pattern: string, span: Span): AstError {
        return AstError {
            kind: kind,
            pattern: pattern,
            span: span,
            aux_span: null,
            nest_limit: 0,
        };
    }

    /// Creates an `AstError` with an auxiliary span.
    pub static fn withAux(kind: AstErrorKind, pattern: string, span: Span, aux: Span): AstError {
        return AstError {
            kind: kind,
            pattern: pattern,
            span: span,
            aux_span: aux,
            nest_limit: 0,
        };
    }

    /// Returns the error kind.
    pub fn getKind(): AstErrorKind {
        return _.kind;
    }

    /// Returns the original regex pattern string.
    pub fn getPattern(): string {
        return _.pattern;
    }

    /// Returns the primary error span.
    pub fn getSpan(): Span {
        return _.span;
    }

    /// Returns the auxiliary span if present.
    pub fn auxiliarySpan(): Span? {
        return _.aux_span;
    }

    /// Returns a human-readable description of this error kind.
    pub fn message(): string {
        return astErrorKindMessage(_.kind);
    }
}

/// The type of an error that occurred while building an AST.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AstErrorKind {
    /// The capturing group limit was exceeded.
    CaptureLimitExceeded,
    /// An invalid escape sequence was found in a character class set.
    ClassEscapeInvalid,
    /// An invalid character class range was found (`start > end`).
    ClassRangeInvalid,
    /// An invalid range boundary was found in a character class.
    ClassRangeLiteral,
    /// An opening `[` was found with no corresponding closing `]`.
    ClassUnclosed,
    /// An empty decimal number was encountered.
    DecimalEmpty,
    /// An invalid decimal number was given where one was expected.
    DecimalInvalid,
    /// A bracketed hex literal was empty.
    EscapeHexEmpty,
    /// A bracketed hex literal did not correspond to a Unicode scalar value.
    EscapeHexInvalid,
    /// An invalid hexadecimal digit was found.
    EscapeHexInvalidDigit,
    /// EOF was found before an escape sequence was completed.
    EscapeUnexpectedEof,
    /// An unrecognized escape sequence.
    EscapeUnrecognized,
    /// A dangling negation was used when setting flags, e.g. `i-`.
    FlagDanglingNegation,
    /// A flag was used twice, e.g. `i-i`.
    FlagDuplicate,
    /// The negation operator was used twice, e.g. `-i-s`.
    FlagRepeatedNegation,
    /// Expected a flag but got EOF, e.g. `(?`.
    FlagUnexpectedEof,
    /// Unrecognized flag, e.g. `a`.
    FlagUnrecognized,
    /// A duplicate capture name was found.
    GroupNameDuplicate,
    /// A capture group name is empty, e.g. `(?P<>abc)`.
    GroupNameEmpty,
    /// An invalid character was seen for a capture group name.
    GroupNameInvalid,
    /// A closing `>` could not be found for a capture group name.
    GroupNameUnexpectedEof,
    /// An unclosed group, e.g. `(ab`.
    GroupUnclosed,
    /// An unopened group, e.g. `ab)`.
    GroupUnopened,
    /// The nest limit was exceeded.
    NestLimitExceeded,
    /// The range provided in a counted repetition operator is invalid (`min > max`).
    RepetitionCountInvalid,
    /// An opening `{` was not followed by a valid decimal value.
    RepetitionCountDecimalEmpty,
    /// An opening `{` was found with no corresponding closing `}`.
    RepetitionCountUnclosed,
    /// A repetition operator was applied to a missing sub-expression.
    RepetitionMissing,
    /// The special word boundary syntax `\b{...}` was unclosed or invalid.
    SpecialWordBoundaryUnclosed,
    /// The special word boundary syntax `\b{...}` named an unrecognized kind.
    SpecialWordBoundaryUnrecognized,
    /// `\b{` reached EOF before distinguishing repetition vs word boundary.
    SpecialWordOrRepetitionUnexpectedEof,
    /// The Unicode class is not valid.
    UnicodeClassInvalid,
    /// Backreferences are not supported.
    UnsupportedBackreference,
    /// Look-around assertions are not supported.
    UnsupportedLookAround,
}

/// Returns the human-readable diagnostic string for an `AstErrorKind`.
pub fn astErrorKindMessage(kind: AstErrorKind): string {
    if (kind == AstErrorKind.CaptureLimitExceeded) { return "exceeded the maximum number of capturing groups (u32::MAX)"; }
    if (kind == AstErrorKind.ClassEscapeInvalid) { return "invalid escape sequence found in character class"; }
    if (kind == AstErrorKind.ClassRangeInvalid) { return "invalid character class range, the start must be <= the end"; }
    if (kind == AstErrorKind.ClassRangeLiteral) { return "invalid range boundary, must be a literal"; }
    if (kind == AstErrorKind.ClassUnclosed) { return "unclosed character class"; }
    if (kind == AstErrorKind.DecimalEmpty) { return "decimal literal empty"; }
    if (kind == AstErrorKind.DecimalInvalid) { return "decimal literal invalid"; }
    if (kind == AstErrorKind.EscapeHexEmpty) { return "hexadecimal literal empty"; }
    if (kind == AstErrorKind.EscapeHexInvalid) { return "hexadecimal literal is not a Unicode scalar value"; }
    if (kind == AstErrorKind.EscapeHexInvalidDigit) { return "invalid hexadecimal digit"; }
    if (kind == AstErrorKind.EscapeUnexpectedEof) { return "incomplete escape sequence, reached end of pattern prematurely"; }
    if (kind == AstErrorKind.EscapeUnrecognized) { return "unrecognized escape sequence"; }
    if (kind == AstErrorKind.FlagDanglingNegation) { return "dangling flag negation operator"; }
    if (kind == AstErrorKind.FlagDuplicate) { return "duplicate flag"; }
    if (kind == AstErrorKind.FlagRepeatedNegation) { return "flag negation operator repeated"; }
    if (kind == AstErrorKind.FlagUnexpectedEof) { return "expected flag but got end of regex"; }
    if (kind == AstErrorKind.FlagUnrecognized) { return "unrecognized flag"; }
    if (kind == AstErrorKind.GroupNameDuplicate) { return "duplicate capture group name"; }
    if (kind == AstErrorKind.GroupNameEmpty) { return "empty capture group name"; }
    if (kind == AstErrorKind.GroupNameInvalid) { return "invalid capture group character"; }
    if (kind == AstErrorKind.GroupNameUnexpectedEof) { return "unclosed capture group name"; }
    if (kind == AstErrorKind.GroupUnclosed) { return "unclosed group"; }
    if (kind == AstErrorKind.GroupUnopened) { return "unopened group"; }
    if (kind == AstErrorKind.NestLimitExceeded) { return "exceeded the maximum nested expression limit"; }
    if (kind == AstErrorKind.RepetitionCountInvalid) { return "invalid repetition count range, the start must be <= the end"; }
    if (kind == AstErrorKind.RepetitionCountDecimalEmpty) { return "repetition quantifier expects a valid decimal"; }
    if (kind == AstErrorKind.RepetitionCountUnclosed) { return "unclosed counted repetition"; }
    if (kind == AstErrorKind.RepetitionMissing) { return "repetition operator missing expression"; }
    if (kind == AstErrorKind.SpecialWordBoundaryUnclosed) { return "special word boundary assertion is either unclosed or contains an invalid character"; }
    if (kind == AstErrorKind.SpecialWordBoundaryUnrecognized) { return "unrecognized special word boundary assertion, valid choices are: start, end, start-half or end-half"; }
    if (kind == AstErrorKind.SpecialWordOrRepetitionUnexpectedEof) { return "found either the beginning of a special word boundary or a bounded repetition on a \\b with an opening brace, but no closing brace"; }
    if (kind == AstErrorKind.UnicodeClassInvalid) { return "invalid Unicode character class"; }
    if (kind == AstErrorKind.UnsupportedBackreference) { return "backreferences are not supported"; }
    return "look-around, including look-ahead and look-behind, is not supported";
}

/// A single position in a regular expression.
///
/// A position encodes one half of a span and includes the byte offset, line
/// number, and column number.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Position {
    /// The absolute offset of this position, starting at `0` from the beginning of the pattern.
    pub offset: usize,
    /// The 1-indexed line number.
    pub line: usize,
    /// The 1-indexed column number (in Unicode scalar values).
    pub column: usize,

    /// Creates a new `Position`.
    pub static fn new(offset: usize, line: usize, column: usize): Position {
        return Position { offset: offset, line: line, column: column };
    }
}

/// Span represents the position information of a single AST item.
///
/// All span positions are absolute byte offsets, 1-indexed lines, and 1-indexed columns.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Span {
    /// The start byte offset (inclusive).
    pub start: Position,
    /// The end byte offset (exclusive).
    pub end: Position,

    /// Creates a new `Span` from `start` and `end`.
    pub static fn new(start: Position, end: Position): Span {
        return Span { start: start, end: end };
    }

    /// Creates a zero-length `Span` at `pos`.
    pub static fn splat(pos: Position): Span {
        return Span { start: pos, end: pos };
    }

    /// Returns a new `Span` with `start` replaced.
    pub fn withStart(pos: Position): Span {
        return Span { start: pos, end: _.end };
    }

    /// Returns a new `Span` with `end` replaced.
    pub fn withEnd(pos: Position): Span {
        return Span { start: _.start, end: pos };
    }

    /// Returns `true` if this span occurs on a single line.
    pub fn isOneLine(): bool {
        return _.start.line == _.end.line;
    }

    /// Returns `true` if this span is empty (`start.offset == end.offset`).
    pub fn isEmpty(): bool {
        return _.start.offset == _.end.offset;
    }
}

/// A comment from a regular expression with an associated span.
///
/// A regular expression can only contain comments when the `x` (ignore whitespace) flag is enabled.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Comment {
    /// The span of this comment, including the beginning `#` and ending `\n`.
    pub span: Span,
    /// The comment text, starting after `#` and excluding the trailing `\n`.
    pub comment: string,
}

/// The kind of a literal in an AST.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LiteralKind {
    /// A plain verbatim literal (e.g. `a`).
    Verbatim,
    /// A metacharacter escaped with `\` (e.g. `\*`).
    Meta,
    /// A superfluous escape (e.g. `\%`).
    Superfluous,
    /// An octal escape (e.g. `\077`).
    Octal,
    /// A fixed-length hexadecimal escape (`\xNN`, `\uNNNN`, `\UNNNNNNNN`).
    HexFixed,
    /// A brace-delimited hexadecimal escape (`\x{...}`, `\u{...}`, `\U{...}`).
    HexBrace,
    /// A special escape sequence (`\a`, `\f`, `\t`, `\n`, `\r`, `\v`, `\0`).
    Special,
}

/// The type of a special literal escape sequence.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SpecialLiteralKind {
    /// Bell (`\a`, `\x07`).
    Bell,
    /// Form feed (`\f`, `\x0C`).
    FormFeed,
    /// Tab (`\t`, `\x09`).
    Tab,
    /// Line feed (`\n`, `\x0A`).
    LineFeed,
    /// Carriage return (`\r`, `\x0D`).
    CarriageReturn,
    /// Vertical tab (`\v`, `\x0B`).
    VerticalTab,
    /// Escaped space (`\ ` in `x` mode).
    Space,
}

/// The type of a Unicode hex literal escape sequence.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HexLiteralKind {
    /// `\x` (2 hex digits when fixed).
    X,
    /// `\u` (4 hex digits when fixed).
    UnicodeShort,
    /// `\U` (8 hex digits when fixed).
    UnicodeLong,
}

/// Returns the fixed hex digit count for a `HexLiteralKind`.
pub fn hexLiteralDigits(kind: HexLiteralKind): u32 {
    if (kind == HexLiteralKind.X) { return 2; }
    if (kind == HexLiteralKind.UnicodeShort) { return 4; }
    return 8;
}

/// A single character literal, which includes escape sequences.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstLiteral {
    /// The span of this literal.
    pub span: Span,
    /// The kind of literal (verbatim, meta, hex, special, etc.).
    pub kind: LiteralKind,
    /// The Unicode scalar value of this literal.
    pub c: u32,
    /// Hex escape subtype when `kind` is `HexFixed` or `HexBrace`.
    pub hex_kind: HexLiteralKind,
    /// Special escape subtype when `kind` is `Special`.
    pub special_kind: SpecialLiteralKind,

    /// If this literal was written as a `\xNN` two-digit hex or octal byte escape,
    /// returns the raw byte value; otherwise `null`.
    pub fn byte(): u8? {
        if (_.c > 0xFF) {
            return null;
        }
        if (_.kind == LiteralKind.Octal) {
            return _.c as u8;
        }
        if (_.kind == LiteralKind.HexFixed && _.hex_kind == HexLiteralKind.X) {
            return _.c as u8;
        }
        return null;
    }
}

/// The available Perl character classes (`\d`, `\s`, `\w`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassPerlKind {
    /// Decimal numbers (`\d` / `\D`).
    Digit,
    /// Whitespace (`\s` / `\S`).
    Space,
    /// Word characters (`\w` / `\W`).
    Word,
}

/// A built-in Perl character class (`\d`, `\D`, `\s`, `\S`, `\w`, `\W`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassPerl {
    /// The span of this class.
    pub span: Span,
    /// The kind of Perl class.
    pub kind: ClassPerlKind,
    /// Whether the class is negated (uppercase `\D`, `\S`, `\W`).
    pub negated: bool,
}

/// The available ASCII character classes (e.g. `[:alnum:]`, `[:alpha:]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassAsciiKind {
    /// `[0-9A-Za-z]`
    Alnum,
    /// `[A-Za-z]`
    Alpha,
    /// `[\x00-\x7F]`
    Ascii,
    /// `[ \t]`
    Blank,
    /// `[\x00-\x1F\x7F]`
    Cntrl,
    /// `[0-9]`
    Digit,
    /// `[!-~]`
    Graph,
    /// `[a-z]`
    Lower,
    /// `[ -~]`
    Print,
    /// `[!-/:-@\[-`{-~]`
    Punct,
    /// `[\t\n\v\f\r ]`
    Space,
    /// `[A-Z]`
    Upper,
    /// `[0-9A-Za-z_]`
    Word,
    /// `[0-9A-Fa-f]`
    Xdigit,
}

/// Maps a `ClassAsciiKind` to its canonical POSIX class name.
pub fn classAsciiKindName(kind: ClassAsciiKind): string {
    if (kind == ClassAsciiKind.Alnum) { return "alnum"; }
    if (kind == ClassAsciiKind.Alpha) { return "alpha"; }
    if (kind == ClassAsciiKind.Ascii) { return "ascii"; }
    if (kind == ClassAsciiKind.Blank) { return "blank"; }
    if (kind == ClassAsciiKind.Cntrl) { return "cntrl"; }
    if (kind == ClassAsciiKind.Digit) { return "digit"; }
    if (kind == ClassAsciiKind.Graph) { return "graph"; }
    if (kind == ClassAsciiKind.Lower) { return "lower"; }
    if (kind == ClassAsciiKind.Print) { return "print"; }
    if (kind == ClassAsciiKind.Punct) { return "punct"; }
    if (kind == ClassAsciiKind.Space) { return "space"; }
    if (kind == ClassAsciiKind.Upper) { return "upper"; }
    if (kind == ClassAsciiKind.Word) { return "word"; }
    return "xdigit";
}

/// Parses an ASCII class name (e.g. `"alnum"`) into a `ClassAsciiKind`.
pub fn classAsciiKindFromName(name: string): ClassAsciiKind? {
    if (name == "alnum") { return ClassAsciiKind.Alnum; }
    if (name == "alpha") { return ClassAsciiKind.Alpha; }
    if (name == "ascii") { return ClassAsciiKind.Ascii; }
    if (name == "blank") { return ClassAsciiKind.Blank; }
    if (name == "cntrl") { return ClassAsciiKind.Cntrl; }
    if (name == "digit") { return ClassAsciiKind.Digit; }
    if (name == "graph") { return ClassAsciiKind.Graph; }
    if (name == "lower") { return ClassAsciiKind.Lower; }
    if (name == "print") { return ClassAsciiKind.Print; }
    if (name == "punct") { return ClassAsciiKind.Punct; }
    if (name == "space") { return ClassAsciiKind.Space; }
    if (name == "upper") { return ClassAsciiKind.Upper; }
    if (name == "word") { return ClassAsciiKind.Word; }
    if (name == "xdigit") { return ClassAsciiKind.Xdigit; }
    return null;
}

/// An ASCII character class (`[:alpha:]`, `[:^alpha:]`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassAscii {
    /// The span of this class, including `[:` and `:]`.
    pub span: Span,
    /// The kind of ASCII class.
    pub kind: ClassAsciiKind,
    /// Whether the class is negated (`[:^...:]`).
    pub negated: bool,
}

/// The type of operator used in a Unicode character class (`\p{Name=Val}` vs `\p{Name!=Val}`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassUnicodeOpKind {
    /// `=` equality operator.
    Equal,
    /// `:` colon equality operator.
    Colon,
    /// `!=` inequality operator.
    NotEqual,
}

/// The available forms of Unicode character classes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassUnicodeKind {
    /// A one-letter abbreviated class (e.g. `\pN`).
    OneLetter,
    /// A named binary/category/script class (e.g. `\p{Greek}`).
    Named,
    /// A property name + operator + value class (e.g. `\p{scx=Katakana}`).
    NamedValue,
}

/// A Unicode character class (`\p{...}` or `\P{...}`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassUnicode {
    /// The span of this class.
    pub span: Span,
    /// Whether this class is negated (`\P`).
    pub negated: bool,
    /// Form of the Unicode class.
    pub kind: ClassUnicodeKind,
    /// Single letter codepoint for `OneLetter`.
    pub one_letter: u32,
    /// Property name (or named class).
    pub name: string,
    /// Property value for `NamedValue`.
    pub value: string,
    /// Operator for `NamedValue`.
    pub op: ClassUnicodeOpKind,

    /// Returns `true` if this class has been logically negated (accounting for `!=` XOR `\P`).
    pub fn isNegated(): bool {
        if (_.kind == ClassUnicodeKind.NamedValue && _.op == ClassUnicodeOpKind.NotEqual) {
            return !_.negated;
        }
        return _.negated;
    }
}

/// The type of a character class set binary operation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassSetBinaryOpKind {
    /// Intersection (`&&`).
    Intersection,
    /// Difference (`--`).
    Difference,
    /// Symmetric difference (`~~`).
    SymmetricDifference,
}

/// Discriminant for `ClassSetItemNode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassSetItemKind {
    /// Empty item.
    Empty,
    /// Single literal character.
    Literal,
    /// Inclusive range `a-z`.
    Range,
    /// POSIX ASCII class `[:alpha:]`.
    Ascii,
    /// Unicode class `\p{...}`.
    Unicode,
    /// Perl class `\d`, `\s`, `\w`.
    Perl,
    /// Nested bracketed class `[...]`.
    Bracketed,
    /// Union of items.
    Union,
}

/// A single item inside a bracketed character class `[...]`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassSetItemNode {
    /// Item kind.
    pub kind: ClassSetItemKind,
    /// Span of this item.
    pub span: Span,
    /// Literal payload (for `Literal` or range start).
    pub literal: AstLiteral,
    /// Range end literal (for `Range`).
    pub range_end: AstLiteral,
    /// ASCII class payload (for `Ascii`).
    pub ascii: ClassAscii,
    /// Unicode class payload (for `Unicode`).
    pub unicode: ClassUnicode,
    /// Perl class payload (for `Perl`).
    pub perl: ClassPerl,
    /// Nested bracketed class id or child slice start.
    pub child_id: u32,
    /// Child count (for `Union`).
    pub child_len: u32,
}

/// Discriminant for `ClassSetNode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassSetKind {
    /// A single item (which may be a union).
    Item,
    /// A binary set operation (`&&`, `--`, `~~`).
    BinaryOp,
}

/// A node in a character class set expression tree.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassSetNode {
    /// Node kind (`Item` or `BinaryOp`).
    pub kind: ClassSetKind,
    /// Span of this class set expression.
    pub span: Span,
    /// Item id when `kind == ClassSetKind.Item`.
    pub item_id: u32,
    /// Binary operator when `kind == ClassSetKind.BinaryOp`.
    pub op: ClassSetBinaryOpKind,
    /// Left operand `ClassSetNode` id.
    pub lhs: u32,
    /// Right operand `ClassSetNode` id.
    pub rhs: u32,
}

/// A bracketed character class, e.g. `[a-z0-9]` or `[^a-z]`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ClassBracketed {
    /// The span of this class, including `[` and `]`.
    pub span: Span,
    /// Whether this class is negated (`[^...]`).
    pub negated: bool,
    /// Root `ClassSetNode` index in `AstArena`.
    pub kind_set_id: u32,
}

/// A zero-width assertion kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AssertionKind {
    /// `^` — start of line (or start of text without `m`).
    StartLine,
    /// `$` — end of line (or end of text without `m`).
    EndLine,
    /// `\A` — start of text.
    StartText,
    /// `\z` — end of text.
    EndText,
    /// `\b` — word boundary.
    WordBoundary,
    /// `\B` — non-word boundary.
    NotWordBoundary,
    /// `\b{start}` — start of word boundary.
    WordBoundaryStart,
    /// `\b{end}` — end of word boundary.
    WordBoundaryEnd,
    /// `\<` — start-angle word boundary.
    WordBoundaryStartAngle,
    /// `\>` — end-angle word boundary.
    WordBoundaryEndAngle,
    /// `\b{start-half}` — half start word boundary.
    WordBoundaryStartHalf,
    /// `\b{end-half}` — half end word boundary.
    WordBoundaryEndHalf,
}

/// A single zero-width assertion in an AST.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Assertion {
    /// The span of this assertion.
    pub span: Span,
    /// The kind of assertion.
    pub kind: AssertionKind,
}

/// The kind of a repetition operator (`?`, `*`, `+`, `{m}`, `{m,}`, `{m,n}`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RepetitionKind {
    /// `?`
    ZeroOrOne,
    /// `*`
    ZeroOrMore,
    /// `+`
    OneOrMore,
    /// `{m}` exact count.
    RangeExact,
    /// `{m,}` at least `m`.
    RangeAtLeast,
    /// `{m,n}` bounded range.
    RangeBounded,
}

/// A repetition operator with its span and optional bounds.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RepetitionOp {
    /// The span of this operator.
    pub span: Span,
    /// The kind of operator.
    pub kind: RepetitionKind,
    /// Lower bound `m` (for ranged repetitions).
    pub min: u32,
    /// Upper bound `n` (for `RangeBounded`).
    pub max: u32,
}

/// A repetition operation applied to a sub-AST.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstRepetition {
    /// The span of this repetition expression.
    pub span: Span,
    /// The repetition operator.
    pub op: RepetitionOp,
    /// Whether this repetition is greedy (`true`) or lazy/non-greedy (`false`).
    pub greedy: bool,
    /// Child `AstNode` index in `AstArena`.
    pub ast_id: u32,
}

/// A single regex inline flag (`i`, `m`, `s`, `R`, `U`, `u`, `x`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Flag {
    /// `i` — case-insensitive matching.
    CaseInsensitive,
    /// `m` — multi-line mode (`^` and `$` match line boundaries).
    MultiLine,
    /// `s` — dot matches newline (`\n`).
    DotMatchesNewLine,
    /// `R` — CRLF mode (`\r\n` line terminators).
    CRLF,
    /// `U` — swap greediness.
    SwapGreed,
    /// `u` — Unicode mode.
    Unicode,
    /// `x` — ignore insignificant whitespace and `#` comments.
    IgnoreWhitespace,
}

/// Returns the bitmask index (`0..=6`) for a `Flag`.
pub fn flagBit(f: Flag): u8 {
    if (f == Flag.CaseInsensitive) { return 1; }
    if (f == Flag.MultiLine) { return 2; }
    if (f == Flag.DotMatchesNewLine) { return 4; }
    if (f == Flag.CRLF) { return 8; }
    if (f == Flag.SwapGreed) { return 16; }
    if (f == Flag.Unicode) { return 32; }
    return 64;
}

/// Parses a single ASCII flag byte (`i`, `m`, `s`, `R`, `U`, `u`, `x`) into a `Flag`.
pub fn flagFromByte(b: u8): Flag? {
    if (b == 0x69) { return Flag.CaseInsensitive; }
    if (b == 0x6D) { return Flag.MultiLine; }
    if (b == 0x73) { return Flag.DotMatchesNewLine; }
    if (b == 0x52) { return Flag.CRLF; }
    if (b == 0x55) { return Flag.SwapGreed; }
    if (b == 0x75) { return Flag.Unicode; }
    if (b == 0x78) { return Flag.IgnoreWhitespace; }
    return null;
}

/// Returns the single-byte ASCII representation of a `Flag`.
pub fn flagToByte(f: Flag): u8 {
    if (f == Flag.CaseInsensitive) { return 0x69; }
    if (f == Flag.MultiLine) { return 0x6D; }
    if (f == Flag.DotMatchesNewLine) { return 0x73; }
    if (f == Flag.CRLF) { return 0x52; }
    if (f == Flag.SwapGreed) { return 0x55; }
    if (f == Flag.Unicode) { return 0x75; }
    return 0x78;
}

/// Kind of a single item in a `Flags` sequence.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FlagsItemKind {
    /// The `-` negation operator.
    Negation,
    /// A specific regex flag.
    Flag,
}

/// A single item inside a `Flags` list.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FlagsItem {
    /// The span of this item.
    pub span: Span,
    /// Whether this is `-` or a `Flag`.
    pub kind: FlagsItemKind,
    /// The flag value when `kind == FlagsItemKind.Flag`.
    pub flag: Flag,
}

/// A group of flags that is not set standalone (e.g. inside `(?i:...)` or `(?i)`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Flags {
    /// The span of this group of flags.
    pub span: Span,
    /// Fixed-capacity sequence of flag items (at most 16 items: 7 flags + negation).
    pub items: [16]FlagsItem,
    /// Number of valid items in `items`.
    pub len: u8,

    /// Creates an empty `Flags` with span `span`.
    pub static fn empty(span: Span): Flags {
        let dummy = FlagsItem {
            span: span,
            kind: FlagsItemKind.Negation,
            flag: Flag.CaseInsensitive,
        };
        const arr: [16]FlagsItem = [
            dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy,
            dummy, dummy, dummy, dummy, dummy, dummy, dummy, dummy,
        ];
        return Flags { span: span, items: arr, len: 0 };
    }

    /// Adds a `FlagsItem` to this `Flags` list; returns the original span if duplicate.
    pub fn addItem(*_, item: FlagsItem): Span? {
        let i: usize = 0;
        while (i < (_.len as usize)) {
            let existing = _.items[i];
            if (existing.kind == item.kind) {
                if (item.kind == FlagsItemKind.Negation || existing.flag == item.flag) {
                    return existing.span;
                }
            }
            i = i + 1;
        }
        if ((_.len as usize) < 16) {
            _.items[_.len as usize] = item;
            _.len = _.len + 1;
        }
        return null;
    }

    /// Returns the state of `flag` in this `Flags` list (`true` enabled, `false` disabled, `null` unset).
    pub fn flagState(flag: Flag): bool? {
        let enabled = true;
        let i: usize = 0;
        while (i < (_.len as usize)) {
            let item = _.items[i];
            if (item.kind == FlagsItemKind.Negation) {
                enabled = false;
            } else if (item.flag == flag) {
                return enabled;
            }
            i = i + 1;
        }
        return null;
    }
}

/// A standalone flag-setting directive, e.g. `(?i)` or `(?-s)`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SetFlags {
    /// The span of this directive, including `(?` and `)`.
    pub span: Span,
    /// The flags being modified.
    pub flags: Flags,
}

/// A capture group name (e.g. `(?P<foo>...)` or `(?<foo>...)`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CaptureName {
    /// The span of the capture name.
    pub span: Span,
    /// The name string.
    pub name: string,
    /// The 1-indexed capture group index.
    pub index: u32,
    /// Whether the syntax started with `(?P<` (`true`) or `(?<` (`false`).
    pub starts_with_p: bool,
}

/// The kind of a parenthesized group.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GroupKind {
    /// Standard numbered capturing group `(...)`.
    CaptureIndex,
    /// Named capturing group `(?P<name>...)` or `(?<name>...)`.
    CaptureName,
    /// Non-capturing group `(?:...)` or `(?i:...)`.
    NonCapturing,
}

/// A parenthesized group in an AST.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstGroup {
    /// The span of this group, including `(` and `)`.
    pub span: Span,
    /// The kind of group.
    pub kind: GroupKind,
    /// Capture index for `CaptureIndex` / `CaptureName`.
    pub capture_index: u32,
    /// Capture name metadata for `CaptureName`.
    pub capture_name: CaptureName,
    /// Flags for `NonCapturing`.
    pub flags: Flags,
    /// Child `AstNode` index in `AstArena`.
    pub ast_id: u32,

    /// Returns the capture index if this group is capturing, else `null`.
    pub fn captureIndex(): u32? {
        if (_.kind == GroupKind.CaptureIndex || _.kind == GroupKind.CaptureName) {
            return _.capture_index;
        }
        return null;
    }

    /// Returns whether this group is capturing.
    pub fn isCapturing(): bool {
        return _.kind == GroupKind.CaptureIndex || _.kind == GroupKind.CaptureName;
    }
}

/// Discriminant for `AstNode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AstKind {
    /// An empty regex matching the empty string.
    Empty,
    /// A standalone set of flags `(?i)`.
    Flags,
    /// A single character literal.
    Literal,
    /// The `.` any-character metacharacter.
    Dot,
    /// A zero-width assertion (`^`, `$`, `\b`, `\A`, `\z`, ...).
    Assertion,
    /// A Unicode character class (`\p{...}`).
    ClassUnicode,
    /// A Perl character class (`\d`, `\s`, `\w`).
    ClassPerl,
    /// A bracketed character class (`[...]`).
    ClassBracketed,
    /// A repetition (`a*`, `a+`, `a?`, `a{1,3}`).
    Repetition,
    /// A grouped sub-expression `(...)`.
    Group,
    /// An alternation of sub-expressions `a|b|c`.
    Alternation,
    /// A concatenation of sub-expressions `abc`.
    Concat,
}

/// A single node in the abstract syntax tree (stored in `AstArena`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AstNode {
    /// Node discriminant.
    pub kind: AstKind,
    /// Span of this AST node.
    pub span: Span,
    /// Standalone flags payload (`AstKind.Flags`).
    pub set_flags: SetFlags,
    /// Literal payload (`AstKind.Literal`).
    pub literal: AstLiteral,
    /// Assertion payload (`AstKind.Assertion`).
    pub assertion: Assertion,
    /// Unicode class payload (`AstKind.ClassUnicode`).
    pub class_unicode: ClassUnicode,
    /// Perl class payload (`AstKind.ClassPerl`).
    pub class_perl: ClassPerl,
    /// Bracketed class payload (`AstKind.ClassBracketed`).
    pub class_bracketed: ClassBracketed,
    /// Repetition payload (`AstKind.Repetition`).
    pub repetition: AstRepetition,
    /// Group payload (`AstKind.Group`).
    pub group: AstGroup,
    /// Start index in `AstArena.child_ids` (for `Alternation` and `Concat`).
    pub child_start: u32,
    /// Number of children in `AstArena.child_ids` (for `Alternation` and `Concat`).
    pub child_len: u32,

    /// Returns `true` if this node is `AstKind.Empty`.
    pub fn isEmpty(): bool {
        return _.kind == AstKind.Empty;
    }

    /// Returns `true` if this node has comments or sub-expressions (i.e. non-empty).
    pub fn hasSubexprs(): bool {
        return _.kind == AstKind.Repetition
            || _.kind == AstKind.Group
            || _.kind == AstKind.Alternation
            || _.kind == AstKind.Concat;
    }
}

/// Creates a default zero-initialized `AstLiteral` at `span`.
pub fn defaultAstLiteral(span: Span): AstLiteral {
    return AstLiteral {
        span: span,
        kind: LiteralKind.Verbatim,
        c: 0,
        hex_kind: HexLiteralKind.X,
        special_kind: SpecialLiteralKind.Bell,
    };
}

/// Creates a default `AstNode` of kind `Empty` at `span`.
pub fn defaultAstNode(span: Span): AstNode {
    let lit = defaultAstLiteral(span);
    let fl = Flags.empty(span);
    return AstNode {
        kind: AstKind.Empty,
        span: span,
        set_flags: SetFlags { span: span, flags: fl },
        literal: lit,
        assertion: Assertion { span: span, kind: AssertionKind.StartLine },
        class_unicode: ClassUnicode {
            span: span,
            negated: false,
            kind: ClassUnicodeKind.OneLetter,
            one_letter: 0,
            name: "",
            value: "",
            op: ClassUnicodeOpKind.Equal,
        },
        class_perl: ClassPerl { span: span, kind: ClassPerlKind.Digit, negated: false },
        class_bracketed: ClassBracketed { span: span, negated: false, kind_set_id: AST_NONE },
        repetition: AstRepetition {
            span: span,
            op: RepetitionOp { span: span, kind: RepetitionKind.ZeroOrMore, min: 0, max: 0 },
            greedy: true,
            ast_id: AST_NONE,
        },
        group: AstGroup {
            span: span,
            kind: GroupKind.NonCapturing,
            capture_index: 0,
            capture_name: CaptureName { span: span, name: "", index: 0, starts_with_p: false },
            flags: fl,
            ast_id: AST_NONE,
        },
        child_start: 0,
        child_len: 0,
    };
}

/// Creates a default `ClassSetItemNode` of kind `Empty` at `span`.
pub fn defaultClassSetItem(span: Span): ClassSetItemNode {
    let lit = defaultAstLiteral(span);
    return ClassSetItemNode {
        kind: ClassSetItemKind.Empty,
        span: span,
        literal: lit,
        range_end: lit,
        ascii: ClassAscii { span: span, kind: ClassAsciiKind.Alnum, negated: false },
        unicode: ClassUnicode {
            span: span,
            negated: false,
            kind: ClassUnicodeKind.OneLetter,
            one_letter: 0,
            name: "",
            value: "",
            op: ClassUnicodeOpKind.Equal,
        },
        perl: ClassPerl { span: span, kind: ClassPerlKind.Digit, negated: false },
        child_id: AST_NONE,
        child_len: 0,
    };
}

/// Fixed-capacity arena storing an entire parsed regular expression AST.
///
/// Mirrors `regex_syntax::ast::WithComments` while remaining 100% stack-safe and zero-GC.
pub struct AstArena {
    /// All AST nodes allocated during parsing.
    pub nodes: [512]AstNode,
    /// Number of allocated AST nodes.
    pub node_len: u32,
    /// Child node id pool for `Concat` and `Alternation` nodes.
    pub child_ids: [1024]u32,
    /// Number of entries in `child_ids`.
    pub child_id_len: u32,
    /// All `ClassSetNode`s allocated during parsing.
    pub class_sets: [256]ClassSetNode,
    /// Number of allocated `ClassSetNode`s.
    pub class_set_len: u32,
    /// All `ClassSetItemNode`s allocated during parsing.
    pub class_items: [512]ClassSetItemNode,
    /// Number of allocated `ClassSetItemNode`s.
    pub class_item_len: u32,
    /// Child item id pool for `ClassSetUnion`.
    pub class_item_ids: [1024]u32,
    /// Number of entries in `class_item_ids`.
    pub class_item_id_len: u32,
    /// Comments collected in ignore-whitespace (`x`) mode.
    pub comments: [64]Comment,
    /// Number of collected comments.
    pub comment_len: u32,
    /// Root `AstNode` index.
    pub root: u32,

    /// Creates an empty `AstArena`.
    pub static fn new(): AstArena {
        let p = Position.new(0, 1, 1);
        let sp = Span.splat(p);
        let def_node = defaultAstNode(sp);
        let def_set = ClassSetNode {
            kind: ClassSetKind.Item,
            span: sp,
            item_id: AST_NONE,
            op: ClassSetBinaryOpKind.Intersection,
            lhs: AST_NONE,
            rhs: AST_NONE,
        };
        let def_item = defaultClassSetItem(sp);
        let def_comment = Comment { span: sp, comment: "" };
        return AstArena {
            nodes: [def_node; 512],
            node_len: 0,
            child_ids: [0; 1024],
            child_id_len: 0,
            class_sets: [def_set; 256],
            class_set_len: 0,
            class_items: [def_item; 512],
            class_item_len: 0,
            class_item_ids: [0; 1024],
            class_item_id_len: 0,
            comments: [def_comment; 64],
            comment_len: 0,
            root: AST_NONE,
        };
    }

    /// Allocates an `AstNode` and returns its index.
    pub fn allocNode(*_, node: AstNode): u32 {
        let idx = _.node_len;
        if (idx < 512) {
            _.nodes[idx as usize] = node;
            _.node_len = idx + 1;
            return idx;
        }
        return AST_NONE;
    }

    /// Allocates a `ClassSetNode` and returns its index.
    pub fn allocClassSet(*_, cs: ClassSetNode): u32 {
        let idx = _.class_set_len;
        if (idx < 256) {
            _.class_sets[idx as usize] = cs;
            _.class_set_len = idx + 1;
            return idx;
        }
        return AST_NONE;
    }

    /// Allocates a `ClassSetItemNode` and returns its index.
    pub fn allocClassItem(*_, item: ClassSetItemNode): u32 {
        let idx = _.class_item_len;
        if (idx < 512) {
            _.class_items[idx as usize] = item;
            _.class_item_len = idx + 1;
            return idx;
        }
        return AST_NONE;
    }

    /// Appends a slice of child AST node ids to `child_ids`, returning `(start, len)`.
    pub fn appendChildren(*_, ids: []const u32): u32 {
        let start = _.child_id_len;
        let i: usize = 0;
        while (i < ids.len && _.child_id_len < 1024) {
            _.child_ids[_.child_id_len as usize] = ids[i];
            _.child_id_len = _.child_id_len + 1;
            i = i + 1;
        }
        return start;
    }

    /// Appends a slice of class item ids to `class_item_ids`, returning start offset.
    pub fn appendClassItemIds(*_, ids: []const u32): u32 {
        let start = _.class_item_id_len;
        let i: usize = 0;
        while (i < ids.len && _.class_item_id_len < 1024) {
            _.class_item_ids[_.class_item_id_len as usize] = ids[i];
            _.class_item_id_len = _.class_item_id_len + 1;
            i = i + 1;
        }
        return start;
    }

    /// Records a comment in `comments`.
    pub fn pushComment(*_, c: Comment) {
        if (_.comment_len < 64) {
            _.comments[_.comment_len as usize] = c;
            _.comment_len = _.comment_len + 1;
        }
    }

    /// Returns `true` if the root AST node is absent or `AstKind.Empty`.
    pub fn isEmpty(): bool {
        if (_.root == AST_NONE) { return true; }
        return _.nodes[_.root as usize].isEmpty();
    }

    /// Returns the `Span` of the root AST node, or a zero-length span at `(0, 1, 1)`.
    pub fn rootSpan(): Span {
        if (_.root == AST_NONE) {
            return Span.splat(Position.new(0, 1, 1));
        }
        return _.nodes[_.root as usize].span;
    }

    /// Returns the number of comments collected in `x` mode.
    pub fn commentCount(): usize {
        return _.comment_len as usize;
    }
}

/// Compares two `Position` values lexicographically by byte offset (`-1`, `0`, `1`).
pub fn cmpPosition(a: Position, b: Position): i32 {
    if (a.offset < b.offset) { return -1; }
    if (a.offset > b.offset) { return 1; }
    return 0;
}

/// Compares two `Span` values lexicographically by `(start, end)` (`-1`, `0`, `1`).
pub fn cmpSpan(a: Span, b: Span): i32 {
    let cs = cmpPosition(a.start, b.start);
    if (cs != 0) { return cs; }
    return cmpPosition(a.end, b.end);
}

/// Computes the minimal enclosing `Span` covering both `a` and `b`.
pub fn spanUnion(a: Span, b: Span): Span {
    let s = if (a.start.offset <= b.start.offset) a.start else b.start;
    let e = if (a.end.offset >= b.end.offset) a.end else b.end;
    return Span.new(s, e);
}

/// Returns `true` if `AssertionKind` is a word-boundary assertion.
pub fn assertionIsWordBoundary(kind: AssertionKind): bool {
    return kind == AssertionKind.WordBoundary
        || kind == AssertionKind.NotWordBoundary
        || kind == AssertionKind.WordBoundaryStart
        || kind == AssertionKind.WordBoundaryEnd
        || kind == AssertionKind.WordBoundaryStartAngle
        || kind == AssertionKind.WordBoundaryEndAngle
        || kind == AssertionKind.WordBoundaryStartHalf
        || kind == AssertionKind.WordBoundaryEndHalf;
}

/// Returns `true` if `AssertionKind` is a line or text anchor (`^`, `$`, `\A`, `\z`).
pub fn assertionIsAnchor(kind: AssertionKind): bool {
    return kind == AssertionKind.StartLine
        || kind == AssertionKind.EndLine
        || kind == AssertionKind.StartText
        || kind == AssertionKind.EndText;
}

/// Returns the minimum repetition count required by a `RepetitionOp`.
pub fn repetitionOpMin(op: RepetitionOp): u32 {
    if (op.kind == RepetitionKind.ZeroOrOne || op.kind == RepetitionKind.ZeroOrMore) { return 0; }
    if (op.kind == RepetitionKind.OneOrMore) { return 1; }
    return op.min;
}

/// Returns the maximum repetition count permitted by a `RepetitionOp`, or `null` if unbounded.
pub fn repetitionOpMax(op: RepetitionOp): u32? {
    if (op.kind == RepetitionKind.ZeroOrOne) { return 1; }
    if (op.kind == RepetitionKind.ZeroOrMore || op.kind == RepetitionKind.OneOrMore || op.kind == RepetitionKind.RangeAtLeast) {
        return null;
    }
    if (op.kind == RepetitionKind.RangeExact) { return op.min; }
    return op.max;
}

/// Returns `true` if a `ClassSetBinaryOpKind` is commutative (`&&` or `~~`).
pub fn classSetBinaryOpIsCommutative(op: ClassSetBinaryOpKind): bool {
    return op == ClassSetBinaryOpKind.Intersection || op == ClassSetBinaryOpKind.SymmetricDifference;
}

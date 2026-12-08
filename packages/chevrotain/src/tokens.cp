// Chevrotain Token types, token instances, categories hierarchy, pattern definitions, and text ranges.
import { strEq, isDigit, isAlpha, isSpace, isHexDigit } from "cap:ascii";
const std = @import("std");

pub const VERSION: string = "13.2.0";

/// Special sentinel group name for tokens that should be skipped by the Lexer.
pub const LEXER_SKIPPED: string = "SKIPPED";

/// Special sentinel indicating a TokenType has no lexing pattern (e.g. abstract categories or EOF).
pub const LEXER_NA_PATTERN: string = "__CHEVROTAIN_NA__";

/// Default start index for token type IDs (1-based, 0 reserved for invalid/unassigned).
pub const TOKEN_IDX_UNASSIGNED: u32 = 0;

/// Reserved token type index for EOF.
pub const EOF_TOKEN_IDX: u32 = 1;

/// Maximum number of categories a single TokenType can directly belong to in fixed storage.
pub const MAX_DIRECT_CATEGORIES: usize = 16;

/// Maximum number of transitive category matches tracked per TokenType.
pub const MAX_CATEGORY_MATCHES: usize = 64;

/// Maximum number of start character hints per TokenType.
pub const MAX_START_CHARS_HINT: usize = 64;

/// Maximum number of longer_alt candidates per TokenType.
pub const MAX_LONGER_ALTS: usize = 8;

/// Represents a half-open or inclusive character offset range in source text.
pub struct IRange {
    start: usize = 0,
    end: usize = 0,

    static fn init(start: usize, end: usize): IRange {
        return IRange{ start: start, end: end };
    }

    fn isValid(): bool {
        return _.start <= _.end;
    }

    fn length(): usize {
        if (_.end < _.start) return 0;
        return _.end - _.start;
    }

    fn contains(offset: usize): bool {
        return offset >= _.start && offset <= _.end;
    }

    fn containsRange(other: IRange): bool {
        return _.start <= other.start && _.end >= other.end;
    }

    fn strictlyContainsRange(other: IRange): bool {
        return (_.start < other.start && _.end >= other.end) ||
            (_.start <= other.start && _.end > other.end);
    }

    fn isContainedInRange(other: IRange): bool {
        return other.containsRange(_);
    }

    fn isStrictlyContainedInRange(other: IRange): bool {
        return other.strictlyContainsRange(_);
    }

    fn overlaps(other: IRange): bool {
        return _.start <= other.end && other.start <= _.end;
    }

    fn equals(other: IRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Validates whether a range is valid (start <= end).
pub fn isValidRange(r: IRange): bool {
    return r.isValid();
}

/// Custom pattern matcher callback signature:
/// Given full input text and current byte offset, returns the matched length (> 0) or null if no match.
pub type CustomPatternMatcherFn = fn (text: string, start_offset: usize) usize?;

/// Extended custom pattern matcher with access to previously lexed tokens and groups.
pub type CustomPatternMatcherWithContextFn = fn (
    text: string,
    start_offset: usize,
    matched_tokens: []const IToken,
) usize?;

/// Result returned by a pattern match attempt.
pub struct PatternMatchResult {
    matched: bool = false,
    length: usize = 0,
    payload: string = "",

    static fn none(): PatternMatchResult {
        return PatternMatchResult{ matched: false, length: 0, payload: "" };
    }

    static fn ok(length: usize): PatternMatchResult {
        return PatternMatchResult{ matched: true, length: length, payload: "" };
    }

    static fn withPayload(length: usize, payload: string): PatternMatchResult {
        return PatternMatchResult{ matched: true, length: length, payload: payload };
    }
}

/// Discriminator for how a TokenType matches source input.
pub enum PatternKind {
    /// No pattern (abstract category or EOF).
    NA,
    /// Exact literal string match.
    Literal,
    /// Regular expression pattern string (anchored at current offset).
    Regex,
    /// Single character class predicate (e.g. digits, whitespace, identifier).
    CharClass,
    /// Custom matcher function `fn(text, offset) usize?`.
    Custom,
    /// Custom matcher function with matched tokens context.
    CustomWithContext,
}

/// Built-in fast character class matchers for common lexical constructs.
pub enum BuiltinCharClass {
    None,
    Whitespace,
    HorizontalWhitespace,
    LineBreak,
    Digits,
    Integer,
    Number,
    Identifier,
    Alpha,
    HexNumber,
    DoubleQuotedString,
    SingleQuotedString,
    LineCommentSlash,
    BlockCommentSlashStar,
}

/// Unified pattern specification for a TokenType.
pub struct TokenPattern {
    kind: PatternKind = .NA,
    literal: string = "",
    regex_source: string = "",
    case_insensitive: bool = false,
    multiline: bool = false,
    char_class: BuiltinCharClass = .None,
    custom_fn: CustomPatternMatcherFn? = null,
    custom_ctx_fn: CustomPatternMatcherWithContextFn? = null,

    static fn na(): TokenPattern {
        return TokenPattern{ kind: .NA };
    }

    static fn fromLiteral(lit: string): TokenPattern {
        return TokenPattern{ kind: .Literal, literal: lit };
    }

    static fn fromLiteralIgnoreCase(lit: string): TokenPattern {
        return TokenPattern{ kind: .Literal, literal: lit, case_insensitive: true };
    }

    static fn fromRegex(source: string): TokenPattern {
        return TokenPattern{ kind: .Regex, regex_source: source };
    }

    static fn fromRegexFlags(source: string, case_insensitive: bool, multiline: bool): TokenPattern {
        return TokenPattern{
            kind: .Regex,
            regex_source: source,
            case_insensitive: case_insensitive,
            multiline: multiline,
        };
    }

    static fn fromCharClass(cls: BuiltinCharClass): TokenPattern {
        return TokenPattern{ kind: .CharClass, char_class: cls };
    }

    static fn fromCustom(f: CustomPatternMatcherFn): TokenPattern {
        return TokenPattern{ kind: .Custom, custom_fn: f };
    }

    static fn fromCustomWithContext(f: CustomPatternMatcherWithContextFn): TokenPattern {
        return TokenPattern{ kind: .CustomWithContext, custom_ctx_fn: f };
    }

    fn isNA(): bool {
        return _.kind == .NA;
    }

    fn isLiteral(): bool {
        return _.kind == .Literal;
    }

    fn isRegex(): bool {
        return _.kind == .Regex;
    }

    fn isCustom(): bool {
        return _.kind == .Custom || _.kind == .CustomWithContext;
    }

    fn describe(): string {
        return switch (_.kind) {
            .NA => "Lexer.NA",
            .Literal => _.literal,
            .Regex => _.regex_source,
            .CharClass => switch (_.char_class) {
                .None => "<none>",
                .Whitespace => "/\\s+/",
                .HorizontalWhitespace => "/[ \\t]+/",
                .LineBreak => "/\\r?\\n/",
                .Digits => "/[0-9]+/",
                .Integer => "/-?[0-9]+/",
                .Number => "/-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][+-]?[0-9]+)?/",
                .Identifier => "/[a-zA-Z_$][a-zA-Z0-9_$]*/",
                .Alpha => "/[a-zA-Z]+/",
                .HexNumber => "/0[xX][0-9a-fA-F]+/",
                .DoubleQuotedString => "/\"([^\"\\\\]|\\\\.)*\"/",
                .SingleQuotedString => "/'([^'\\\\]|\\\\.)*'/",
                .LineCommentSlash => "/\\/\\/[^\\r\\n]*/",
                .BlockCommentSlashStar => "/\\/\\*[\\s\\S]*?\\*\\//",
            },
            .Custom => "<custom>",
            .CustomWithContext => "<custom_ctx>",
        };
    }
}

/// Optional tri-state boolean for token configuration fields (unset / false / true).
pub enum TriBool {
    Unset,
    False,
    True,

    fn isTrue(): bool {
        return _ == .True;
    }

    fn isFalse(): bool {
        return _ == .False;
    }

    fn isSet(): bool {
        return _ != .Unset;
    }
}

/// Configuration passed to `createToken`.
pub struct ITokenConfig {
    name: string,
    pattern: TokenPattern = TokenPattern.na(),
    label: string = "",
    group: string = "",
    categories: []const u32 = [],
    longer_alt: []const u32 = [],
    push_mode: string = "",
    pop_mode: bool = false,
    line_breaks: TriBool = .Unset,
    start_chars_hint: []const u8 = [],
}

/// Core TokenType metadata object in Chevrotain.
/// Each TokenType receives a unique `tokenTypeIdx` (1-based) upon creation.
pub struct TokenType {
    name: string = "",
    tokenTypeIdx: u32 = TOKEN_IDX_UNASSIGNED,
    PATTERN: TokenPattern = TokenPattern.na(),
    LABEL: string = "",
    GROUP: string = "",
    PUSH_MODE: string = "",
    POP_MODE: bool = false,
    LINE_BREAKS: TriBool = .Unset,

    /// Direct parent category tokenTypeIdx list.
    categories_buf: [MAX_DIRECT_CATEGORIES]u32 = [0; MAX_DIRECT_CATEGORIES],
    categories_len: usize = 0,

    /// Transitive child tokenTypeIdx list that match this category.
    category_matches_buf: [MAX_CATEGORY_MATCHES]u32 = [0; MAX_CATEGORY_MATCHES],
    category_matches_len: usize = 0,

    /// True if any other TokenType has this TokenType in its transitive categories.
    isParent: bool = false,

    /// Optional longer_alt tokenTypeIdx candidates.
    longer_alt_buf: [MAX_LONGER_ALTS]u32 = [0; MAX_LONGER_ALTS],
    longer_alt_len: usize = 0,

    /// Optional start_chars_hint bytes for lexer dispatch optimization.
    start_chars_buf: [MAX_START_CHARS_HINT]u8 = [0; MAX_START_CHARS_HINT],
    start_chars_len: usize = 0,

    /// Returns direct parent category indices.
    fn categories(): []const u32 {
        return _.categories_buf[0.._.categories_len];
    }

    /// Returns transitive matching child tokenTypeIdx list.
    fn categoryMatches(): []const u32 {
        return _.category_matches_buf[0.._.category_matches_len];
    }

    /// Returns longer_alt tokenTypeIdx candidates.
    fn longerAlts(): []const u32 {
        return _.longer_alt_buf[0.._.longer_alt_len];
    }

    /// Returns configured start_chars_hint bytes.
    fn startCharsHint(): []const u8 {
        return _.start_chars_buf[0.._.start_chars_len];
    }

    /// Checks whether a given tokenTypeIdx matches this TokenType (directly or via category).
    fn matchesIdx(instance_idx: u32): bool {
        if (instance_idx == _.tokenTypeIdx) return true;
        if (!_.isParent) return false;
        let i: usize = 0;
        while (i < _.category_matches_len) : (i += 1) {
            if (_.category_matches_buf[i] == instance_idx) return true;
        }
        return false;
    }

    /// Adds a direct parent category index if not already present.
    fn addCategory(*_, cat_idx: u32): bool {
        let i: usize = 0;
        while (i < _.categories_len) : (i += 1) {
            if (_.categories_buf[i] == cat_idx) return false;
        }
        if (_.categories_len >= MAX_DIRECT_CATEGORIES) return false;
        _.categories_buf[_.categories_len] = cat_idx;
        _.categories_len += 1;
        return true;
    }

    /// Records a child tokenTypeIdx in this TokenType's categoryMatches list.
    fn addCategoryMatch(*_, child_idx: u32): bool {
        let i: usize = 0;
        while (i < _.category_matches_len) : (i += 1) {
            if (_.category_matches_buf[i] == child_idx) return false;
        }
        if (_.category_matches_len >= MAX_CATEGORY_MATCHES) return false;
        _.category_matches_buf[_.category_matches_len] = child_idx;
        _.category_matches_len += 1;
        _.isParent = true;
        return true;
    }

    /// Adds a longer_alt tokenTypeIdx candidate.
    fn addLongerAlt(*_, alt_idx: u32): bool {
        let i: usize = 0;
        while (i < _.longer_alt_len) : (i += 1) {
            if (_.longer_alt_buf[i] == alt_idx) return false;
        }
        if (_.longer_alt_len >= MAX_LONGER_ALTS) return false;
        _.longer_alt_buf[_.longer_alt_len] = alt_idx;
        _.longer_alt_len += 1;
        return true;
    }

    /// Returns whether this token type has a non-empty LABEL.
    fn hasLabel(): bool {
        return _.LABEL.len > 0;
    }

    /// Returns LABEL if set, otherwise name.
    fn displayLabel(): string {
        if (_.LABEL.len > 0) return _.LABEL;
        return _.name;
    }

    /// Returns whether this token type belongs to the SKIPPED group.
    fn isSkipped(): bool {
        return strEq(_.GROUP, LEXER_SKIPPED);
    }

    /// Returns whether this token type belongs to a custom named group (not empty and not SKIPPED).
    fn hasCustomGroup(): bool {
        return _.GROUP.len > 0 && !strEq(_.GROUP, LEXER_SKIPPED);
    }
}

/// Concrete lexed token instance.
pub struct IToken {
    /// The matched text slice from the input.
    image: string = "",
    /// 0-based byte offset of the first character of the token.
    startOffset: usize = 0,
    /// 0-based byte offset of the last character of the token (inclusive, or startOffset if empty).
    endOffset: usize = 0,
    /// 1-based line number of the first character (0 if not tracked).
    startLine: usize = 0,
    /// 1-based line number of the last character (0 if not tracked).
    endLine: usize = 0,
    /// 1-based column number of the first character (0 if not tracked).
    startColumn: usize = 0,
    /// 1-based column number of the last character (0 if not tracked).
    endColumn: usize = 0,
    /// Unique numeric index of this token's TokenType.
    tokenTypeIdx: u32 = TOKEN_IDX_UNASSIGNED,
    /// Name of this token's TokenType for fast diagnostics without registry lookup.
    tokenTypeName: string = "",
    /// True if this token was synthesized during error recovery (single-token insertion).
    isInsertedInRecovery: bool = false,
    /// Optional payload string attached by custom matchers.
    payload: string = "",

    fn isEOF(): bool {
        return _.tokenTypeIdx == EOF_TOKEN_IDX;
    }

    fn isValidLocation(): bool {
        return _.startOffset != std.math.maxInt(usize) && _.endOffset != std.math.maxInt(usize);
    }

    fn range(): IRange {
        return IRange{ start: _.startOffset, end: _.endOffset };
    }
}

/// Sentinel invalid offset value (corresponds to NaN/-1 in JS Chevrotain).
pub const INVALID_OFFSET: usize = std.math.maxInt(usize);

/// Creates a virtual EOF token instance at the end of input.
pub fn createEofToken(): IToken {
    return IToken{
        image: "",
        startOffset: INVALID_OFFSET,
        endOffset: INVALID_OFFSET,
        startLine: 0,
        endLine: 0,
        startColumn: 0,
        endColumn: 0,
        tokenTypeIdx: EOF_TOKEN_IDX,
        tokenTypeName: "EOF",
        isInsertedInRecovery: false,
        payload: "",
    };
}

/// Creates a concrete `IToken` instance matching upstream `createTokenInstance`.
pub fn createTokenInstance(
    tok_type: TokenType,
    image: string,
    start_offset: usize,
    end_offset: usize,
    start_line: usize,
    end_line: usize,
    start_column: usize,
    end_column: usize,
): IToken {
    return IToken{
        image: image,
        startOffset: start_offset,
        endOffset: end_offset,
        startLine: start_line,
        endLine: end_line,
        startColumn: start_column,
        endColumn: end_column,
        tokenTypeIdx: tok_type.tokenTypeIdx,
        tokenTypeName: tok_type.name,
        isInsertedInRecovery: false,
        payload: "",
    };
}

/// Returns the token's LABEL if present, otherwise its name.
pub fn tokenLabel(tok_type: TokenType): string {
    return tok_type.displayLabel();
}

/// Returns the token's name.
pub fn tokenName(tok_type: TokenType): string {
    return tok_type.name;
}

/// Returns true if the token has a non-empty LABEL property.
pub fn hasTokenLabel(tok_type: TokenType): bool {
    return tok_type.hasLabel();
}

/// Returns true if `tok_type` has been assigned a valid tokenTypeIdx.
pub fn isTokenType(tok_type: TokenType): bool {
    return tok_type.tokenTypeIdx != TOKEN_IDX_UNASSIGNED;
}

/// Checks whether a token instance matches a TokenType directly or via token categories.
pub fn tokenMatcher(token: IToken, tok_type: TokenType): bool {
    return tokenStructuredMatcher(token, tok_type);
}

/// Structured token matcher supporting category inheritance.
pub fn tokenStructuredMatcher(tok_instance: IToken, tok_type: TokenType): bool {
    const instance_type = tok_instance.tokenTypeIdx;
    if (instance_type == tok_type.tokenTypeIdx) {
        return true;
    }
    if (!tok_type.isParent) {
        return false;
    }
    return tok_type.matchesIdx(instance_type);
}

/// Fast-path token matcher when a grammar does not use token categories.
pub fn tokenStructuredMatcherNoCategories(token: IToken, tok_type: TokenType): bool {
    return token.tokenTypeIdx == tok_type.tokenTypeIdx;
}

/// Global/scoped TokenType registry managing tokenTypeIdx allocation and category augmentation.
/// Mirrors Chevrotain's `tokenShortNameIdx` and `tokenIdxToClass` without global mutable pointer aliasing hazards.
pub struct TokenRegistry {
    allocator: std.mem.Allocator,
    tokens: std.ArrayListUnmanaged(TokenType) = .empty,
    next_idx: u32 = 2, // 1 is reserved for EOF

    static fn init(allocator: std.mem.Allocator): TokenRegistry! {
        let reg = TokenRegistry{
            allocator: allocator,
            tokens: .empty,
            next_idx: 2,
        };
        // Index 0: unassigned placeholder; Index 1: EOF
        try reg.tokens.append(allocator, TokenType{
            name: "__UNASSIGNED__",
            tokenTypeIdx: TOKEN_IDX_UNASSIGNED,
        });
        try reg.tokens.append(allocator, createEofTokenType());
        return reg;
    }

    fn deinit(*_) {
        _.tokens.deinit(_.allocator);
    }

    /// Returns the built-in EOF TokenType.
    fn eof(): TokenType {
        return _.tokens.items[EOF_TOKEN_IDX];
    }

    /// Registers a new TokenType from `ITokenConfig` and augments its category hierarchy.
    fn createToken(*_, config: ITokenConfig): TokenType! {
        const idx = _.next_idx;
        _.next_idx += 1;

        let tok = TokenType{
            name: config.name,
            tokenTypeIdx: idx,
            PATTERN: config.pattern,
            LABEL: config.label,
            GROUP: config.group,
            PUSH_MODE: config.push_mode,
            POP_MODE: config.pop_mode,
            LINE_BREAKS: config.line_breaks,
        };

        for (cat_idx of config.categories) {
            * = tok.addCategory(cat_idx);
        }
        for (alt_idx of config.longer_alt) {
            * = tok.addLongerAlt(alt_idx);
        }
        let hint_len = config.start_chars_hint.len;
        if (hint_len > MAX_START_CHARS_HINT) hint_len = MAX_START_CHARS_HINT;
        let i: usize = 0;
        while (i < hint_len) : (i += 1) {
            tok.start_chars_buf[i] = config.start_chars_hint[i];
        }
        tok.start_chars_len = hint_len;

        try _.tokens.append(_.allocator, tok);
        _.augmentAllCategories();
        return _.tokens.items[idx];
    }

    /// Convenience helper to create a literal token with minimal boilerplate.
    fn createLiteral(*_, name: string, lit: string): TokenType! {
        return try _.createToken(ITokenConfig{
            name: name,
            pattern: TokenPattern.fromLiteral(lit),
        });
    }

    /// Convenience helper to create a regex token.
    fn createRegex(*_, name: string, pattern: string): TokenType! {
        return try _.createToken(ITokenConfig{
            name: name,
            pattern: TokenPattern.fromRegex(pattern),
        });
    }

    /// Convenience helper to create a char-class token.
    fn createCharClass(*_, name: string, cls: BuiltinCharClass): TokenType! {
        return try _.createToken(ITokenConfig{
            name: name,
            pattern: TokenPattern.fromCharClass(cls),
        });
    }

    /// Convenience helper to create an abstract category token (pattern: Lexer.NA).
    fn createCategory(*_, name: string): TokenType! {
        return try _.createToken(ITokenConfig{
            name: name,
            pattern: TokenPattern.na(),
        });
    }

    /// Updates an existing token's longer_alt list (needed when two tokens reference each other).
    fn setLongerAlt(*_, tok_idx: u32, alt_idx: u32): bool {
        if (tok_idx == 0 || tok_idx >= _.tokens.items.len) return false;
        return _.tokens.items[tok_idx].addLongerAlt(alt_idx);
    }

    /// Adds a parent category to an existing token and re-augments transitive category maps.
    fn addCategoryToToken(*_, tok_idx: u32, parent_cat_idx: u32): bool {
        if (tok_idx == 0 || tok_idx >= _.tokens.items.len) return false;
        if (parent_cat_idx == 0 || parent_cat_idx >= _.tokens.items.len) return false;
        const added = _.tokens.items[tok_idx].addCategory(parent_cat_idx);
        if (added) {
            _.augmentAllCategories();
        }
        return added;
    }

    /// Looks up a TokenType by its numeric tokenTypeIdx.
    fn get(idx: u32): TokenType? {
        if (idx == 0 || idx >= _.tokens.items.len) return null;
        return _.tokens.items[idx];
    }

    /// Looks up a TokenType by name.
    fn getByName(name: string): TokenType? {
        let i: usize = 1;
        while (i < _.tokens.items.len) : (i += 1) {
            if (strEq(_.tokens.items[i].name, name)) {
                return _.tokens.items[i];
            }
        }
        return null;
    }

    /// Returns all registered TokenTypes (excluding index 0 placeholder).
    fn allTokens(): []const TokenType {
        if (_.tokens.items.len <= 1) return [];
        return _.tokens.items[1..];
    }

    /// Returns total count of registered token types (including EOF).
    fn count(): usize {
        if (_.tokens.items.len <= 1) return 0;
        return _.tokens.items.len - 1;
    }

    /// Checks whether a token instance matches a given TokenType index (including categories).
    fn matches(token: IToken, target_idx: u32): bool {
        if (token.tokenTypeIdx == target_idx) return true;
        if (target_idx == 0 || target_idx >= _.tokens.items.len) return false;
        return _.tokens.items[target_idx].matchesIdx(token.tokenTypeIdx);
    }

    /// Returns true if any registered token uses categories.
    fn hasAnyCategories(): bool {
        let i: usize = 1;
        while (i < _.tokens.items.len) : (i += 1) {
            if (_.tokens.items[i].isParent) return true;
        }
        return false;
    }

    /// Recomputes transitive categoryMatches for all tokens, guarding against cycles.
    fn augmentAllCategories(*_) {
        let i: usize = 1;
        while (i < _.tokens.items.len) : (i += 1) {
            _.tokens.items[i].category_matches_len = 0;
            _.tokens.items[i].isParent = false;
        }

        let start_idx: usize = 1;
        while (start_idx < _.tokens.items.len) : (start_idx += 1) {
            let path: [64]u32 = [0; 64];
            _.propagateCategories(&path, 0, @as(u32, @intCast(start_idx)));
        }
    }

    fn propagateCategories(*_, path: *[64]u32, path_len: usize, curr_idx: u32) {
        if (curr_idx == 0 || curr_idx >= _.tokens.items.len) return;

        // Every ancestor in `path` is a child token that belongs to `curr_idx` as a category.
        let p: usize = 0;
        while (p < path_len) : (p += 1) {
            * = _.tokens.items[curr_idx].addCategoryMatch(path[p]);
        }

        if (path_len >= 64) return;
        path[path_len] = curr_idx;
        const new_len = path_len + 1;

        const cat_count = _.tokens.items[curr_idx].categories_len;
        let c: usize = 0;
        while (c < cat_count) : (c += 1) {
            const next_cat = _.tokens.items[curr_idx].categories_buf[c];
            // Cycle detection: skip if next_cat is already in path
            let in_path = false;
            let k: usize = 0;
            while (k < new_len) : (k += 1) {
                if (path[k] == next_cat) {
                    in_path = true;
                    break;
                }
            }
            if (!in_path) {
                _.propagateCategories(path, new_len, next_cat);
            }
        }
    }
}

/// Creates the canonical EOF TokenType value.
pub fn createEofTokenType(): TokenType {
    return TokenType{
        name: "EOF",
        tokenTypeIdx: EOF_TOKEN_IDX,
        PATTERN: TokenPattern.na(),
        LABEL: "",
        GROUP: "",
    };
}

/// Global canonical EOF TokenType constant matching upstream `export const EOF`.
pub const EOF: TokenType = createEofTokenType();

/// Standalone `createToken` helper for creating a TokenType with an explicit index
/// (for use outside a TokenRegistry or with static token sets).
let g_standalone_token_idx: u32 = 1000;

pub fn createToken(config: ITokenConfig): TokenType {
    const idx = g_standalone_token_idx;
    g_standalone_token_idx += 1;
    let tok = TokenType{
        name: config.name,
        tokenTypeIdx: idx,
        PATTERN: config.pattern,
        LABEL: config.label,
        GROUP: config.group,
        PUSH_MODE: config.push_mode,
        POP_MODE: config.pop_mode,
        LINE_BREAKS: config.line_breaks,
    };
    for (cat_idx of config.categories) {
        * = tok.addCategory(cat_idx);
    }
    for (alt_idx of config.longer_alt) {
        * = tok.addLongerAlt(alt_idx);
    }
    let hint_len = config.start_chars_hint.len;
    if (hint_len > MAX_START_CHARS_HINT) hint_len = MAX_START_CHARS_HINT;
    let i: usize = 0;
    while (i < hint_len) : (i += 1) {
        tok.start_chars_buf[i] = config.start_chars_hint[i];
    }
    tok.start_chars_len = hint_len;
    return tok;
}

/// Augments a slice of TokenTypes in place so parent categories record all transitive child tokenTypeIdx values.
pub fn augmentTokenTypes(token_types: *[]TokenType) {
    // Reset category matches
    let i: usize = 0;
    while (i < token_types.len) : (i += 1) {
        token_types[i].category_matches_len = 0;
        token_types[i].isParent = false;
    }

    // For each token, walk its category graph and register it in every reachable parent
    let s: usize = 0;
    while (s < token_types.len) : (s += 1) {
        let visited: [128]u32 = [0; 128];
        let visited_len: usize = 0;
        let stack: [128]u32 = [0; 128];
        let stack_len: usize = 0;

        const child_idx = token_types[s].tokenTypeIdx;
        visited[0] = child_idx;
        visited_len = 1;

        let c: usize = 0;
        while (c < token_types[s].categories_len) : (c += 1) {
            if (stack_len < 128) {
                stack[stack_len] = token_types[s].categories_buf[c];
                stack_len += 1;
            }
        }

        while (stack_len > 0) {
            stack_len -= 1;
            const parent_idx = stack[stack_len];

            // Skip if already visited
            let seen = false;
            let v: usize = 0;
            while (v < visited_len) : (v += 1) {
                if (visited[v] == parent_idx) {
                    seen = true;
                    break;
                }
            }
            if (seen) continue;
            if (visited_len < 128) {
                visited[visited_len] = parent_idx;
                visited_len += 1;
            }

            // Locate parent in slice
            let p: usize = 0;
            while (p < token_types.len) : (p += 1) {
                if (token_types[p].tokenTypeIdx == parent_idx) {
                    * = token_types[p].addCategoryMatch(child_idx);
                    // Push grandparent categories
                    let gc: usize = 0;
                    while (gc < token_types[p].categories_len) : (gc += 1) {
                        if (stack_len < 128) {
                            stack[stack_len] = token_types[p].categories_buf[gc];
                            stack_len += 1;
                        }
                    }
                    break;
                }
            }
        }
    }
}

/// Checks whether two token types overlap (either identical, one is a category of the other,
/// or they share a common child token type).
pub fn areTokenTypesIntersecting(a: TokenType, b: TokenType): bool {
    if (a.tokenTypeIdx == b.tokenTypeIdx) return true;
    if (a.matchesIdx(b.tokenTypeIdx)) return true;
    if (b.matchesIdx(a.tokenTypeIdx)) return true;
    if (a.isParent && b.isParent) {
        let i: usize = 0;
        while (i < a.category_matches_len) : (i += 1) {
            if (b.matchesIdx(a.category_matches_buf[i])) return true;
        }
    }
    return false;
}

/// Collects all unique tokenTypeIdx values reachable from a slice of TokenTypes (including categories).
pub fn expandCategories(allocator: std.mem.Allocator, token_types: []const TokenType): ([]u32)! {
    let result: std.ArrayListUnmanaged(u32) = .empty;
    errdefer result.deinit(allocator);

    for (tok of token_types) {
        try appendUniqueU32(allocator, *result, tok.tokenTypeIdx);
        for (cat_idx of tok.categories()) {
            try appendUniqueU32(allocator, *result, cat_idx);
        }
    }
    return try result.toOwnedSlice(allocator);
}

/// Appends a u32 value to an ArrayListUnmanaged only if not already present.
pub fn appendUniqueU32(
    allocator: std.mem.Allocator,
    list: *std.ArrayListUnmanaged(u32),
    val: u32,
)! {
    for (existing of list.items) {
        if (existing == val) return;
    }
    try list.append(allocator, val);
}

/// Checks whether a u32 slice contains a target value.
pub fn sliceContainsU32(items: []const u32, target: u32): bool {
    for (v of items) {
        if (v == target) return true;
    }
    return false;
}

/// Case-insensitive ASCII byte comparison helper.
pub fn asciiLower(ch: u8): u8 {
    if (ch >= 'A' && ch <= 'Z') return ch + 32;
    return ch;
}

/// Case-insensitive ASCII string prefix check at `offset`.
pub fn matchesLiteralAt(text: string, offset: usize, lit: string, case_insensitive: bool): bool {
    if (lit.len == 0) return false;
    if (offset + lit.len > text.len) return false;
    if (!case_insensitive) {
        return std.mem.eql(u8, text[offset .. offset + lit.len], lit);
    }
    let i: usize = 0;
    while (i < lit.len) : (i += 1) {
        if (asciiLower(text[offset + i]) != asciiLower(lit[i])) return false;
    }
    return true;
}

/// Matches a BuiltinCharClass starting at `offset` in `text`.
/// Returns matched byte length (> 0) or null if no match.
pub fn matchBuiltinCharClass(cls: BuiltinCharClass, text: string, offset: usize): usize? {
    if (offset >= text.len) return null;
    const n = text.len;
    let pos = offset;

    switch (cls) {
        .None => return null,
        .Whitespace => {
            while (pos < n && isSpace(text[pos])) : (pos += 1) {}
            return if (pos > offset) pos - offset else null;
        },
        .HorizontalWhitespace => {
            while (pos < n && (text[pos] == ' ' || text[pos] == '\t')) : (pos += 1) {}
            return if (pos > offset) pos - offset else null;
        },
        .LineBreak => {
            if (text[pos] == '\r') {
                if (pos + 1 < n && text[pos + 1] == '\n') return 2;
                return 1;
            }
            if (text[pos] == '\n') return 1;
            return null;
        },
        .Digits => {
            while (pos < n && isDigit(text[pos])) : (pos += 1) {}
            return if (pos > offset) pos - offset else null;
        },
        .Integer => {
            if (text[pos] == '-') pos += 1;
            const digit_start = pos;
            while (pos < n && isDigit(text[pos])) : (pos += 1) {}
            return if (pos > digit_start) pos - offset else null;
        },
        .Number => {
            if (text[pos] == '-') pos += 1;
            if (pos >= n || !isDigit(text[pos])) return null;
            if (text[pos] == '0') {
                pos += 1;
            } else {
                while (pos < n && isDigit(text[pos])) : (pos += 1) {}
            }
            if (pos < n && text[pos] == '.') {
                if (pos + 1 < n && isDigit(text[pos + 1])) {
                    pos += 1;
                    while (pos < n && isDigit(text[pos])) : (pos += 1) {}
                }
            }
            if (pos < n && (text[pos] == 'e' || text[pos] == 'E')) {
                let exp_pos = pos + 1;
                if (exp_pos < n && (text[exp_pos] == '+' || text[exp_pos] == '-')) {
                    exp_pos += 1;
                }
                if (exp_pos < n && isDigit(text[exp_pos])) {
                    pos = exp_pos;
                    while (pos < n && isDigit(text[pos])) : (pos += 1) {}
                }
            }
            return pos - offset;
        },
        .Identifier => {
            const first = text[pos];
            if (!(isAlpha(first) || first == '_' || first == '$')) return null;
            pos += 1;
            while (pos < n) : (pos += 1) {
                const c = text[pos];
                if (!(isAlpha(c) || isDigit(c) || c == '_' || c == '$')) break;
            }
            return pos - offset;
        },
        .Alpha => {
            while (pos < n && isAlpha(text[pos])) : (pos += 1) {}
            return if (pos > offset) pos - offset else null;
        },
        .HexNumber => {
            if (pos + 2 >= n) return null;
            if (text[pos] != '0' || (text[pos + 1] != 'x' && text[pos + 1] != 'X')) return null;
            pos += 2;
            const hex_start = pos;
            while (pos < n && isHexDigit(text[pos])) : (pos += 1) {}
            return if (pos > hex_start) pos - offset else null;
        },
        .DoubleQuotedString => {
            if (text[pos] != '"') return null;
            pos += 1;
            while (pos < n) : (pos += 1) {
                if (text[pos] == '\\') {
                    pos += 1;
                    if (pos >= n) return null;
                } else if (text[pos] == '"') {
                    return (pos + 1) - offset;
                }
            }
            return null;
        },
        .SingleQuotedString => {
            if (text[pos] != '\'') return null;
            pos += 1;
            while (pos < n) : (pos += 1) {
                if (text[pos] == '\\') {
                    pos += 1;
                    if (pos >= n) return null;
                } else if (text[pos] == '\'') {
                    return (pos + 1) - offset;
                }
            }
            return null;
        },
        .LineCommentSlash => {
            if (pos + 1 >= n || text[pos] != '/' || text[pos + 1] != '/') return null;
            pos += 2;
            while (pos < n && text[pos] != '\n' && text[pos] != '\r') : (pos += 1) {}
            return pos - offset;
        },
        .BlockCommentSlashStar => {
            if (pos + 3 >= n || text[pos] != '/' || text[pos + 1] != '*') return null;
            pos += 2;
            while (pos + 1 < n) : (pos += 1) {
                if (text[pos] == '*' && text[pos + 1] == '/') {
                    return (pos + 2) - offset;
                }
            }
            return null;
        },
    }
}

// Source: npm/parseley@0.13.1 (https://github.com/mxxii/parseley.git, MIT) | Upstream LOC: 404 -> CP LOC: 1662 (411.4%)
// Pure CP 1:1 port of parseley (lib/parseley.mjs + lib/ast.d.mts + lib/parseley.d.mts):
// CSS selectors parser, AST, serializer, normalizer, and specificity comparator.

const std = @import("std");

/// Error set returned by `parseley` parsing and serialization functions.
pub const ParseleyError = error{
    /// Input was only partially tokenized before encountering an invalid character.
    PartialTokenization,
    /// Input did not match a valid CSS selector.
    NoMatch,
    /// Input was only partially parsed (unexpected trailing tokens).
    PartialParse,
    /// Expected opening parenthesis in `:is()`, `:where()`, or `:not()`.
    ExpectedOpenParen,
    /// Expected selector list inside `:is()`, `:where()`, or `:not()`.
    ExpectedSelectorList,
    /// Expected closing parenthesis in `:is()`, `:where()`, or `:not()`.
    ExpectedCloseParen,
    /// Value passed to `serialize` or `normalize` is not a valid AST node.
    InvalidAstNode,
};

/// Specificity as defined by the W3C Selectors specification: `[id, class, tag]`.
pub type Specificity = [3]u32;

/// Attribute value matcher operator (`=`, `~=`, `|=`, `^=`, `$=`, `*=`).
pub enum AttrMatcher {
    eq,
    includes,
    dash_match,
    prefix,
    suffix,
    substring,

    /// Return the CSS operator string for this matcher.
    pub fn asStr(): []const u8 {
        return switch (_) {
            AttrMatcher.eq => "=",
            AttrMatcher.includes => "~=",
            AttrMatcher.dash_match => "|=",
            AttrMatcher.prefix => "^=",
            AttrMatcher.suffix => "$=",
            AttrMatcher.substring => "*=",
        };
    }
}

/// Case-sensitivity modifier for attribute value selectors (`i` or `s`).
pub enum AttrModifier {
    i,
    s,

    /// Return the single-character modifier string.
    pub fn asStr(): []const u8 {
        return switch (_) {
            AttrModifier.i => "i",
            AttrModifier.s => "s",
        };
    }
}

/// Combinator connecting two compound selectors (` `, `+`, `>`, `~`, `||`).
pub enum CombinatorKind {
    descendant,
    adjacent,
    child,
    sibling,
    column,

    /// Return the CSS combinator string.
    pub fn asStr(): []const u8 {
        return switch (_) {
            CombinatorKind.descendant => " ",
            CombinatorKind.adjacent => "+",
            CombinatorKind.child => ">",
            CombinatorKind.sibling => "~",
            CombinatorKind.column => "||",
        };
    }
}

/// The `*` universal selector (`specificity: [0, 0, 0]`).
pub struct UniversalSelector {
    namespace: ([]const u8)? = null,
    specificity: Specificity = [0, 0, 0],
}

/// Tag name (type) selector (`specificity: [0, 0, 1]`).
pub struct TagSelector {
    name: []const u8,
    namespace: ([]const u8)? = null,
    specificity: Specificity = [0, 0, 1],
}

/// Class selector (`.class`, `specificity: [0, 1, 0]`).
pub struct ClassSelector {
    name: []const u8,
    specificity: Specificity = [0, 1, 0],
}

/// Id selector (`#id`, `specificity: [1, 0, 0]`).
pub struct IdSelector {
    name: []const u8,
    specificity: Specificity = [1, 0, 0],
}

/// Attribute presence selector (`[attr]`, `specificity: [0, 1, 0]`).
pub struct AttributePresenceSelector {
    name: []const u8,
    namespace: ([]const u8)? = null,
    specificity: Specificity = [0, 1, 0],
}

/// Attribute value selector (`[attr=value]`, `specificity: [0, 1, 0]`).
pub struct AttributeValueSelector {
    name: []const u8,
    namespace: ([]const u8)? = null,
    matcher: AttrMatcher,
    value: []const u8,
    modifier: AttrModifier? = null,
    specificity: Specificity = [0, 1, 0],
}

/// Non-functional pseudo-class selector (`:hover`, `specificity: [0, 1, 0]`).
pub struct PseudoClassSelector {
    name: []const u8,
    specificity: Specificity = [0, 1, 0],
}

/// Functional pseudo-class `:is(...)` selector.
pub struct IsSelector {
    name: []const u8,
    list: []CompoundSelector,
    specificity: Specificity,
}

/// Functional pseudo-class `:where(...)` selector (`specificity: [0, 0, 0]`).
pub struct WhereSelector {
    name: []const u8,
    list: []CompoundSelector,
    specificity: Specificity = [0, 0, 0],
}

/// Functional pseudo-class `:not(...)` selector.
pub struct NotSelector {
    name: []const u8,
    list: []CompoundSelector,
    specificity: Specificity,
}

/// Combinator with what is on the left side of it.
pub struct Combinator {
    combinator: CombinatorKind,
    left: *CompoundSelector,
    specificity: Specificity,
}

/// Any single condition on an element (including `Combinator` per `parseley` AST design).
pub union(enum) SimpleSelector {
    universal: UniversalSelector,
    tag: TagSelector,
    class: ClassSelector,
    id: IdSelector,
    attr_presence: AttributePresenceSelector,
    attr_value: AttributeValueSelector,
    pc: PseudoClassSelector,
    fpc_is: IsSelector,
    fpc_where: WhereSelector,
    fpc_not: NotSelector,
    combinator: Combinator,

    /// Return the specificity tuple of this simple selector.
    pub fn getSpecificity(): Specificity {
        return switch (_) {
            SimpleSelector.universal(v) => v.specificity,
            SimpleSelector.tag(v) => v.specificity,
            SimpleSelector.class(v) => v.specificity,
            SimpleSelector.id(v) => v.specificity,
            SimpleSelector.attr_presence(v) => v.specificity,
            SimpleSelector.attr_value(v) => v.specificity,
            SimpleSelector.pc(v) => v.specificity,
            SimpleSelector.fpc_is(v) => v.specificity,
            SimpleSelector.fpc_where(v) => v.specificity,
            SimpleSelector.fpc_not(v) => v.specificity,
            SimpleSelector.combinator(v) => v.specificity,
        };
    }
}

/// Compound (or complex) selector: a list of `SimpleSelector` conditions describing an element.
/// If a `Combinator` is present, it is the last entry in `list`.
pub struct CompoundSelector {
    list: []SimpleSelector,
    specificity: Specificity,
}

/// Comma-separated list of compound selectors.
pub struct ListSelector {
    list: []CompoundSelector,
}

/// Any kind of selector supported by `parseley`.
pub union(enum) Selector {
    list: ListSelector,
    compound: CompoundSelector,
    simple: SimpleSelector,
}

/// Case-folding mode for `normalize()`.
pub enum NormalizeMode {
    /// Lowercases element/attribute names and namespace prefixes (default).
    html,
    /// Preserves case for element/attribute names and namespace prefixes.
    xml,
}

const EMPTY_ATTR_LIST: [0][]const u8 = [];

/// Options controlling how `normalize()` canonicalizes a selector AST.
pub struct NormalizeOptions {
    /// Case-folding mode (`html` by default, or `xml`).
    mode: NormalizeMode = NormalizeMode.html,
    /// Attribute names whose values should be lowercased by default when no modifier is present.
    attributes_with_normalized_values: []const []const u8 = &EMPTY_ATTR_LIST,
    /// When `false` (default), missing attribute modifiers become explicit (`i` or `s`).
    allow_unspecified_case_sensitivity_for_attributes: bool = false,
}

// ============================================================================
// Specificity arithmetic & comparators
// ============================================================================

/// Sum two specificity tuples component-wise.
pub fn sumSpec(a: Specificity, b: Specificity): Specificity {
    return [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
}

/// Return the lexicographically greater of two specificity tuples.
pub fn maxSpec(a: Specificity, b: Specificity): Specificity {
    if (a[0] > b[0] || (a[0] == b[0] && (a[1] > b[1] || (a[1] == b[1] && a[2] >= b[2])))) {
        return a;
    }
    return b;
}

/// Compare two specificity tuples (`-1`, `0`, `1`).
pub fn compareSpecificity(a: Specificity, b: Specificity): i8 {
    if (a[0] != b[0]) {
        return if (a[0] < b[0]) -1 else 1;
    }
    if (a[1] != b[1]) {
        return if (a[1] < b[1]) -1 else 1;
    }
    if (a[2] < b[2]) {
        return -1;
    }
    if (a[2] > b[2]) {
        return 1;
    }
    return 0;
}

/// Compare two `SimpleSelector` nodes based on their specificity.
pub fn compareSelectors(a: SimpleSelector, b: SimpleSelector): i8 {
    return compareSpecificity(a.getSpecificity(), b.getSpecificity());
}

/// Compare two `CompoundSelector` nodes based on their specificity.
pub fn compareCompoundSelectors(a: CompoundSelector, b: CompoundSelector): i8 {
    return compareSpecificity(a.specificity, b.specificity);
}

// ============================================================================
// CSS Lexer & Unescaping
// ============================================================================

enum TokKind {
    ws,
    hash,
    ident,
    str1,
    str2,
    star,
    dot,
    comma,
    lbrack,
    rbrack,
    eq,
    gt,
    pipe,
    plus,
    tilde,
    caret,
    dollar,
    colon,
    lparen,
    rparen,
}

struct CssToken {
    kind: TokKind,
    text: []const u8,
    offset: usize,
    len: usize,
}

fn isCssWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\x0c';
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn hexVal(c: u8): u32 {
    if (c >= '0' && c <= '9') {
        return @as(u32, c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return @as(u32, c - 'a') + 10;
    }
    return @as(u32, c - 'A') + 10;
}

fn isNonAscii(c: u8): bool {
    return c >= 0x80;
}

fn matchUnicodeEscape(s: []const u8, pos: usize): usize {
    if (pos + 1 >= s.len || s[pos] != '\\' || !isHexDigit(s[pos + 1])) {
        return 0;
    }
    let j = pos + 1;
    let digits: usize = 0;
    while (j < s.len && digits < 6 && isHexDigit(s[j])) {
        j += 1;
        digits += 1;
    }
    if (j < s.len) {
        if (s[j] == '\r' && j + 1 < s.len && s[j + 1] == '\n') {
            j += 2;
        } else if (isCssWs(s[j])) {
            j += 1;
        }
    }
    return j - pos;
}

fn matchSimpleEscape(s: []const u8, pos: usize): usize {
    if (pos + 1 >= s.len || s[pos] != '\\') {
        return 0;
    }
    const c = s[pos + 1];
    if (c == '\n' || c == '\r' || c == '\x0c' || isHexDigit(c)) {
        return 0;
    }
    return 2;
}

fn matchNmStart(s: []const u8, pos: usize): usize {
    if (pos >= s.len) {
        return 0;
    }
    const c = s[pos];
    if (c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || isNonAscii(c)) {
        return 1;
    }
    const u = matchUnicodeEscape(s, pos);
    if (u > 0) {
        return u;
    }
    return matchSimpleEscape(s, pos);
}

fn matchNmChar(s: []const u8, pos: usize): usize {
    if (pos >= s.len) {
        return 0;
    }
    const c = s[pos];
    if (c == '_' || c == '-' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || isNonAscii(c)) {
        return 1;
    }
    const u = matchUnicodeEscape(s, pos);
    if (u > 0) {
        return u;
    }
    return matchSimpleEscape(s, pos);
}

fn matchIdent(s: []const u8, pos: usize): usize {
    let cur = pos;
    if (cur < s.len && s[cur] == '-') {
        cur += 1;
    }
    const first = matchNmStart(s, cur);
    if (first == 0) {
        return 0;
    }
    cur += first;
    while (cur < s.len) {
        const step = matchNmChar(s, cur);
        if (step == 0) {
            break;
        }
        cur += step;
    }
    return cur - pos;
}

fn matchHash(s: []const u8, pos: usize): usize {
    if (pos >= s.len || s[pos] != '#') {
        return 0;
    }
    let cur = pos + 1;
    const first = matchNmChar(s, cur);
    if (first == 0) {
        return 0;
    }
    cur += first;
    while (cur < s.len) {
        const step = matchNmChar(s, cur);
        if (step == 0) {
            break;
        }
        cur += step;
    }
    return cur - pos;
}

fn matchQuotedString(s: []const u8, pos: usize, quote: u8): usize {
    if (pos >= s.len || s[pos] != quote) {
        return 0;
    }
    let cur = pos + 1;
    while (cur < s.len) {
        const c = s[cur];
        if (c == quote) {
            return (cur + 1) - pos;
        }
        if (c == '\n' || c == '\r' || c == '\x0c') {
            return 0;
        }
        if (c == '\\') {
            if (cur + 1 >= s.len) {
                return 0;
            }
            if (s[cur + 1] == '\r' && cur + 2 < s.len && s[cur + 2] == '\n') {
                cur += 3;
                continue;
            }
            if (s[cur + 1] == '\n' || s[cur + 1] == '\r' || s[cur + 1] == '\x0c') {
                cur += 2;
                continue;
            }
            const u = matchUnicodeEscape(s, cur);
            if (u > 0) {
                cur += u;
                continue;
            }
            const e = matchSimpleEscape(s, cur);
            if (e > 0) {
                cur += e;
                continue;
            }
            return 0;
        }
        cur += 1;
    }
    return 0;
}

fn tokenizeSelector(allocator: std.mem.Allocator, input: []const u8): anyerror![]CssToken {
    let tokens: std.ArrayList(CssToken) = .empty;
    errdefer tokens.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        const c = input[pos];
        if (isCssWs(c)) {
            const start = pos;
            while (pos < input.len && isCssWs(input[pos])) {
                pos += 1;
            }
            try tokens.append(allocator, CssToken{
                kind: TokKind.ws,
                text: input[start..pos],
                offset: start,
                len: pos - start,
            });
            continue;
        }

        const hash_len = matchHash(input, pos);
        if (hash_len > 0) {
            try tokens.append(allocator, CssToken{
                kind: TokKind.hash,
                text: input[pos .. pos + hash_len],
                offset: pos,
                len: hash_len,
            });
            pos += hash_len;
            continue;
        }

        const ident_len = matchIdent(input, pos);
        if (ident_len > 0) {
            try tokens.append(allocator, CssToken{
                kind: TokKind.ident,
                text: input[pos .. pos + ident_len],
                offset: pos,
                len: ident_len,
            });
            pos += ident_len;
            continue;
        }

        if (c == '\'') {
            const slen = matchQuotedString(input, pos, '\'');
            if (slen == 0) {
                return ParseleyError.PartialTokenization;
            }
            try tokens.append(allocator, CssToken{
                kind: TokKind.str1,
                text: input[pos .. pos + slen],
                offset: pos,
                len: slen,
            });
            pos += slen;
            continue;
        }

        if (c == '"') {
            const slen = matchQuotedString(input, pos, '"');
            if (slen == 0) {
                return ParseleyError.PartialTokenization;
            }
            try tokens.append(allocator, CssToken{
                kind: TokKind.str2,
                text: input[pos .. pos + slen],
                offset: pos,
                len: slen,
            });
            pos += slen;
            continue;
        }

        const punct: TokKind? = switch (c) {
            '*' => TokKind.star,
            '.' => TokKind.dot,
            ',' => TokKind.comma,
            '[' => TokKind.lbrack,
            ']' => TokKind.rbrack,
            '=' => TokKind.eq,
            '>' => TokKind.gt,
            '|' => TokKind.pipe,
            '+' => TokKind.plus,
            '~' => TokKind.tilde,
            '^' => TokKind.caret,
            '$' => TokKind.dollar,
            ':' => TokKind.colon,
            '(' => TokKind.lparen,
            ')' => TokKind.rparen,
            else => null,
        };

        if (pk := punct) {
            try tokens.append(allocator, CssToken{
                kind: pk,
                text: input[pos .. pos + 1],
                offset: pos,
                len: 1,
            });
            pos += 1;
            continue;
        }

        return ParseleyError.PartialTokenization;
    }

    return tokens.toOwnedSlice(allocator);
}

/// Decode CSS escape sequences (`\hex` unicode escapes and `\char` simple escapes) into UTF-8.
pub fn unescapeCss(allocator: std.mem.Allocator, escaped: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < escaped.len) {
        const u_len = matchUnicodeEscape(escaped, pos);
        if (u_len > 0) {
            let cp: u32 = 0;
            let j = pos + 1;
            let digits: usize = 0;
            while (j < pos + u_len && digits < 6 && isHexDigit(escaped[j])) {
                cp = cp * 16 + hexVal(escaped[j]);
                j += 1;
                digits += 1;
            }
            const safe_cp: u21 = if (cp > 0x10FFFF) 0xFFFD else @as(u21, @intCast(cp));
            let buf: [4]u8 = [0, 0, 0, 0];
            const enc_len = std.unicode.utf8Encode(safe_cp, &buf) catch 0;
            if (enc_len > 0) {
                try out.appendSlice(allocator, buf[0..enc_len]);
            }
            pos += u_len;
            continue;
        }
        const e_len = matchSimpleEscape(escaped, pos);
        if (e_len > 0) {
            try out.append(allocator, escaped[pos + 1]);
            pos += e_len;
            continue;
        }
        try out.append(allocator, escaped[pos]);
        pos += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Format an error indicator line with carets under the offending token offset
/// (mirrors `prettyPrintPosition` in upstream `parseley`).
pub fn prettyPrintPosition(allocator: std.mem.Allocator, str: []const u8, offset: usize, len: usize): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (c of str) {
        if (c == '\t') {
            try out.appendSlice(allocator, "\xe2\x90\x89");
        } else if (c == '\r') {
            try out.appendSlice(allocator, "\xe2\x90\x8d");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "\xe2\x90\x8a");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '\n');

    let i: usize = 0;
    while (i < offset) {
        try out.append(allocator, ' ');
        i += 1;
    }
    const carets = if (len == 0) 1 else len;
    let k: usize = 0;
    while (k < carets) {
        try out.append(allocator, '^');
        k += 1;
    }
    return out.toOwnedSlice(allocator);
}

// ============================================================================
// Recursive-descent CSS Selector Parser
// ============================================================================

struct QualifiedName {
    name: []const u8,
    namespace: ([]const u8)?,
}

struct AttrValPart {
    value: []const u8,
    modifier: AttrModifier?,
}

struct Parser {
    allocator: std.mem.Allocator,
    tokens: []const CssToken,
    pos: usize,

    fn peek(): CssToken? {
        if (_.pos < _.tokens.len) {
            return _.tokens[_.pos];
        }
        return null;
    }

    fn peekKind(): TokKind? {
        if (tok := _.peek()) {
            return tok.kind;
        }
        return null;
    }

    fn skipWs(*_) {
        while (_.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.ws) {
            _.pos += 1;
        }
    }

    fn consumeKind(*_, k: TokKind): bool {
        if (_.pos < _.tokens.len && _.tokens[_.pos].kind == k) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn parseIdent(*_): anyerror!([]const u8)? {
        if (_.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.ident) {
            const raw = _.tokens[_.pos].text;
            _.pos += 1;
            const decoded = try unescapeCss(_.allocator, raw);
            return decoded;
        }
        return null;
    }

    fn parseString(*_): anyerror!([]const u8)? {
        if (_.pos < _.tokens.len && (_.tokens[_.pos].kind == TokKind.str1 || _.tokens[_.pos].kind == TokKind.str2)) {
            const raw = _.tokens[_.pos].text;
            _.pos += 1;
            const inner = raw[1 .. raw.len - 1];
            const decoded = try unescapeCss(_.allocator, inner);
            return decoded;
        }
        return null;
    }

    fn parseNamespace(*_): anyerror!([]const u8)? {
        const saved = _.pos;
        if (_.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.pipe) {
            // Make sure this is not `||`
            if (_.pos + 1 < _.tokens.len && _.tokens[_.pos + 1].kind == TokKind.pipe) {
                return null;
            }
            _.pos += 1;
            const empty_ns = try _.allocator.dupe(u8, "");
            return empty_ns;
        }
        if (_.pos + 1 < _.tokens.len && _.tokens[_.pos].kind == TokKind.ident && _.tokens[_.pos + 1].kind == TokKind.pipe) {
            // Make sure it's not `ident||`
            if (_.pos + 2 < _.tokens.len && _.tokens[_.pos + 2].kind == TokKind.pipe) {
                return null;
            }
            const raw = _.tokens[_.pos].text;
            _.pos += 2;
            const decoded = try unescapeCss(_.allocator, raw);
            return decoded;
        }
        _.pos = saved;
        return null;
    }

    fn parseQualifiedName(*_): anyerror!QualifiedName? {
        const saved = _.pos;
        if (ns := try _.parseNamespace()) {
            if (nm := try _.parseIdent()) {
                return QualifiedName{ name: nm, namespace: ns };
            }
            _.pos = saved;
            return null;
        }
        if (nm := try _.parseIdent()) {
            return QualifiedName{ name: nm, namespace: null };
        }
        return null;
    }

    fn parseTypeSelector(*_): anyerror!SimpleSelector? {
        const saved = _.pos;
        if (ns := try _.parseNamespace()) {
            if (_.consumeKind(TokKind.star)) {
                return SimpleSelector{ universal: UniversalSelector{ namespace: ns } };
            }
            if (nm := try _.parseIdent()) {
                return SimpleSelector{ tag: TagSelector{ name: nm, namespace: ns } };
            }
            _.pos = saved;
            return null;
        }
        if (_.consumeKind(TokKind.star)) {
            return SimpleSelector{ universal: UniversalSelector{ namespace: null } };
        }
        if (nm := try _.parseIdent()) {
            return SimpleSelector{ tag: TagSelector{ name: nm, namespace: null } };
        }
        return null;
    }

    fn parseAttrMatcher(*_): AttrMatcher? {
        if (_.consumeKind(TokKind.eq)) {
            return AttrMatcher.eq;
        }
        if (_.pos + 1 < _.tokens.len && _.tokens[_.pos + 1].kind == TokKind.eq) {
            const k = _.tokens[_.pos].kind;
            if (k == TokKind.tilde) {
                _.pos += 2;
                return AttrMatcher.includes;
            }
            if (k == TokKind.pipe) {
                _.pos += 2;
                return AttrMatcher.dash_match;
            }
            if (k == TokKind.caret) {
                _.pos += 2;
                return AttrMatcher.prefix;
            }
            if (k == TokKind.dollar) {
                _.pos += 2;
                return AttrMatcher.suffix;
            }
            if (k == TokKind.star) {
                _.pos += 2;
                return AttrMatcher.substring;
            }
        }
        return null;
    }

    fn parseAttrModifier(*_): AttrModifier? {
        if (_.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.ident) {
            const t = _.tokens[_.pos].text;
            if (std.mem.eql(u8, t, "i") || std.mem.eql(u8, t, "I")) {
                _.pos += 1;
                return AttrModifier.i;
            }
            if (std.mem.eql(u8, t, "s") || std.mem.eql(u8, t, "S")) {
                _.pos += 1;
                return AttrModifier.s;
            }
        }
        return null;
    }

    fn parseAttrValue(*_): anyerror!AttrValPart? {
        if (s := try _.parseString()) {
            const saved = _.pos;
            _.skipWs();
            const mod = _.parseAttrModifier();
            if (mod == null) {
                _.pos = saved;
            }
            return AttrValPart{ value: s, modifier: mod };
        }
        if (id := try _.parseIdent()) {
            const saved = _.pos;
            let mod: AttrModifier? = null;
            if (_.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.ws) {
                _.pos += 1;
                mod = _.parseAttrModifier();
                if (mod == null) {
                    _.pos = saved;
                }
            }
            return AttrValPart{ value: id, modifier: mod };
        }
        return null;
    }

    fn parseAttrSelector(*_): anyerror!SimpleSelector? {
        const saved = _.pos;
        if (!_.consumeKind(TokKind.lbrack)) {
            return null;
        }
        _.skipWs();
        const qn_opt = try _.parseQualifiedName();
        if (qn_opt == null) {
            _.pos = saved;
            return null;
        }
        const qn = qn_opt.?;
        _.skipWs();
        if (_.consumeKind(TokKind.rbrack)) {
            return SimpleSelector{
                attr_presence: AttributePresenceSelector{
                    name: qn.name,
                    namespace: qn.namespace,
                },
            };
        }
        const matcher_opt = _.parseAttrMatcher();
        if (matcher_opt == null) {
            _.pos = saved;
            return null;
        }
        const matcher = matcher_opt.?;
        _.skipWs();
        const val_part_opt = try _.parseAttrValue();
        if (val_part_opt == null) {
            _.pos = saved;
            return null;
        }
        const val_part = val_part_opt.?;
        _.skipWs();
        if (!_.consumeKind(TokKind.rbrack)) {
            _.pos = saved;
            return null;
        }
        return SimpleSelector{
            attr_value: AttributeValueSelector{
                name: qn.name,
                namespace: qn.namespace,
                matcher: matcher,
                value: val_part.value,
                modifier: val_part.modifier,
            },
        };
    }

    fn parsePseudoSelector(*_): anyerror!SimpleSelector? {
        const saved = _.pos;
        if (!_.consumeKind(TokKind.colon)) {
            return null;
        }
        const nm_opt = try _.parseIdent();
        if (nm_opt == null) {
            _.pos = saved;
            return null;
        }
        const nm = nm_opt.?;

        const is_fpc_is = std.ascii.eqlIgnoreCase(nm, "is");
        const is_fpc_where = std.ascii.eqlIgnoreCase(nm, "where");
        const is_fpc_not = std.ascii.eqlIgnoreCase(nm, "not");

        if (is_fpc_is || is_fpc_where || is_fpc_not) {
            if (!_.consumeKind(TokKind.lparen)) {
                return ParseleyError.ExpectedOpenParen;
            }
            _.skipWs();
            const inner_opt = try _.parseListSelector();
            if (inner_opt == null) {
                return ParseleyError.ExpectedSelectorList;
            }
            const inner = inner_opt.?;
            _.skipWs();
            if (!_.consumeKind(TokKind.rparen)) {
                return ParseleyError.ExpectedCloseParen;
            }

            let max_spec: Specificity = [0, 0, 0];
            for (comp of inner.list) {
                max_spec = maxSpec(max_spec, comp.specificity);
            }

            if (is_fpc_is) {
                return SimpleSelector{
                    fpc_is: IsSelector{
                        name: nm,
                        list: inner.list,
                        specificity: max_spec,
                    },
                };
            }
            if (is_fpc_where) {
                return SimpleSelector{
                    fpc_where: WhereSelector{
                        name: nm,
                        list: inner.list,
                        specificity: [0, 0, 0],
                    },
                };
            }
            return SimpleSelector{
                fpc_not: NotSelector{
                    name: nm,
                    list: inner.list,
                    specificity: max_spec,
                },
            };
        }

        // Plain pseudo-class must NOT be followed by '('
        if (_.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.lparen) {
            _.pos = saved;
            return null;
        }

        return SimpleSelector{
            pc: PseudoClassSelector{
                name: nm,
            },
        };
    }

    fn parseSubclassSelector(*_): anyerror!SimpleSelector? {
        if (_.pos >= _.tokens.len) {
            return null;
        }
        const k = _.tokens[_.pos].kind;
        if (k == TokKind.hash) {
            const raw = _.tokens[_.pos].text;
            _.pos += 1;
            const decoded = try unescapeCss(_.allocator, raw[1..]);
            return SimpleSelector{ id: IdSelector{ name: decoded } };
        }
        if (k == TokKind.dot) {
            const saved = _.pos;
            _.pos += 1;
            if (nm := try _.parseIdent()) {
                return SimpleSelector{ class: ClassSelector{ name: nm } };
            }
            _.pos = saved;
            return null;
        }
        if (k == TokKind.lbrack) {
            return _.parseAttrSelector();
        }
        if (k == TokKind.colon) {
            return _.parsePseudoSelector();
        }
        return null;
    }

    fn parseCompoundSelector(*_): anyerror!CompoundSelector? {
        let items: std.ArrayList(SimpleSelector) = .empty;
        errdefer items.deinit(_.allocator);

        if (ts := try _.parseTypeSelector()) {
            try items.append(_.allocator, ts);
        }

        while (true) {
            if (sub := try _.parseSubclassSelector()) {
                try items.append(_.allocator, sub);
            } else {
                break;
            }
        }

        if (items.items.len == 0) {
            items.deinit(_.allocator);
            return null;
        }

        let spec: Specificity = [0, 0, 0];
        for (it of items.items) {
            spec = sumSpec(spec, it.getSpecificity());
        }

        return CompoundSelector{
            list: try items.toOwnedSlice(_.allocator),
            specificity: spec,
        };
    }

    fn parseCombinatorSeparator(*_): CombinatorKind? {
        const saved = _.pos;
        const had_ws = _.pos < _.tokens.len && _.tokens[_.pos].kind == TokKind.ws;
        _.skipWs();

        if (_.consumeKind(TokKind.gt)) {
            _.skipWs();
            return CombinatorKind.child;
        }
        if (_.consumeKind(TokKind.plus)) {
            _.skipWs();
            return CombinatorKind.adjacent;
        }
        if (_.consumeKind(TokKind.tilde)) {
            _.skipWs();
            return CombinatorKind.sibling;
        }
        if (_.pos + 1 < _.tokens.len && _.tokens[_.pos].kind == TokKind.pipe && _.tokens[_.pos + 1].kind == TokKind.pipe) {
            _.pos += 2;
            _.skipWs();
            return CombinatorKind.column;
        }

        if (had_ws) {
            return CombinatorKind.descendant;
        }
        _.pos = saved;
        return null;
    }

    fn parseComplexSelector(*_): anyerror!CompoundSelector? {
        const left_opt = try _.parseCompoundSelector();
        if (left_opt == null) {
            return null;
        }
        let left = left_opt.?;

        while (true) {
            const saved = _.pos;
            const comb_opt = _.parseCombinatorSeparator();
            if (comb_opt == null) {
                break;
            }
            const comb = comb_opt.?;
            const right_opt = try _.parseCompoundSelector();
            if (right_opt == null) {
                _.pos = saved;
                break;
            }
            const right = right_opt.?;

            let left_ptr = try _.allocator.create(CompoundSelector);
            left_ptr.* = left;

            const comb_node = SimpleSelector{
                combinator: Combinator{
                    combinator: comb,
                    left: left_ptr,
                    specificity: left.specificity,
                },
            };

            let merged = try _.allocator.alloc(SimpleSelector, right.list.len + 1);
            let idx: usize = 0;
            while (idx < right.list.len) {
                merged[idx] = right.list[idx];
                idx += 1;
            }
            merged[right.list.len] = comb_node;
            _.allocator.free(right.list);

            left = CompoundSelector{
                list: merged,
                specificity: sumSpec(left.specificity, right.specificity),
            };
        }

        return left;
    }

    fn parseListSelector(*_): anyerror!ListSelector? {
        let items: std.ArrayList(CompoundSelector) = .empty;
        errdefer items.deinit(_.allocator);

        const first_opt = try _.parseComplexSelector();
        if (first_opt == null) {
            items.deinit(_.allocator);
            return null;
        }
        try items.append(_.allocator, first_opt.?);

        while (true) {
            const saved = _.pos;
            _.skipWs();
            if (!_.consumeKind(TokKind.comma)) {
                _.pos = saved;
                break;
            }
            _.skipWs();
            const next_opt = try _.parseComplexSelector();
            if (next_opt == null) {
                _.pos = saved;
                break;
            }
            try items.append(_.allocator, next_opt.?);
        }

        return ListSelector{
            list: try items.toOwnedSlice(_.allocator),
        };
    }
}

/// Parse a CSS selector string (supports comma-separated selector lists) into a `ListSelector`.
pub fn parse(allocator: std.mem.Allocator, str: []const u8): anyerror!ListSelector {
    const tokens = try tokenizeSelector(allocator, str);
    defer allocator.free(tokens);

    let parser = Parser{
        allocator: allocator,
        tokens: tokens,
        pos: 0,
    };

    parser.skipWs();
    const res_opt = try parser.parseListSelector();
    if (res_opt == null) {
        return ParseleyError.NoMatch;
    }
    const res = res_opt.?;
    parser.skipWs();

    if (parser.pos < tokens.len) {
        return ParseleyError.PartialParse;
    }
    return res;
}

/// Parse a single CSS selector string (no commas) into a `CompoundSelector`.
pub fn parse1(allocator: std.mem.Allocator, str: []const u8): anyerror!CompoundSelector {
    const tokens = try tokenizeSelector(allocator, str);
    defer allocator.free(tokens);

    let parser = Parser{
        allocator: allocator,
        tokens: tokens,
        pos: 0,
    };

    parser.skipWs();
    const res_opt = try parser.parseComplexSelector();
    if (res_opt == null) {
        return ParseleyError.NoMatch;
    }
    const res = res_opt.?;
    parser.skipWs();

    if (parser.pos < tokens.len) {
        return ParseleyError.PartialParse;
    }
    return res;
}

// ============================================================================
// Serializer (1:1 port of serialize, _serNs, _codePoint, _serIdent, _serStr)
// ============================================================================

fn appendCodePointEscape(allocator: std.mem.Allocator, out: *std.ArrayList(u8), byte_val: u8): anyerror!usize {
    const formatted = try std.fmt.allocPrint(allocator, "\\{x} ", .{byte_val});
    defer allocator.free(formatted);
    try out.appendSlice(allocator, formatted);
    return formatted.len;
}

fn serIdent(allocator: std.mem.Allocator, str: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < str.len) {
        const c = str[i];
        if (i == 0 && c >= '0' && c <= '9') {
            * = try appendCodePointEscape(allocator, &out, c);
            i += 1;
            continue;
        }
        if (i == 0 && c == '-' && str.len == 1) {
            try out.appendSlice(allocator, "\\-");
            i += 1;
            continue;
        }
        if (i == 0 && c == '-' && str.len > 1 && str[1] >= '0' && str[1] <= '9') {
            try out.append(allocator, '-');
            * = try appendCodePointEscape(allocator, &out, str[1]);
            i += 2;
            continue;
        }
        if (c == 0) {
            try out.appendSlice(allocator, "\xef\xbf\xbd");
            i += 1;
            continue;
        }
        if ((c >= 0x01 && c <= 0x1f) || c == 0x7f) {
            * = try appendCodePointEscape(allocator, &out, c);
            i += 1;
            continue;
        }
        const is_safe = c == '-' || c == '_' || (c >= '0' && c <= '9') ||
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80;
        if (is_safe) {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '\\');
            try out.append(allocator, c);
        }
        i += 1;
    }

    return out.toOwnedSlice(allocator);
}

fn serStr(allocator: std.mem.Allocator, str: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (c of str) {
        if (c == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (c == 0) {
            try out.appendSlice(allocator, "\xef\xbf\xbd");
        } else if ((c >= 0x01 && c <= 0x1f) || c == 0x7f) {
            * = try appendCodePointEscape(allocator, &out, c);
        } else {
            try out.append(allocator, c);
        }
    }

    return out.toOwnedSlice(allocator);
}

fn serNs(allocator: std.mem.Allocator, ns_opt: ([]const u8)?): anyerror![]u8 {
    if (ns := ns_opt) {
        const escaped = try serIdent(allocator, ns);
        defer allocator.free(escaped);
        return std.fmt.allocPrint(allocator, "{s}|", .{escaped});
    }
    return allocator.dupe(u8, "");
}

/// Serialize a `SimpleSelector` AST node back to a CSS selector string.
pub fn serializeSimple(allocator: std.mem.Allocator, node: SimpleSelector): anyerror![]u8 {
    switch (node) {
        SimpleSelector.universal(u) => {
            const ns = try serNs(allocator, u.namespace);
            defer allocator.free(ns);
            return std.fmt.allocPrint(allocator, "{s}*", .{ns});
        },
        SimpleSelector.tag(t) => {
            const ns = try serNs(allocator, t.namespace);
            defer allocator.free(ns);
            const nm = try serIdent(allocator, t.name);
            defer allocator.free(nm);
            return std.fmt.allocPrint(allocator, "{s}{s}", .{ ns, nm });
        },
        SimpleSelector.class(c) => {
            const nm = try serIdent(allocator, c.name);
            defer allocator.free(nm);
            return std.fmt.allocPrint(allocator, ".{s}", .{nm});
        },
        SimpleSelector.id(id_node) => {
            const nm = try serIdent(allocator, id_node.name);
            defer allocator.free(nm);
            return std.fmt.allocPrint(allocator, "#{s}", .{nm});
        },
        SimpleSelector.attr_presence(a) => {
            const ns = try serNs(allocator, a.namespace);
            defer allocator.free(ns);
            const nm = try serIdent(allocator, a.name);
            defer allocator.free(nm);
            return std.fmt.allocPrint(allocator, "[{s}{s}]", .{ ns, nm });
        },
        SimpleSelector.attr_value(a) => {
            const ns = try serNs(allocator, a.namespace);
            defer allocator.free(ns);
            const nm = try serIdent(allocator, a.name);
            defer allocator.free(nm);
            const val = try serStr(allocator, a.value);
            defer allocator.free(val);
            const mod_s: []const u8 = if (m := a.modifier) m.asStr() else "";
            return std.fmt.allocPrint(allocator, "[{s}{s}{s}\"{s}\"{s}]", .{
                ns, nm, a.matcher.asStr(), val, mod_s,
            });
        },
        SimpleSelector.pc(p) => {
            const nm = try serIdent(allocator, p.name);
            defer allocator.free(nm);
            return std.fmt.allocPrint(allocator, ":{s}", .{nm});
        },
        SimpleSelector.fpc_is(f) => {
            return serializeFpc(allocator, f.name, f.list);
        },
        SimpleSelector.fpc_where(f) => {
            return serializeFpc(allocator, f.name, f.list);
        },
        SimpleSelector.fpc_not(f) => {
            return serializeFpc(allocator, f.name, f.list);
        },
        SimpleSelector.combinator(comb) => {
            const left_s = try serializeCompound(allocator, comb.left.*);
            defer allocator.free(left_s);
            return std.fmt.allocPrint(allocator, "{s}{s}", .{ left_s, comb.combinator.asStr() });
        },
    }
}

fn serializeFpc(allocator: std.mem.Allocator, name: []const u8, list: []const CompoundSelector): anyerror![]u8 {
    const nm = try serIdent(allocator, name);
    defer allocator.free(nm);

    let inner: std.ArrayList(u8) = .empty;
    defer inner.deinit(allocator);

    let idx: usize = 0;
    while (idx < list.len) {
        if (idx > 0) {
            try inner.append(allocator, ',');
        }
        const s = try serializeCompound(allocator, list[idx]);
        defer allocator.free(s);
        try inner.appendSlice(allocator, s);
        idx += 1;
    }

    return std.fmt.allocPrint(allocator, ":{s}({s})", .{ nm, inner.items });
}

/// Serialize a `CompoundSelector` AST node back to a CSS selector string.
pub fn serializeCompound(allocator: std.mem.Allocator, comp: CompoundSelector): anyerror![]u8 {
    let acc = try allocator.dupe(u8, "");
    errdefer allocator.free(acc);

    for (node of comp.list) {
        const part = try serializeSimple(allocator, node);
        defer allocator.free(part);

        let next: []u8 = undefined;
        switch (node) {
            SimpleSelector.combinator(_) => {
                next = try std.fmt.allocPrint(allocator, "{s}{s}", .{ part, acc });
            },
            else => {
                next = try std.fmt.allocPrint(allocator, "{s}{s}", .{ acc, part });
            },
        }
        allocator.free(acc);
        acc = next;
    }

    return acc;
}

/// Serialize a `ListSelector` AST node back to a CSS selector string.
pub fn serializeList(allocator: std.mem.Allocator, list_sel: ListSelector): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let idx: usize = 0;
    while (idx < list_sel.list.len) {
        if (idx > 0) {
            try out.append(allocator, ',');
        }
        const part = try serializeCompound(allocator, list_sel.list[idx]);
        defer allocator.free(part);
        try out.appendSlice(allocator, part);
        idx += 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Convert any `Selector` AST node back to a CSS selector string.
pub fn serialize(allocator: std.mem.Allocator, selector: Selector): anyerror![]u8 {
    return switch (selector) {
        Selector.list(l) => serializeList(allocator, l),
        Selector.compound(c) => serializeCompound(allocator, c),
        Selector.simple(s) => serializeSimple(allocator, s),
    };
}

// ============================================================================
// Normalizer (1:1 port of normalize, _getSelectorPriority, _compareSelectorPriority)
// ============================================================================

fn allocLower(allocator: std.mem.Allocator, s: []const u8): anyerror![]u8 {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) {
        out[i] = std.ascii.toLower(s[i]);
        i += 1;
    }
    return out;
}

fn containsAttrIgnoreCase(list: []const []const u8, target: []const u8): bool {
    for (item of list) {
        if (std.ascii.eqlIgnoreCase(item, target)) {
            return true;
        }
    }
    return false;
}

fn selectorPriorityRank(node: SimpleSelector): u8 {
    return switch (node) {
        SimpleSelector.universal(_) => 1,
        SimpleSelector.tag(_) => 1,
        SimpleSelector.id(_) => 2,
        SimpleSelector.class(_) => 3,
        SimpleSelector.attr_presence(_) => 4,
        SimpleSelector.attr_value(_) => 5,
        SimpleSelector.pc(_) => 6,
        SimpleSelector.fpc_is(_) => 7,
        SimpleSelector.fpc_where(_) => 7,
        SimpleSelector.fpc_not(_) => 7,
        SimpleSelector.combinator(_) => 15,
    };
}

fn selectorPriorityKey(allocator: std.mem.Allocator, node: SimpleSelector): anyerror!([]u8)? {
    return switch (node) {
        SimpleSelector.universal(_) => null,
        SimpleSelector.tag(_) => null,
        SimpleSelector.id(_) => null,
        SimpleSelector.class(c) => try allocator.dupe(u8, c.name),
        SimpleSelector.pc(p) => try allocator.dupe(u8, p.name),
        else => try serializeSimple(allocator, node),
    };
}

fn compareSimplePriority(allocator: std.mem.Allocator, a: SimpleSelector, b: SimpleSelector): anyerror!bool {
    const ra = selectorPriorityRank(a);
    const rb = selectorPriorityRank(b);
    if (ra != rb) {
        return ra < rb;
    }
    const ka = try selectorPriorityKey(allocator, a);
    defer {
        if (ka != null) allocator.free(ka.?);
    }
    const kb = try selectorPriorityKey(allocator, b);
    defer {
        if (kb != null) allocator.free(kb.?);
    }
    if (ka == null && kb == null) {
        return false;
    }
    if (ka == null) {
        return true;
    }
    if (kb == null) {
        return false;
    }
    return std.mem.lessThan(u8, ka.?, kb.?);
}

fn sortCompoundSlice(allocator: std.mem.Allocator, items: []CompoundSelector): anyerror!usize {
    let i: usize = 1;
    while (i < items.len) {
        const key_item = items[i];
        const key_ser = try serializeCompound(allocator, key_item);
        defer allocator.free(key_ser);

        let j = i;
        while (j > 0) {
            const prev_ser = try serializeCompound(allocator, items[j - 1]);
            const less = std.mem.lessThan(u8, key_ser, prev_ser);
            allocator.free(prev_ser);
            if (!less) {
                break;
            }
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key_item;
        i += 1;
    }
    return items.len;
}

fn sortSimpleSlice(allocator: std.mem.Allocator, items: []SimpleSelector): anyerror!usize {
    let i: usize = 1;
    while (i < items.len) {
        const key_item = items[i];
        let j = i;
        while (j > 0) {
            const less = try compareSimplePriority(allocator, key_item, items[j - 1]);
            if (!less) {
                break;
            }
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key_item;
        i += 1;
    }
    return items.len;
}

fn normalizeSimple(allocator: std.mem.Allocator, node: *SimpleSelector, options: NormalizeOptions): anyerror!bool {
    const is_html = options.mode == NormalizeMode.html;
    switch (node.*) {
        SimpleSelector.universal(u) => {
            if (is_html) {
                if (ns := u.namespace) {
                    node.*.universal.namespace = try allocLower(allocator, ns);
                }
            }
        },
        SimpleSelector.tag(t) => {
            if (is_html) {
                node.*.tag.name = try allocLower(allocator, t.name);
                if (ns := t.namespace) {
                    node.*.tag.namespace = try allocLower(allocator, ns);
                }
            }
        },
        SimpleSelector.attr_presence(a) => {
            if (is_html) {
                node.*.attr_presence.name = try allocLower(allocator, a.name);
                if (ns := a.namespace) {
                    node.*.attr_presence.namespace = try allocLower(allocator, ns);
                }
            }
        },
        SimpleSelector.attr_value(a) => {
            if (is_html) {
                node.*.attr_value.name = try allocLower(allocator, a.name);
                if (ns := a.namespace) {
                    node.*.attr_value.namespace = try allocLower(allocator, ns);
                }
            }
            const is_ci = (a.modifier != null && a.modifier.? == AttrModifier.i) ||
                (a.modifier == null && containsAttrIgnoreCase(options.attributes_with_normalized_values, a.name));
            if (is_ci) {
                node.*.attr_value.value = try allocLower(allocator, a.value);
            }
            if (!options.allow_unspecified_case_sensitivity_for_attributes && a.modifier == null) {
                node.*.attr_value.modifier = if (is_ci) AttrModifier.i else AttrModifier.s;
            }
        },
        SimpleSelector.pc(p) => {
            node.*.pc.name = try allocLower(allocator, p.name);
        },
        SimpleSelector.fpc_is(f) => {
            node.*.fpc_is.name = try allocLower(allocator, f.name);
            let idx: usize = 0;
            while (idx < node.*.fpc_is.list.len) {
                * = try normalizeCompound(allocator, &node.*.fpc_is.list[idx], options);
                idx += 1;
            }
            * = try sortCompoundSlice(allocator, node.*.fpc_is.list);
        },
        SimpleSelector.fpc_where(f) => {
            node.*.fpc_where.name = try allocLower(allocator, f.name);
            let idx: usize = 0;
            while (idx < node.*.fpc_where.list.len) {
                * = try normalizeCompound(allocator, &node.*.fpc_where.list[idx], options);
                idx += 1;
            }
            * = try sortCompoundSlice(allocator, node.*.fpc_where.list);
        },
        SimpleSelector.fpc_not(f) => {
            node.*.fpc_not.name = try allocLower(allocator, f.name);
            let idx: usize = 0;
            while (idx < node.*.fpc_not.list.len) {
                * = try normalizeCompound(allocator, &node.*.fpc_not.list[idx], options);
                idx += 1;
            }
            * = try sortCompoundSlice(allocator, node.*.fpc_not.list);
        },
        SimpleSelector.combinator(comb) => {
            * = try normalizeCompound(allocator, comb.left, options);
        },
        else => {},
    }
    return true;
}

fn normalizeCompound(allocator: std.mem.Allocator, comp: *CompoundSelector, options: NormalizeOptions): anyerror!bool {
    let idx: usize = 0;
    while (idx < comp.list.len) {
        * = try normalizeSimple(allocator, &comp.list[idx], options);
        idx += 1;
    }
    * = try sortSimpleSlice(allocator, comp.list);
    return true;
}

/// Canonicalize a `Selector` AST **in place** for consistent comparison and `serialize()` output.
/// Returns `selector` for fluent chaining (mirrors upstream `normalize(selector, options)`).
pub fn normalize(allocator: std.mem.Allocator, selector: *Selector, options: NormalizeOptions): anyerror!*Selector {
    switch (selector.*) {
        Selector.list(_) => {
            let idx: usize = 0;
            while (idx < selector.*.list.list.len) {
                * = try normalizeCompound(allocator, &selector.*.list.list[idx], options);
                idx += 1;
            }
            * = try sortCompoundSlice(allocator, selector.*.list.list);
        },
        Selector.compound(_) => {
            * = try normalizeCompound(allocator, &selector.*.compound, options);
        },
        Selector.simple(_) => {
            * = try normalizeSimple(allocator, &selector.*.simple, options);
        },
    }
    return selector;
}

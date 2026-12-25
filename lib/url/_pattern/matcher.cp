// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// lib/url/_pattern/matcher.cp — WHATWG URLPattern §4.3-§4.4 parser, pattern string generator, regex engine & backtracking matcher.

const std = @import("std");
import { OwnedBytes } from "../../col/raiiContainers.cp";
import {
    MAX_GROUPS,
    URLPatternGroup,
    URLPatternComponentResult,
    upToLower,
    upEq,
    upIsAlpha,
    upIsDigit,
    upIsWord,
    upIsSpace,
    decodeUtf8,
    isUnicodeIdContinue,
} from "./types.cp";
import {
    escapePatternString,
    canonicalizeProtocol,
    canonicalizeUsername,
    canonicalizePassword,
    canonicalizeHostname,
    canonicalizeIPv6Hostname,
    canonicalizePort,
    canonicalizePathname,
    canonicalizeOpaquePathname,
    canonicalizeSearch,
    canonicalizeHash,
} from "./canonicalize.cp";
import {
    Token,
    TokenKind,
    TokenizePolicy,
    tokenize,
} from "./tokenizer.cp";

pub const MAX_PARTS: usize = 64;
const MAX_REGEX_ENDS: usize = 128;
const MAX_REGEX_STEPS: usize = 8000;

const NUM_GROUP_NAMES: [32]string = [
    "0", "1", "2", "3", "4", "5", "6", "7",
    "8", "9", "10", "11", "12", "13", "14", "15",
    "16", "17", "18", "19", "20", "21", "22", "23",
    "24", "25", "26", "27", "28", "29", "30", "31",
];

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EncodingKind {
    None,
    Protocol,
    Username,
    Password,
    Hostname,
    IPv6Hostname,
    Port,
    Pathname,
    OpaquePathname,
    Search,
    Hash,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PartKind {
    FixedText,
    SegmentWildcard,
    FullWildcard,
    Regexp,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PartModifier {
    None,
    Optional,
    ZeroOrMore,
    OneOrMore,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PatternPart {
    pub kind: PartKind,
    pub modifier: PartModifier,
    pub name: string,
    pub prefix: string,
    pub value: string,
    pub suffix: string,
}

fn emptyPart(): PatternPart {
    return PatternPart{
        kind: PartKind.FixedText,
        modifier: PartModifier.None,
        name: "",
        prefix: "",
        value: "",
        suffix: "",
    };
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CompiledComponent {
    pub raw: string,
    pub pattern_string: string,
    pub delimiter: u8,
    pub ignore_case: bool,
    pub has_regexp_groups: bool,
    pub parts: [MAX_PARTS]PatternPart,
    pub part_count: usize,
    pub ok: bool,
}

fn failCompiled(raw: string, delim: u8, ic: bool): CompiledComponent {
    return CompiledComponent{
        raw: raw,
        pattern_string: raw,
        delimiter: delim,
        ignore_case: ic,
        has_regexp_groups: false,
        parts: [emptyPart(); MAX_PARTS],
        part_count: 0,
        ok: false,
    };
}

fn charEq(a: u8, b: u8, ignore_case: bool): bool {
    if (ignore_case) return upToLower(a) == upToLower(b);
    return a == b;
}

fn delimSlice(d: u8): string {
    if (d == '/') return "/";
    if (d == '.') return ".";
    return "";
}

fn segmentWildcardRegexp(d: u8): string {
    if (d == '/') return "[^\\/]+?";
    if (d == '.') return "[^\\.]+?";
    return "[^]+?";
}

fn applyEncoding(enc: EncodingKind, val: string): string? {
    if (val.len == 0) return "";
    if (enc == EncodingKind.None) return val;
    if (enc == EncodingKind.Protocol) return canonicalizeProtocol(val);
    if (enc == EncodingKind.Username) return canonicalizeUsername(val);
    if (enc == EncodingKind.Password) return canonicalizePassword(val);
    if (enc == EncodingKind.Hostname) return canonicalizeHostname(val);
    if (enc == EncodingKind.IPv6Hostname) return canonicalizeIPv6Hostname(val);
    if (enc == EncodingKind.Port) return canonicalizePort(val, "");
    if (enc == EncodingKind.Pathname) return canonicalizePathname(val);
    if (enc == EncodingKind.OpaquePathname) return canonicalizeOpaquePathname(val);
    if (enc == EncodingKind.Search) return canonicalizeSearch(val);
    if (enc == EncodingKind.Hash) return canonicalizeHash(val);
    return val;
}

fn modifierFromToken(tok: Token?): PartModifier {
    if (tok == null) return PartModifier.None;
    const t = tok.?;
    if (t.kind == TokenKind.Asterisk) return PartModifier.ZeroOrMore;
    if (t.kind == TokenKind.OtherModifier) {
        if (t.value.len > 0 && t.value[0] == '?') return PartModifier.Optional;
        if (t.value.len > 0 && t.value[0] == '+') return PartModifier.OneOrMore;
    }
    return PartModifier.None;
}

fn modifierString(m: PartModifier): string {
    if (m == PartModifier.Optional) return "?";
    if (m == PartModifier.ZeroOrMore) return "*";
    if (m == PartModifier.OneOrMore) return "+";
    return "";
}

fn isNumericGroupName(name: string): bool {
    return name.len > 0 && upIsDigit(name[0]);
}

fn hasDuplicateGroupName(parts: []const PatternPart, count: usize): bool {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const nm = parts[i].name;
        if (nm.len == 0) continue;
        let j: usize = i + 1;
        while (j < count) : (j += 1) {
            if (upEq(parts[j].name, nm)) return true;
        }
    }
    return false;
}

// ============================================================================
// WHATWG URLPattern §4.3 "parse a pattern string"
// ============================================================================

struct PatternParserState {
    tokens: []const Token,
    index: usize,
    delimiter: u8,
    enc: EncodingKind,
    pending_fixed: OwnedBytes,
    parts: [MAX_PARTS]PatternPart,
    part_count: usize,
    next_num_group: usize,
    has_regexp: bool,
}

fn pTryConsume(p: *PatternParserState, kind: TokenKind): Token? {
    if (p.index >= p.tokens.len) return null;
    if (p.tokens[p.index].kind != kind) return null;
    const tok = p.tokens[p.index];
    p.index += 1;
    return tok;
}

fn pTryConsumeModifier(p: *PatternParserState): Token? {
    if (t := pTryConsume(p, TokenKind.OtherModifier)) return t;
    return pTryConsume(p, TokenKind.Asterisk);
}

fn pTryConsumeRegexpOrWildcard(p: *PatternParserState, name_tok: Token?): Token? {
    if (t := pTryConsume(p, TokenKind.Regexp)) return t;
    if (name_tok != null) return null;
    return pTryConsume(p, TokenKind.Asterisk);
}

fn pConsumeText(p: *PatternParserState): string? {
    let buf = OwnedBytes.init(std.heap.page_allocator);
    while (true) {
        if (t := pTryConsume(p, TokenKind.Char)) {
            buf.appendSlice(t.value) catch return null;
            continue;
        }
        if (t := pTryConsume(p, TokenKind.EscapedChar)) {
            buf.appendSlice(t.value) catch return null;
            continue;
        }
        break;
    }
    if (buf.length() == 0) return "";
    return buf.toOwnedSlice() catch return null;
}

fn pFlushPendingFixed(p: *PatternParserState): bool {
    if (p.pending_fixed.length() == 0) return true;
    const raw = p.pending_fixed.toOwnedSlice() catch return false;
    p.pending_fixed = OwnedBytes.init(std.heap.page_allocator);
    const enc_val = applyEncoding(p.enc, raw) ?? return false;
    if (enc_val.len == 0) return true;
    if (p.part_count >= MAX_PARTS) return false;
    p.parts[p.part_count] = PatternPart{
        kind: PartKind.FixedText,
        modifier: PartModifier.None,
        name: "",
        prefix: "",
        value: enc_val,
        suffix: "",
    };
    p.part_count += 1;
    return true;
}

fn pAddPart(
    p: *PatternParserState,
    prefix: string,
    name_tok: Token?,
    re_or_wild: Token?,
    suffix: string,
    mod_tok: Token?,
): bool {
    const mod = modifierFromToken(mod_tok);

    // Pure fixed-text group `{foo}` with no modifier merges into pending_fixed
    if (name_tok == null && re_or_wild == null && mod == PartModifier.None) {
        if (prefix.len > 0) {
            p.pending_fixed.appendSlice(prefix) catch return false;
        }
        if (suffix.len > 0) {
            p.pending_fixed.appendSlice(suffix) catch return false;
        }
        return true;
    }

    if (!pFlushPendingFixed(p)) return false;

    // Fixed-text group with modifier (`{/bar}?`, `{/bar}+`, `{/bar}*`) or empty `{}?`
    if (name_tok == null && re_or_wild == null) {
        if (prefix.len == 0) return true;
        const enc_val = applyEncoding(p.enc, prefix) ?? return false;
        if (enc_val.len == 0) return true;
        if (p.part_count >= MAX_PARTS) return false;
        p.parts[p.part_count] = PatternPart{
            kind: PartKind.FixedText,
            modifier: mod,
            name: "",
            prefix: "",
            value: enc_val,
            suffix: "",
        };
        p.part_count += 1;
        return true;
    }

    const enc_prefix = applyEncoding(p.enc, prefix) ?? return false;
    const enc_suffix = applyEncoding(p.enc, suffix) ?? return false;

    let kind = PartKind.SegmentWildcard;
    let re_val: string = "";
    if (rw := re_or_wild) {
        if (rw.kind == TokenKind.Asterisk) {
            kind = PartKind.FullWildcard;
        } else {
            const seg_re = segmentWildcardRegexp(p.delimiter);
            if (upEq(rw.value, seg_re)) {
                kind = PartKind.SegmentWildcard;
            } else if (upEq(rw.value, ".*")) {
                kind = PartKind.FullWildcard;
            } else {
                kind = PartKind.Regexp;
                re_val = rw.value;
                p.has_regexp = true;
            }
        }
    }

    let gname: string = "";
    if (nt := name_tok) {
        gname = nt.value;
    } else {
        gname = if (p.next_num_group < NUM_GROUP_NAMES.len) NUM_GROUP_NAMES[p.next_num_group] else "31";
        p.next_num_group += 1;
    }

    if (p.part_count >= MAX_PARTS) return false;
    p.parts[p.part_count] = PatternPart{
        kind: kind,
        modifier: mod,
        name: gname,
        prefix: enc_prefix,
        value: re_val,
        suffix: enc_suffix,
    };
    p.part_count += 1;
    return true;
}

// ============================================================================
// WHATWG URLPattern §4.4 "generate a pattern string from a part list"
// ============================================================================

fn partOutputsLeadingParen(part: PatternPart, prev: PatternPart?, delimiter: u8): bool {
    if (part.kind == PartKind.FixedText) return false;
    const custom_name = !isNumericGroupName(part.name);
    if (custom_name) return false;
    const pref_str = delimSlice(delimiter);
    const needs_grp = part.suffix.len > 0 || (part.prefix.len > 0 && !upEq(part.prefix, pref_str));
    if (needs_grp || part.prefix.len > 0) return false;
    if (part.kind == PartKind.Regexp) return true;
    if (part.kind == PartKind.SegmentWildcard) return true;
    // FullWildcard outputs `(.*)` when prev is a non-FixedText part with modifier == None
    if (part.kind == PartKind.FullWildcard) {
        if (pv := prev) {
            if (pv.kind != PartKind.FixedText && pv.modifier == PartModifier.None) return true;
        }
    }
    return false;
}

fn generatePatternString(parts: []const PatternPart, count: usize, delimiter: u8): string {
    let out = OwnedBytes.init(std.heap.page_allocator);
    const pref_str = delimSlice(delimiter);
    const seg_re = segmentWildcardRegexp(delimiter);

    let i: usize = 0;
    while (i < count) : (i += 1) {
        const part = parts[i];
        const prev: PatternPart? = if (i > 0) parts[i - 1] else null;
        const next: PatternPart? = if (i + 1 < count) parts[i + 1] else null;

        if (part.kind == PartKind.FixedText) {
            if (part.modifier == PartModifier.None) {
                out.appendSlice(escapePatternString(part.value)) catch return "";
            } else {
                out.appendByte('{') catch return "";
                out.appendSlice(escapePatternString(part.value)) catch return "";
                out.appendByte('}') catch return "";
                out.appendSlice(modifierString(part.modifier)) catch return "";
            }
            continue;
        }

        const custom_name = !isNumericGroupName(part.name);
        let needs_grouping = part.suffix.len > 0 || (part.prefix.len > 0 && !upEq(part.prefix, pref_str));

        // If `:name` (no modifier) is followed by FixedText starting with an identifier continue char,
        // or by an unnamed `(...)` / `(.*)` part, wrap in `{...}` so re-parsing stays unambiguous.
        if (!needs_grouping && custom_name && part.kind == PartKind.SegmentWildcard && part.modifier == PartModifier.None) {
            if (nx := next) {
                if (nx.kind == PartKind.FixedText && nx.value.len > 0) {
                    const u8dec = decodeUtf8(nx.value, 0);
                    if (u8dec.len > 0 && isUnicodeIdContinue(u8dec.cp)) {
                        needs_grouping = true;
                    }
                } else if (partOutputsLeadingParen(nx, part, delimiter)) {
                    needs_grouping = true;
                }
            }
        }

        // If this part has NO prefix, and the previous part is a FixedText ending with the implicit prefix char,
        // wrap in `{...}` so re-parsing does not steal the trailing delimiter as an implicit prefix.
        if (!needs_grouping && part.prefix.len == 0 && delimiter != 0) {
            if (pv := prev) {
                if (pv.kind == PartKind.FixedText && pv.value.len > 0 && pv.value[pv.value.len - 1] == delimiter) {
                    needs_grouping = true;
                }
            }
        }

        if (needs_grouping) {
            out.appendByte('{') catch return "";
        }

        out.appendSlice(escapePatternString(part.prefix)) catch return "";

        if (custom_name) {
            out.appendByte(':') catch return "";
            out.appendSlice(part.name) catch return "";
        }

        if (part.kind == PartKind.Regexp) {
            out.appendByte('(') catch return "";
            out.appendSlice(part.value) catch return "";
            out.appendByte(')') catch return "";
        } else if (part.kind == PartKind.SegmentWildcard) {
            if (!custom_name) {
                out.appendByte('(') catch return "";
                out.appendSlice(seg_re) catch return "";
                out.appendByte(')') catch return "";
            }
        } else if (part.kind == PartKind.FullWildcard) {
            const can_star = !custom_name && (
                prev == null ||
                prev.?.kind == PartKind.FixedText ||
                prev.?.modifier != PartModifier.None ||
                needs_grouping ||
                part.prefix.len > 0
            );
            if (can_star) {
                out.appendByte('*') catch return "";
            } else {
                out.appendSlice("(.*)") catch return "";
            }
        }

        // If `:name` has a suffix starting with an ident-continue char, escape its first code point
        if (part.kind == PartKind.SegmentWildcard && custom_name && part.suffix.len > 0) {
            const u8dec = decodeUtf8(part.suffix, 0);
            if (u8dec.len > 0 && isUnicodeIdContinue(u8dec.cp)) {
                out.appendByte('\\') catch return "";
            }
        }

        out.appendSlice(escapePatternString(part.suffix)) catch return "";

        if (needs_grouping) {
            out.appendByte('}') catch return "";
        }

        out.appendSlice(modifierString(part.modifier)) catch return "";
    }

    return out.toOwnedSlice() catch return "";
}

/// Compile a single URLPattern component pattern string with the specified WHATWG encoding callback.
pub fn compileComponentWithEncoding(
    pattern: string,
    delimiter: u8,
    ignore_case: bool,
    enc: EncodingKind,
): CompiledComponent {
    let comp = failCompiled(pattern, delimiter, ignore_case);
    const tlist = tokenize(pattern, TokenizePolicy.Strict);
    if (!tlist.ok) return comp;

    let p = PatternParserState{
        tokens: tlist.tokens[0..tlist.count],
        index: 0,
        delimiter: delimiter,
        enc: enc,
        pending_fixed: OwnedBytes.init(std.heap.page_allocator),
        parts: [emptyPart(); MAX_PARTS],
        part_count: 0,
        next_num_group: 0,
        has_regexp: false,
    };

    const pref_str = delimSlice(delimiter);

    while (p.index < p.tokens.len) {
        const char_tok = pTryConsume(&p, TokenKind.Char);
        const name_tok = pTryConsume(&p, TokenKind.Name);
        const re_or_wild = pTryConsumeRegexpOrWildcard(&p, name_tok);

        if (name_tok != null || re_or_wild != null) {
            let prefix: string = if (ct := char_tok) ct.value else "";
            if (prefix.len > 0 && (delimiter == 0 || !upEq(prefix, pref_str))) {
                p.pending_fixed.appendSlice(prefix) catch return comp;
                prefix = "";
            }
            if (!pFlushPendingFixed(&p)) return comp;
            const mod_tok = pTryConsumeModifier(&p);
            if (!pAddPart(&p, prefix, name_tok, re_or_wild, "", mod_tok)) return comp;
            continue;
        }

        const fixed_tok = if (char_tok != null) char_tok else pTryConsume(&p, TokenKind.EscapedChar);
        if (ft := fixed_tok) {
            p.pending_fixed.appendSlice(ft.value) catch return comp;
            continue;
        }

        if (pTryConsume(&p, TokenKind.Open) != null) {
            const g_prefix = pConsumeText(&p) ?? return comp;
            const g_name = pTryConsume(&p, TokenKind.Name);
            const g_re = pTryConsumeRegexpOrWildcard(&p, g_name);
            const g_suffix = pConsumeText(&p) ?? return comp;
            if (pTryConsume(&p, TokenKind.Close) == null) return comp;
            const g_mod = pTryConsumeModifier(&p);
            if (!pAddPart(&p, g_prefix, g_name, g_re, g_suffix, g_mod)) return comp;
            continue;
        }

        if (pTryConsume(&p, TokenKind.End) != null) {
            break;
        }

        // Unexpected token (e.g. stray `}`, stray modifier `?`/`+` on fixed text)
        return comp;
    }

    if (!pFlushPendingFixed(&p)) return comp;
    if (hasDuplicateGroupName(p.parts[0..], p.part_count)) return comp;

    comp.parts = p.parts;
    comp.part_count = p.part_count;
    comp.has_regexp_groups = p.has_regexp;
    comp.pattern_string = generatePatternString(comp.parts[0..], comp.part_count, delimiter);
    comp.ok = true;
    return comp;
}

/// Backward-compatible wrapper compiling a component without encoding callback.
pub fn compileComponent(pattern: string, delimiter: u8, ignore_case: bool): CompiledComponent {
    return compileComponentWithEncoding(pattern, delimiter, ignore_case, EncodingKind.None);
}

/// Returns true if a compiled protocol component matches any WHATWG special scheme
/// (`http`, `https`, `ws`, `wss`, `ftp`, `file`).
pub fn protocolMatchesSpecialScheme(comp: CompiledComponent): bool {
    if (!comp.ok) return false;
    const SPECIAL: [6]string = ["ftp", "file", "http", "https", "ws", "wss"];
    let i: usize = 0;
    while (i < SPECIAL.len) : (i += 1) {
        if (execComponent(comp, SPECIAL[i]) != null) return true;
    }
    return false;
}

// ============================================================================
// Pure-CP Backtracking Regex Engine (for `(...)` & `:name(...)` groups)
// Supports ECMAScript `v`-mode `[...]` set difference (`--`) & intersection (`&&`),
// plus `(?:...)` and `(?<name>...)` sub-groups.
// ============================================================================

struct RegexCtx {
    input: string,
    ignore_case: bool,
    steps: usize,
    ends: [MAX_REGEX_ENDS]usize,
    end_count: usize,
}

fn addRegexEnd(ctx: *RegexCtx, pos: usize) {
    let i: usize = 0;
    while (i < ctx.end_count) : (i += 1) {
        if (ctx.ends[i] == pos) return;
    }
    if (ctx.end_count < MAX_REGEX_ENDS) {
        ctx.ends[ctx.end_count] = pos;
        ctx.end_count += 1;
    }
}

fn findMatchingParenRegex(s: string, open_pos: usize): usize? {
    let i = open_pos + 1;
    let depth: usize = 1;
    let class_depth: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (class_depth > 0) {
            if (c == '[') {
                class_depth += 1;
            } else if (c == ']') {
                class_depth -= 1;
            }
            continue;
        }
        if (c == '[') {
            class_depth = 1;
        } else if (c == '(') {
            depth += 1;
        } else if (c == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn findClassEnd(pat: string, start: usize): usize? {
    let i = start + 1;
    let depth: usize = 1;
    while (i < pat.len) : (i += 1) {
        if (pat[i] == '\\') {
            i += 1;
            continue;
        }
        if (pat[i] == '[') {
            depth += 1;
        } else if (pat[i] == ']') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn matchEscapeClass(esc: u8, c: u8, ignore_case: bool): bool {
    if (esc == 'd') return upIsDigit(c);
    if (esc == 'D') return !upIsDigit(c);
    if (esc == 'w') return upIsWord(c);
    if (esc == 'W') return !upIsWord(c);
    if (esc == 's') return upIsSpace(c);
    if (esc == 'S') return !upIsSpace(c);
    if (esc == 't') return c == '\t';
    if (esc == 'n') return c == '\n';
    if (esc == 'r') return c == '\r';
    if (esc == 'f') return c == 0x0C;
    if (esc == 'v') return c == 0x0B;
    if (esc == '0') return c == 0;
    return charEq(esc, c, ignore_case);
}

fn findTopLevelSetOp(cls: string, op: u8): usize? {
    let i: usize = 0;
    let depth: usize = 0;
    while (i + 1 < cls.len) : (i += 1) {
        if (cls[i] == '\\') {
            i += 1;
            continue;
        }
        if (cls[i] == '[') {
            depth += 1;
        } else if (cls[i] == ']' && depth > 0) {
            depth -= 1;
        } else if (depth == 0 && cls[i] == op && cls[i + 1] == op) {
            return i;
        }
    }
    return null;
}

fn matchCharClass(cls: string, c: u8, ignore_case: bool): bool {
    if (cls.len == 0) return false;
    let body = cls;
    let negated = false;
    if (body[0] == '^') {
        negated = true;
        body = body[1..];
    }

    // ECMAScript `v`-mode set difference `A--B`
    if (sub_pos := findTopLevelSetOp(body, '-')) {
        const lhs = matchCharClass(body[0..sub_pos], c, ignore_case);
        const rhs = matchCharClass(body[sub_pos + 2 ..], c, ignore_case);
        const res = lhs && !rhs;
        return if (negated) !res else res;
    }

    // ECMAScript `v`-mode set intersection `A&&B`
    if (and_pos := findTopLevelSetOp(body, '&')) {
        const lhs = matchCharClass(body[0..and_pos], c, ignore_case);
        const rhs = matchCharClass(body[and_pos + 2 ..], c, ignore_case);
        const res = lhs && rhs;
        return if (negated) !res else res;
    }

    let i: usize = 0;
    let matched = false;
    while (i < body.len) {
        if (body[i] == '[') {
            if (ce := findClassEnd(body, i)) {
                if (matchCharClass(body[i + 1 .. ce], c, ignore_case)) matched = true;
                i = ce + 1;
                continue;
            }
        }
        let ch: u8 = body[i];
        let is_shorthand = false;
        if (ch == '\\' && i + 1 < body.len) {
            const next = body[i + 1];
            if (next == 'd' || next == 'D' || next == 'w' || next == 'W' || next == 's' || next == 'S') {
                if (matchEscapeClass(next, c, ignore_case)) matched = true;
                is_shorthand = true;
                i += 2;
            } else {
                ch = next;
                i += 2;
            }
        } else {
            i += 1;
        }
        if (is_shorthand) continue;

        // Check range `a-z`
        if (i + 1 < body.len && body[i] == '-' && body[i + 1] != '-') {
            let hi: u8 = body[i + 1];
            let advance: usize = 2;
            if (hi == '\\' && i + 2 < body.len) {
                hi = body[i + 2];
                advance = 3;
            }
            const tc = if (ignore_case) upToLower(c) else c;
            const lo_c = if (ignore_case) upToLower(ch) else ch;
            const hi_c = if (ignore_case) upToLower(hi) else hi;
            if (tc >= lo_c && tc <= hi_c) matched = true;
            i += advance;
        } else {
            if (charEq(ch, c, ignore_case)) matched = true;
        }
    }
    return if (negated) !matched else matched;
}

struct RegexQuant {
    min_rep: usize,
    max_rep: usize,
    next_idx: usize,
    lazy: bool = false,
}

fn finishRegexQuant(pat: string, min_rep: usize, max_rep: usize, next_idx: usize): RegexQuant {
    if (next_idx < pat.len && pat[next_idx] == '?') {
        return RegexQuant{ min_rep: min_rep, max_rep: max_rep, next_idx: next_idx + 1, lazy: true };
    }
    return RegexQuant{ min_rep: min_rep, max_rep: max_rep, next_idx: next_idx, lazy: false };
}

fn parseRegexQuant(pat: string, pos: usize): RegexQuant {
    if (pos >= pat.len) return RegexQuant{ min_rep: 1, max_rep: 1, next_idx: pos };
    const c = pat[pos];
    if (c == '?') return finishRegexQuant(pat, 0, 1, pos + 1);
    if (c == '*') return finishRegexQuant(pat, 0, 1024, pos + 1);
    if (c == '+') return finishRegexQuant(pat, 1, 1024, pos + 1);
    if (c == '{') {
        let i = pos + 1;
        let min_v: usize = 0;
        let has_min = false;
        while (i < pat.len && upIsDigit(pat[i])) : (i += 1) {
            min_v = min_v * 10 + @as(usize, pat[i] - '0');
            has_min = true;
        }
        if (has_min && i < pat.len && pat[i] == '}') {
            return finishRegexQuant(pat, min_v, min_v, i + 1);
        }
        if (has_min && i < pat.len && pat[i] == ',') {
            i += 1;
            if (i < pat.len && pat[i] == '}') {
                return finishRegexQuant(pat, min_v, 1024, i + 1);
            }
            let max_v: usize = 0;
            let has_max = false;
            while (i < pat.len && upIsDigit(pat[i])) : (i += 1) {
                max_v = max_v * 10 + @as(usize, pat[i] - '0');
                has_max = true;
            }
            if (has_max && i < pat.len && pat[i] == '}') {
                return finishRegexQuant(pat, min_v, max_v, i + 1);
            }
        }
    }
    return RegexQuant{ min_rep: 1, max_rep: 1, next_idx: pos };
}

fn matchRegexAtomSingle(pat: string, atom_start: usize, atom_end: usize, ctx: *RegexCtx, inp_pos: usize): usize? {
    if (inp_pos >= ctx.input.len) return null;
    const c = ctx.input[inp_pos];
    const first = pat[atom_start];

    if (first == '.') {
        return inp_pos + 1;
    }
    if (first == '\\' && atom_start + 1 < atom_end) {
        if (matchEscapeClass(pat[atom_start + 1], c, ctx.ignore_case)) {
            return inp_pos + 1;
        }
        return null;
    }
    if (first == '[' && atom_end > atom_start + 1) {
        if (matchCharClass(pat[atom_start + 1 .. atom_end - 1], c, ctx.ignore_case)) {
            return inp_pos + 1;
        }
        return null;
    }
    if (charEq(first, c, ctx.ignore_case)) {
        return inp_pos + 1;
    }
    return null;
}

fn stripRegexGroupHeader(pat: string, p_pos: usize, pe: usize): string {
    if (p_pos + 2 < pe && pat[p_pos + 1] == '?') {
        if (pat[p_pos + 2] == ':') {
            return pat[p_pos + 3 .. pe];
        }
        if (pat[p_pos + 2] == '<' && p_pos + 3 < pe && pat[p_pos + 3] != '=' && pat[p_pos + 3] != '!') {
            // Named group `(?<name>...)`
            let gt = p_pos + 3;
            while (gt < pe && pat[gt] != '>') : (gt += 1) {}
            if (gt < pe) return pat[gt + 1 .. pe];
        }
    }
    return pat[p_pos + 1 .. pe];
}

fn runRegexSeq(pat: string, p_pos: usize, ctx: *RegexCtx, inp_pos: usize) {
    if (ctx.steps >= MAX_REGEX_STEPS) return;
    ctx.steps += 1;

    if (p_pos >= pat.len) {
        addRegexEnd(ctx, inp_pos);
        return;
    }

    let atom_end: usize = p_pos + 1;
    let is_group = false;
    let group_inner: string = "";

    const c = pat[p_pos];
    if (c == '\\') {
        if (p_pos + 1 >= pat.len) return;
        atom_end = p_pos + 2;
    } else if (c == '[') {
        const ce = findClassEnd(pat, p_pos) ?? return;
        atom_end = ce + 1;
    } else if (c == '(') {
        const pe = findMatchingParenRegex(pat, p_pos) ?? return;
        is_group = true;
        group_inner = stripRegexGroupHeader(pat, p_pos, pe);
        atom_end = pe + 1;
    }

    const q = parseRegexQuant(pat, atom_end);
    const next_p = q.next_idx;

    if (!is_group) {
        let positions: [256]usize = [0; 256];
        positions[0] = inp_pos;
        let max_reached: usize = 0;
        let cur = inp_pos;
        while (max_reached < q.max_rep && max_reached + 1 < 256) {
            const nxt = matchRegexAtomSingle(pat, p_pos, atom_end, ctx, cur);
            if (nxt == null) break;
            cur = nxt.?;
            max_reached += 1;
            positions[max_reached] = cur;
        }
        if (max_reached >= q.min_rep) {
            if (q.lazy) {
                let rep = q.min_rep;
                while (rep <= max_reached) : (rep += 1) {
                    runRegexSeq(pat, next_p, ctx, positions[rep]);
                }
            } else {
                let rep = max_reached;
                while (true) {
                    runRegexSeq(pat, next_p, ctx, positions[rep]);
                    if (rep == q.min_rep) break;
                    rep -= 1;
                }
            }
        }
        return;
    }

    runRegexGroupRep(group_inner, pat, next_p, q.min_rep, q.max_rep, 0, q.lazy, ctx, inp_pos);
}

fn runRegexGroupRep(
    inner: string,
    outer_pat: string,
    next_p: usize,
    min_rep: usize,
    max_rep: usize,
    cur_rep: usize,
    lazy: bool,
    ctx: *RegexCtx,
    inp_pos: usize,
) {
    if (ctx.steps >= MAX_REGEX_STEPS) return;

    if (lazy && cur_rep >= min_rep) {
        runRegexSeq(outer_pat, next_p, ctx, inp_pos);
    }

    if (cur_rep < max_rep) {
        let sub_ctx = RegexCtx{
            input: ctx.input,
            ignore_case: ctx.ignore_case,
            steps: 0,
            ends: [0; MAX_REGEX_ENDS],
            end_count: 0,
        };
        runRegexAlt(inner, &sub_ctx, inp_pos);
        ctx.steps += sub_ctx.steps;

        let k: usize = 0;
        while (k < sub_ctx.end_count) : (k += 1) {
            const nxt = sub_ctx.ends[k];
            if (nxt == inp_pos && cur_rep >= min_rep) continue;
            runRegexGroupRep(inner, outer_pat, next_p, min_rep, max_rep, cur_rep + 1, lazy, ctx, nxt);
        }
    }

    if (!lazy && cur_rep >= min_rep) {
        runRegexSeq(outer_pat, next_p, ctx, inp_pos);
    }
}

fn runRegexAlt(pat: string, ctx: *RegexCtx, inp_pos: usize) {
    let start: usize = 0;
    let i: usize = 0;
    let p_depth: usize = 0;
    let class_depth: usize = 0;
    while (i <= pat.len) : (i += 1) {
        if (i < pat.len) {
            const c = pat[i];
            if (c == '\\') {
                i += 1;
                continue;
            }
            if (class_depth > 0) {
                if (c == '[') {
                    class_depth += 1;
                } else if (c == ']') {
                    class_depth -= 1;
                }
                continue;
            }
            if (c == '[') {
                class_depth = 1;
                continue;
            }
            if (c == '(') {
                p_depth += 1;
                continue;
            }
            if (c == ')' && p_depth > 0) {
                p_depth -= 1;
                continue;
            }
        }
        if (i == pat.len || (p_depth == 0 && class_depth == 0 && pat[i] == '|')) {
            runRegexSeq(pat[start..i], 0, ctx, inp_pos);
            start = i + 1;
        }
    }
}

/// Collect all valid match end positions for `regex` starting at `inp_pos`, sorted descending (greedy).
fn regexCollectEnds(regex: string, input: string, inp_pos: usize, ignore_case: bool, out_ends: []usize): usize {
    let ctx = RegexCtx{
        input: input,
        ignore_case: ignore_case,
        steps: 0,
        ends: [0; MAX_REGEX_ENDS],
        end_count: 0,
    };
    runRegexAlt(regex, &ctx, inp_pos);

    const n = if (ctx.end_count < out_ends.len) ctx.end_count else out_ends.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out_ends[i] = ctx.ends[i];
    }

    i = 1;
    while (i < n) : (i += 1) {
        const key = out_ends[i];
        let j = i;
        while (j > 0 && out_ends[j - 1] < key) : (j -= 1) {
            out_ends[j] = out_ends[j - 1];
        }
        out_ends[j] = key;
    }
    return n;
}

// ============================================================================
// URLPattern Component Backtracking Matcher
// ============================================================================

fn matchLiteral(lit: string, input: string, pos: usize, ignore_case: bool): usize? {
    if (pos + lit.len > input.len) return null;
    let i: usize = 0;
    while (i < lit.len) : (i += 1) {
        if (!charEq(lit[i], input[pos + i], ignore_case)) return null;
    }
    return pos + lit.len;
}

fn setGroup(res: *URLPatternComponentResult, name: string, value: string?) {
    if (name.len == 0) return;
    let i: usize = 0;
    while (i < res.group_count) : (i += 1) {
        if (upEq(res.groups[i].name, name)) {
            res.groups[i].value = value;
            return;
        }
    }
    if (res.group_count < MAX_GROUPS) {
        res.groups[res.group_count] = URLPatternGroup{ name: name, value: value };
        res.group_count += 1;
    }
}

fn matchSegmentSingleEnd(input: string, pos: usize, delimiter: u8): usize {
    let end = pos;
    while (end < input.len) : (end += 1) {
        if (delimiter != 0 && input[end] == delimiter) break;
    }
    return end;
}

fn matchFixedRepeat(
    comp: CompiledComponent,
    idx: usize,
    lit: string,
    min_rep: usize,
    cur_rep: usize,
    input: string,
    pos: usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;
    // Greedy: try another repetition first
    if (lit.len > 0 && cur_rep < 64) {
        if (nxt := matchLiteral(lit, input, pos, comp.ignore_case)) {
            if (matchFixedRepeat(comp, idx, lit, min_rep, cur_rep + 1, input, nxt, res)) {
                return true;
            }
        }
    }
    res.group_count = saved_gc;
    if (cur_rep >= min_rep) {
        if (matchParts(comp, idx + 1, input, pos, res)) {
            return true;
        }
    }
    res.group_count = saved_gc;
    return false;
}

/// Match `comp.parts[idx..]` against `input[pos..]` (exact full-string match).
fn matchParts(
    comp: CompiledComponent,
    idx: usize,
    input: string,
    pos: usize,
    res: *URLPatternComponentResult,
): bool {
    if (idx >= comp.part_count) {
        return pos == input.len;
    }

    const part = comp.parts[idx];
    const saved_gc = res.group_count;

    // 1. FixedText (with optional modifier from `{...}?`, `{...}+`, `{...}*`)
    if (part.kind == PartKind.FixedText) {
        if (part.modifier == PartModifier.None) {
            const nxt = matchLiteral(part.value, input, pos, comp.ignore_case) ?? return false;
            return matchParts(comp, idx + 1, input, nxt, res);
        }
        if (part.modifier == PartModifier.Optional) {
            if (nxt := matchLiteral(part.value, input, pos, comp.ignore_case)) {
                if (matchParts(comp, idx + 1, input, nxt, res)) return true;
            }
            res.group_count = saved_gc;
            return matchParts(comp, idx + 1, input, pos, res);
        }
        const min_rep: usize = if (part.modifier == PartModifier.OneOrMore) 1 else 0;
        return matchFixedRepeat(comp, idx, part.value, min_rep, 0, input, pos, res);
    }

    // 2. FullWildcard (`*`, `*?`, `*+`, `**`) with optional prefix/suffix & modifier
    if (part.kind == PartKind.FullWildcard) {
        if (after_prefix := matchLiteral(part.prefix, input, pos, comp.ignore_case)) {
            const val_start = after_prefix;
            // Greedy: try longest match first down to val_start
            let end = input.len;
            while (true) {
                if (after_suffix := matchLiteral(part.suffix, input, end, comp.ignore_case)) {
                    // ECMAScript 262 §22.2.2.5.1 RepeatMatcher:
                    // For Optional (`?`) or ZeroOrMore (`*`), a zero-width match (`after_suffix == pos`)
                    // is rejected in favor of the 0-repetition branch (group = null / undefined).
                    const is_zero_width_opt = (after_suffix == pos) &&
                        (part.modifier == PartModifier.Optional || part.modifier == PartModifier.ZeroOrMore);
                    if (!is_zero_width_opt) {
                        res.group_count = saved_gc;
                        setGroup(res, part.name, input[val_start..end]);
                        if (matchParts(comp, idx + 1, input, after_suffix, res)) {
                            return true;
                        }
                    }
                }
                if (end == val_start) break;
                end -= 1;
            }
        }
        if (part.modifier == PartModifier.Optional || part.modifier == PartModifier.ZeroOrMore) {
            res.group_count = saved_gc;
            setGroup(res, part.name, null);
            if (matchParts(comp, idx + 1, input, pos, res)) {
                return true;
            }
        }
        res.group_count = saved_gc;
        return false;
    }

    // 3. SegmentWildcard (`:name`, `:name?`, `:name+`, `:name*`) & Regexp (`(...)`, `:id(...)`)
    return matchQuantifiedValue(comp, idx, part, input, pos, res);
}

fn matchQuantifiedValue(
    comp: CompiledComponent,
    idx: usize,
    part: PatternPart,
    input: string,
    pos: usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;

    if (after_prefix := matchLiteral(part.prefix, input, pos, comp.ignore_case)) {
        const val_start = after_prefix;
        if (part.modifier == PartModifier.None || part.modifier == PartModifier.Optional) {
            if (matchSingleValueAndContinue(comp, idx, part, input, val_start, res)) {
                return true;
            }
        } else {
            if (matchRepeatedValues(comp, idx, part, input, val_start, val_start, 0, res)) {
                return true;
            }
        }
    }

    if (part.modifier == PartModifier.Optional || part.modifier == PartModifier.ZeroOrMore) {
        res.group_count = saved_gc;
        setGroup(res, part.name, null);
        if (matchParts(comp, idx + 1, input, pos, res)) {
            return true;
        }
    }

    res.group_count = saved_gc;
    return false;
}

fn matchSingleValueAndContinue(
    comp: CompiledComponent,
    idx: usize,
    part: PatternPart,
    input: string,
    val_start: usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;

    if (part.kind == PartKind.SegmentWildcard) {
        // WHATWG URLPattern §4.5: SegmentWildcard is LAZY (`[^/]+?`) — try shortest non-empty match first!
        const max_end = matchSegmentSingleEnd(input, val_start, comp.delimiter);
        if (max_end <= val_start) return false;
        let end = val_start + 1;
        while (end <= max_end) : (end += 1) {
            if (after_suffix := matchLiteral(part.suffix, input, end, comp.ignore_case)) {
                res.group_count = saved_gc;
                setGroup(res, part.name, input[val_start..end]);
                if (matchParts(comp, idx + 1, input, after_suffix, res)) {
                    return true;
                }
            }
        }
        res.group_count = saved_gc;
        return false;
    }

    // Regexp
    let ends: [MAX_REGEX_ENDS]usize = [0; MAX_REGEX_ENDS];
    const n = regexCollectEnds(part.value, input, val_start, comp.ignore_case, ends[0..]);
    let k: usize = 0;
    while (k < n) : (k += 1) {
        if (after_suffix := matchLiteral(part.suffix, input, ends[k], comp.ignore_case)) {
            if (part.modifier == PartModifier.Optional && part.prefix.len == 0 && after_suffix == val_start) {
                continue;
            }
            res.group_count = saved_gc;
            setGroup(res, part.name, input[val_start..ends[k]]);
            if (matchParts(comp, idx + 1, input, after_suffix, res)) {
                return true;
            }
        }
    }
    res.group_count = saved_gc;
    return false;
}

fn matchRepeatedValues(
    comp: CompiledComponent,
    idx: usize,
    part: PatternPart,
    input: string,
    capture_start: usize,
    cur_pos: usize,
    count: usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;

    let ends: [MAX_REGEX_ENDS]usize = [0; MAX_REGEX_ENDS];
    let n: usize = 0;

    if (part.kind == PartKind.SegmentWildcard) {
        const max_end = matchSegmentSingleEnd(input, cur_pos, comp.delimiter);
        if (max_end > cur_pos) {
            let e = max_end;
            while (e > cur_pos && n < MAX_REGEX_ENDS) : (e -= 1) {
                ends[n] = e;
                n += 1;
            }
        }
    } else {
        n = regexCollectEnds(part.value, input, cur_pos, comp.ignore_case, ends[0..]);
    }

    let k: usize = 0;
    while (k < n) : (k += 1) {
        const item_end = ends[k];
        // Greedy: try consuming `suffix + prefix + next_item` (or `delimiter` if no prefix/suffix)
        if (count < 64 && item_end > cur_pos) {
            if (part.prefix.len > 0 || part.suffix.len > 0) {
                if (after_suf := matchLiteral(part.suffix, input, item_end, comp.ignore_case)) {
                    if (after_pre := matchLiteral(part.prefix, input, after_suf, comp.ignore_case)) {
                        if (matchRepeatedValues(comp, idx, part, input, capture_start, after_pre, count + 1, res)) {
                            return true;
                        }
                    }
                }
            } else if (comp.delimiter != 0) {
                if (after_del := matchLiteral(delimSlice(comp.delimiter), input, item_end, comp.ignore_case)) {
                    if (matchRepeatedValues(comp, idx, part, input, capture_start, after_del, count + 1, res)) {
                        return true;
                    }
                }
            }
        }
        // Finish repetition here (matching trailing suffix)
        if (after_suffix := matchLiteral(part.suffix, input, item_end, comp.ignore_case)) {
            res.group_count = saved_gc;
            setGroup(res, part.name, input[capture_start..item_end]);
            if (matchParts(comp, idx + 1, input, after_suffix, res)) {
                return true;
            }
        }
    }

    res.group_count = saved_gc;
    return false;
}

/// Execute a compiled component against `input`. Returns `URLPatternComponentResult` on match, or `null`.
pub fn execComponent(comp: CompiledComponent, input: string): URLPatternComponentResult? {
    if (!comp.ok) return null;
    let res = URLPatternComponentResult.empty(input);
    if (!matchParts(comp, 0, input, 0, &res)) {
        return null;
    }
    return res;
}

// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// lib/url/_pattern/tokenizer.cp — WHATWG URLPattern §4.1 Tokenizer & ECMAScript v-mode RegExp validator.

import {
    decodeUtf8,
    isUnicodeIdStart,
    isUnicodeIdContinue,
    upIsAlpha,
    upIsDigit,
} from "./types.cp";

pub const MAX_TOKENS: usize = 512;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TokenKind {
    Open,
    Close,
    Regexp,
    Name,
    Char,
    EscapedChar,
    OtherModifier,
    Asterisk,
    End,
    InvalidChar,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TokenizePolicy {
    Strict,
    Lenient,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Token {
    pub kind: TokenKind,
    pub index: usize,
    pub value: string,
}

pub fn emptyToken(): Token {
    return Token{ kind: TokenKind.End, index: 0, value: "" };
}

pub struct TokenList {
    pub tokens: [MAX_TOKENS]Token,
    pub count: usize,
    pub ok: bool,
}

fn isValidEscapedInRegexV(c: u8, in_class: bool): bool {
    // ECMAScript RegExp `v` mode valid single-char escapes:
    // SyntaxCharacter: ^ $ \ . * + ? ( ) [ ] { } | /
    if (c == '^' || c == '$' || c == '\\' || c == '.' || c == '*' || c == '+' || c == '?' ||
        c == '(' || c == ')' || c == '[' || c == ']' || c == '{' || c == '}' || c == '|' || c == '/') {
        return true;
    }
    // Character class & control escapes: d D s S w W b B f n r t v 0
    if (c == 'd' || c == 'D' || c == 's' || c == 'S' || c == 'w' || c == 'W' ||
        c == 'b' || c == 'B' || c == 'f' || c == 'n' || c == 'r' || c == 't' || c == 'v' || c == '0') {
        return true;
    }
    // ClassSetReservedPunctuator / ClassSetSyntaxCharacter allowed inside `[...]` in `v` mode
    if (in_class) {
        if (c == '-' || c == '&' || c == '!' || c == '#' || c == '%' || c == ',' || c == ':' ||
            c == ';' || c == '<' || c == '=' || c == '>' || c == '@' || c == '`' || c == '~') {
            return true;
        }
    }
    return false;
}

/// Validates a WHATWG URLPattern regexp group body `(...)` against ECMAScript `v` (unicodeSets) rules:
/// - Must be non-empty ASCII only (WHATWG URLPattern §4.1)
/// - No dangling trailing backslash; rejects invalid identity escapes (e.g. `\m`, `\H`)
/// - Balanced character classes `[...]` (supporting `v`-mode nested `[...]` with `--` / `&&`)
/// - No nested unnamed capturing groups; allows `(?:...)`, `(?=...)`, `(?!...)`, `(?<=...)`, `(?<!...)`, `(?<name>...)`
/// - Rejects PCRE-only `(?R)` and leading unescaped quantifiers (`*`, `+`, `?`)
pub fn validateRegExpGroup(re: string): bool {
    if (re.len == 0) return false;
    let i: usize = 0;
    let class_depth: usize = 0;
    let paren_depth: usize = 0;
    let at_atom_start = true;

    while (i < re.len) : (i += 1) {
        const c = re[i];
        if (c >= 0x80) return false;

        if (c == '\\') {
            if (i + 1 >= re.len) return false;
            const nxt = re[i + 1];
            if (nxt >= 0x80) return false;
            if (nxt == 'x') {
                if (i + 3 >= re.len) return false;
                i += 3;
                at_atom_start = false;
                continue;
            }
            if (nxt == 'u') {
                if (i + 2 < re.len && re[i + 2] == '{') {
                    let j = i + 3;
                    while (j < re.len && re[j] != '}') : (j += 1) {}
                    if (j >= re.len || j == i + 3) return false;
                    i = j;
                } else {
                    if (i + 5 >= re.len) return false;
                    i += 5;
                }
                at_atom_start = false;
                continue;
            }
            if (nxt == 'p' || nxt == 'P') {
                if (i + 2 >= re.len || re[i + 2] != '{') return false;
                let j = i + 3;
                while (j < re.len && re[j] != '}') : (j += 1) {}
                if (j >= re.len || j == i + 3) return false;
                i = j;
                at_atom_start = false;
                continue;
            }
            if (nxt == 'c') {
                if (i + 2 >= re.len || !upIsAlpha(re[i + 2])) return false;
                i += 2;
                at_atom_start = false;
                continue;
            }
            if (nxt == 'k') {
                if (i + 2 >= re.len || re[i + 2] != '<') return false;
                let j = i + 3;
                while (j < re.len && re[j] != '>') : (j += 1) {}
                if (j >= re.len || j == i + 3) return false;
                i = j;
                at_atom_start = false;
                continue;
            }
            if (!isValidEscapedInRegexV(nxt, class_depth > 0)) {
                return false;
            }
            i += 1;
            at_atom_start = false;
            continue;
        }

        if (class_depth > 0) {
            if (c == '[') {
                class_depth += 1;
            } else if (c == ']') {
                class_depth -= 1;
                if (class_depth == 0) at_atom_start = false;
            }
            continue;
        }

        if (c == '[') {
            class_depth = 1;
            continue;
        }

        if (c == '(') {
            // Nested capturing groups without `?` are forbidden in WHATWG URLPattern §4.1
            if (i + 1 >= re.len || re[i + 1] != '?') return false;
            paren_depth += 1;
            i += 1;
            if (i + 1 < re.len && (re[i + 1] == ':' || re[i + 1] == '=' || re[i + 1] == '!')) {
                i += 1;
            } else if (i + 2 < re.len && re[i + 1] == '<' && (re[i + 2] == '=' || re[i + 2] == '!')) {
                i += 2;
            } else if (i + 2 < re.len && re[i + 1] == '<') {
                // Named nested group `(?<name>...)` — valid in ECMAScript RegExp
                let j = i + 2;
                if (j >= re.len || !(upIsAlpha(re[j]) || re[j] == '_' || re[j] == '$')) return false;
                while (j < re.len && (upIsAlpha(re[j]) || upIsDigit(re[j]) || re[j] == '_' || re[j] == '$')) : (j += 1) {}
                if (j >= re.len || re[j] != '>') return false;
                i = j;
            } else {
                // Invalid `(?...)` syntax (e.g. PCRE `(?R)`)
                return false;
            }
            at_atom_start = true;
            continue;
        }

        if (c == ')') {
            if (paren_depth == 0) return false;
            paren_depth -= 1;
            at_atom_start = false;
            continue;
        }

        if (c == '|') {
            at_atom_start = true;
            continue;
        }

        if (at_atom_start && (c == '*' || c == '+' || c == '?')) {
            return false;
        }
        at_atom_start = false;
    }

    return class_depth == 0 && paren_depth == 0;
}

/// WHATWG URLPattern §4.1 "tokenize" algorithm.
pub fn tokenize(input: string, policy: TokenizePolicy): TokenList {
    let list = TokenList{
        tokens: [emptyToken(); MAX_TOKENS],
        count: 0,
        ok: false,
    };

    let i: usize = 0;
    while (i < input.len) {
        if (list.count + 1 >= MAX_TOKENS) return list;
        const c = input[i];

        if (c == '*') {
            list.tokens[list.count] = Token{ kind: TokenKind.Asterisk, index: i, value: input[i .. i + 1] };
            list.count += 1;
            i += 1;
            continue;
        }

        if (c == '+' || c == '?') {
            list.tokens[list.count] = Token{ kind: TokenKind.OtherModifier, index: i, value: input[i .. i + 1] };
            list.count += 1;
            i += 1;
            continue;
        }

        if (c == '\\') {
            if (i + 1 >= input.len) {
                if (policy == TokenizePolicy.Strict) return list;
                list.tokens[list.count] = Token{ kind: TokenKind.InvalidChar, index: i, value: input[i .. i + 1] };
                list.count += 1;
                i += 1;
                continue;
            }
            const u8dec = decodeUtf8(input, i + 1);
            const clen = if (u8dec.len > 0) u8dec.len else 1;
            list.tokens[list.count] = Token{ kind: TokenKind.EscapedChar, index: i, value: input[i + 1 .. i + 1 + clen] };
            list.count += 1;
            i += 1 + clen;
            continue;
        }

        if (c == '{') {
            list.tokens[list.count] = Token{ kind: TokenKind.Open, index: i, value: input[i .. i + 1] };
            list.count += 1;
            i += 1;
            continue;
        }

        if (c == '}') {
            list.tokens[list.count] = Token{ kind: TokenKind.Close, index: i, value: input[i .. i + 1] };
            list.count += 1;
            i += 1;
            continue;
        }

        if (c == ':') {
            const name_start = i + 1;
            let name_pos = name_start;
            let first = true;
            while (name_pos < input.len) {
                const u8dec = decodeUtf8(input, name_pos);
                if (u8dec.len == 0) break;
                const valid = if (first) isUnicodeIdStart(u8dec.cp) else isUnicodeIdContinue(u8dec.cp);
                if (!valid) break;
                name_pos += u8dec.len;
                first = false;
            }
            if (name_pos == name_start) {
                if (policy == TokenizePolicy.Strict) return list;
                list.tokens[list.count] = Token{ kind: TokenKind.InvalidChar, index: i, value: input[i .. i + 1] };
                list.count += 1;
                i += 1;
                continue;
            }
            list.tokens[list.count] = Token{ kind: TokenKind.Name, index: i, value: input[name_start..name_pos] };
            list.count += 1;
            i = name_pos;
            continue;
        }

        if (c == '(') {
            let depth: usize = 1;
            let j = i + 1;
            let regexp_err = false;
            let class_depth: usize = 0;
            while (j < input.len) {
                const rc = input[j];
                if (rc >= 0x80) {
                    regexp_err = true;
                    break;
                }
                if (rc == '\\') {
                    if (j + 1 >= input.len || input[j + 1] >= 0x80) {
                        regexp_err = true;
                        break;
                    }
                    j += 2;
                    continue;
                }
                if (class_depth > 0) {
                    if (rc == '[') {
                        class_depth += 1;
                    } else if (rc == ']') {
                        class_depth -= 1;
                    }
                    j += 1;
                    continue;
                }
                if (rc == '[') {
                    class_depth = 1;
                    j += 1;
                    continue;
                }
                if (rc == ')') {
                    depth -= 1;
                    if (depth == 0) {
                        j += 1;
                        break;
                    }
                    j += 1;
                    continue;
                }
                if (rc == '(') {
                    depth += 1;
                    if (j + 1 >= input.len || input[j + 1] != '?') {
                        regexp_err = true;
                        break;
                    }
                    j += 1;
                    continue;
                }
                j += 1;
            }

            if (regexp_err || depth != 0 || j <= i + 2) {
                if (policy == TokenizePolicy.Strict) return list;
                list.tokens[list.count] = Token{ kind: TokenKind.InvalidChar, index: i, value: input[i .. i + 1] };
                list.count += 1;
                i += 1;
                continue;
            }

            const body = input[i + 1 .. j - 1];
            if (policy == TokenizePolicy.Strict && !validateRegExpGroup(body)) {
                return list;
            }
            list.tokens[list.count] = Token{ kind: TokenKind.Regexp, index: i, value: body };
            list.count += 1;
            i = j;
            continue;
        }

        const u8dec = decodeUtf8(input, i);
        const clen = if (u8dec.len > 0) u8dec.len else 1;
        list.tokens[list.count] = Token{ kind: TokenKind.Char, index: i, value: input[i .. i + clen] };
        list.count += 1;
        i += clen;
    }

    list.tokens[list.count] = Token{ kind: TokenKind.End, index: input.len, value: "" };
    list.count += 1;
    list.ok = true;
    return list;
}

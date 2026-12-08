// packages/regress/src/parse.cp — Full ECMAScript Regular Expression parser (mirrors regress::parse)
const std = @import("std");
import {
    Interval,
    CodePointSet,
    MAX_CODEPOINT,
} from "./codepointset.cp";
import {
    Flags,
    CompileError,
    CompileErrorKind,
    NamedGroupEntry,
    MAX_CAPTURES,
} from "./types.cp";
import {
    decodeUtf8At,
    isAsciiWordChar,
    isAsciiDigitCp,
    isWhitespaceCp,
} from "./unicode.cp";
import {
    lookupUnicodeProperty,
} from "./unicodetables.cp";
import {
    IrId,
    IrKind,
    IrNode,
    IrArena,
    BuiltinClassKind,
    AnchorKind,
    LookaroundKind,
} from "./ir.cp";

/// Result of parsing a regex pattern into an `IrArena`.
pub struct ParseRegexResult {
    pub arena: IrArena?,
    pub err: CompileError?,

    pub static fn ok(arena: IrArena): ParseRegexResult {
        return ParseRegexResult { arena: arena, err: null };
    }

    pub static fn fail(e: CompileError): ParseRegexResult {
        return ParseRegexResult { arena: null, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Parse an ECMAScript regex pattern with the given `Flags` into an `IrArena`.
pub fn parseRegex(pattern: []const u8, flags: Flags, allocator: std.mem.Allocator): ParseRegexResult {
    let arena = IrArena.init(flags, allocator);
    let parser = RegexParser.init(pattern, flags, &arena);

    const rootRes = parser.parseDisjunction(0);
    if (e := rootRes.err) {
        arena.deinit();
        return ParseRegexResult.fail(e);
    }
    if (parser.pos < pattern.len) {
        const errPos = parser.pos;
        arena.deinit();
        return ParseRegexResult.fail(CompileError.init(.UnmatchedParen, "unexpected ')' in pattern", errPos));
    }

    arena.root = rootRes.id;
    return ParseRegexResult.ok(arena);
}

struct NodeParseResult {
    pub id: IrId,
    pub err: CompileError?,

    pub static fn ok(id: IrId): NodeParseResult {
        return NodeParseResult { id: id, err: null };
    }

    pub static fn fail(e: CompileError): NodeParseResult {
        return NodeParseResult { id: 0, err: e };
    }
}

struct RegexParser {
    pattern: []const u8,
    pos: usize,
    flags: Flags,
    arena: *IrArena,

    pub static fn init(pattern: []const u8, flags: Flags, arena: *IrArena): RegexParser {
        return RegexParser {
            pattern: pattern,
            pos: 0,
            flags: flags,
            arena: arena,
        };
    }

    fn peek(): u8? {
        if (_.pos >= _.pattern.len) return null;
        return _.pattern[_.pos];
    }

    fn parseDisjunction(*_, depth: usize): NodeParseResult {
        if (depth > 64) {
            return NodeParseResult.fail(CompileError.init(.MaxRecursionDepth, "regex nesting too deep", _.pos));
        }

        const first = _.parseAlternative(depth + 1);
        if (first.err != null) return first;

        if (_.pos >= _.pattern.len or _.pattern[_.pos] != '|') {
            return first;
        }

        let alts = std.ArrayListUnmanaged(IrId).empty;
        defer alts.deinit(_.arena.allocator);
        alts.append(_.arena.allocator, first.id) catch {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
        };

        while (_.pos < _.pattern.len and _.pattern[_.pos] == '|') {
            _.pos += 1;
            const next = _.parseAlternative(depth + 1);
            if (next.err != null) return next;
            alts.append(_.arena.allocator, next.id) catch {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
            };
        }

        const cStart = _.arena.children.items.len;
        _.arena.children.appendSlice(_.arena.allocator, alts.items) catch {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
        };
        let node = IrNode.init(.Alt);
        node.childrenStart = cStart;
        node.childrenLen = alts.items.len;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
        };
        return NodeParseResult.ok(id);
    }

    fn parseAlternative(*_, depth: usize): NodeParseResult {
        let terms = std.ArrayListUnmanaged(IrId).empty;
        defer terms.deinit(_.arena.allocator);

        while (_.pos < _.pattern.len) {
            const c = _.pattern[_.pos];
            if (c == '|' or c == ')') break;
            const term = _.parseTerm(depth + 1);
            if (term.err != null) return term;
            terms.append(_.arena.allocator, term.id) catch {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
            };
        }

        if (terms.items.len == 0) {
            const id = _.arena.pushNode(IrNode.init(.Empty)) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
            };
            return NodeParseResult.ok(id);
        }
        if (terms.items.len == 1) {
            return NodeParseResult.ok(terms.items[0]);
        }

        const cStart = _.arena.children.items.len;
        _.arena.children.appendSlice(_.arena.allocator, terms.items) catch {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
        };
        let node = IrNode.init(.Cat);
        node.childrenStart = cStart;
        node.childrenLen = terms.items.len;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", _.pos));
        };
        return NodeParseResult.ok(id);
    }

    fn parseTerm(*_, depth: usize): NodeParseResult {
        const atomStart = _.pos;
        const atom = _.parseAtom(depth + 1);
        if (atom.err != null) return atom;

        // Check if atom is an assertion (anchors/word-boundary/lookaround cannot be quantified in strict JS)
        const atomNode = _.arena.get(atom.id);
        const isAssertion = atomNode.kind == .Anchor or atomNode.kind == .WordBoundary;

        if (_.pos < _.pattern.len) {
            const qChar = _.pattern[_.pos];
            if (qChar == '*' or qChar == '+' or qChar == '?' or qChar == '{') {
                if (isAssertion) {
                    return NodeParseResult.fail(CompileError.init(.InvalidQuantifier, "cannot quantify assertion", _.pos));
                }
                return _.parseQuantifier(atom.id, atomStart);
            }
        }
        return atom;
    }

    fn parseQuantifier(*_, childId: IrId, atomStart: usize): NodeParseResult {
        const qPos = _.pos;
        const c = _.pattern[_.pos];
        let minC: usize = 0;
        let maxC: usize? = null;

        if (c == '*') {
            _.pos += 1;
            minC = 0;
            maxC = null;
        } else if (c == '+') {
            _.pos += 1;
            minC = 1;
            maxC = null;
        } else if (c == '?') {
            _.pos += 1;
            minC = 0;
            maxC = 1;
        } else if (c == '{') {
            const braceRes = _.tryParseBraceQuantifier();
            if (!braceRes.matched) {
                // In non-unicode JS, lone `{` is treated as literal; in unicode mode it is an error
                if (_.flags.isUnicode()) {
                    return NodeParseResult.fail(CompileError.init(.InvalidQuantifier, "invalid brace quantifier", qPos));
                }
                return NodeParseResult.ok(childId);
            }
            if (e := braceRes.err) return NodeParseResult.fail(e);
            minC = braceRes.minC;
            maxC = braceRes.maxC;
        }

        let greedy = true;
        if (_.pos < _.pattern.len and _.pattern[_.pos] == '?') {
            greedy = false;
            _.pos += 1;
        }

        let node = IrNode.init(.Loop);
        node.child = childId;
        node.minCount = minC;
        node.maxCount = maxC;
        node.greedy = greedy;
        * = atomStart;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", qPos));
        };
        return NodeParseResult.ok(id);
    }

    fn tryParseBraceQuantifier(*_): BraceQuantResult {
        const saved = _.pos;
        _.pos += 1; // skip '{'
        const minRes = _.readDecUint();
        if (!minRes.ok) {
            _.pos = saved;
            return BraceQuantResult { matched: false, minC: 0, maxC: null, err: null };
        }
        let maxC: usize? = minRes.val;
        if (_.pos < _.pattern.len and _.pattern[_.pos] == ',') {
            _.pos += 1;
            if (_.pos < _.pattern.len and _.pattern[_.pos] == '}') {
                maxC = null;
            } else {
                const maxRes = _.readDecUint();
                if (!maxRes.ok) {
                    _.pos = saved;
                    return BraceQuantResult { matched: false, minC: 0, maxC: null, err: null };
                }
                maxC = maxRes.val;
            }
        }
        if (_.pos >= _.pattern.len or _.pattern[_.pos] != '}') {
            _.pos = saved;
            return BraceQuantResult { matched: false, minC: 0, maxC: null, err: null };
        }
        _.pos += 1; // skip '}'
        if (mx := maxC) {
            if (mx < minRes.val) {
                return BraceQuantResult {
                    matched: true,
                    minC: minRes.val,
                    maxC: maxC,
                    err: CompileError.init(.InvalidQuantifier, "quantifier min > max", saved),
                };
            }
        }
        return BraceQuantResult { matched: true, minC: minRes.val, maxC: maxC, err: null };
    }

    fn readDecUint(*_): DecUintResult {
        let val: usize = 0;
        let digits: usize = 0;
        while (_.pos < _.pattern.len and _.pattern[_.pos] >= '0' and _.pattern[_.pos] <= '9') {
            val = val * 10 + @as(usize, _.pattern[_.pos] - '0');
            digits += 1;
            _.pos += 1;
        }
        return DecUintResult { ok: digits > 0, val: val };
    }

    fn parseAtom(*_, depth: usize): NodeParseResult {
        const pos = _.pos;
        const c = _.pattern[pos];

        if (c == '^') {
            _.pos += 1;
            let node = IrNode.init(.Anchor);
            node.anchorKind = .StartOfLine;
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", pos));
            };
            return NodeParseResult.ok(id);
        }

        if (c == '$') {
            _.pos += 1;
            let node = IrNode.init(.Anchor);
            node.anchorKind = .EndOfLine;
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", pos));
            };
            return NodeParseResult.ok(id);
        }

        if (c == '.') {
            _.pos += 1;
            const id = _.arena.pushNode(IrNode.init(.Any)) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", pos));
            };
            return NodeParseResult.ok(id);
        }

        if (c == '(') {
            return _.parseGroup(depth + 1);
        }

        if (c == '[') {
            return _.parseBracket();
        }

        if (c == '\\') {
            return _.parseEscapeAtom();
        }

        if (c == '*' or c == '+' or c == '?') {
            return NodeParseResult.fail(CompileError.init(.InvalidQuantifier, "nothing to repeat", pos));
        }

        // Literal UTF-8 code point
        const decoded = decodeUtf8At(_.pattern, pos) orelse {
            return NodeParseResult.fail(CompileError.init(.UnexpectedEof, "unexpected end of pattern", pos));
        };
        _.pos += decoded.len;
        let node = IrNode.init(.Char);
        node.cp = decoded.cp;
        node.icase = _.flags.icase;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", pos));
        };
        return NodeParseResult.ok(id);
    }

    fn parseGroup(*_, depth: usize): NodeParseResult {
        const startPos = _.pos;
        _.pos += 1; // skip '('

        if (_.pos < _.pattern.len and _.pattern[_.pos] == '?') {
            _.pos += 1;
            if (_.pos >= _.pattern.len) {
                return NodeParseResult.fail(CompileError.init(.InvalidGroupSyntax, "unterminated group", startPos));
            }
            const tag = _.pattern[_.pos];

            // Non-capturing group `(?:...)`
            if (tag == ':') {
                _.pos += 1;
                const inner = _.parseDisjunction(depth + 1);
                if (inner.err != null) return inner;
                if (_.pos >= _.pattern.len or _.pattern[_.pos] != ')') {
                    return NodeParseResult.fail(CompileError.init(.UnmatchedParen, "expected ')'", _.pos));
                }
                _.pos += 1;
                return inner;
            }

            // Positive/negative lookahead `(?=...)` / `(?!...)`
            if (tag == '=' or tag == '!') {
                _.pos += 1;
                const inner = _.parseDisjunction(depth + 1);
                if (inner.err != null) return inner;
                if (_.pos >= _.pattern.len or _.pattern[_.pos] != ')') {
                    return NodeParseResult.fail(CompileError.init(.UnmatchedParen, "expected ')'", _.pos));
                }
                _.pos += 1;
                let node = IrNode.init(.Lookaround);
                node.lookaroundKind = if (tag == '=') .PosAhead else .NegAhead;
                node.child = inner.id;
                const id = _.arena.pushNode(node) orelse {
                    return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
                };
                return NodeParseResult.ok(id);
            }

            // Lookbehind `(?<=...)` / `(?<!...)` OR Named capture group `(?<name>...)`
            if (tag == '<') {
                _.pos += 1;
                if (_.pos < _.pattern.len and (_.pattern[_.pos] == '=' or _.pattern[_.pos] == '!')) {
                    const lbTag = _.pattern[_.pos];
                    _.pos += 1;
                    const inner = _.parseDisjunction(depth + 1);
                    if (inner.err != null) return inner;
                    if (_.pos >= _.pattern.len or _.pattern[_.pos] != ')') {
                        return NodeParseResult.fail(CompileError.init(.UnmatchedParen, "expected ')'", _.pos));
                    }
                    _.pos += 1;
                    let node = IrNode.init(.Lookaround);
                    node.lookaroundKind = if (lbTag == '=') .PosBehind else .NegBehind;
                    node.child = inner.id;
                    const id = _.arena.pushNode(node) orelse {
                        return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
                    };
                    return NodeParseResult.ok(id);
                }

                // Named capture `(?<name>...)`
                const nameStart = _.pos;
                while (_.pos < _.pattern.len and _.pattern[_.pos] != '>') {
                    _.pos += 1;
                }
                if (_.pos >= _.pattern.len or _.pos == nameStart) {
                    return NodeParseResult.fail(CompileError.init(.InvalidGroupSyntax, "invalid named capture group", startPos));
                }
                const gName = _.pattern[nameStart.._.pos];
                _.pos += 1; // skip '>'
                if (_.arena.lookupNamedGroup(gName) != null) {
                    return NodeParseResult.fail(CompileError.init(.DuplicateGroupName, "duplicate capture group name", nameStart));
                }
                if (_.arena.groupCount + 1 >= MAX_CAPTURES) {
                    return NodeParseResult.fail(CompileError.init(.TooManyCaptures, "too many capture groups", startPos));
                }
                _.arena.groupCount += 1;
                const gIdx = _.arena.groupCount;
                _.arena.namedGroups.append(_.arena.allocator, NamedGroupEntry {
                    name: gName,
                    groupIndex: gIdx,
                }) catch {
                    return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
                };
                const inner = _.parseDisjunction(depth + 1);
                if (inner.err != null) return inner;
                if (_.pos >= _.pattern.len or _.pattern[_.pos] != ')') {
                    return NodeParseResult.fail(CompileError.init(.UnmatchedParen, "expected ')'", _.pos));
                }
                _.pos += 1;
                let node = IrNode.init(.Capture);
                node.groupIndex = gIdx;
                node.child = inner.id;
                const id = _.arena.pushNode(node) orelse {
                    return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
                };
                return NodeParseResult.ok(id);
            }

            return NodeParseResult.fail(CompileError.init(.InvalidGroupSyntax, "unsupported group modifier", startPos));
        }

        // Standard capturing group `(...)`
        if (_.arena.groupCount + 1 >= MAX_CAPTURES) {
            return NodeParseResult.fail(CompileError.init(.TooManyCaptures, "too many capture groups", startPos));
        }
        _.arena.groupCount += 1;
        const gIdx = _.arena.groupCount;
        const inner = _.parseDisjunction(depth + 1);
        if (inner.err != null) return inner;
        if (_.pos >= _.pattern.len or _.pattern[_.pos] != ')') {
            return NodeParseResult.fail(CompileError.init(.UnmatchedParen, "expected ')'", _.pos));
        }
        _.pos += 1;
        let node = IrNode.init(.Capture);
        node.groupIndex = gIdx;
        node.child = inner.id;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
        };
        return NodeParseResult.ok(id);
    }

    fn parseEscapeAtom(*_): NodeParseResult {
        const escPos = _.pos;
        _.pos += 1; // skip '\'
        if (_.pos >= _.pattern.len) {
            return NodeParseResult.fail(CompileError.init(.InvalidEscape, "trailing backslash", escPos));
        }
        const c = _.pattern[_.pos];

        // Word boundaries \b / \B
        if (c == 'b' or c == 'B') {
            _.pos += 1;
            let node = IrNode.init(.WordBoundary);
            node.invert = c == 'B';
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", escPos));
            };
            return NodeParseResult.ok(id);
        }

        // Shorthand character classes \d \D \w \W \s \S
        if (c == 'd' or c == 'D' or c == 'w' or c == 'W' or c == 's' or c == 'S') {
            _.pos += 1;
            let node = IrNode.init(.BuiltinClass);
            node.builtinClass = switch (c) {
                'd' => .Digit,
                'D' => .NotDigit,
                'w' => .Word,
                'W' => .NotWord,
                's' => .Space,
                else => .NotSpace,
            };
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", escPos));
            };
            return NodeParseResult.ok(id);
        }

        // Unicode property escape `\p{...}` / `\P{...}`
        if (c == 'p' or c == 'P') {
            _.pos += 1;
            if (_.pos >= _.pattern.len or _.pattern[_.pos] != '{') {
                return NodeParseResult.fail(CompileError.init(.InvalidUnicodeProperty, "expected '{' after \\p", escPos));
            }
            _.pos += 1;
            const pStart = _.pos;
            while (_.pos < _.pattern.len and _.pattern[_.pos] != '}') {
                _.pos += 1;
            }
            if (_.pos >= _.pattern.len) {
                return NodeParseResult.fail(CompileError.init(.InvalidUnicodeProperty, "unclosed \\p{...}", escPos));
            }
            const propName = _.pattern[pStart.._.pos];
            _.pos += 1; // skip '}'
            if (lookupUnicodeProperty(propName) == null) {
                return NodeParseResult.fail(CompileError.init(.InvalidUnicodeProperty, "unknown Unicode property", pStart));
            }
            let node = IrNode.init(.UnicodeProp);
            node.propName = propName;
            node.invert = c == 'P';
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", escPos));
            };
            return NodeParseResult.ok(id);
        }

        // Named backreference `\k<name>`
        if (c == 'k' and _.pos + 1 < _.pattern.len and _.pattern[_.pos + 1] == '<') {
            _.pos += 2;
            const nStart = _.pos;
            while (_.pos < _.pattern.len and _.pattern[_.pos] != '>') {
                _.pos += 1;
            }
            if (_.pos >= _.pattern.len or _.pos == nStart) {
                return NodeParseResult.fail(CompileError.init(.InvalidBackreference, "invalid named backreference", escPos));
            }
            const name = _.pattern[nStart.._.pos];
            _.pos += 1;
            const gIdx = _.arena.lookupNamedGroup(name) orelse {
                return NodeParseResult.fail(CompileError.init(.InvalidBackreference, "unknown named capture group", nStart));
            };
            let node = IrNode.init(.BackRef);
            node.groupIndex = gIdx;
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", escPos));
            };
            return NodeParseResult.ok(id);
        }

        // Numeric backreference `\1`..`\9`
        if (c >= '1' and c <= '9') {
            const numRes = _.readDecUint();
            let node = IrNode.init(.BackRef);
            node.groupIndex = numRes.val;
            const id = _.arena.pushNode(node) orelse {
                return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", escPos));
            };
            return NodeParseResult.ok(id);
        }

        // Single-char escape
        const cp = _.parseEscapeChar(escPos) orelse {
            return NodeParseResult.fail(CompileError.init(.InvalidEscape, "invalid escape sequence", escPos));
        };
        let node = IrNode.init(.Char);
        node.cp = cp;
        node.icase = _.flags.icase;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", escPos));
        };
        return NodeParseResult.ok(id);
    }

    fn parseEscapeChar(*_, escPos: usize): u32? {
        * = escPos;
        if (_.pos >= _.pattern.len) return null;
        const c = _.pattern[_.pos];
        _.pos += 1;
        return switch (c) {
            'n' => '\n',
            'r' => '\r',
            't' => '\t',
            'f' => 0x0C,
            'v' => 0x0B,
            '0' => 0,
            'x' => _.readHexExact(2),
            'u' => {
                if (_.pos < _.pattern.len and _.pattern[_.pos] == '{') {
                    _.pos += 1;
                    let acc: u32 = 0;
                    let count: usize = 0;
                    while (_.pos < _.pattern.len and _.pattern[_.pos] != '}') {
                        const d = hexVal(_.pattern[_.pos]) orelse return null;
                        acc = (acc << 4) | @as(u32, d);
                        if (acc > MAX_CODEPOINT) return null;
                        count += 1;
                        _.pos += 1;
                    }
                    if (count == 0 or _.pos >= _.pattern.len or _.pattern[_.pos] != '}') return null;
                    _.pos += 1;
                    return acc;
                }
                return _.readHexExact(4);
            },
            'c' => {
                if (_.pos >= _.pattern.len) return null;
                const ctrl = _.pattern[_.pos];
                _.pos += 1;
                return @as(u32, ctrl % 32);
            },
            else => @as(u32, c),
        };
    }

    fn readHexExact(*_, n: usize): u32? {
        if (_.pos + n > _.pattern.len) return null;
        let acc: u32 = 0;
        let i: usize = 0;
        while (i < n) {
            const d = hexVal(_.pattern[_.pos + i]) orelse return null;
            acc = (acc << 4) | @as(u32, d);
            i += 1;
        }
        _.pos += n;
        return acc;
    }

    fn parseBracket(*_): NodeParseResult {
        const startPos = _.pos;
        _.pos += 1; // skip '['
        let invert = false;
        if (_.pos < _.pattern.len and _.pattern[_.pos] == '^') {
            invert = true;
            _.pos += 1;
        }

        let set = CodePointSet.init(_.arena.allocator);
        defer set.deinit();

        while (_.pos < _.pattern.len and _.pattern[_.pos] != ']') {
            const itemStart = _.pos;
            // Handle shorthand class escapes inside `[...]`
            if (_.pattern[_.pos] == '\\' and _.pos + 1 < _.pattern.len) {
                const next = _.pattern[_.pos + 1];
                if (next == 'd' or next == 'D' or next == 'w' or next == 'W' or next == 's' or next == 'S') {
                    _.pos += 2;
                    addBuiltinToSet(&set, next);
                    continue;
                }
                if (next == 'p' or next == 'P') {
                    _.pos += 2;
                    if (_.pos >= _.pattern.len or _.pattern[_.pos] != '{') {
                        return NodeParseResult.fail(CompileError.init(.InvalidUnicodeProperty, "expected '{'", itemStart));
                    }
                    _.pos += 1;
                    const pStart = _.pos;
                    while (_.pos < _.pattern.len and _.pattern[_.pos] != '}') _.pos += 1;
                    if (_.pos >= _.pattern.len) {
                        return NodeParseResult.fail(CompileError.init(.InvalidUnicodeProperty, "unclosed \\p", itemStart));
                    }
                    const propName = _.pattern[pStart.._.pos];
                    _.pos += 1;
                    const ranges = lookupUnicodeProperty(propName) orelse {
                        return NodeParseResult.fail(CompileError.init(.InvalidUnicodeProperty, "unknown Unicode property", pStart));
                    };
                    if (next == 'p') {
                        * = set.addSlice(ranges);
                    } else {
                        let tmp = CodePointSet.fromSlice(_.arena.allocator, ranges) orelse {
                            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", pStart));
                        };
                        defer tmp.deinit();
                        * = tmp.invert();
                        * = set.addSet(&tmp);
                    }
                    continue;
                }
            }

            const firstCp = _.readBracketChar() orelse {
                return NodeParseResult.fail(CompileError.init(.UnclosedBracket, "invalid character in bracket", itemStart));
            };

            // Check for range `a-z`
            if (_.pos + 1 < _.pattern.len and _.pattern[_.pos] == '-' and _.pattern[_.pos + 1] != ']') {
                _.pos += 1; // skip '-'
                const lastCp = _.readBracketChar() orelse {
                    return NodeParseResult.fail(CompileError.init(.InvalidRange, "invalid range end in bracket", _.pos));
                };
                if (firstCp > lastCp) {
                    return NodeParseResult.fail(CompileError.init(.InvalidRange, "character class range out of order", itemStart));
                }
                * = set.add(Interval.new(firstCp, lastCp));
            } else {
                * = set.addOne(firstCp);
            }
        }

        if (_.pos >= _.pattern.len or _.pattern[_.pos] != ']') {
            return NodeParseResult.fail(CompileError.init(.UnclosedBracket, "unclosed character class '['", startPos));
        }
        _.pos += 1; // skip ']'

        const bid = _.arena.pushBracket(invert, &set, _.flags.icase, _.flags.isUnicode()) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
        };
        let node = IrNode.init(.Bracket);
        node.bracketId = bid;
        const id = _.arena.pushNode(node) orelse {
            return NodeParseResult.fail(CompileError.init(.OutOfMemory, "out of memory", startPos));
        };
        return NodeParseResult.ok(id);
    }

    fn readBracketChar(*_): u32? {
        if (_.pos >= _.pattern.len) return null;
        if (_.pattern[_.pos] == '\\') {
            const escPos = _.pos;
            _.pos += 1;
            if (_.pos < _.pattern.len and _.pattern[_.pos] == 'b') {
                _.pos += 1;
                return 0x08; // backspace inside [...]
            }
            return _.parseEscapeChar(escPos);
        }
        const d = decodeUtf8At(_.pattern, _.pos) orelse return null;
        _.pos += d.len;
        return d.cp;
    }
}

struct BraceQuantResult {
    pub matched: bool,
    pub minC: usize,
    pub maxC: usize?,
    pub err: CompileError?,
}

struct DecUintResult {
    pub ok: bool,
    pub val: usize,
}

fn hexVal(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

fn addBuiltinToSet(set: *CodePointSet, tag: u8) {
    if (tag == 'd') {
        * = set.add(Interval.new('0', '9'));
    } else if (tag == 'D') {
        * = set.add(Interval.new(0, '0' - 1));
        * = set.add(Interval.new('9' + 1, MAX_CODEPOINT));
    } else if (tag == 'w') {
        * = set.add(Interval.new('0', '9'));
        * = set.add(Interval.new('A', 'Z'));
        * = set.addOne('_');
        * = set.add(Interval.new('a', 'z'));
    } else if (tag == 'W') {
        let tmp = CodePointSet.init(set.allocator);
        defer tmp.deinit();
        addBuiltinToSet(&tmp, 'w');
        * = tmp.invert();
        * = set.addSet(&tmp);
    } else if (tag == 's') {
        * = set.add(Interval.new(0x09, 0x0D));
        * = set.addOne(' ');
        * = set.addOne(0x00A0);
        * = set.addOne(0x1680);
        * = set.add(Interval.new(0x2000, 0x200A));
        * = set.add(Interval.new(0x2028, 0x2029));
        * = set.addOne(0x202F);
        * = set.addOne(0x205F);
        * = set.addOne(0x3000);
        * = set.addOne(0xFEFF);
    } else if (tag == 'S') {
        let tmp = CodePointSet.init(set.allocator);
        defer tmp.deinit();
        addBuiltinToSet(&tmp, 's');
        * = tmp.invert();
        * = set.addSet(&tmp);
    }
}

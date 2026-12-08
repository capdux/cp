// packages/askama-parser/src/target.cp — Pattern Target AST and recursive-descent parser (mirrors askama_parser::target)
const std = @import("std");
import {
    Span,
    ParseError,
    ParseErrorKind,
    skipWhitespace,
    isIdentStart,
    isIdentContinue,
    isAsciiDigit,
    startsWithAt,
} from "./span.cp";
import {
    NumLit,
    StrLit,
    CharLit,
    parseNumLit,
    parseStrLit,
    parseCharLit,
} from "./literal.cp";

/// Handle index into `TargetArena`.
pub const TargetId = usize;

/// Kind of a destructuring / match pattern `Target` (mirrors `askama_parser::Target<'a>`).
pub enum TargetKind {
    Name,
    Tuple,
    Array,
    Struct,
    NumLit,
    StrLit,
    CharLit,
    BoolLit,
    Path,
    Or,
    Placeholder,
    Rest,
    Ref,
    Mut,
}

/// Named field in a struct pattern (`Struct { field: target }` or shorthand `Struct { field }`).
pub struct NamedTarget {
    pub fieldName: []const u8,
    pub target: TargetId,
    pub isShorthand: bool,
    pub span: Span,
}

/// Arena-stored pattern node.
pub struct TargetNode {
    pub kind: TargetKind,
    pub span: Span,
    pub text: []const u8,
    pub boolVal: bool,
    pub childrenStart: usize,
    pub childrenLen: usize,
    pub fieldsStart: usize,
    pub fieldsLen: usize,
    pub hasRest: bool,

    pub static fn init(kind: TargetKind, span: Span): TargetNode {
        return TargetNode {
            kind: kind,
            span: span,
            text: "",
            boolVal: false,
            childrenStart: 0,
            childrenLen: 0,
            fieldsStart: 0,
            fieldsLen: 0,
            hasRest: false,
        };
    }
}

/// Arena storing all `TargetNode`s, child lists, and named struct pattern fields.
pub struct TargetArena {
    pub nodes: std.ArrayListUnmanaged(TargetNode),
    pub children: std.ArrayListUnmanaged(TargetId),
    pub fields: std.ArrayListUnmanaged(NamedTarget),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): TargetArena {
        return TargetArena {
            nodes: std.ArrayListUnmanaged(TargetNode).empty,
            children: std.ArrayListUnmanaged(TargetId).empty,
            fields: std.ArrayListUnmanaged(NamedTarget).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.children.deinit(_.allocator);
        _.fields.deinit(_.allocator);
    }

    pub fn pushNode(*_, node: TargetNode): TargetId? {
        const id = _.nodes.items.len;
        _.nodes.append(_.allocator, node) catch return null;
        return id;
    }

    pub fn get(id: TargetId): TargetNode {
        return _.nodes.items[id];
    }

    pub fn childrenOf(id: TargetId): []const TargetId {
        const n = _.nodes.items[id];
        return _.children.items[n.childrenStart..n.childrenStart + n.childrenLen];
    }

    pub fn fieldsOf(id: TargetId): []const NamedTarget {
        const n = _.nodes.items[id];
        return _.fields.items[n.fieldsStart..n.fieldsStart + n.fieldsLen];
    }

    pub fn count(): usize {
        return _.nodes.items.len;
    }
}

/// Result of parsing a pattern target.
pub struct TargetParseResult {
    pub id: TargetId,
    pub nextPos: usize,
    pub err: ParseError?,

    pub static fn ok(id: TargetId, nextPos: usize): TargetParseResult {
        return TargetParseResult { id: id, nextPos: nextPos, err: null };
    }

    pub static fn fail(e: ParseError): TargetParseResult {
        return TargetParseResult { id: 0, nextPos: e.span.start, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Parse a full pattern target including top-level `|` or-patterns (`A | B | C`).
pub fn parseTarget(arena: *TargetArena, src: []const u8, startPos: usize, depth: usize): TargetParseResult {
    if (depth > 64) {
        return TargetParseResult.fail(ParseError.atOffset(.MaxRecursionDepth, "pattern nesting too deep", src, startPos));
    }

    let pos = skipWhitespace(src, startPos);
    // Optional leading `|` in Rust match arms
    if (pos < src.len and src[pos] == '|' and !(pos + 1 < src.len and src[pos + 1] == '|')) {
        pos = skipWhitespace(src, pos + 1);
    }

    const first = parseSingleTarget(arena, src, pos, depth + 1);
    if (first.err != null) return first;

    let curPos = skipWhitespace(src, first.nextPos);
    if (!(curPos < src.len and src[curPos] == '|' and !(curPos + 1 < src.len and src[curPos + 1] == '|'))) {
        return first;
    }

    let alts = std.ArrayListUnmanaged(TargetId).empty;
    defer alts.deinit(arena.allocator);
    alts.append(arena.allocator, first.id) catch {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, curPos));
    };

    while (curPos < src.len and src[curPos] == '|' and !(curPos + 1 < src.len and src[curPos + 1] == '|')) {
        curPos = skipWhitespace(src, curPos + 1);
        const alt = parseSingleTarget(arena, src, curPos, depth + 1);
        if (alt.err != null) return alt;
        alts.append(arena.allocator, alt.id) catch {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, curPos));
        };
        curPos = skipWhitespace(src, alt.nextPos);
    }

    const childrenStart = arena.children.items.len;
    arena.children.appendSlice(arena.allocator, alts.items) catch {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, curPos));
    };
    let node = TargetNode.init(.Or, Span.init(pos, curPos));
    node.childrenStart = childrenStart;
    node.childrenLen = alts.items.len;
    const id = arena.pushNode(node) orelse {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, curPos));
    };
    return TargetParseResult.ok(id, curPos);
}

/// Parse a single (non-or) pattern target.
pub fn parseSingleTarget(arena: *TargetArena, src: []const u8, startPos: usize, depth: usize): TargetParseResult {
    let pos = skipWhitespace(src, startPos);
    if (pos >= src.len) {
        return TargetParseResult.fail(ParseError.atOffset(.UnexpectedEof, "expected pattern target", src, pos));
    }

    // Rest pattern `..`
    if (startsWithAt(src, pos, "..")) {
        const node = TargetNode.init(.Rest, Span.init(pos, pos + 2));
        const id = arena.pushNode(node) orelse {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return TargetParseResult.ok(id, pos + 2);
    }

    // Tuple pattern `(a, b, ..)`
    if (src[pos] == '(') {
        return parseTupleTarget(arena, src, pos, "", depth + 1);
    }

    // Array / slice pattern `[a, b, ..]`
    if (src[pos] == '[') {
        return parseArrayTarget(arena, src, pos, depth + 1);
    }

    // String literal pattern `"..."` / `b"..."` / `r#"..."#`
    if (src[pos] == '"' or (pos + 1 < src.len and (src[pos] == 'b' or src[pos] == 'c') and src[pos + 1] == '"')) {
        const sr = parseStrLit(src, pos);
        if (e := sr.err) return TargetParseResult.fail(e);
        let node = TargetNode.init(.StrLit, sr.lit.span);
        node.text = sr.lit.content;
        const id = arena.pushNode(node) orelse {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return TargetParseResult.ok(id, sr.nextPos);
    }

    // Char literal pattern `'a'` / `b'a'`
    if (src[pos] == '\'' or (pos + 1 < src.len and src[pos] == 'b' and src[pos + 1] == '\'')) {
        const cr = parseCharLit(src, pos);
        if (e := cr.err) return TargetParseResult.fail(e);
        let node = TargetNode.init(.CharLit, cr.lit.span);
        node.text = cr.lit.content;
        const id = arena.pushNode(node) orelse {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return TargetParseResult.ok(id, cr.nextPos);
    }

    // Numeric literal pattern (including negative `-42`)
    if (isAsciiDigit(src[pos]) or (src[pos] == '-' and pos + 1 < src.len and isAsciiDigit(src[pos + 1]))) {
        const numStart = pos;
        if (src[pos] == '-') pos += 1;
        const nr = parseNumLit(src, pos);
        if (e := nr.err) return TargetParseResult.fail(e);
        let node = TargetNode.init(.NumLit, Span.init(numStart, nr.nextPos));
        node.text = src[numStart..nr.nextPos];
        const id = arena.pushNode(node) orelse {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, numStart));
        };
        return TargetParseResult.ok(id, nr.nextPos);
    }

    // Reference pattern `&pat`
    if (src[pos] == '&') {
        const inner = parseSingleTarget(arena, src, pos + 1, depth + 1);
        if (inner.err != null) return inner;
        const cStart = arena.children.items.len;
        arena.children.append(arena.allocator, inner.id) catch {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        let node = TargetNode.init(.Ref, Span.init(pos, inner.nextPos));
        node.childrenStart = cStart;
        node.childrenLen = 1;
        const id = arena.pushNode(node) orelse {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return TargetParseResult.ok(id, inner.nextPos);
    }

    // Identifier, placeholder `_`, bool literal, path `A::B`, tuple struct `Some(x)`, struct `Point { x, y }`
    if (isIdentStart(src[pos]) or startsWithAt(src, pos, "::")) {
        const identStart = pos;
        if (startsWithAt(src, pos, "::")) {
            pos += 2;
        }
        while (pos < src.len and isIdentContinue(src[pos])) {
            pos += 1;
        }
        let isPath = false;
        while (startsWithAt(src, pos, "::")) {
            isPath = true;
            pos += 2;
            while (pos < src.len and isIdentContinue(src[pos])) {
                pos += 1;
            }
        }
        const word = src[identStart..pos];

        if (!isPath and std.mem.eql(u8, word, "_")) {
            const node = TargetNode.init(.Placeholder, Span.init(identStart, pos));
            const id = arena.pushNode(node) orelse {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
            };
            return TargetParseResult.ok(id, pos);
        }

        if (!isPath and (std.mem.eql(u8, word, "true") or std.mem.eql(u8, word, "false"))) {
            let node = TargetNode.init(.BoolLit, Span.init(identStart, pos));
            node.text = word;
            node.boolVal = std.mem.eql(u8, word, "true");
            const id = arena.pushNode(node) orelse {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
            };
            return TargetParseResult.ok(id, pos);
        }

        if (!isPath and std.mem.eql(u8, word, "mut")) {
            const inner = parseSingleTarget(arena, src, pos, depth + 1);
            if (inner.err != null) return inner;
            const cStart = arena.children.items.len;
            arena.children.append(arena.allocator, inner.id) catch {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
            };
            let node = TargetNode.init(.Mut, Span.init(identStart, inner.nextPos));
            node.childrenStart = cStart;
            node.childrenLen = 1;
            const id = arena.pushNode(node) orelse {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
            };
            return TargetParseResult.ok(id, inner.nextPos);
        }

        const afterWord = skipWhitespace(src, pos);
        // Tuple variant/struct: `Some(x, y)`
        if (afterWord < src.len and src[afterWord] == '(') {
            return parseTupleTarget(arena, src, afterWord, word, depth + 1);
        }
        // Struct pattern: `Point { x, y: z, .. }`
        if (afterWord < src.len and src[afterWord] == '{') {
            return parseStructTarget(arena, src, afterWord, word, identStart, depth + 1);
        }

        let node = TargetNode.init(if (isPath) .Path else .Name, Span.init(identStart, pos));
        node.text = word;
        const id = arena.pushNode(node) orelse {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
        };
        return TargetParseResult.ok(id, pos);
    }

    return TargetParseResult.fail(ParseError.atOffset(.InvalidTarget, "unexpected token in pattern target", src, pos));
}

fn parseTupleTarget(
    arena: *TargetArena,
    src: []const u8,
    openPos: usize,
    pathName: []const u8,
    depth: usize,
): TargetParseResult {
    let pos = skipWhitespace(src, openPos + 1);
    let items = std.ArrayListUnmanaged(TargetId).empty;
    defer items.deinit(arena.allocator);
    let hasRest = false;

    while (pos < src.len and src[pos] != ')') {
        const item = parseTarget(arena, src, pos, depth + 1);
        if (item.err != null) return item;
        if (arena.get(item.id).kind == .Rest) {
            hasRest = true;
        }
        items.append(arena.allocator, item.id) catch {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        pos = skipWhitespace(src, item.nextPos);
        if (pos < src.len and src[pos] == ',') {
            pos = skipWhitespace(src, pos + 1);
        } else {
            break;
        }
    }

    if (pos >= src.len or src[pos] != ')') {
        return TargetParseResult.fail(ParseError.atOffset(.InvalidTarget, "expected ')' to close tuple pattern", src, pos));
    }
    pos += 1;

    const cStart = arena.children.items.len;
    arena.children.appendSlice(arena.allocator, items.items) catch {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    let node = TargetNode.init(.Tuple, Span.init(openPos, pos));
    node.text = pathName;
    node.childrenStart = cStart;
    node.childrenLen = items.items.len;
    node.hasRest = hasRest;
    const id = arena.pushNode(node) orelse {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    return TargetParseResult.ok(id, pos);
}

fn parseArrayTarget(arena: *TargetArena, src: []const u8, openPos: usize, depth: usize): TargetParseResult {
    let pos = skipWhitespace(src, openPos + 1);
    let items = std.ArrayListUnmanaged(TargetId).empty;
    defer items.deinit(arena.allocator);
    let hasRest = false;

    while (pos < src.len and src[pos] != ']') {
        const item = parseTarget(arena, src, pos, depth + 1);
        if (item.err != null) return item;
        if (arena.get(item.id).kind == .Rest) hasRest = true;
        items.append(arena.allocator, item.id) catch {
            return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        pos = skipWhitespace(src, item.nextPos);
        if (pos < src.len and src[pos] == ',') {
            pos = skipWhitespace(src, pos + 1);
        } else {
            break;
        }
    }

    if (pos >= src.len or src[pos] != ']') {
        return TargetParseResult.fail(ParseError.atOffset(.InvalidTarget, "expected ']' to close array pattern", src, pos));
    }
    pos += 1;

    const cStart = arena.children.items.len;
    arena.children.appendSlice(arena.allocator, items.items) catch {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    let node = TargetNode.init(.Array, Span.init(openPos, pos));
    node.childrenStart = cStart;
    node.childrenLen = items.items.len;
    node.hasRest = hasRest;
    const id = arena.pushNode(node) orelse {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    return TargetParseResult.ok(id, pos);
}

fn parseStructTarget(
    arena: *TargetArena,
    src: []const u8,
    openPos: usize,
    structPath: []const u8,
    spanStart: usize,
    depth: usize,
): TargetParseResult {
    let pos = skipWhitespace(src, openPos + 1);
    let fList = std.ArrayListUnmanaged(NamedTarget).empty;
    defer fList.deinit(arena.allocator);
    let hasRest = false;

    while (pos < src.len and src[pos] != '}') {
        if (startsWithAt(src, pos, "..")) {
            hasRest = true;
            pos = skipWhitespace(src, pos + 2);
            if (pos < src.len and src[pos] == ',') pos = skipWhitespace(src, pos + 1);
            break;
        }
        const fStart = pos;
        if (!isIdentStart(src[pos])) {
            return TargetParseResult.fail(ParseError.atOffset(.InvalidTarget, "expected field name in struct pattern", src, pos));
        }
        while (pos < src.len and isIdentContinue(src[pos])) {
            pos += 1;
        }
        const fName = src[fStart..pos];
        pos = skipWhitespace(src, pos);
        if (pos < src.len and src[pos] == ':') {
            pos = skipWhitespace(src, pos + 1);
            const sub = parseTarget(arena, src, pos, depth + 1);
            if (sub.err != null) return sub;
            fList.append(arena.allocator, NamedTarget {
                fieldName: fName,
                target: sub.id,
                isShorthand: false,
                span: Span.init(fStart, sub.nextPos),
            }) catch {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, fStart));
            };
            pos = skipWhitespace(src, sub.nextPos);
        } else {
            let shortNode = TargetNode.init(.Name, Span.init(fStart, fStart + fName.len));
            shortNode.text = fName;
            const subId = arena.pushNode(shortNode) orelse {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, fStart));
            };
            fList.append(arena.allocator, NamedTarget {
                fieldName: fName,
                target: subId,
                isShorthand: true,
                span: Span.init(fStart, fStart + fName.len),
            }) catch {
                return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, fStart));
            };
        }
        if (pos < src.len and src[pos] == ',') {
            pos = skipWhitespace(src, pos + 1);
        } else {
            break;
        }
    }

    if (pos >= src.len or src[pos] != '}') {
        return TargetParseResult.fail(ParseError.atOffset(.InvalidTarget, "expected '}' to close struct pattern", src, pos));
    }
    pos += 1;

    const fStartIdx = arena.fields.items.len;
    arena.fields.appendSlice(arena.allocator, fList.items) catch {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, spanStart));
    };
    let node = TargetNode.init(.Struct, Span.init(spanStart, pos));
    node.text = structPath;
    node.fieldsStart = fStartIdx;
    node.fieldsLen = fList.items.len;
    node.hasRest = hasRest;
    const id = arena.pushNode(node) orelse {
        return TargetParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, spanStart));
    };
    return TargetParseResult.ok(id, pos);
}

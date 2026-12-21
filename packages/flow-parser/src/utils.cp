// flow-parser/src/utils.cp — Reserved words, GenID, SyntaxError, UTF-8 decoder, Docblock parser, AST Builders
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    AstNode,
    Comment,
    CommentType,
    FlowParserError,
    LiteralKind,
    NodeKind,
    Position,
    Range,
    SourceLocation,
    SyntaxErrorInfo,
    FLAG_COMPUTED,
    FLAG_EXPRESSION,
    FLAG_METHOD,
    FLAG_OPTIONAL,
    FLAG_PREFIX,
    FLAG_SHORTHAND,
} from "./types.cp";

pub fn isReservedWord(name: []const u8): bool {
    const reserved: [38][]const u8 = .{
        "await",      "break",    "case",       "catch",    "class",
        "const",      "continue", "debugger",   "default",  "delete",
        "do",         "else",     "enum",       "export",   "extends",
        "false",      "finally",  "for",        "function", "if",
        "import",     "in",       "instanceof", "new",      "null",
        "return",     "super",    "switch",     "this",     "throw",
        "true",       "try",      "typeof",     "var",      "void",
        "while",      "with",     "yield",
    };
    for (w of reserved) {
        if (std.mem.eql(u8, name, w)) return true;
    }
    return false;
}

pub fn isContextualKeyword(name: []const u8): bool {
    const words: [25][]const u8 = .{
        "as",       "async",    "component", "declare",   "from",
        "get",      "hook",     "implements","infer",     "interface",
        "is",       "keyof",    "let",       "match",     "of",
        "opaque",   "readonly", "record",    "renders",   "satisfies",
        "set",      "static",   "type",      "asserts",   "namespace",
    };
    for (w of words) {
        if (std.mem.eql(u8, name, w)) return true;
    }
    return false;
}

pub fn createSyntaxError(node: *const AstNode, message: []const u8): SyntaxErrorInfo {
    return SyntaxErrorInfo{
        message: message,
        line: node.loc.start.line,
        column: node.loc.start.column,
    };
}

pub const GEN_PREFIX: []const u8 = "$$gen$";

pub struct GenID {
    pub alloc: std.mem.Allocator,
    pub genN: usize = 0,
    pub prefix: []u8,
    pub used: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(alloc: std.mem.Allocator, uniqueTransformPrefix: []const u8): !GenID {
        const pfx = try std.fmt.allocPrint(alloc, "{s}{s}", .{ GEN_PREFIX, uniqueTransformPrefix });
        return GenID{
            alloc: alloc,
            genN: 0,
            prefix: pfx,
        };
    }

    pub fn deinit(*_) {
        for (u of _.used.items) {
            unsafe { _.alloc.free(u); }
        }
        _.used.deinit(_.alloc);
        unsafe { _.alloc.free(_.prefix); }
    }

    pub fn hasUsed(name: []const u8): bool {
        for (u of _.used.items) {
            if (std.mem.eql(u8, u, name)) return true;
        }
        return false;
    }

    pub fn addUsage(*_, name: []const u8): !void {
        if (std.mem.startsWith(u8, name, _.prefix) && !_.hasUsed(name)) {
            const dup = try unsafe { _.alloc.dupe(u8, name) };
            try _.used.append(_.alloc, dup);
        }
    }

    pub fn id(*_): ![]const u8 {
        while (true) {
            const candidate = try std.fmt.allocPrint(_.alloc, "{s}{d}", .{ _.prefix, _.genN });
            _.genN += 1;
            if (!_.hasUsed(candidate)) {
                try _.used.append(_.alloc, candidate);
                return candidate;
            }
            unsafe { _.alloc.free(candidate); }
        }
    }
}

/// Decode a UTF-8 encoded string from a byte buffer with known length.
/// Mirrors HermesParserDecodeUTF8String.js:
/// - Reads all bytes up to length including null bytes.
/// - Preserves surrogate-pair encoded code points (WTF-8 / CESU-8).
pub fn decodeUTF8String(alloc: std.mem.Allocator, ptrIn: usize, length: usize, heap: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let ptr: usize = ptrIn;
    const endPtr: usize = @min(ptrIn + length, heap.len);
    while (ptr < endPtr) {
        const b0: u32 = heap[ptr];
        ptr += 1;
        if ((b0 & 0x80) == 0) {
            try out.appendByte(@intCast(b0));
            continue;
        }
        if (ptr >= endPtr) {
            try out.appendByte(@intCast(b0));
            break;
        }
        const b1: u32 = heap[ptr] & 0x3f;
        ptr += 1;
        if ((b0 & 0xe0) == 0xc0) {
            const cp: u21 = @intCast(((b0 & 0x1f) << 6) | b1);
            let buf: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(cp, &buf) catch 0;
            if (n > 0) {
                try out.appendSlice(buf[0..n]);
            }
            continue;
        }
        if (ptr >= endPtr) break;
        const b2: u32 = heap[ptr] & 0x3f;
        ptr += 1;
        let cp32: u32 = 0;
        if ((b0 & 0xf0) == 0xe0) {
            cp32 = ((b0 & 0x0f) << 12) | (b1 << 6) | b2;
        } else {
            if (ptr >= endPtr) break;
            const b3: u32 = heap[ptr] & 0x3f;
            ptr += 1;
            cp32 = ((b0 & 0x07) << 18) | (b1 << 12) | (b2 << 6) | b3;
        }
        if (cp32 <= 0x10ffff) {
            if (cp32 >= 0xd800 && cp32 <= 0xdfff) {
                // Preserve raw 3-byte CESU-8 surrogate encoding
                try out.appendByte(@intCast(0xe0 | ((cp32 >> 12) & 0x0f)));
                try out.appendByte(@intCast(0x80 | ((cp32 >> 6) & 0x3f)));
                try out.appendByte(@intCast(0x80 | (cp32 & 0x3f)));
            } else {
                const cp: u21 = @intCast(cp32);
                let buf: [4]u8 = undefined;
                const n = std.unicode.utf8Encode(cp, &buf) catch 0;
                if (n > 0) {
                    try out.appendSlice(buf[0..n]);
                }
            }
        }
    }
    return out.toOwnedSlice();
}

pub struct DocblockDirective {
    pub name: []const u8,
    pub values: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
}

pub struct DocblockResult {
    pub directives: std.ArrayListUnmanaged(DocblockDirective) = std.ArrayListUnmanaged(DocblockDirective).empty,
    pub comment: Comment,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.directives.items) {
            d.values.deinit(alloc);
        }
        _.directives.deinit(alloc);
    }

    pub fn get(name: []const u8): ([]const []const u8)? {
        for (d of _.directives.items) {
            if (std.mem.eql(u8, d.name, name)) {
                return d.values.items;
            }
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }
}

fn isDirectiveNameChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_' || c == '-';
}

/// Parse directives like `@flow strict-local`, `@format`, `@noflow` from a block comment body.
pub fn parseDocblockString(alloc: std.mem.Allocator, docblock: []const u8): !std.ArrayListUnmanaged(DocblockDirective) {
    let result = std.ArrayListUnmanaged(DocblockDirective).empty;
    let start: usize = 0;
    while (start <= docblock.len) {
        let end: usize = start;
        while (end < docblock.len && docblock[end] != '\n') {
            end += 1;
        }
        let line = docblock[start..end];
        // Trim leading whitespace
        line = std.mem.trimStart(u8, line, " \t\r");
        // Strip leading "* " or "*"
        if (line.len > 0 && line[0] == '*') {
            line = line[1..];
            if (line.len > 0 && line[0] == ' ') {
                line = line[1..];
            }
        }
        line = std.mem.trim(u8, line, " \t\r");
        if (line.len > 1 && line[0] == '@') {
            let nameEnd: usize = 1;
            while (nameEnd < line.len && isDirectiveNameChar(line[nameEnd])) {
                nameEnd += 1;
            }
            if (nameEnd > 1) {
                const validRest = nameEnd == line.len || line[nameEnd] == ' ';
                if (validRest) {
                    const name = line[1..nameEnd];
                    const val = if (nameEnd < line.len) std.mem.trim(u8, line[nameEnd..], " \t\r") else "";
                    let foundIdx: usize? = null;
                    let idx: usize = 0;
                    while (idx < result.items.len) {
                        if (std.mem.eql(u8, result.items[idx].name, name)) {
                            foundIdx = idx;
                            break;
                        }
                        idx += 1;
                    }
                    if (fi := foundIdx) {
                        try result.items[fi].values.append(alloc, val);
                    } else {
                        let dir = DocblockDirective{ name: name };
                        try dir.values.append(alloc, val);
                        try result.append(alloc, dir);
                    }
                }
            }
        }
        if (end >= docblock.len) break;
        start = end + 1;
    }
    return result;
}

/// Extract module docblock from a Program AST node and its comments array.
pub fn getModuleDocblock(alloc: std.mem.Allocator, program: *const AstNode, comments: []const Comment): !DocblockResult? {
    if (program.kind != .Program) return null;
    if (comments.len == 0) return null;

    let firstComment: Comment? = null;
    const first = comments[0];
    if (first.kind == .Block) {
        firstComment = first;
    } else if (comments.len > 1) {
        const second = comments[1];
        if (first.kind == .Line && first.range.start == 0 && second.kind == .Block) {
            firstComment = second;
        }
    }
    if (fc := firstComment) {
        const body = program.getChildList("body");
        if (body.len > 0 && body[0].range.start < fc.range.start) {
            return null;
        }
        const dirs = try parseDocblockString(alloc, fc.value);
        return DocblockResult{
            directives: dirs,
            comment: fc,
        };
    }
    return null;
}

/// Fast check whether source code contains a `@flow` pragma in leading comments.
pub fn hasFlowPragmaInComments(alloc: std.mem.Allocator, comments: []const Comment): bool {
    for (c of comments) {
        if (c.kind == .Block) {
            let dirs = parseDocblockString(alloc, c.value) catch return false;
            defer {
                for (*d of dirs.items) d.values.deinit(alloc);
                dirs.deinit(alloc);
            }
            for (d of dirs.items) {
                if (std.mem.eql(u8, d.name, "noflow")) return false;
                if (std.mem.eql(u8, d.name, "flow")) return true;
            }
        } else if (c.kind == .Line) {
            if (std.mem.indexOf(u8, c.value, "@noflow") != null) return false;
            if (std.mem.indexOf(u8, c.value, "@flow") != null) return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// AST Builders (port of dist/utils/Builders.js)
// ---------------------------------------------------------------------------

pub fn createDefaultPosition(): Position {
    return Position{ line: 1, column: 0 };
}

pub struct NodeBuildInfo {
    pub loc: SourceLocation? = null,
    pub range: Range? = null,
    pub parent: (*AstNode)? = null,
}

pub fn applyBuildInfo(node: *AstNode, info: NodeBuildInfo?) {
    if (inf := info) {
        if (l := inf.loc) {
            node.loc = l;
        } else {
            node.loc = SourceLocation.default();
        }
        if (r := inf.range) {
            node.range = r;
        } else {
            node.range = Range{ start: 0, end: 0 };
        }
        node.parent = inf.parent;
    } else {
        node.loc = SourceLocation.default();
        node.range = Range{ start: 0, end: 0 };
        node.parent = null;
    }
}

pub fn ident(alloc: std.mem.Allocator, name: []const u8, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .Identifier);
    node.name = name;
    node.setFlag(FLAG_OPTIONAL, false);
    try node.setChild(alloc, "typeAnnotation", null);
    applyBuildInfo(node, info);
    return node;
}

pub fn stringLiteral(alloc: std.mem.Allocator, value: []const u8, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .Literal);
    node.strValue = value;
    node.raw = try std.fmt.allocPrint(alloc, "\"{s}\"", .{value});
    node.literalKind = .string;
    applyBuildInfo(node, info);
    return node;
}

pub fn numberLiteral(alloc: std.mem.Allocator, value: f64, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .Literal);
    node.numValue = value;
    node.raw = try std.fmt.allocPrint(alloc, "{d}", .{value});
    node.literalKind = .numeric;
    applyBuildInfo(node, info);
    return node;
}

pub fn booleanLiteral(alloc: std.mem.Allocator, value: bool, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .Literal);
    node.boolValue = value;
    node.raw = if (value) "true" else "false";
    node.literalKind = .boolean;
    applyBuildInfo(node, info);
    return node;
}

pub fn nullLiteral(alloc: std.mem.Allocator, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .Literal);
    node.raw = "null";
    node.literalKind = .null_;
    applyBuildInfo(node, info);
    return node;
}

pub fn logicalExpression(alloc: std.mem.Allocator, operator: []const u8, left: *AstNode, right: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .LogicalExpression);
    node.operator = operator;
    try node.setChild(alloc, "left", left);
    try node.setChild(alloc, "right", right);
    applyBuildInfo(node, info);
    return node;
}

pub fn conjunction(alloc: std.mem.Allocator, tests: []const *AstNode): !*AstNode {
    if (tests.len == 0) return FlowParserError.InvalidMutation;
    let acc = tests[0];
    let i: usize = 1;
    while (i < tests.len) {
        acc = try logicalExpression(alloc, "&&", acc, tests[i], null);
        i += 1;
    }
    return acc;
}

pub fn disjunction(alloc: std.mem.Allocator, tests: []const *AstNode): !*AstNode {
    if (tests.len == 0) return FlowParserError.InvalidMutation;
    let acc = tests[0];
    let i: usize = 1;
    while (i < tests.len) {
        acc = try logicalExpression(alloc, "||", acc, tests[i], null);
        i += 1;
    }
    return acc;
}

pub fn variableDeclaration(alloc: std.mem.Allocator, kind: []const u8, id: *AstNode, initExpr: (*AstNode)?, info: NodeBuildInfo?): !*AstNode {
    const declarator = try AstNode.create(alloc, .VariableDeclarator);
    try declarator.setChild(alloc, "id", id);
    try declarator.setChild(alloc, "init", initExpr);
    applyBuildInfo(declarator, null);

    const decl = try AstNode.create(alloc, .VariableDeclaration);
    decl.kindStr = kind;
    try decl.appendChild(alloc, "declarations", declarator);
    applyBuildInfo(decl, info);
    return decl;
}

pub fn callExpression(alloc: std.mem.Allocator, callee: *AstNode, args: []const *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .CallExpression);
    try node.setChild(alloc, "callee", callee);
    try node.setChild(alloc, "typeArguments", null);
    try node.setChildList(alloc, "arguments", args);
    node.setFlag(FLAG_OPTIONAL, false);
    applyBuildInfo(node, info);
    return node;
}

pub fn memberExpression(alloc: std.mem.Allocator, object: *AstNode, prop: *AstNode, computed: bool, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .MemberExpression);
    try node.setChild(alloc, "object", object);
    try node.setChild(alloc, "property", prop);
    node.setFlag(FLAG_COMPUTED, computed);
    node.setFlag(FLAG_OPTIONAL, false);
    applyBuildInfo(node, info);
    return node;
}

pub fn throwStatement(alloc: std.mem.Allocator, arg: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const errId = try ident(alloc, "Error", null);
    const errArgs: [1]*AstNode = .{arg};
    const call = try callExpression(alloc, errId, &errArgs, null);
    const node = try AstNode.create(alloc, .ThrowStatement);
    try node.setChild(alloc, "argument", call);
    applyBuildInfo(node, info);
    return node;
}

pub fn blockStatement(alloc: std.mem.Allocator, stmts: []const *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .BlockStatement);
    try node.setChildList(alloc, "body", stmts);
    applyBuildInfo(node, info);
    return node;
}

pub fn returnStatement(alloc: std.mem.Allocator, arg: (*AstNode)?, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .ReturnStatement);
    try node.setChild(alloc, "argument", arg);
    applyBuildInfo(node, info);
    return node;
}

pub fn ifStatement(alloc: std.mem.Allocator, testExpr: *AstNode, consequent: *AstNode, alternate: (*AstNode)?, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .IfStatement);
    try node.setChild(alloc, "test", testExpr);
    try node.setChild(alloc, "consequent", consequent);
    try node.setChild(alloc, "alternate", alternate);
    applyBuildInfo(node, info);
    return node;
}

pub fn iife(alloc: std.mem.Allocator, statements: []const *AstNode, params: []const *AstNode, args: []const *AstNode): !*AstNode {
    const body = try blockStatement(alloc, statements, null);
    const callee = try AstNode.create(alloc, .ArrowFunctionExpression);
    try callee.setChildList(alloc, "params", params);
    try callee.setChild(alloc, "body", body);
    try callee.setChild(alloc, "typeParameters", null);
    try callee.setChild(alloc, "returnType", null);
    try callee.setChild(alloc, "predicate", null);
    callee.setFlag(FLAG_EXPRESSION, false);
    applyBuildInfo(callee, null);
    return callExpression(alloc, callee, args, null);
}

pub fn binaryExpression(alloc: std.mem.Allocator, operator: []const u8, left: *AstNode, right: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .BinaryExpression);
    node.operator = operator;
    try node.setChild(alloc, "left", left);
    try node.setChild(alloc, "right", right);
    applyBuildInfo(node, info);
    return node;
}

pub fn unaryExpression(alloc: std.mem.Allocator, operator: []const u8, argument: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .UnaryExpression);
    node.operator = operator;
    node.setFlag(FLAG_PREFIX, true);
    try node.setChild(alloc, "argument", argument);
    applyBuildInfo(node, info);
    return node;
}

pub fn typeofExpression(alloc: std.mem.Allocator, arg: *AstNode, kind: []const u8): !*AstNode {
    const u = try unaryExpression(alloc, "typeof", arg, null);
    const rhs = try stringLiteral(alloc, kind, null);
    return binaryExpression(alloc, "===", u, rhs, null);
}

pub fn assignmentExpression(alloc: std.mem.Allocator, operator: []const u8, left: *AstNode, right: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .AssignmentExpression);
    node.operator = operator;
    try node.setChild(alloc, "left", left);
    try node.setChild(alloc, "right", right);
    applyBuildInfo(node, info);
    return node;
}

pub fn objectExpression(alloc: std.mem.Allocator, props: []const *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .ObjectExpression);
    try node.setChildList(alloc, "properties", props);
    applyBuildInfo(node, info);
    return node;
}

pub fn arrayExpression(alloc: std.mem.Allocator, elems: []const *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .ArrayExpression);
    try node.setChildList(alloc, "elements", elems);
    applyBuildInfo(node, info);
    return node;
}

pub fn property(alloc: std.mem.Allocator, key: *AstNode, value: *AstNode, shorthand: bool, computed: bool, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .Property);
    node.kindStr = "init";
    node.setFlag(FLAG_SHORTHAND, shorthand);
    node.setFlag(FLAG_COMPUTED, computed);
    node.setFlag(FLAG_METHOD, false);
    try node.setChild(alloc, "key", key);
    try node.setChild(alloc, "value", value);
    applyBuildInfo(node, info);
    return node;
}

pub fn expressionStatement(alloc: std.mem.Allocator, expr: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .ExpressionStatement);
    try node.setChild(alloc, "expression", expr);
    applyBuildInfo(node, info);
    return node;
}

pub fn anyTypeAnnotation(alloc: std.mem.Allocator, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .AnyTypeAnnotation);
    applyBuildInfo(node, info);
    return node;
}

pub fn genericTypeAnnotation(alloc: std.mem.Allocator, name: []const u8, info: NodeBuildInfo?): !*AstNode {
    const idNode = try ident(alloc, name, info);
    const node = try AstNode.create(alloc, .GenericTypeAnnotation);
    try node.setChild(alloc, "id", idNode);
    try node.setChild(alloc, "typeArguments", null);
    applyBuildInfo(node, info);
    return node;
}

pub fn typeAnnotationWrap(alloc: std.mem.Allocator, inner: *AstNode, info: NodeBuildInfo?): !*AstNode {
    const node = try AstNode.create(alloc, .TypeAnnotation);
    try node.setChild(alloc, "typeAnnotation", inner);
    applyBuildInfo(node, info);
    return node;
}

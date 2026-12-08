// packages/askama-parser/src/parser.cp — Full Askama Jinja-style template parser & Ast (mirrors askama_parser::Ast + node::parse_template)
const std = @import("std");
import {
    Span,
    ParseError,
    ParseErrorKind,
    Whitespace,
    Ws,
    Syntax,
    startsWithAt,
    isAsciiWhitespace,
    isIdentStart,
    isIdentContinue,
    skipWhitespace,
    trimWs,
} from "./span.cp";
import {
    parseStrLit,
} from "./literal.cp";
import {
    TargetId,
    TargetArena,
    parseTarget,
} from "./target.cp";
import {
    ExprId,
    ExprArena,
    parseExpr,
} from "./expr.cp";
import {
    NodeId,
    NodeKind,
    Node,
    CondBranch,
    WhenArm,
    MacroArg,
    NodeArena,
} from "./node.cp";

/// Parsed Askama template AST owning its arenas and top-level node list.
/// Mirrors `askama_parser::Ast<'a>`.
pub struct Ast {
    pub source: []const u8,
    pub syntax: Syntax,
    pub rootNodes: std.ArrayListUnmanaged(NodeId),
    pub nodes: NodeArena,
    pub exprs: ExprArena,
    pub targets: TargetArena,
    pub allocator: std.mem.Allocator,

    pub static fn init(source: []const u8, syntax: Syntax, allocator: std.mem.Allocator): Ast {
        return Ast {
            source: source,
            syntax: syntax,
            rootNodes: std.ArrayListUnmanaged(NodeId).empty,
            nodes: NodeArena.init(allocator),
            exprs: ExprArena.init(allocator),
            targets: TargetArena.init(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.rootNodes.deinit(_.allocator);
        _.nodes.deinit();
        _.exprs.deinit();
        _.targets.deinit();
    }

    /// Return the slice of top-level node IDs.
    pub fn topLevelNodes(): []const NodeId {
        return _.rootNodes.items;
    }

    /// Return total number of template AST nodes allocated.
    pub fn nodeCount(): usize {
        return _.nodes.count();
    }

    /// Return total number of expression AST nodes allocated.
    pub fn exprCount(): usize {
        return _.exprs.count();
    }

    /// Return total number of target pattern nodes allocated.
    pub fn targetCount(): usize {
        return _.targets.count();
    }

    /// Return the `{% extends "..." %}` template path if present at top level.
    pub fn extendsPath(): ([]const u8)? {
        let i: usize = 0;
        while (i < _.rootNodes.items.len) {
            const n = _.nodes.get(_.rootNodes.items[i]);
            if (n.kind == .Extends) return n.text;
            i += 1;
        }
        return null;
    }

    /// Count how many `{% block ... %}` definitions appear in the AST.
    pub fn blockCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.nodes.items.len) {
            if (_.nodes.nodes.items[i].kind == .BlockDef) c += 1;
            i += 1;
        }
        return c;
    }

    /// Count how many `{% macro ... %}` definitions appear in the AST.
    pub fn macroCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.nodes.items.len) {
            if (_.nodes.nodes.items[i].kind == .Macro) c += 1;
            i += 1;
        }
        return c;
    }

    /// Find a `BlockDef` node ID by block name.
    pub fn findBlock(name: []const u8): NodeId? {
        let i: usize = 0;
        while (i < _.nodes.nodes.items.len) {
            const n = _.nodes.nodes.items[i];
            if (n.kind == .BlockDef and std.mem.eql(u8, n.text, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Find a `Macro` node ID by macro name.
    pub fn findMacro(name: []const u8): NodeId? {
        let i: usize = 0;
        while (i < _.nodes.nodes.items.len) {
            const n = _.nodes.nodes.items[i];
            if (n.kind == .Macro and std.mem.eql(u8, n.text, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Result of parsing a complete Askama template.
pub struct AstParseResult {
    pub ast: Ast?,
    pub err: ParseError?,

    pub static fn ok(ast: Ast): AstParseResult {
        return AstParseResult { ast: ast, err: null };
    }

    pub static fn fail(e: ParseError): AstParseResult {
        return AstParseResult { ast: null, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

/// Convenience entry point: parse `source` with default Jinja2/Askama syntax.
pub fn parseTemplate(source: []const u8, allocator: std.mem.Allocator): AstParseResult {
    return parseTemplateWithSyntax(source, Syntax.defaultSyntax(), allocator);
}

/// Parse `source` using a custom `Syntax`.
pub fn parseTemplateWithSyntax(source: []const u8, syntax: Syntax, allocator: std.mem.Allocator): AstParseResult {
    if (msg := syntax.validate()) {
        return AstParseResult.fail(ParseError.atOffset(.InvalidSyntaxConfig, msg, source, 0));
    }
    let ast = Ast.init(source, syntax, allocator);
    let parser = TemplateParser.init(&ast);
    const err = parser.parseUntil(&ast.rootNodes, .Root, 0);
    if (e := err) {
        ast.deinit();
        return AstParseResult.fail(e);
    }
    return AstParseResult.ok(ast);
}

/// Stop condition for block body parsing.
enum StopMode {
    Root,
    IfBody,
    ForBody,
    MatchBody,
    BlockBody,
    MacroBody,
    FilterBody,
    CallBody,
}

struct BlockHeader {
    pub ws: Ws,
    pub inner: []const u8,
    pub innerOffset: usize,
    pub tagStart: usize,
    pub tagEnd: usize,
}

struct BlockReadResult {
    pub header: BlockHeader,
    pub err: ParseError?,
}

struct TemplateParser {
    ast: *Ast,
    pos: usize,
    lastStopTag: []const u8,
    lastStopHeader: BlockHeader,

    pub static fn init(ast: *Ast): TemplateParser {
        return TemplateParser {
            ast: ast,
            pos: 0,
            lastStopTag: "",
            lastStopHeader: BlockHeader {
                ws: Ws.none(),
                inner: "",
                innerOffset: 0,
                tagStart: 0,
                tagEnd: 0,
            },
        };
    }

    fn src(): []const u8 {
        return _.ast.source;
    }

    fn syn(): Syntax {
        return _.ast.syntax;
    }

    /// Parse nodes into `outList` until EOF or a matching closing/branch tag for `mode`.
    fn parseUntil(*_, outList: *std.ArrayListUnmanaged(NodeId), mode: StopMode, depth: usize): ParseError? {
        if (depth > 64) {
            return ParseError.atOffset(.MaxRecursionDepth, "template block nesting too deep", _.src(), _.pos);
        }

        const source = _.src();
        const syntax = _.syn();

        while (_.pos < source.len) {
            // Check for comment `{# ... #}`
            if (syntax.matchesCommentStart(source, _.pos)) {
                const cErr = _.parseComment(outList);
                if (cErr != null) return cErr;
                continue;
            }

            // Check for expression `{{ ... }}`
            if (syntax.matchesExprStart(source, _.pos)) {
                const eErr = _.parseExprTag(outList);
                if (eErr != null) return eErr;
                continue;
            }

            // Check for block `{% ... %}`
            if (syntax.matchesBlockStart(source, _.pos)) {
                const savedPos = _.pos;
                const bRes = _.readBlockTag();
                if (e := bRes.err) return e;
                const hdr = bRes.header;
                const trimmed = trimWs(hdr.inner);
                const kw = firstWord(trimmed);

                // Check if this tag closes or splits the current StopMode
                if (_.isStopKeyword(mode, kw)) {
                    _.lastStopTag = kw;
                    _.lastStopHeader = hdr;
                    return null;
                }

                // Dispatch block statement
                const stmtErr = _.parseBlockStatement(hdr, trimmed, kw, outList, depth);
                if (stmtErr != null) return stmtErr;
                * = savedPos;
                continue;
            }

            // Otherwise, scan literal text up to next delimiter
            const litErr = _.parseLiteralText(outList);
            if (litErr != null) return litErr;
        }

        if (mode != .Root) {
            return ParseError.atOffset(.UnclosedBlock, "unclosed template block tag before end of input", source, _.pos);
        }
        return null;
    }

    fn isStopKeyword(mode: StopMode, kw: []const u8): bool {
        return switch (mode) {
            .Root => false,
            .IfBody => std.mem.eql(u8, kw, "else") or std.mem.eql(u8, kw, "elif") or std.mem.eql(u8, kw, "endif"),
            .ForBody => std.mem.eql(u8, kw, "else") or std.mem.eql(u8, kw, "endfor"),
            .MatchBody => std.mem.eql(u8, kw, "when") or std.mem.eql(u8, kw, "else") or std.mem.eql(u8, kw, "endmatch"),
            .BlockBody => std.mem.eql(u8, kw, "endblock"),
            .MacroBody => std.mem.eql(u8, kw, "endmacro"),
            .FilterBody => std.mem.eql(u8, kw, "endfilter"),
            .CallBody => std.mem.eql(u8, kw, "endcall"),
        };
    }

    fn parseLiteralText(*_, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const source = _.src();
        const syntax = _.syn();
        const start = _.pos;

        while (_.pos < source.len) {
            if (syntax.matchesBlockStart(source, _.pos)
                or syntax.matchesExprStart(source, _.pos)
                or syntax.matchesCommentStart(source, _.pos))
            {
                break;
            }
            _.pos += 1;
        }

        const raw = source[start.._.pos];
        // Split into leading whitespace, core text, trailing whitespace (mirrors `node::Lit`)
        let lwsEnd: usize = 0;
        while (lwsEnd < raw.len and isAsciiWhitespace(raw[lwsEnd])) {
            lwsEnd += 1;
        }
        let rwsStart = raw.len;
        while (rwsStart > lwsEnd and isAsciiWhitespace(raw[rwsStart - 1])) {
            rwsStart -= 1;
        }

        let node = Node.init(.Lit, Span.init(start, _.pos));
        node.lws = raw[0..lwsEnd];
        node.text = raw[lwsEnd..rwsStart];
        node.rws = raw[rwsStart..];
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", source, start);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", source, start);
        };
        return null;
    }

    /// Parse `{# ... #}` comment supporting nested `{# {# ... #} #}` comments.
    fn parseComment(*_, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const source = _.src();
        const syntax = _.syn();
        const start = _.pos;
        _.pos += syntax.commentStart.len;

        let leftWs: Whitespace? = null;
        if (_.pos < source.len) {
            if (w := Whitespace.fromByte(source[_.pos])) {
                leftWs = w;
                _.pos += 1;
            }
        }

        const contentStart = _.pos;
        let nesting: usize = 1;
        while (_.pos < source.len and nesting > 0) {
            if (syntax.matchesCommentStart(source, _.pos)) {
                nesting += 1;
                _.pos += syntax.commentStart.len;
                continue;
            }
            if (startsWithAt(source, _.pos, syntax.commentEnd)) {
                nesting -= 1;
                if (nesting == 0) {
                    let contentEnd = _.pos;
                    let rightWs: Whitespace? = null;
                    if (contentEnd > contentStart) {
                        if (w := Whitespace.fromByte(source[contentEnd - 1])) {
                            rightWs = w;
                            contentEnd -= 1;
                        }
                    }
                    _.pos += syntax.commentEnd.len;
                    let node = Node.init(.Comment, Span.init(start, _.pos));
                    node.ws = Ws.init(leftWs, rightWs);
                    node.text = source[contentStart..contentEnd];
                    const id = _.ast.nodes.pushNode(node) orelse {
                        return ParseError.atOffset(.OutOfMemory, "out of memory", source, start);
                    };
                    outList.append(_.ast.allocator, id) catch {
                        return ParseError.atOffset(.OutOfMemory, "out of memory", source, start);
                    };
                    return null;
                }
                _.pos += syntax.commentEnd.len;
                continue;
            }
            _.pos += 1;
        }

        return ParseError.atOffset(.UnclosedComment, "unclosed template comment", source, start);
    }

    /// Parse `{{ expr }}` interpolation tag.
    fn parseExprTag(*_, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const source = _.src();
        const syntax = _.syn();
        const start = _.pos;
        _.pos += syntax.exprStart.len;

        let leftWs: Whitespace? = null;
        if (_.pos < source.len) {
            if (w := Whitespace.fromByte(source[_.pos])) {
                // Only treat `-` as whitespace trim if followed by whitespace or not an expression negation like `{{-1}}`
                const isNegNum = source[_.pos] == '-' and _.pos + 1 < source.len and (source[_.pos + 1] >= '0' and source[_.pos + 1] <= '9');
                if (!isNegNum) {
                    leftWs = w;
                    _.pos += 1;
                }
            }
        }

        const innerStart = _.pos;
        const closePos = findClosingDelim(source, _.pos, syntax.exprEnd) orelse {
            return ParseError.atOffset(.UnclosedExpr, "unclosed expression tag", source, start);
        };

        let innerEnd = closePos;
        let rightWs: Whitespace? = null;
        if (innerEnd > innerStart) {
            if (w := Whitespace.fromByte(source[innerEnd - 1])) {
                // Check if preceded by whitespace (to avoid stealing trailing unary/binop)
                if (innerEnd >= innerStart + 2 and isAsciiWhitespace(source[innerEnd - 2])) {
                    rightWs = w;
                    innerEnd -= 1;
                }
            }
        }

        const innerSlice = source[innerStart..innerEnd];
        const exprRes = parseExpr(&_.ast.exprs, &_.ast.targets, innerSlice, 0, 0);
        if (e := exprRes.err) {
            return ParseError.init(e.kind, e.message, source, Span.init(innerStart + e.span.start, innerStart + e.span.end));
        }

        _.pos = closePos + syntax.exprEnd.len;
        let node = Node.init(.Expr, Span.init(start, _.pos));
        node.ws = Ws.init(leftWs, rightWs);
        node.exprId = exprRes.id;
        node.text = trimWs(innerSlice);
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", source, start);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", source, start);
        };
        return null;
    }

    /// Read a `{% ... %}` tag header and advance `_.pos` past `blockEnd`.
    fn readBlockTag(*_): BlockReadResult {
        const source = _.src();
        const syntax = _.syn();
        const start = _.pos;
        _.pos += syntax.blockStart.len;

        let leftWs: Whitespace? = null;
        if (_.pos < source.len) {
            if (w := Whitespace.fromByte(source[_.pos])) {
                leftWs = w;
                _.pos += 1;
            }
        }

        const innerStart = _.pos;
        const closePos = findClosingDelim(source, _.pos, syntax.blockEnd) orelse {
            return BlockReadResult {
                header: _.lastStopHeader,
                err: ParseError.atOffset(.UnclosedTag, "unclosed block tag", source, start),
            };
        };

        let innerEnd = closePos;
        let rightWs: Whitespace? = null;
        if (innerEnd > innerStart) {
            if (w := Whitespace.fromByte(source[innerEnd - 1])) {
                rightWs = w;
                innerEnd -= 1;
            }
        }

        _.pos = closePos + syntax.blockEnd.len;
        return BlockReadResult {
            header: BlockHeader {
                ws: Ws.init(leftWs, rightWs),
                inner: source[innerStart..innerEnd],
                innerOffset: innerStart,
                tagStart: start,
                tagEnd: _.pos,
            },
            err: null,
        };
    }

    fn parseBlockStatement(
        *_,
        hdr: BlockHeader,
        trimmed: []const u8,
        kw: []const u8,
        outList: *std.ArrayListUnmanaged(NodeId),
        depth: usize,
    ): ParseError? {
        if (std.mem.eql(u8, kw, "if")) return _.parseIf(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "for")) return _.parseFor(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "match")) return _.parseMatch(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "block")) return _.parseBlockDef(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "macro")) return _.parseMacro(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "filter")) return _.parseFilterBlock(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "raw")) return _.parseRaw(hdr, outList);
        if (std.mem.eql(u8, kw, "let") or std.mem.eql(u8, kw, "set")) return _.parseLet(hdr, trimmed, kw.len, outList);
        if (std.mem.eql(u8, kw, "extends")) return _.parseExtends(hdr, trimmed, outList);
        if (std.mem.eql(u8, kw, "include")) return _.parseInclude(hdr, trimmed, outList);
        if (std.mem.eql(u8, kw, "import")) return _.parseImport(hdr, trimmed, outList);
        if (std.mem.eql(u8, kw, "call")) return _.parseCall(hdr, trimmed, outList, depth);
        if (std.mem.eql(u8, kw, "break")) return _.pushSimpleNode(.Break, hdr, outList);
        if (std.mem.eql(u8, kw, "continue")) return _.pushSimpleNode(.Continue, hdr, outList);

        return ParseError.atOffset(.UnexpectedToken, "unknown template block keyword", _.src(), hdr.tagStart);
    }

    fn pushSimpleNode(*_, kind: NodeKind, hdr: BlockHeader, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        let node = Node.init(kind, Span.init(hdr.tagStart, hdr.tagEnd));
        node.ws = hdr.ws;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseIf(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        let branches = std.ArrayListUnmanaged(CondBranch).empty;
        defer branches.deinit(_.ast.allocator);

        let curHdr = hdr;
        let curCondSrc = trimWs(trimmed[2..]);
        let hasElse = false;

        while (true) {
            let condId: ExprId? = null;
            if (!hasElse) {
                const cRes = parseExpr(&_.ast.exprs, &_.ast.targets, curCondSrc, 0, 0);
                if (e := cRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), curHdr.tagStart);
                condId = cRes.id;
            }

            let body = std.ArrayListUnmanaged(NodeId).empty;
            defer body.deinit(_.ast.allocator);
            const bErr = _.parseUntil(&body, .IfBody, depth + 1);
            if (bErr != null) return bErr;

            const bodyStart = _.ast.nodes.children.items.len;
            _.ast.nodes.children.appendSlice(_.ast.allocator, body.items) catch {
                return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), curHdr.tagStart);
            };
            branches.append(_.ast.allocator, CondBranch {
                ws: curHdr.ws,
                condExpr: condId,
                bodyStart: bodyStart,
                bodyLen: body.items.len,
                span: Span.init(curHdr.tagStart, _.lastStopHeader.tagStart),
            }) catch {
                return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), curHdr.tagStart);
            };

            const stopKw = _.lastStopTag;
            curHdr = _.lastStopHeader;
            if (std.mem.eql(u8, stopKw, "endif")) {
                break;
            }
            const stopTrimmed = trimWs(curHdr.inner);
            if (std.mem.eql(u8, stopKw, "elif")) {
                if (hasElse) return ParseError.atOffset(.UnexpectedToken, "elif after else", _.src(), curHdr.tagStart);
                curCondSrc = trimWs(stopTrimmed[4..]);
            } else if (std.mem.eql(u8, stopKw, "else")) {
                const afterElse = trimWs(stopTrimmed[4..]);
                if (afterElse.len >= 2 and std.mem.eql(u8, firstWord(afterElse), "if")) {
                    if (hasElse) return ParseError.atOffset(.UnexpectedToken, "else if after else", _.src(), curHdr.tagStart);
                    curCondSrc = trimWs(afterElse[2..]);
                } else {
                    if (hasElse) return ParseError.atOffset(.UnexpectedToken, "duplicate else branch", _.src(), curHdr.tagStart);
                    hasElse = true;
                    curCondSrc = "";
                }
            }
        }

        const brStart = _.ast.nodes.branches.items.len;
        _.ast.nodes.branches.appendSlice(_.ast.allocator, branches.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        let node = Node.init(.If, Span.init(hdr.tagStart, curHdr.tagEnd));
        node.ws = hdr.ws;
        node.closeWs = curHdr.ws;
        node.branchesStart = brStart;
        node.branchesLen = branches.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseFor(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        const rest = trimWs(trimmed[3..]);
        const targetRes = parseTarget(&_.ast.targets, rest, 0, 0);
        if (e := targetRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);

        const afterTarget = skipWhitespace(rest, targetRes.nextPos);
        if (!startsWithAt(rest, afterTarget, "in") or (afterTarget + 2 < rest.len and isIdentContinue(rest[afterTarget + 2]))) {
            return ParseError.atOffset(.UnexpectedToken, "expected 'in' in for loop", _.src(), hdr.tagStart);
        }
        const iterSrc = trimWs(rest[afterTarget + 2..]);
        const iterRes = parseExpr(&_.ast.exprs, &_.ast.targets, iterSrc, 0, 0);
        if (e := iterRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);

        // Optional `if guard` after iter expression
        let guardId: ExprId? = null;
        const afterIter = skipWhitespace(iterSrc, iterRes.nextPos);
        if (startsWithAt(iterSrc, afterIter, "if") and (afterIter + 2 >= iterSrc.len or !isIdentContinue(iterSrc[afterIter + 2]))) {
            const gSrc = trimWs(iterSrc[afterIter + 2..]);
            const gRes = parseExpr(&_.ast.exprs, &_.ast.targets, gSrc, 0, 0);
            if (e := gRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
            guardId = gRes.id;
        }

        let body = std.ArrayListUnmanaged(NodeId).empty;
        defer body.deinit(_.ast.allocator);
        const bErr = _.parseUntil(&body, .ForBody, depth + 1);
        if (bErr != null) return bErr;

        let elseBody = std.ArrayListUnmanaged(NodeId).empty;
        defer elseBody.deinit(_.ast.allocator);
        if (std.mem.eql(u8, _.lastStopTag, "else")) {
            const eErr = _.parseUntil(&elseBody, .ForBody, depth + 1);
            if (eErr != null) return eErr;
            if (!std.mem.eql(u8, _.lastStopTag, "endfor")) {
                return ParseError.atOffset(.MismatchedClosingTag, "expected endfor", _.src(), _.lastStopHeader.tagStart);
            }
        }

        const bodyStart = _.ast.nodes.children.items.len;
        _.ast.nodes.children.appendSlice(_.ast.allocator, body.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        const elseStart = _.ast.nodes.children.items.len;
        _.ast.nodes.children.appendSlice(_.ast.allocator, elseBody.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };

        let node = Node.init(.Loop, Span.init(hdr.tagStart, _.lastStopHeader.tagEnd));
        node.ws = hdr.ws;
        node.closeWs = _.lastStopHeader.ws;
        node.targetId = targetRes.id;
        node.exprId = iterRes.id;
        node.guardExprId = guardId;
        node.bodyStart = bodyStart;
        node.bodyLen = body.items.len;
        node.elseStart = elseStart;
        node.elseLen = elseBody.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseMatch(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        const exprSrc = trimWs(trimmed[5..]);
        const exprRes = parseExpr(&_.ast.exprs, &_.ast.targets, exprSrc, 0, 0);
        if (e := exprRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);

        let arms = std.ArrayListUnmanaged(WhenArm).empty;
        defer arms.deinit(_.ast.allocator);

        // Skip leading whitespace/comments before first `when`/`else`/`endmatch`
        let preamble = std.ArrayListUnmanaged(NodeId).empty;
        defer preamble.deinit(_.ast.allocator);
        const preErr = _.parseUntil(&preamble, .MatchBody, depth + 1);
        if (preErr != null) return preErr;

        while (!std.mem.eql(u8, _.lastStopTag, "endmatch")) {
            const armHdr = _.lastStopHeader;
            const armKw = _.lastStopTag;
            const armTrimmed = trimWs(armHdr.inner);
            let isElse = std.mem.eql(u8, armKw, "else");
            let patId: TargetId? = null;
            if (!isElse) {
                const patSrc = trimWs(armTrimmed[4..]);
                const pRes = parseTarget(&_.ast.targets, patSrc, 0, 0);
                if (e := pRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), armHdr.tagStart);
                patId = pRes.id;
            }

            let armBody = std.ArrayListUnmanaged(NodeId).empty;
            defer armBody.deinit(_.ast.allocator);
            const aErr = _.parseUntil(&armBody, .MatchBody, depth + 1);
            if (aErr != null) return aErr;

            const bodyStart = _.ast.nodes.children.items.len;
            _.ast.nodes.children.appendSlice(_.ast.allocator, armBody.items) catch {
                return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), armHdr.tagStart);
            };
            arms.append(_.ast.allocator, WhenArm {
                ws: armHdr.ws,
                target: patId,
                isElse: isElse,
                bodyStart: bodyStart,
                bodyLen: armBody.items.len,
                span: Span.init(armHdr.tagStart, _.lastStopHeader.tagStart),
            }) catch {
                return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), armHdr.tagStart);
            };
        }

        const armsStart = _.ast.nodes.arms.items.len;
        _.ast.nodes.arms.appendSlice(_.ast.allocator, arms.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        let node = Node.init(.Match, Span.init(hdr.tagStart, _.lastStopHeader.tagEnd));
        node.ws = hdr.ws;
        node.closeWs = _.lastStopHeader.ws;
        node.exprId = exprRes.id;
        node.armsStart = armsStart;
        node.armsLen = arms.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseBlockDef(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        const name = firstWord(trimWs(trimmed[5..]));
        if (name.len == 0) {
            return ParseError.atOffset(.InvalidIdentifier, "expected block name", _.src(), hdr.tagStart);
        }

        let body = std.ArrayListUnmanaged(NodeId).empty;
        defer body.deinit(_.ast.allocator);
        const bErr = _.parseUntil(&body, .BlockBody, depth + 1);
        if (bErr != null) return bErr;

        const bodyStart = _.ast.nodes.children.items.len;
        _.ast.nodes.children.appendSlice(_.ast.allocator, body.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        let node = Node.init(.BlockDef, Span.init(hdr.tagStart, _.lastStopHeader.tagEnd));
        node.ws = hdr.ws;
        node.closeWs = _.lastStopHeader.ws;
        node.text = name;
        node.bodyStart = bodyStart;
        node.bodyLen = body.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseMacro(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        const rest = trimWs(trimmed[5..]);
        const name = firstWord(rest);
        if (name.len == 0) {
            return ParseError.atOffset(.InvalidIdentifier, "expected macro name", _.src(), hdr.tagStart);
        }

        let mArgs = std.ArrayListUnmanaged(MacroArg).empty;
        defer mArgs.deinit(_.ast.allocator);

        let p = skipWhitespace(rest, name.len);
        if (p < rest.len and rest[p] == '(') {
            p = skipWhitespace(rest, p + 1);
            while (p < rest.len and rest[p] != ')') {
                const aStart = p;
                while (p < rest.len and isIdentContinue(rest[p])) p += 1;
                const argName = rest[aStart..p];
                if (argName.len == 0) {
                    return ParseError.atOffset(.InvalidIdentifier, "expected macro argument name", _.src(), hdr.tagStart);
                }
                p = skipWhitespace(rest, p);
                let defExpr: ExprId? = null;
                if (p < rest.len and rest[p] == '=') {
                    const eRes = parseExpr(&_.ast.exprs, &_.ast.targets, rest, p + 1, 0);
                    if (e := eRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
                    defExpr = eRes.id;
                    p = skipWhitespace(rest, eRes.nextPos);
                }
                mArgs.append(_.ast.allocator, MacroArg {
                    name: argName,
                    defaultExpr: defExpr,
                    span: Span.init(hdr.innerOffset + aStart, hdr.innerOffset + p),
                }) catch {
                    return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
                };
                if (p < rest.len and rest[p] == ',') {
                    p = skipWhitespace(rest, p + 1);
                } else {
                    break;
                }
            }
        }

        let body = std.ArrayListUnmanaged(NodeId).empty;
        defer body.deinit(_.ast.allocator);
        const bErr = _.parseUntil(&body, .MacroBody, depth + 1);
        if (bErr != null) return bErr;

        const bodyStart = _.ast.nodes.children.items.len;
        _.ast.nodes.children.appendSlice(_.ast.allocator, body.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        const argsStart = _.ast.nodes.macroArgs.items.len;
        _.ast.nodes.macroArgs.appendSlice(_.ast.allocator, mArgs.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        let node = Node.init(.Macro, Span.init(hdr.tagStart, _.lastStopHeader.tagEnd));
        node.ws = hdr.ws;
        node.closeWs = _.lastStopHeader.ws;
        node.text = name;
        node.bodyStart = bodyStart;
        node.bodyLen = body.items.len;
        node.macroArgsStart = argsStart;
        node.macroArgsLen = mArgs.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseFilterBlock(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        const filterSrc = trimWs(trimmed[6..]);
        const filterName = firstWord(filterSrc);
        if (filterName.len == 0) {
            return ParseError.atOffset(.InvalidIdentifier, "expected filter name", _.src(), hdr.tagStart);
        }

        let body = std.ArrayListUnmanaged(NodeId).empty;
        defer body.deinit(_.ast.allocator);
        const bErr = _.parseUntil(&body, .FilterBody, depth + 1);
        if (bErr != null) return bErr;

        const bodyStart = _.ast.nodes.children.items.len;
        _.ast.nodes.children.appendSlice(_.ast.allocator, body.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        let node = Node.init(.FilterBlock, Span.init(hdr.tagStart, _.lastStopHeader.tagEnd));
        node.ws = hdr.ws;
        node.closeWs = _.lastStopHeader.ws;
        node.text = filterName;
        node.bodyStart = bodyStart;
        node.bodyLen = body.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseRaw(*_, hdr: BlockHeader, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const source = _.src();
        const syntax = _.syn();
        const rawStart = _.pos;

        while (_.pos < source.len) {
            if (syntax.matchesBlockStart(source, _.pos)) {
                const probeStart = _.pos;
                const bRes = _.readBlockTag();
                if (bRes.err == null and std.mem.eql(u8, firstWord(trimWs(bRes.header.inner)), "endraw")) {
                    let node = Node.init(.Raw, Span.init(hdr.tagStart, bRes.header.tagEnd));
                    node.ws = hdr.ws;
                    node.closeWs = bRes.header.ws;
                    node.text = source[rawStart..probeStart];
                    const id = _.ast.nodes.pushNode(node) orelse {
                        return ParseError.atOffset(.OutOfMemory, "out of memory", source, hdr.tagStart);
                    };
                    outList.append(_.ast.allocator, id) catch {
                        return ParseError.atOffset(.OutOfMemory, "out of memory", source, hdr.tagStart);
                    };
                    return null;
                }
                _.pos = probeStart + 1;
                continue;
            }
            _.pos += 1;
        }
        return ParseError.atOffset(.UnclosedRaw, "unclosed raw block (missing endraw)", source, hdr.tagStart);
    }

    fn parseLet(*_, hdr: BlockHeader, trimmed: []const u8, kwLen: usize, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const rest = trimWs(trimmed[kwLen..]);
        const targetRes = parseTarget(&_.ast.targets, rest, 0, 0);
        if (e := targetRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);

        let valId: ExprId? = null;
        const afterTarget = skipWhitespace(rest, targetRes.nextPos);
        if (afterTarget < rest.len and rest[afterTarget] == '=') {
            const valRes = parseExpr(&_.ast.exprs, &_.ast.targets, rest, afterTarget + 1, 0);
            if (e := valRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
            valId = valRes.id;
        }

        let node = Node.init(.Let, Span.init(hdr.tagStart, hdr.tagEnd));
        node.ws = hdr.ws;
        node.targetId = targetRes.id;
        node.exprId = valId;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseExtends(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const rest = trimWs(trimmed[7..]);
        const sr = parseStrLit(rest, 0);
        if (e := sr.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
        let node = Node.init(.Extends, Span.init(hdr.tagStart, hdr.tagEnd));
        node.ws = hdr.ws;
        node.text = sr.lit.content;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseInclude(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const rest = trimWs(trimmed[7..]);
        const sr = parseStrLit(rest, 0);
        if (e := sr.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
        let node = Node.init(.Include, Span.init(hdr.tagStart, hdr.tagEnd));
        node.ws = hdr.ws;
        node.text = sr.lit.content;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseImport(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId)): ParseError? {
        const rest = trimWs(trimmed[6..]);
        const sr = parseStrLit(rest, 0);
        if (e := sr.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
        const afterPath = skipWhitespace(rest, sr.nextPos);
        if (!startsWithAt(rest, afterPath, "as") or (afterPath + 2 < rest.len and isIdentContinue(rest[afterPath + 2]))) {
            return ParseError.atOffset(.UnexpectedToken, "expected 'as <scope>' in import", _.src(), hdr.tagStart);
        }
        const scope = firstWord(trimWs(rest[afterPath + 2..]));
        if (scope.len == 0) {
            return ParseError.atOffset(.InvalidIdentifier, "expected scope identifier after 'as'", _.src(), hdr.tagStart);
        }
        let node = Node.init(.Import, Span.init(hdr.tagStart, hdr.tagEnd));
        node.ws = hdr.ws;
        node.text = sr.lit.content;
        node.auxText = scope;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        return null;
    }

    fn parseCall(*_, hdr: BlockHeader, trimmed: []const u8, outList: *std.ArrayListUnmanaged(NodeId), depth: usize): ParseError? {
        const rest = trimWs(trimmed[4..]);
        let p: usize = 0;
        let scope: []const u8 = "";
        let nameStart: usize = 0;

        while (p < rest.len and isIdentContinue(rest[p])) p += 1;
        if (startsWithAt(rest, p, "::")) {
            scope = rest[0..p];
            p += 2;
            nameStart = p;
            while (p < rest.len and isIdentContinue(rest[p])) p += 1;
        }
        const macroName = rest[nameStart..p];
        if (macroName.len == 0) {
            return ParseError.atOffset(.InvalidIdentifier, "expected macro name in call", _.src(), hdr.tagStart);
        }

        let cArgs = std.ArrayListUnmanaged(ExprId).empty;
        defer cArgs.deinit(_.ast.allocator);
        p = skipWhitespace(rest, p);
        if (p < rest.len and rest[p] == '(') {
            p = skipWhitespace(rest, p + 1);
            while (p < rest.len and rest[p] != ')') {
                const aRes = parseExpr(&_.ast.exprs, &_.ast.targets, rest, p, 0);
                if (e := aRes.err) return ParseError.atOffset(e.kind, e.message, _.src(), hdr.tagStart);
                cArgs.append(_.ast.allocator, aRes.id) catch {
                    return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
                };
                p = skipWhitespace(rest, aRes.nextPos);
                if (p < rest.len and rest[p] == ',') {
                    p = skipWhitespace(rest, p + 1);
                } else {
                    break;
                }
            }
        }

        const cArgsStart = _.ast.nodes.callArgs.items.len;
        _.ast.nodes.callArgs.appendSlice(_.ast.allocator, cArgs.items) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };

        let node = Node.init(.Call, Span.init(hdr.tagStart, hdr.tagEnd));
        node.ws = hdr.ws;
        node.text = macroName;
        node.auxText = scope;
        node.callArgsStart = cArgsStart;
        node.callArgsLen = cArgs.items.len;
        const id = _.ast.nodes.pushNode(node) orelse {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        outList.append(_.ast.allocator, id) catch {
            return ParseError.atOffset(.OutOfMemory, "out of memory", _.src(), hdr.tagStart);
        };
        * = depth;
        return null;
    }
}

/// Find the closing delimiter `delim` starting at `startPos`, skipping over quoted string/char literals.
fn findClosingDelim(src: []const u8, startPos: usize, delim: []const u8): usize? {
    let pos = startPos;
    while (pos < src.len) {
        if (startsWithAt(src, pos, delim)) return pos;
        if (src[pos] == '"') {
            pos += 1;
            while (pos < src.len) {
                if (src[pos] == '\\') {
                    pos += 2;
                    continue;
                }
                if (src[pos] == '"') {
                    pos += 1;
                    break;
                }
                pos += 1;
            }
            continue;
        }
        if (src[pos] == '\'') {
            pos += 1;
            if (pos < src.len and src[pos] == '\\') {
                pos += 2;
            } else if (pos < src.len) {
                pos += 1;
            }
            if (pos < src.len and src[pos] == '\'') pos += 1;
            continue;
        }
        pos += 1;
    }
    return null;
}

/// Extract the leading identifier word from a trimmed slice.
fn firstWord(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len and isIdentContinue(s[i])) {
        i += 1;
    }
    return s[0..i];
}

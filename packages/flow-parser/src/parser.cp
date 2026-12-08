// flow-parser/src/parser.cp — Full JS, Flow, JSX, Component, Enum, Match, and Record Recursive-Descent Parser
const std = @import("std");
import {
    AstNode,
    Comment,
    FlowOption,
    FlowParserError,
    LiteralKind,
    NodeKind,
    ParseError,
    ParseResult,
    ParserOptions,
    Position,
    Range,
    SourceLocation,
    SourceType,
    Token,
    TokenType,
    FLAG_ASYNC,
    FLAG_AWAIT,
    FLAG_COMPUTED,
    FLAG_DECLARE,
    FLAG_DEFINITE,
    FLAG_DELEGATE,
    FLAG_EXPRESSION,
    FLAG_GENERATOR,
    FLAG_HAS_UNKNOWN_MEMBERS,
    FLAG_METHOD,
    FLAG_OPTIONAL,
    FLAG_PREFIX,
    FLAG_SELF_CLOSING,
    FLAG_SHORTHAND,
    FLAG_STATIC,
    FLAG_TAIL,
} from "./types.cp";
import { Lexer } from "./lexer.cp";
import { ParserState } from "./parserCore.cp";
import {
    parseGenericTypeAnnotation,
    parseObjectTypeAnnotation,
    parseQualifiedTypeIdentifier,
    parseType,
    parseTypeAnnotation,
    parseTypeParameterDeclaration,
    parseTypeParameterInstantiation,
} from "./parserTypes.cp";
import {
    parseEnumDeclaration,
    parseInterfaceDeclaration,
    parseMatchPattern,
    parseOpaqueType,
    parseTypeAlias,
} from "./parserFlow.cp";
import { hasFlowPragmaInComments } from "./utils.cp";

pub fn parseSource(backingAlloc: std.mem.Allocator, code: []const u8, options: ParserOptions): !ParseResult {
    let arena = std.heap.ArenaAllocator.init(backingAlloc);
    errdefer arena.deinit();
    const alloc = arena.allocator();

    let lexer = Lexer.init(alloc, code, options.sourceFilename);
    const lexRes = try lexer.tokenize();

    const hasFlowPragma = hasFlowPragmaInComments(alloc, lexRes.comments);
    let enableTypes = options.enableTypes;
    if (options.enableTypesPragmaDetection) {
        enableTypes = true;
    } else if (options.flow == .all) {
        enableTypes = true;
    }

    let p = ParserState.init(alloc, code, lexRes.tokens, lexRes.comments, options, enableTypes, hasFlowPragma);
    for (e of lexRes.errors) {
        try p.errors.append(alloc, e);
    }

    const program = try parseProgram(&p, lexRes.interpreter, lexRes.interpreterLoc, lexRes.interpreterRange);

    if (options.throwOnParseErrors && p.errors.items.len > 0) {
        return FlowParserError.SyntaxError;
    }

    let finalSourceType: SourceType = .script;
    if (st := options.sourceType) {
        finalSourceType = st;
    } else if (p.detectedModule) {
        finalSourceType = .module;
    }

    const outTokens: []Token = if (options.tokens) lexRes.tokens else &.{};
    return ParseResult{
        arena: arena,
        program: program,
        comments: lexRes.comments,
        tokens: outTokens,
        errors: p.errors.items,
        sourceType: finalSourceType,
        hasFlowPragma: hasFlowPragma,
    };
}

fn parseProgram(
    p: *ParserState,
    interpreter: ([]const u8)?,
    interpLoc: SourceLocation,
    interpRange: Range,
): !*AstNode {
    const startLoc = if (p.tokens.len > 0) p.tokens[0].loc else p.eofLoc();
    let body = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof()) {
        const before = p.pos;
        const stmt = try parseStatement(p);
        try body.append(p.alloc, stmt);
        if (p.pos == before && !p.isEof()) {
            * = p.advance();
        }
    }
    const endLoc = p.eofLoc();
    const progLoc = SourceLocation{
        start: startLoc.start,
        end: endLoc.end,
        source: p.options.sourceFilename,
    };
    const progRange = Range{ start: 0, end: @intCast(p.source.len) };
    const program = try AstNode.createWithLoc(p.alloc, .Program, progLoc, progRange);
    try program.setChildList(p.alloc, "body", body.items);
    if (interpVal := interpreter) {
        const interpNode = try AstNode.createWithLoc(p.alloc, .InterpreterDirective, interpLoc, interpRange);
        interpNode.strValue = interpVal;
        try program.setChild(p.alloc, "interpreter", interpNode);
    }
    return program;
}

// ---------------------------------------------------------------------------
// Statements & Declarations
// ---------------------------------------------------------------------------

pub fn parseStatement(p: *ParserState): anyerror!*AstNode {
    if (p.isPunct(";")) {
        const tok = p.advance();
        return AstNode.createWithLoc(p.alloc, .EmptyStatement, tok.loc, tok.range);
    }
    if (p.isPunct("{")) {
        return parseBlockStatement(p);
    }

    // Decorators on class declarations
    if (p.options.enableExperimentalDecorators && p.isPunct("@")) {
        let decs = std.ArrayListUnmanaged(*AstNode).empty;
        while (p.isPunct("@")) {
            const decor = try parseDecorator(p);
            try decs.append(p.alloc, decor);
        }
        if (p.isKeyword("export")) {
            return parseExportDeclaration(p);
        }
        return parseClassDeclaration(p, decs.items);
    }

    if (p.isKeyword("var") || p.isKeyword("const")) {
        return parseVariableDeclaration(p, true);
    }
    if (p.isIdentVal("let") && looksLikeLetDecl(p)) {
        return parseVariableDeclaration(p, true);
    }
    if (p.isKeyword("function")) {
        return parseFunctionDeclaration(p, false);
    }
    if (p.isIdentVal("async") && p.peekAt(1).kind == .Keyword && std.mem.eql(u8, p.peekAt(1).value, "function") && !p.peekAt(1).lineTerminatorBefore) {
        * = p.advance();
        return parseFunctionDeclaration(p, true);
    }
    if (p.isKeyword("class")) {
        return parseClassDeclaration(p, &.{});
    }
    if (p.isKeyword("import")) {
        p.detectedModule = true;
        return parseImportDeclaration(p);
    }
    if (p.isKeyword("export")) {
        p.detectedModule = true;
        return parseExportDeclaration(p);
    }
    if (p.isKeyword("if")) return parseIfStatement(p);
    if (p.isKeyword("switch")) return parseSwitchStatement(p);
    if (p.isKeyword("for")) return parseForStatement(p);
    if (p.isKeyword("while")) return parseWhileStatement(p);
    if (p.isKeyword("do")) return parseDoWhileStatement(p);
    if (p.isKeyword("with")) return parseWithStatement(p);
    if (p.isKeyword("try")) return parseTryStatement(p);
    if (p.isKeyword("return")) return parseReturnStatement(p);
    if (p.isKeyword("throw")) return parseThrowStatement(p);
    if (p.isKeyword("break")) return parseBreakStatement(p);
    if (p.isKeyword("continue")) return parseContinueStatement(p);
    if (p.isKeyword("debugger")) {
        const tok = p.advance();
        p.eatSemicolon();
        return AstNode.createWithLoc(p.alloc, .DebuggerStatement, tok.loc, tok.range);
    }

    // Flow-specific declarations
    if (p.enableTypes) {
        if (p.isIdentVal("type") && p.peekAt(1).kind == .Identifier && !p.peekAt(1).lineTerminatorBefore) {
            return parseTypeAlias(p, false);
        }
        if (p.isIdentVal("opaque") && p.peekAt(1).kind == .Identifier && std.mem.eql(u8, p.peekAt(1).value, "type")) {
            return parseOpaqueType(p, false);
        }
        if (p.isIdentVal("interface") && p.peekAt(1).kind == .Identifier && !p.peekAt(1).lineTerminatorBefore) {
            return parseInterfaceDeclaration(p, false);
        }
        if (p.isIdentVal("declare") && !p.peekAt(1).lineTerminatorBefore) {
            const nxt = p.peekAt(1);
            if (nxt.kind == .Keyword || nxt.kind == .Identifier) {
                return parseDeclareStatement(p);
            }
        }
    }

    if (p.options.enableEnums && p.isKeyword("enum")) {
        return parseEnumDeclaration(p, false);
    }
    if (p.options.enableExperimentalComponentSyntax && p.isIdentVal("component") && p.peekAt(1).kind == .Identifier && !p.peekAt(1).lineTerminatorBefore) {
        return parseComponentDeclaration(p);
    }
    if (p.options.enableExperimentalComponentSyntax && p.isIdentVal("hook") && p.peekAt(1).kind == .Identifier && !p.peekAt(1).lineTerminatorBefore) {
        return parseHookDeclaration(p);
    }
    if (p.options.enableRecords && p.isIdentVal("record") && p.peekAt(1).kind == .Identifier && !p.peekAt(1).lineTerminatorBefore) {
        return parseRecordDeclaration(p);
    }
    if (p.options.enableExperimentalFlowMatchSyntax && p.isIdentVal("match") && p.peekPunctAt(1, "(")) {
        return parseMatchStatement(p);
    }

    // Labeled statement: label: stmt
    if (p.isIdent() && p.peekPunctAt(1, ":")) {
        const startLoc = p.startLoc();
        const startRng = p.startRange();
        const label = try p.parseIdentifierNode();
        * = p.advance(); // ':'
        const body = try parseStatement(p);
        const node = try AstNode.createWithLoc(p.alloc, .LabeledStatement, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "label", label);
        try node.setChild(p.alloc, "body", body);
        return node;
    }

    // Expression statement
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const expr = try parseExpression(p);
    p.eatSemicolon();
    const stmt = try AstNode.createWithLoc(p.alloc, .ExpressionStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try stmt.setChild(p.alloc, "expression", expr);
    return stmt;
}

fn looksLikeLetDecl(p: *ParserState): bool {
    const nxt = p.peekAt(1);
    if (nxt.lineTerminatorBefore) return false;
    if (nxt.kind == .Identifier) return true;
    if (nxt.kind == .Punctuator && (std.mem.eql(u8, nxt.value, "{") || std.mem.eql(u8, nxt.value, "["))) return true;
    return false;
}

fn parseBlockStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("{");
    let body = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("}")) {
        const before = p.pos;
        const stmt = try parseStatement(p);
        try body.append(p.alloc, stmt);
        if (p.pos == before && !p.isEof()) * = p.advance();
    }
    try p.expectPunct("}");
    const node = try AstNode.createWithLoc(p.alloc, .BlockStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "body", body.items);
    return node;
}

fn parseDecorator(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("@");
    const expr = try parseLeftHandSideExpression(p);
    const node = try AstNode.createWithLoc(p.alloc, .Decorator, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "expression", expr);
    return node;
}

fn parseVariableDeclaration(p: *ParserState, eatSemi: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const kindTok = p.advance();
    let decls = std.ArrayListUnmanaged(*AstNode).empty;

    while (!p.isEof()) {
        const dStart = p.startLoc();
        const dRng = p.startRange();
        const id = try parseBindingPattern(p);
        let definite = false;
        if (p.enableTypes && p.eatPunct("!")) {
            definite = true;
        }
        if (p.enableTypes && p.isPunct(":")) {
            const ta = try parseTypeAnnotation(p);
            try id.setChild(p.alloc, "typeAnnotation", ta);
        }
        let initExpr: (*AstNode)? = null;
        if (p.eatPunct("=")) {
            initExpr = try parseAssignmentExpression(p);
        }
        const decl = try AstNode.createWithLoc(p.alloc, .VariableDeclarator, p.finishLoc(dStart), p.finishRange(dRng));
        try decl.setChild(p.alloc, "id", id);
        try decl.setChild(p.alloc, "init", initExpr);
        decl.setFlag(FLAG_DEFINITE, definite);
        try decls.append(p.alloc, decl);
        if (!p.eatPunct(",")) break;
    }

    if (eatSemi) p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .VariableDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    node.kindStr = kindTok.value;
    try node.setChildList(p.alloc, "declarations", decls.items);
    return node;
}

fn parseFunctionDeclaration(p: *ParserState, isAsync: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("function");
    const isGen = p.eatPunct("*");
    let id: (*AstNode)? = null;
    if (p.isIdent()) {
        id = try p.parseIdentifierNode();
    }
    let typeParams: (*AstNode)? = null;
    if (p.enableTypes && p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    const params = try parseFunctionParams(p);
    let returnType: (*AstNode)? = null;
    let predicate: (*AstNode)? = null;
    if (p.enableTypes && p.isPunct(":")) {
        returnType = try parseTypeAnnotation(p);
    }
    if (p.enableTypes && p.isPunct("%") && p.peekAt(1).kind == .Identifier && std.mem.eql(u8, p.peekAt(1).value, "checks")) {
        predicate = try parsePredicate(p);
    }
    p.inFunction += 1;
    const body = try parseBlockStatement(p);
    p.inFunction -= 1;

    const node = try AstNode.createWithLoc(p.alloc, .FunctionDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    node.setFlag(FLAG_ASYNC, isAsync);
    node.setFlag(FLAG_GENERATOR, isGen);
    try node.setChild(p.alloc, "id", id);
    try node.setChildList(p.alloc, "params", params);
    try node.setChild(p.alloc, "body", body);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "returnType", returnType);
    try node.setChild(p.alloc, "predicate", predicate);
    return node;
}

fn parsePredicate(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.advance(); // '%'
    * = p.advance(); // 'checks'
    if (p.eatPunct("(")) {
        const val = try parseExpression(p);
        try p.expectPunct(")");
        const node = try AstNode.createWithLoc(p.alloc, .DeclaredPredicate, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "value", val);
        return node;
    }
    return AstNode.createWithLoc(p.alloc, .InferredPredicate, p.finishLoc(startLoc), p.finishRange(startRng));
}

fn parseFunctionParams(p: *ParserState): anyerror![]*AstNode {
    try p.expectPunct("(");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct(")")) {
        const pStart = p.startLoc();
        const pRng = p.startRange();
        if (p.eatPunct("...")) {
            const arg = try parseBindingPattern(p);
            if (p.enableTypes && p.isPunct(":")) {
                const ta = try parseTypeAnnotation(p);
                try arg.setChild(p.alloc, "typeAnnotation", ta);
            }
            const rest = try AstNode.createWithLoc(p.alloc, .RestElement, p.finishLoc(pStart), p.finishRange(pRng));
            try rest.setChild(p.alloc, "argument", arg);
            try params.append(p.alloc, rest);
            * = p.eatPunct(",");
            break;
        }
        // Handle Flow `this: Type` parameter
        if (p.isKeyword("this") && p.peekPunctAt(1, ":")) {
            const id = try p.parseIdentifierNode();
            const ta = try parseTypeAnnotation(p);
            try id.setChild(p.alloc, "typeAnnotation", ta);
            try params.append(p.alloc, id);
            if (!p.eatPunct(",")) break;
            continue;
        }
        let pat = try parseBindingPattern(p);
        if (p.enableTypes && p.eatPunct("?")) {
            pat.setFlag(FLAG_OPTIONAL, true);
        }
        if (p.enableTypes && p.isPunct(":")) {
            const ta = try parseTypeAnnotation(p);
            try pat.setChild(p.alloc, "typeAnnotation", ta);
        }
        if (p.eatPunct("=")) {
            const right = try parseAssignmentExpression(p);
            const assign = try AstNode.createWithLoc(p.alloc, .AssignmentPattern, p.finishLoc(pStart), p.finishRange(pRng));
            try assign.setChild(p.alloc, "left", pat);
            try assign.setChild(p.alloc, "right", right);
            pat = assign;
        }
        try params.append(p.alloc, pat);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(")");
    return params.items;
}

fn parseClassDeclaration(p: *ParserState, decorators: []const *AstNode): anyerror!*AstNode {
    return parseClassNode(p, .ClassDeclaration, decorators);
}

fn parseClassNode(p: *ParserState, kind: NodeKind, decorators: []const *AstNode): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("class");
    let id: (*AstNode)? = null;
    if (p.isIdent()) {
        id = try p.parseIdentifierNode();
    }
    let typeParams: (*AstNode)? = null;
    if (p.enableTypes && p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    let superClass: (*AstNode)? = null;
    let superTypeArgs: (*AstNode)? = null;
    if (p.eatKeyword("extends")) {
        superClass = try parseLeftHandSideExpression(p);
        if (p.enableTypes && p.isPunct("<")) {
            superTypeArgs = try parseTypeParameterInstantiation(p);
        }
    }
    let impls = std.ArrayListUnmanaged(*AstNode).empty;
    if (p.enableTypes && p.eatIdentVal("implements")) {
        while (!p.isEof() && !p.isPunct("{")) {
            const iStart = p.startLoc();
            const iRng = p.startRange();
            const cid = try p.parseIdentifierNode();
            let targs: (*AstNode)? = null;
            if (p.isPunct("<")) {
                targs = try parseTypeParameterInstantiation(p);
            }
            const ci = try AstNode.createWithLoc(p.alloc, .ClassImplements, p.finishLoc(iStart), p.finishRange(iRng));
            try ci.setChild(p.alloc, "id", cid);
            try ci.setChild(p.alloc, "typeArguments", targs);
            try impls.append(p.alloc, ci);
            if (!p.eatPunct(",")) break;
        }
    }

    const body = try parseClassBody(p);
    const node = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "superClass", superClass);
    try node.setChild(p.alloc, "superTypeArguments", superTypeArgs);
    try node.setChildList(p.alloc, "implements", impls.items);
    try node.setChildList(p.alloc, "decorators", decorators);
    try node.setChild(p.alloc, "body", body);
    return node;
}

fn parseClassBody(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("{");
    let elements = std.ArrayListUnmanaged(*AstNode).empty;

    while (!p.isEof() && !p.isPunct("}")) {
        if (p.eatPunct(";")) continue;
        const mStart = p.startLoc();
        const mRng = p.startRange();

        let decs = std.ArrayListUnmanaged(*AstNode).empty;
        while (p.options.enableExperimentalDecorators && p.isPunct("@")) {
            const decor = try parseDecorator(p);
            try decs.append(p.alloc, decor);
        }

        // Static block: static { ... }
        if (p.isIdentVal("static") && p.peekPunctAt(1, "{")) {
            * = p.advance();
            const blk = try parseBlockStatement(p);
            const sb = try AstNode.createWithLoc(p.alloc, .StaticBlock, p.finishLoc(mStart), p.finishRange(mRng));
            try sb.setChildList(p.alloc, "body", blk.getChildList("body"));
            try elements.append(p.alloc, sb);
            continue;
        }

        let isDeclare = false;
        let isStatic = false;
        let isAsync = false;
        let isGen = false;
        let variance: (*AstNode)? = null;
        let methodKind: []const u8 = "method";

        if (p.enableTypes && p.isIdentVal("declare") && !p.peekPunctAt(1, "(") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "=")) {
            * = p.advance();
            isDeclare = true;
        }
        if (p.isIdentVal("static") && !p.peekPunctAt(1, "(") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "=")) {
            * = p.advance();
            isStatic = true;
        }
        if (p.enableTypes && (p.isPunct("+") || p.isPunct("-"))) {
            const vTok = p.advance();
            const vNode = try AstNode.createWithLoc(p.alloc, .Variance, vTok.loc, vTok.range);
            vNode.kindStr = if (std.mem.eql(u8, vTok.value, "+")) "plus" else "minus";
            variance = vNode;
        }
        if (p.isIdentVal("async") && !p.peekPunctAt(1, "(") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "=")) {
            * = p.advance();
            isAsync = true;
        }
        if (p.eatPunct("*")) {
            isGen = true;
        }
        if ((p.isIdentVal("get") || p.isIdentVal("set")) && !p.peekPunctAt(1, "(") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "=")) {
            methodKind = p.advance().value;
        }

        let computed = false;
        let key: *AstNode = undefined;
        if (p.eatPunct("[")) {
            computed = true;
            key = try parseAssignmentExpression(p);
            try p.expectPunct("]");
        } else if (p.cur().kind == .Identifier && p.cur().value.len > 0 && p.cur().value[0] == '#') {
            key = try p.parsePrivateIdentifierNode();
        } else if (p.cur().kind == .String || p.cur().kind == .Numeric) {
            key = try p.parseLiteralNode();
        } else {
            key = try p.parseIdentifierNode();
        }

        const optional = p.enableTypes && p.eatPunct("?");
        const definite = p.enableTypes && p.eatPunct("!");

        // Method vs Property
        if (p.isPunct("(") || (p.enableTypes && p.isPunct("<"))) {
            if (!computed && key.kind == .Identifier && std.mem.eql(u8, key.name, "constructor")) {
                methodKind = "constructor";
            }
            let typeParams: (*AstNode)? = null;
            if (p.enableTypes && p.isPunct("<")) {
                typeParams = try parseTypeParameterDeclaration(p);
            }
            const params = try parseFunctionParams(p);
            let returnType: (*AstNode)? = null;
            if (p.enableTypes && p.isPunct(":")) {
                returnType = try parseTypeAnnotation(p);
            }
            const fnBody = try parseBlockStatement(p);
            const fnExpr = try AstNode.createWithLoc(p.alloc, .FunctionExpression, p.finishLoc(mStart), p.finishRange(mRng));
            fnExpr.setFlag(FLAG_ASYNC, isAsync);
            fnExpr.setFlag(FLAG_GENERATOR, isGen);
            try fnExpr.setChild(p.alloc, "id", null);
            try fnExpr.setChildList(p.alloc, "params", params);
            try fnExpr.setChild(p.alloc, "body", fnBody);
            try fnExpr.setChild(p.alloc, "typeParameters", typeParams);
            try fnExpr.setChild(p.alloc, "returnType", returnType);

            const mdef = try AstNode.createWithLoc(p.alloc, .MethodDefinition, p.finishLoc(mStart), p.finishRange(mRng));
            mdef.kindStr = methodKind;
            mdef.setFlag(FLAG_STATIC, isStatic);
            mdef.setFlag(FLAG_COMPUTED, computed);
            try mdef.setChild(p.alloc, "key", key);
            try mdef.setChild(p.alloc, "value", fnExpr);
            try mdef.setChildList(p.alloc, "decorators", decs.items);
            try elements.append(p.alloc, mdef);
        } else {
            let ta: (*AstNode)? = null;
            if (p.enableTypes && p.isPunct(":")) {
                ta = try parseTypeAnnotation(p);
            }
            let val: (*AstNode)? = null;
            if (p.eatPunct("=")) {
                val = try parseAssignmentExpression(p);
            }
            p.eatSemicolon();
            const pdef = try AstNode.createWithLoc(p.alloc, .PropertyDefinition, p.finishLoc(mStart), p.finishRange(mRng));
            pdef.setFlag(FLAG_STATIC, isStatic);
            pdef.setFlag(FLAG_COMPUTED, computed);
            pdef.setFlag(FLAG_DECLARE, isDeclare);
            pdef.setFlag(FLAG_OPTIONAL, optional);
            pdef.setFlag(FLAG_DEFINITE, definite);
            try pdef.setChild(p.alloc, "key", key);
            try pdef.setChild(p.alloc, "value", val);
            try pdef.setChild(p.alloc, "typeAnnotation", ta);
            try pdef.setChild(p.alloc, "variance", variance);
            try pdef.setChildList(p.alloc, "decorators", decs.items);
            try elements.append(p.alloc, pdef);
        }
    }
    try p.expectPunct("}");
    const body = try AstNode.createWithLoc(p.alloc, .ClassBody, p.finishLoc(startLoc), p.finishRange(startRng));
    try body.setChildList(p.alloc, "body", elements.items);
    return body;
}

fn parseImportDeclaration(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("import");

    // Dynamic import expression statement: import("...")
    if (p.isPunct("(")) {
        const expr = try parseImportExpressionAfterKeyword(p, startLoc, startRng);
        p.eatSemicolon();
        const stmt = try AstNode.createWithLoc(p.alloc, .ExpressionStatement, p.finishLoc(startLoc), p.finishRange(startRng));
        try stmt.setChild(p.alloc, "expression", expr);
        return stmt;
    }

    let importKind: []const u8 = "value";
    if (p.enableTypes && p.isIdentVal("type") && !p.peekPunctAt(1, ",") && p.peekAt(1).kind != .Keyword) {
        if (!p.isIdentVal("from")) {
            * = p.advance();
            importKind = "type";
        }
    } else if (p.enableTypes && p.isKeyword("typeof")) {
        * = p.advance();
        importKind = "typeof";
    }

    let specifiers = std.ArrayListUnmanaged(*AstNode).empty;
    if (p.cur().kind != .String) {
        // Default import
        if (p.isIdent()) {
            const dStart = p.startLoc();
            const dRng = p.startRange();
            const local = try p.parseIdentifierNode();
            const spec = try AstNode.createWithLoc(p.alloc, .ImportDefaultSpecifier, p.finishLoc(dStart), p.finishRange(dRng));
            try spec.setChild(p.alloc, "local", local);
            try specifiers.append(p.alloc, spec);
            * = p.eatPunct(",");
        }
        // Namespace import: * as ns
        if (p.eatPunct("*")) {
            const nStart = p.startLoc();
            const nRng = p.startRange();
            * = p.eatIdentVal("as");
            const local = try p.parseIdentifierNode();
            const spec = try AstNode.createWithLoc(p.alloc, .ImportNamespaceSpecifier, p.finishLoc(nStart), p.finishRange(nRng));
            try spec.setChild(p.alloc, "local", local);
            try specifiers.append(p.alloc, spec);
        } else if (p.eatPunct("{")) {
            while (!p.isEof() && !p.isPunct("}")) {
                const sStart = p.startLoc();
                const sRng = p.startRange();
                let specKind: []const u8 = "value";
                if (p.enableTypes && (p.isIdentVal("type") || p.isKeyword("typeof")) &&
                    !p.peekPunctAt(1, ",") && !p.peekPunctAt(1, "}") && !std.mem.eql(u8, p.peekAt(1).value, "as"))
                {
                    specKind = p.advance().value;
                }
                const imported = try p.parseIdentifierNode();
                let local = imported;
                if (p.eatIdentVal("as")) {
                    local = try p.parseIdentifierNode();
                } else {
                    const localCopy = try AstNode.createWithLoc(p.alloc, .Identifier, imported.loc, imported.range);
                    localCopy.name = imported.name;
                    local = localCopy;
                }
                const spec = try AstNode.createWithLoc(p.alloc, .ImportSpecifier, p.finishLoc(sStart), p.finishRange(sRng));
                spec.importKind = specKind;
                try spec.setChild(p.alloc, "imported", imported);
                try spec.setChild(p.alloc, "local", local);
                try specifiers.append(p.alloc, spec);
                if (!p.eatPunct(",")) break;
            }
            try p.expectPunct("}");
        }
        * = p.eatIdentVal("from");
    }

    const source = try p.parseLiteralNode();
    p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .ImportDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    node.importKind = importKind;
    try node.setChildList(p.alloc, "specifiers", specifiers.items);
    try node.setChild(p.alloc, "source", source);
    try node.ensureChildList(p.alloc, "attributes");
    return node;
}

fn parseExportDeclaration(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("export");

    // export default ...
    if (p.eatKeyword("default")) {
        let decl: *AstNode = undefined;
        if (p.isKeyword("function")) {
            decl = try parseFunctionDeclaration(p, false);
        } else if (p.isIdentVal("async") && p.peekAt(1).kind == .Keyword && std.mem.eql(u8, p.peekAt(1).value, "function")) {
            * = p.advance();
            decl = try parseFunctionDeclaration(p, true);
        } else if (p.isKeyword("class")) {
            decl = try parseClassDeclaration(p, &.{});
        } else if (p.options.enableEnums && p.isKeyword("enum")) {
            decl = try parseEnumDeclaration(p, false);
        } else if (p.options.enableExperimentalComponentSyntax && p.isIdentVal("component")) {
            decl = try parseComponentDeclaration(p);
        } else if (p.options.enableRecords && p.isIdentVal("record")) {
            decl = try parseRecordDeclaration(p);
        } else {
            decl = try parseAssignmentExpression(p);
            p.eatSemicolon();
        }
        const node = try AstNode.createWithLoc(p.alloc, .ExportDefaultDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
        node.exportKind = "value";
        try node.setChild(p.alloc, "declaration", decl);
        return node;
    }

    let exportKind: []const u8 = "value";
    if (p.enableTypes && p.isIdentVal("type") && (p.peekPunctAt(1, "*") || p.peekPunctAt(1, "{"))) {
        * = p.advance();
        exportKind = "type";
    }

    // export * [as ns] from "..."
    if (p.eatPunct("*")) {
        let exported: (*AstNode)? = null;
        if (p.eatIdentVal("as")) {
            exported = try p.parseIdentifierNode();
        }
        * = p.eatIdentVal("from");
        const source = try p.parseLiteralNode();
        p.eatSemicolon();
        const node = try AstNode.createWithLoc(p.alloc, .ExportAllDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
        node.exportKind = exportKind;
        try node.setChild(p.alloc, "exported", exported);
        try node.setChild(p.alloc, "source", source);
        try node.ensureChildList(p.alloc, "attributes");
        return node;
    }

    // export { a, b as c } [from "..."]
    if (p.eatPunct("{")) {
        let specs = std.ArrayListUnmanaged(*AstNode).empty;
        while (!p.isEof() && !p.isPunct("}")) {
            const sStart = p.startLoc();
            const sRng = p.startRange();
            const local = try p.parseIdentifierNode();
            let exported = local;
            if (p.eatIdentVal("as")) {
                exported = try p.parseIdentifierNode();
            } else {
                const expCopy = try AstNode.createWithLoc(p.alloc, .Identifier, local.loc, local.range);
                expCopy.name = local.name;
                exported = expCopy;
            }
            const spec = try AstNode.createWithLoc(p.alloc, .ExportSpecifier, p.finishLoc(sStart), p.finishRange(sRng));
            try spec.setChild(p.alloc, "local", local);
            try spec.setChild(p.alloc, "exported", exported);
            try specs.append(p.alloc, spec);
            if (!p.eatPunct(",")) break;
        }
        try p.expectPunct("}");
        let source: (*AstNode)? = null;
        if (p.eatIdentVal("from")) {
            source = try p.parseLiteralNode();
        }
        p.eatSemicolon();
        const node = try AstNode.createWithLoc(p.alloc, .ExportNamedDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
        node.exportKind = exportKind;
        try node.setChild(p.alloc, "declaration", null);
        try node.setChildList(p.alloc, "specifiers", specs.items);
        try node.setChild(p.alloc, "source", source);
        try node.ensureChildList(p.alloc, "attributes");
        return node;
    }

    // export <declaration>
    const decl = try parseStatement(p);
    if (decl.kind == .TypeAlias || decl.kind == .OpaqueType || decl.kind == .InterfaceDeclaration) {
        exportKind = "type";
    }
    const node = try AstNode.createWithLoc(p.alloc, .ExportNamedDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    node.exportKind = exportKind;
    try node.setChild(p.alloc, "declaration", decl);
    try node.ensureChildList(p.alloc, "specifiers");
    try node.setChild(p.alloc, "source", null);
    try node.ensureChildList(p.alloc, "attributes");
    return node;
}

// ---------------------------------------------------------------------------
// Control Flow Statements
// ---------------------------------------------------------------------------

fn parseIfStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("if");
    try p.expectPunct("(");
    const testExpr = try parseExpression(p);
    try p.expectPunct(")");
    const consequent = try parseStatement(p);
    let alternate: (*AstNode)? = null;
    if (p.eatKeyword("else")) {
        alternate = try parseStatement(p);
    }
    const node = try AstNode.createWithLoc(p.alloc, .IfStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "test", testExpr);
    try node.setChild(p.alloc, "consequent", consequent);
    try node.setChild(p.alloc, "alternate", alternate);
    return node;
}

fn parseSwitchStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("switch");
    try p.expectPunct("(");
    const disc = try parseExpression(p);
    try p.expectPunct(")");
    try p.expectPunct("{");
    let cases = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("}")) {
        const cStart = p.startLoc();
        const cRng = p.startRange();
        let testExpr: (*AstNode)? = null;
        if (p.eatKeyword("case")) {
            testExpr = try parseExpression(p);
            try p.expectPunct(":");
        } else if (p.eatKeyword("default")) {
            try p.expectPunct(":");
        } else {
            break;
        }
        let cons = std.ArrayListUnmanaged(*AstNode).empty;
        while (!p.isEof() && !p.isPunct("}") && !p.isKeyword("case") && !p.isKeyword("default")) {
            const st = try parseStatement(p);
            try cons.append(p.alloc, st);
        }
        const sc = try AstNode.createWithLoc(p.alloc, .SwitchCase, p.finishLoc(cStart), p.finishRange(cRng));
        try sc.setChild(p.alloc, "test", testExpr);
        try sc.setChildList(p.alloc, "consequent", cons.items);
        try cases.append(p.alloc, sc);
    }
    try p.expectPunct("}");
    const node = try AstNode.createWithLoc(p.alloc, .SwitchStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "discriminant", disc);
    try node.setChildList(p.alloc, "cases", cases.items);
    return node;
}

fn parseForStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("for");
    const isAwait = p.eatKeyword("await");
    try p.expectPunct("(");

    let initNode: (*AstNode)? = null;
    if (!p.isPunct(";")) {
        const prevNoIn = p.noIn;
        p.noIn = true;
        if (p.isKeyword("var") || p.isKeyword("const") || (p.isIdentVal("let") && looksLikeLetDecl(p))) {
            initNode = try parseVariableDeclaration(p, false);
        } else {
            initNode = try parseExpression(p);
        }
        p.noIn = prevNoIn;
    }

    if (p.eatKeyword("in")) {
        const right = try parseExpression(p);
        try p.expectPunct(")");
        const body = try parseStatement(p);
        const node = try AstNode.createWithLoc(p.alloc, .ForInStatement, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "left", initNode);
        try node.setChild(p.alloc, "right", right);
        try node.setChild(p.alloc, "body", body);
        return node;
    }

    if (p.eatIdentVal("of")) {
        const right = try parseAssignmentExpression(p);
        try p.expectPunct(")");
        const body = try parseStatement(p);
        const node = try AstNode.createWithLoc(p.alloc, .ForOfStatement, p.finishLoc(startLoc), p.finishRange(startRng));
        node.setFlag(FLAG_AWAIT, isAwait);
        try node.setChild(p.alloc, "left", initNode);
        try node.setChild(p.alloc, "right", right);
        try node.setChild(p.alloc, "body", body);
        return node;
    }

    try p.expectPunct(";");
    let testExpr: (*AstNode)? = null;
    if (!p.isPunct(";")) {
        testExpr = try parseExpression(p);
    }
    try p.expectPunct(";");
    let updateExpr: (*AstNode)? = null;
    if (!p.isPunct(")")) {
        updateExpr = try parseExpression(p);
    }
    try p.expectPunct(")");
    const body = try parseStatement(p);
    const node = try AstNode.createWithLoc(p.alloc, .ForStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "init", initNode);
    try node.setChild(p.alloc, "test", testExpr);
    try node.setChild(p.alloc, "update", updateExpr);
    try node.setChild(p.alloc, "body", body);
    return node;
}

fn parseWhileStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("while");
    try p.expectPunct("(");
    const testExpr = try parseExpression(p);
    try p.expectPunct(")");
    const body = try parseStatement(p);
    const node = try AstNode.createWithLoc(p.alloc, .WhileStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "test", testExpr);
    try node.setChild(p.alloc, "body", body);
    return node;
}

fn parseDoWhileStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("do");
    const body = try parseStatement(p);
    try p.expectKeyword("while");
    try p.expectPunct("(");
    const testExpr = try parseExpression(p);
    try p.expectPunct(")");
    p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .DoWhileStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "body", body);
    try node.setChild(p.alloc, "test", testExpr);
    return node;
}

fn parseWithStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("with");
    try p.expectPunct("(");
    const obj = try parseExpression(p);
    try p.expectPunct(")");
    const body = try parseStatement(p);
    const node = try AstNode.createWithLoc(p.alloc, .WithStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "object", obj);
    try node.setChild(p.alloc, "body", body);
    return node;
}

fn parseTryStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("try");
    const block = try parseBlockStatement(p);
    let handler: (*AstNode)? = null;
    if (p.eatKeyword("catch")) {
        const cStart = p.startLoc();
        const cRng = p.startRange();
        let param: (*AstNode)? = null;
        if (p.eatPunct("(")) {
            param = try parseBindingPattern(p);
            try p.expectPunct(")");
        }
        const cBody = try parseBlockStatement(p);
        const clause = try AstNode.createWithLoc(p.alloc, .CatchClause, p.finishLoc(cStart), p.finishRange(cRng));
        try clause.setChild(p.alloc, "param", param);
        try clause.setChild(p.alloc, "body", cBody);
        handler = clause;
    }
    let finalizer: (*AstNode)? = null;
    if (p.eatKeyword("finally")) {
        finalizer = try parseBlockStatement(p);
    }
    const node = try AstNode.createWithLoc(p.alloc, .TryStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "block", block);
    try node.setChild(p.alloc, "handler", handler);
    try node.setChild(p.alloc, "finalizer", finalizer);
    return node;
}

fn parseReturnStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("return");
    if (p.inFunction == 0 && !p.options.allowReturnOutsideFunction) {
        try p.addError("'return' outside of function");
    }
    let arg: (*AstNode)? = null;
    if (!p.canInsertSemicolon()) {
        arg = try parseExpression(p);
    }
    p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .ReturnStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "argument", arg);
    return node;
}

fn parseThrowStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("throw");
    const arg = try parseExpression(p);
    p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .ThrowStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "argument", arg);
    return node;
}

fn parseBreakStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("break");
    let label: (*AstNode)? = null;
    if (!p.canInsertSemicolon() && p.isIdent()) {
        label = try p.parseIdentifierNode();
    }
    p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .BreakStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "label", label);
    return node;
}

fn parseContinueStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("continue");
    let label: (*AstNode)? = null;
    if (!p.canInsertSemicolon() && p.isIdent()) {
        label = try p.parseIdentifierNode();
    }
    p.eatSemicolon();
    const node = try AstNode.createWithLoc(p.alloc, .ContinueStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "label", label);
    return node;
}

// ---------------------------------------------------------------------------
// Flow Declarations: type, opaque, interface, declare, enum, component, hook, record, match
// ---------------------------------------------------------------------------

fn parseDeclareStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.advance(); // 'declare'

    if (p.isIdentVal("type")) return parseTypeAlias(p, true);
    if (p.isIdentVal("opaque")) return parseOpaqueType(p, true);
    if (p.isIdentVal("interface")) return parseInterfaceDeclaration(p, true);
    if (p.isKeyword("enum")) return parseEnumDeclaration(p, true);

    if (p.isKeyword("var") || p.isKeyword("const") || p.isIdentVal("let")) {
        const kindTok = p.advance();
        const id = try p.parseIdentifierNode();
        if (p.isPunct(":")) {
            const ta = try parseTypeAnnotation(p);
            try id.setChild(p.alloc, "typeAnnotation", ta);
        }
        p.eatSemicolon();
        const decl = try AstNode.createWithLoc(p.alloc, .VariableDeclarator, id.loc, id.range);
        try decl.setChild(p.alloc, "id", id);
        try decl.setChild(p.alloc, "init", null);
        const node = try AstNode.createWithLoc(p.alloc, .DeclareVariable, p.finishLoc(startLoc), p.finishRange(startRng));
        node.kindStr = kindTok.value;
        try node.appendChild(p.alloc, "declarations", decl);
        return node;
    }

    if (p.eatKeyword("function")) {
        const id = try p.parseIdentifierNode();
        let typeParams: (*AstNode)? = null;
        if (p.isPunct("<")) typeParams = try parseTypeParameterDeclaration(p);
        try p.expectPunct("(");
        let params = std.ArrayListUnmanaged(*AstNode).empty;
        while (!p.isEof() && !p.isPunct(")")) {
            const pStart = p.startLoc();
            const pRng = p.startRange();
            const pname = try p.parseIdentifierNode();
            const opt = p.eatPunct("?");
            try p.expectPunct(":");
            const ptype = try parseType(p);
            const fp = try AstNode.createWithLoc(p.alloc, .FunctionTypeParam, p.finishLoc(pStart), p.finishRange(pRng));
            try fp.setChild(p.alloc, "name", pname);
            try fp.setChild(p.alloc, "typeAnnotation", ptype);
            fp.setFlag(FLAG_OPTIONAL, opt);
            try params.append(p.alloc, fp);
            if (!p.eatPunct(",")) break;
        }
        try p.expectPunct(")");
        try p.expectPunct(":");
        const retType = try parseType(p);
        p.eatSemicolon();
        const fnType = try AstNode.createWithLoc(p.alloc, .FunctionTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        try fnType.setChildList(p.alloc, "params", params.items);
        try fnType.setChild(p.alloc, "returnType", retType);
        try fnType.setChild(p.alloc, "typeParameters", typeParams);
        const ta = try AstNode.createWithLoc(p.alloc, .TypeAnnotation, fnType.loc, fnType.range);
        try ta.setChild(p.alloc, "typeAnnotation", fnType);
        try id.setChild(p.alloc, "typeAnnotation", ta);
        const node = try AstNode.createWithLoc(p.alloc, .DeclareFunction, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "id", id);
        return node;
    }

    if (p.eatKeyword("class")) {
        const id = try p.parseIdentifierNode();
        let typeParams: (*AstNode)? = null;
        if (p.isPunct("<")) typeParams = try parseTypeParameterDeclaration(p);
        let extendsList = std.ArrayListUnmanaged(*AstNode).empty;
        if (p.eatKeyword("extends")) {
            const ext = try parseGenericTypeAnnotation(p);
            try extendsList.append(p.alloc, ext);
        }
        const body = try parseObjectTypeAnnotation(p);
        const node = try AstNode.createWithLoc(p.alloc, .DeclareClass, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "id", id);
        try node.setChild(p.alloc, "typeParameters", typeParams);
        try node.setChildList(p.alloc, "extends", extendsList.items);
        try node.setChild(p.alloc, "body", body);
        return node;
    }

    if (p.eatIdentVal("module")) {
        if (p.eatPunct(".")) {
            * = p.eatIdentVal("exports");
            const ta = try parseTypeAnnotation(p);
            p.eatSemicolon();
            const node = try AstNode.createWithLoc(p.alloc, .DeclareModuleExports, p.finishLoc(startLoc), p.finishRange(startRng));
            try node.setChild(p.alloc, "typeAnnotation", ta);
            return node;
        }
        const id = if (p.cur().kind == .String) try p.parseLiteralNode() else try p.parseIdentifierNode();
        const body = try parseBlockStatement(p);
        const node = try AstNode.createWithLoc(p.alloc, .DeclareModule, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "id", id);
        try node.setChild(p.alloc, "body", body);
        return node;
    }

    if (p.eatIdentVal("namespace")) {
        const id = try p.parseIdentifierNode();
        const body = try parseBlockStatement(p);
        const node = try AstNode.createWithLoc(p.alloc, .DeclareNamespace, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "id", id);
        try node.setChild(p.alloc, "body", body);
        return node;
    }

    if (p.eatKeyword("export")) {
        const decl = try parseDeclareStatement(p);
        const node = try AstNode.createWithLoc(p.alloc, .DeclareExportDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "declaration", decl);
        return node;
    }

    try p.addError("Unsupported declare statement");
    return AstNode.createWithLoc(p.alloc, .EmptyStatement, p.finishLoc(startLoc), p.finishRange(startRng));
}

fn parseComponentDeclaration(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("component");
    const id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    try p.expectPunct("(");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct(")")) {
        const pStart = p.startLoc();
        const pRng = p.startRange();
        if (p.eatPunct("...")) {
            const arg = try parseBindingPattern(p);
            if (p.enableTypes && p.isPunct(":")) {
                const ta = try parseTypeAnnotation(p);
                try arg.setChild(p.alloc, "typeAnnotation", ta);
            }
            const rest = try AstNode.createWithLoc(p.alloc, .RestElement, p.finishLoc(pStart), p.finishRange(pRng));
            try rest.setChild(p.alloc, "argument", arg);
            try params.append(p.alloc, rest);
            * = p.eatPunct(",");
            break;
        }
        const nameNode = if (p.cur().kind == .String) try p.parseLiteralNode() else try p.parseIdentifierNode();
        let localNode: *AstNode = undefined;
        let shorthand = true;
        if (p.eatIdentVal("as")) {
            shorthand = false;
            localNode = try parseBindingPattern(p);
        } else {
            const copy = try AstNode.createWithLoc(p.alloc, .Identifier, nameNode.loc, nameNode.range);
            copy.name = nameNode.name;
            localNode = copy;
        }
        if (p.enableTypes && p.eatPunct("?")) {
            localNode.setFlag(FLAG_OPTIONAL, true);
        }
        if (p.enableTypes && p.isPunct(":")) {
            const ta = try parseTypeAnnotation(p);
            try localNode.setChild(p.alloc, "typeAnnotation", ta);
        }
        if (p.eatPunct("=")) {
            const defVal = try parseAssignmentExpression(p);
            const assign = try AstNode.createWithLoc(p.alloc, .AssignmentPattern, p.finishLoc(pStart), p.finishRange(pRng));
            try assign.setChild(p.alloc, "left", localNode);
            try assign.setChild(p.alloc, "right", defVal);
            localNode = assign;
        }
        const cp = try AstNode.createWithLoc(p.alloc, .ComponentParameter, p.finishLoc(pStart), p.finishRange(pRng));
        cp.setFlag(FLAG_SHORTHAND, shorthand);
        try cp.setChild(p.alloc, "name", nameNode);
        try cp.setChild(p.alloc, "local", localNode);
        try params.append(p.alloc, cp);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(")");

    let rendersType: (*AstNode)? = null;
    if (p.isIdentVal("renders")) {
        rendersType = try parseType(p);
    }

    p.inFunction += 1;
    const body = try parseBlockStatement(p);
    p.inFunction -= 1;

    const node = try AstNode.createWithLoc(p.alloc, .ComponentDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChildList(p.alloc, "params", params.items);
    try node.setChild(p.alloc, "body", body);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "rendersType", rendersType);
    return node;
}

fn parseHookDeclaration(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("hook");
    const id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) typeParams = try parseTypeParameterDeclaration(p);
    const params = try parseFunctionParams(p);
    let returnType: (*AstNode)? = null;
    if (p.isPunct(":")) returnType = try parseTypeAnnotation(p);
    p.inFunction += 1;
    const body = try parseBlockStatement(p);
    p.inFunction -= 1;

    const node = try AstNode.createWithLoc(p.alloc, .HookDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChildList(p.alloc, "params", params);
    try node.setChild(p.alloc, "body", body);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "returnType", returnType);
    return node;
}

fn parseRecordDeclaration(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("record");
    const id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) typeParams = try parseTypeParameterDeclaration(p);
    let impls = std.ArrayListUnmanaged(*AstNode).empty;
    if (p.eatIdentVal("implements")) {
        while (!p.isEof() && !p.isPunct("{")) {
            const iStart = p.startLoc();
            const iRng = p.startRange();
            const iid = try p.parseIdentifierNode();
            let targs: (*AstNode)? = null;
            if (p.isPunct("<")) targs = try parseTypeParameterInstantiation(p);
            const ri = try AstNode.createWithLoc(p.alloc, .RecordDeclarationImplements, p.finishLoc(iStart), p.finishRange(iRng));
            try ri.setChild(p.alloc, "id", iid);
            try ri.setChild(p.alloc, "typeArguments", targs);
            try impls.append(p.alloc, ri);
            if (!p.eatPunct(",")) break;
        }
    }

    const bodyStart = p.startLoc();
    const bodyRng = p.startRange();
    try p.expectPunct("{");
    let elements = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("}")) {
        const eStart = p.startLoc();
        const eRng = p.startRange();
        const isStatic = p.eatIdentVal("static");
        const key = try p.parseIdentifierNode();
        let ta: (*AstNode)? = null;
        if (p.isPunct(":")) {
            ta = try parseTypeAnnotation(p);
        }
        let val: (*AstNode)? = null;
        if (p.eatPunct("=")) {
            val = try parseAssignmentExpression(p);
        }
        if (!p.eatPunct(",")) * = p.eatPunct(";");

        if (isStatic) {
            const sp = try AstNode.createWithLoc(p.alloc, .RecordDeclarationStaticProperty, p.finishLoc(eStart), p.finishRange(eRng));
            try sp.setChild(p.alloc, "key", key);
            try sp.setChild(p.alloc, "typeAnnotation", ta);
            try sp.setChild(p.alloc, "value", val);
            try elements.append(p.alloc, sp);
        } else {
            const rp = try AstNode.createWithLoc(p.alloc, .RecordDeclarationProperty, p.finishLoc(eStart), p.finishRange(eRng));
            try rp.setChild(p.alloc, "key", key);
            try rp.setChild(p.alloc, "typeAnnotation", ta);
            try rp.setChild(p.alloc, "defaultValue", val);
            try elements.append(p.alloc, rp);
        }
    }
    try p.expectPunct("}");

    const body = try AstNode.createWithLoc(p.alloc, .RecordDeclarationBody, p.finishLoc(bodyStart), p.finishRange(bodyRng));
    try body.setChildList(p.alloc, "elements", elements.items);

    const node = try AstNode.createWithLoc(p.alloc, .RecordDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChildList(p.alloc, "implements", impls.items);
    try node.setChild(p.alloc, "body", body);
    return node;
}

// ---------------------------------------------------------------------------
// Match Statement & Match Expression + Match Patterns
// ---------------------------------------------------------------------------

fn parseMatchStatement(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("match");
    try p.expectPunct("(");
    const arg = try parseExpression(p);
    try p.expectPunct(")");
    try p.expectPunct("{");
    let cases = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("}")) {
        const cStart = p.startLoc();
        const cRng = p.startRange();
        const pat = try parseMatchPattern(p);
        let guard: (*AstNode)? = null;
        if (p.eatKeyword("if")) {
            try p.expectPunct("(");
            guard = try parseExpression(p);
            try p.expectPunct(")");
        }
        try p.expectPunct("=>");
        const body = try parseBlockStatement(p);
        const cNode = try AstNode.createWithLoc(p.alloc, .MatchStatementCase, p.finishLoc(cStart), p.finishRange(cRng));
        try cNode.setChild(p.alloc, "pattern", pat);
        try cNode.setChild(p.alloc, "guard", guard);
        try cNode.setChild(p.alloc, "body", body);
        try cases.append(p.alloc, cNode);
    }
    try p.expectPunct("}");
    const node = try AstNode.createWithLoc(p.alloc, .MatchStatement, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "argument", arg);
    try node.setChildList(p.alloc, "cases", cases.items);
    return node;
}

fn parseMatchExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("match");
    try p.expectPunct("(");
    const arg = try parseExpression(p);
    try p.expectPunct(")");
    try p.expectPunct("{");
    let cases = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("}")) {
        const cStart = p.startLoc();
        const cRng = p.startRange();
        const pat = try parseMatchPattern(p);
        let guard: (*AstNode)? = null;
        if (p.eatKeyword("if")) {
            try p.expectPunct("(");
            guard = try parseExpression(p);
            try p.expectPunct(")");
        }
        try p.expectPunct("=>");
        const body = try parseAssignmentExpression(p);
        * = p.eatPunct(",");
        const cNode = try AstNode.createWithLoc(p.alloc, .MatchExpressionCase, p.finishLoc(cStart), p.finishRange(cRng));
        try cNode.setChild(p.alloc, "pattern", pat);
        try cNode.setChild(p.alloc, "guard", guard);
        try cNode.setChild(p.alloc, "body", body);
        try cases.append(p.alloc, cNode);
    }
    try p.expectPunct("}");
    const node = try AstNode.createWithLoc(p.alloc, .MatchExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "argument", arg);
    try node.setChildList(p.alloc, "cases", cases.items);
    return node;
}

// ---------------------------------------------------------------------------
// Binding Patterns
// ---------------------------------------------------------------------------

fn parseBindingPattern(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    if (p.eatPunct("{")) {
        let props = std.ArrayListUnmanaged(*AstNode).empty;
        while (!p.isEof() && !p.isPunct("}")) {
            const pStart = p.startLoc();
            const pRng = p.startRange();
            if (p.eatPunct("...")) {
                const arg = try parseBindingPattern(p);
                const rest = try AstNode.createWithLoc(p.alloc, .RestElement, p.finishLoc(pStart), p.finishRange(pRng));
                try rest.setChild(p.alloc, "argument", arg);
                try props.append(p.alloc, rest);
                * = p.eatPunct(",");
                break;
            }
            let computed = false;
            let key: *AstNode = undefined;
            if (p.eatPunct("[")) {
                computed = true;
                key = try parseAssignmentExpression(p);
                try p.expectPunct("]");
            } else if (p.cur().kind == .String || p.cur().kind == .Numeric) {
                key = try p.parseLiteralNode();
            } else {
                key = try p.parseIdentifierNode();
            }
            let val: *AstNode = undefined;
            let shorthand = false;
            if (p.eatPunct(":")) {
                val = try parseBindingPattern(p);
            } else {
                shorthand = true;
                const copy = try AstNode.createWithLoc(p.alloc, .Identifier, key.loc, key.range);
                copy.name = key.name;
                val = copy;
            }
            if (p.eatPunct("=")) {
                const defVal = try parseAssignmentExpression(p);
                const assign = try AstNode.createWithLoc(p.alloc, .AssignmentPattern, p.finishLoc(pStart), p.finishRange(pRng));
                try assign.setChild(p.alloc, "left", val);
                try assign.setChild(p.alloc, "right", defVal);
                val = assign;
            }
            const prop = try AstNode.createWithLoc(p.alloc, .Property, p.finishLoc(pStart), p.finishRange(pRng));
            prop.kindStr = "init";
            prop.setFlag(FLAG_SHORTHAND, shorthand);
            prop.setFlag(FLAG_COMPUTED, computed);
            try prop.setChild(p.alloc, "key", key);
            try prop.setChild(p.alloc, "value", val);
            try props.append(p.alloc, prop);
            if (!p.eatPunct(",")) break;
        }
        try p.expectPunct("}");
        const node = try AstNode.createWithLoc(p.alloc, .ObjectPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChildList(p.alloc, "properties", props.items);
        try node.setChild(p.alloc, "typeAnnotation", null);
        return node;
    }

    if (p.eatPunct("[")) {
        let elements = std.ArrayListUnmanaged(*AstNode).empty;
        while (!p.isEof() && !p.isPunct("]")) {
            if (p.eatPunct(",")) continue;
            const eStart = p.startLoc();
            const eRng = p.startRange();
            if (p.eatPunct("...")) {
                const arg = try parseBindingPattern(p);
                const rest = try AstNode.createWithLoc(p.alloc, .RestElement, p.finishLoc(eStart), p.finishRange(eRng));
                try rest.setChild(p.alloc, "argument", arg);
                try elements.append(p.alloc, rest);
                * = p.eatPunct(",");
                break;
            }
            let el = try parseBindingPattern(p);
            if (p.eatPunct("=")) {
                const defVal = try parseAssignmentExpression(p);
                const assign = try AstNode.createWithLoc(p.alloc, .AssignmentPattern, p.finishLoc(eStart), p.finishRange(eRng));
                try assign.setChild(p.alloc, "left", el);
                try assign.setChild(p.alloc, "right", defVal);
                el = assign;
            }
            try elements.append(p.alloc, el);
            if (!p.eatPunct(",")) break;
        }
        try p.expectPunct("]");
        const node = try AstNode.createWithLoc(p.alloc, .ArrayPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChildList(p.alloc, "elements", elements.items);
        try node.setChild(p.alloc, "typeAnnotation", null);
        return node;
    }

    return p.parseIdentifierNode();
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

pub fn parseExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const first = try parseAssignmentExpression(p);
    if (!p.isPunct(",")) return first;
    let exprs = std.ArrayListUnmanaged(*AstNode).empty;
    try exprs.append(p.alloc, first);
    while (p.eatPunct(",")) {
        const nxt = try parseAssignmentExpression(p);
        try exprs.append(p.alloc, nxt);
    }
    const node = try AstNode.createWithLoc(p.alloc, .SequenceExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "expressions", exprs.items);
    return node;
}

fn isAssignmentOp(op: []const u8): bool {
    const ops: [15][]const u8 = .{
        "=",   "+=",  "-=",  "*=",  "/=",
        "%=",  "**=", "<<=", ">>=", ">>>=",
        "&=",  "^=",  "|=",  "&&=", "||=",
    };
    for (o of ops) {
        if (std.mem.eql(u8, op, o)) return true;
    }
    return std.mem.eql(u8, op, "??=");
}

pub fn parseAssignmentExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();

    if (p.isKeyword("yield")) {
        * = p.advance();
        const delegate = p.eatPunct("*");
        let arg: (*AstNode)? = null;
        if (!p.canInsertSemicolon() && !p.isPunct(")") && !p.isPunct("]") && !p.isPunct(",") && !p.isPunct(":")) {
            arg = try parseAssignmentExpression(p);
        }
        const node = try AstNode.createWithLoc(p.alloc, .YieldExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        node.setFlag(FLAG_DELEGATE, delegate);
        try node.setChild(p.alloc, "argument", arg);
        return node;
    }

    // Async arrow function: async x => ... or async (x) => ...
    if (p.isIdentVal("async") && !p.peekAt(1).lineTerminatorBefore) {
        if ((p.peekAt(1).kind == .Identifier && p.peekPunctAt(2, "=>")) ||
            (p.peekPunctAt(1, "(") && looksLikeArrowParams(p, p.pos + 1)))
        {
            * = p.advance();
            return parseArrowFunction(p, startLoc, startRng, true);
        }
    }

    // Single-ident arrow function: x => ...
    if (p.isIdent() && p.peekPunctAt(1, "=>") && !p.peekAt(1).lineTerminatorBefore) {
        return parseArrowFunction(p, startLoc, startRng, false);
    }

    // Parenthesized arrow function: (...) => ...
    if (p.isPunct("(") && looksLikeArrowParams(p, p.pos)) {
        return parseArrowFunction(p, startLoc, startRng, false);
    }

    const left = try parseConditionalExpression(p);
    if (p.cur().kind == .Punctuator && isAssignmentOp(p.cur().value)) {
        const op = p.advance().value;
        const right = try parseAssignmentExpression(p);
        const node = try AstNode.createWithLoc(p.alloc, .AssignmentExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        node.operator = op;
        try node.setChild(p.alloc, "left", left);
        try node.setChild(p.alloc, "right", right);
        return node;
    }
    return left;
}

fn looksLikeArrowParams(p: *ParserState, startIdx: usize): bool {
    let depth: i32 = 0;
    let i: usize = startIdx;
    while (i < p.tokens.len) {
        const t = p.tokens[i];
        if (t.kind == .Punctuator) {
            if (std.mem.eql(u8, t.value, "(")) {
                depth += 1;
            } else if (std.mem.eql(u8, t.value, ")")) {
                depth -= 1;
                if (depth == 0) {
                    let nextIdx = i + 1;
                    // Optional return type before `=>`: (x: number): string => ...
                    if (nextIdx < p.tokens.len && p.tokens[nextIdx].kind == .Punctuator && std.mem.eql(u8, p.tokens[nextIdx].value, ":")) {
                        nextIdx += 1;
                        let tDepth: i32 = 0;
                        while (nextIdx < p.tokens.len) {
                            const nt = p.tokens[nextIdx];
                            if (nt.kind == .Punctuator) {
                                if (std.mem.eql(u8, nt.value, "(") || std.mem.eql(u8, nt.value, "{") || std.mem.eql(u8, nt.value, "[") || std.mem.eql(u8, nt.value, "<")) {
                                    tDepth += 1;
                                } else if (std.mem.eql(u8, nt.value, ")") || std.mem.eql(u8, nt.value, "}") || std.mem.eql(u8, nt.value, "]") || std.mem.eql(u8, nt.value, ">")) {
                                    tDepth -= 1;
                                } else if (tDepth == 0 && std.mem.eql(u8, nt.value, "=>")) {
                                    return true;
                                } else if (tDepth == 0 && (std.mem.eql(u8, nt.value, ";") || std.mem.eql(u8, nt.value, ","))) {
                                    return false;
                                }
                            }
                            nextIdx += 1;
                        }
                        return false;
                    }
                    if (nextIdx < p.tokens.len) {
                        const nt = p.tokens[nextIdx];
                        return nt.kind == .Punctuator && std.mem.eql(u8, nt.value, "=>") && !nt.lineTerminatorBefore;
                    }
                    return false;
                }
            }
        }
        i += 1;
    }
    return false;
}

fn parseArrowFunction(p: *ParserState, startLoc: SourceLocation, startRng: Range, isAsync: bool): anyerror!*AstNode {
    let paramsArr = std.ArrayListUnmanaged(*AstNode).empty;
    let params: []*AstNode = paramsArr.items;
    if (p.isPunct("(")) {
        params = try parseFunctionParams(p);
    } else {
        const param = try p.parseIdentifierNode();
        try paramsArr.append(p.alloc, param);
        params = paramsArr.items;
    }
    let returnType: (*AstNode)? = null;
    if (p.enableTypes && p.isPunct(":")) {
        returnType = try parseTypeAnnotation(p);
    }
    try p.expectPunct("=>");
    let body: *AstNode = undefined;
    let isExpr = false;
    p.inFunction += 1;
    if (p.isPunct("{")) {
        body = try parseBlockStatement(p);
    } else {
        body = try parseAssignmentExpression(p);
        isExpr = true;
    }
    p.inFunction -= 1;

    const node = try AstNode.createWithLoc(p.alloc, .ArrowFunctionExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    node.setFlag(FLAG_ASYNC, isAsync);
    node.setFlag(FLAG_EXPRESSION, isExpr);
    try node.setChildList(p.alloc, "params", params);
    try node.setChild(p.alloc, "body", body);
    try node.setChild(p.alloc, "typeParameters", null);
    try node.setChild(p.alloc, "returnType", returnType);
    try node.setChild(p.alloc, "predicate", null);
    return node;
}

fn parseConditionalExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const testExpr = try parseBinaryExpression(p, 1);
    if (p.eatPunct("?")) {
        const prevNoIn = p.noIn;
        p.noIn = false;
        const consequent = try parseAssignmentExpression(p);
        try p.expectPunct(":");
        p.noIn = prevNoIn;
        const alternate = try parseAssignmentExpression(p);
        const node = try AstNode.createWithLoc(p.alloc, .ConditionalExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "test", testExpr);
        try node.setChild(p.alloc, "consequent", consequent);
        try node.setChild(p.alloc, "alternate", alternate);
        return node;
    }
    return testExpr;
}

fn binaryPrecedence(tok: Token, noIn: bool): u8 {
    if (tok.kind == .Keyword) {
        if (std.mem.eql(u8, tok.value, "instanceof")) return 7;
        if (!noIn && std.mem.eql(u8, tok.value, "in")) return 7;
        return 0;
    }
    if (tok.kind != .Punctuator) return 0;
    const v = tok.value;
    if (std.mem.eql(u8, v, "??")) return 1;
    if (std.mem.eql(u8, v, "||")) return 2;
    if (std.mem.eql(u8, v, "&&")) return 3;
    if (std.mem.eql(u8, v, "|")) return 4;
    if (std.mem.eql(u8, v, "^")) return 5;
    if (std.mem.eql(u8, v, "&")) return 6;
    if (std.mem.eql(u8, v, "==") || std.mem.eql(u8, v, "!=") || std.mem.eql(u8, v, "===") || std.mem.eql(u8, v, "!==")) return 7;
    if (std.mem.eql(u8, v, "<") || std.mem.eql(u8, v, ">") || std.mem.eql(u8, v, "<=") || std.mem.eql(u8, v, ">=")) return 8;
    if (std.mem.eql(u8, v, "<<") || std.mem.eql(u8, v, ">>") || std.mem.eql(u8, v, ">>>")) return 9;
    if (std.mem.eql(u8, v, "+") || std.mem.eql(u8, v, "-")) return 10;
    if (std.mem.eql(u8, v, "*") || std.mem.eql(u8, v, "/") || std.mem.eql(u8, v, "%")) return 11;
    if (std.mem.eql(u8, v, "**")) return 12;
    return 0;
}

fn parseBinaryExpression(p: *ParserState, minPrec: u8): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let left = try parseUnaryExpression(p);

    while (!p.isEof()) {
        // Flow `as`, `as const`, `satisfies`
        if (p.enableTypes && !p.cur().lineTerminatorBefore) {
            if (p.isIdentVal("as") && minPrec <= 8) {
                * = p.advance();
                if (p.eatKeyword("const")) {
                    const ac = try AstNode.createWithLoc(p.alloc, .AsConstExpression, p.finishLoc(startLoc), p.finishRange(startRng));
                    try ac.setChild(p.alloc, "expression", left);
                    left = ac;
                    continue;
                }
                const ta = try parseType(p);
                const ae = try AstNode.createWithLoc(p.alloc, .AsExpression, p.finishLoc(startLoc), p.finishRange(startRng));
                try ae.setChild(p.alloc, "expression", left);
                try ae.setChild(p.alloc, "typeAnnotation", ta);
                left = ae;
                continue;
            }
            if (p.isIdentVal("satisfies") && minPrec <= 8) {
                * = p.advance();
                const ta = try parseType(p);
                const se = try AstNode.createWithLoc(p.alloc, .SatisfiesExpression, p.finishLoc(startLoc), p.finishRange(startRng));
                try se.setChild(p.alloc, "expression", left);
                try se.setChild(p.alloc, "typeAnnotation", ta);
                left = se;
                continue;
            }
        }

        const prec = binaryPrecedence(p.cur(), p.noIn);
        if (prec < minPrec) break;
        const opTok = p.advance();
        const nextMin: u8 = if (std.mem.eql(u8, opTok.value, "**")) prec else prec + 1;
        const right = try parseBinaryExpression(p, nextMin);
        const isLogical = std.mem.eql(u8, opTok.value, "&&") || std.mem.eql(u8, opTok.value, "||") || std.mem.eql(u8, opTok.value, "??");
        const kind: NodeKind = if (isLogical) .LogicalExpression else .BinaryExpression;
        const bin = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
        bin.operator = opTok.value;
        try bin.setChild(p.alloc, "left", left);
        try bin.setChild(p.alloc, "right", right);
        left = bin;
    }
    return left;
}

fn parseUnaryExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();

    if (p.isKeyword("await")) {
        * = p.advance();
        const arg = try parseUnaryExpression(p);
        const node = try AstNode.createWithLoc(p.alloc, .AwaitExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "argument", arg);
        return node;
    }

    if (p.isPunct("++") || p.isPunct("--")) {
        const op = p.advance().value;
        const arg = try parseUnaryExpression(p);
        const node = try AstNode.createWithLoc(p.alloc, .UpdateExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        node.operator = op;
        node.setFlag(FLAG_PREFIX, true);
        try node.setChild(p.alloc, "argument", arg);
        return node;
    }

    if (p.isPunct("!") || p.isPunct("~") || p.isPunct("+") || p.isPunct("-") ||
        p.isKeyword("typeof") || p.isKeyword("void") || p.isKeyword("delete"))
    {
        const op = p.advance().value;
        const arg = try parseUnaryExpression(p);
        const node = try AstNode.createWithLoc(p.alloc, .UnaryExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        node.operator = op;
        node.setFlag(FLAG_PREFIX, true);
        try node.setChild(p.alloc, "argument", arg);
        return node;
    }

    let expr = try parseLeftHandSideExpression(p);
    if (!p.cur().lineTerminatorBefore && (p.isPunct("++") || p.isPunct("--"))) {
        const op = p.advance().value;
        const upd = try AstNode.createWithLoc(p.alloc, .UpdateExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        upd.operator = op;
        upd.setFlag(FLAG_PREFIX, false);
        try upd.setChild(p.alloc, "argument", expr);
        expr = upd;
    }
    return expr;
}

fn parseLeftHandSideExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let expr = try parsePrimaryExpression(p);
    let hasOptionalChain = false;

    while (!p.isEof()) {
        if (p.eatPunct(".")) {
            const prop = if (p.cur().kind == .Identifier && p.cur().value.len > 0 && p.cur().value[0] == '#')
                try p.parsePrivateIdentifierNode()
            else
                try p.parseIdentifierNode();
            const mem = try AstNode.createWithLoc(p.alloc, .MemberExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            mem.setFlag(FLAG_COMPUTED, false);
            mem.setFlag(FLAG_OPTIONAL, false);
            try mem.setChild(p.alloc, "object", expr);
            try mem.setChild(p.alloc, "property", prop);
            expr = mem;
            continue;
        }
        if (p.eatPunct("?.")) {
            hasOptionalChain = true;
            if (p.eatPunct("[")) {
                const prop = try parseExpression(p);
                try p.expectPunct("]");
                const mem = try AstNode.createWithLoc(p.alloc, .MemberExpression, p.finishLoc(startLoc), p.finishRange(startRng));
                mem.setFlag(FLAG_COMPUTED, true);
                mem.setFlag(FLAG_OPTIONAL, true);
                try mem.setChild(p.alloc, "object", expr);
                try mem.setChild(p.alloc, "property", prop);
                expr = mem;
            } else if (p.isPunct("(")) {
                const args = try parseCallArguments(p);
                const call = try AstNode.createWithLoc(p.alloc, .CallExpression, p.finishLoc(startLoc), p.finishRange(startRng));
                call.setFlag(FLAG_OPTIONAL, true);
                try call.setChild(p.alloc, "callee", expr);
                try call.setChild(p.alloc, "typeArguments", null);
                try call.setChildList(p.alloc, "arguments", args);
                expr = call;
            } else {
                const prop = try p.parseIdentifierNode();
                const mem = try AstNode.createWithLoc(p.alloc, .MemberExpression, p.finishLoc(startLoc), p.finishRange(startRng));
                mem.setFlag(FLAG_COMPUTED, false);
                mem.setFlag(FLAG_OPTIONAL, true);
                try mem.setChild(p.alloc, "object", expr);
                try mem.setChild(p.alloc, "property", prop);
                expr = mem;
            }
            continue;
        }
        if (p.eatPunct("[")) {
            const prop = try parseExpression(p);
            try p.expectPunct("]");
            const mem = try AstNode.createWithLoc(p.alloc, .MemberExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            mem.setFlag(FLAG_COMPUTED, true);
            mem.setFlag(FLAG_OPTIONAL, false);
            try mem.setChild(p.alloc, "object", expr);
            try mem.setChild(p.alloc, "property", prop);
            expr = mem;
            continue;
        }
        if (p.isPunct("(")) {
            const args = try parseCallArguments(p);
            const call = try AstNode.createWithLoc(p.alloc, .CallExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            call.setFlag(FLAG_OPTIONAL, false);
            try call.setChild(p.alloc, "callee", expr);
            try call.setChild(p.alloc, "typeArguments", null);
            try call.setChildList(p.alloc, "arguments", args);
            expr = call;
            continue;
        }
        if (p.cur().kind == .Template) {
            const quasi = try parseTemplateLiteral(p);
            const tagged = try AstNode.createWithLoc(p.alloc, .TaggedTemplateExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            try tagged.setChild(p.alloc, "tag", expr);
            try tagged.setChild(p.alloc, "typeArguments", null);
            try tagged.setChild(p.alloc, "quasi", quasi);
            expr = tagged;
            continue;
        }
        if (p.enableTypes && !p.cur().lineTerminatorBefore && p.isPunct("!") && !p.peekPunctAt(1, "=")) {
            * = p.advance();
            const nn = try AstNode.createWithLoc(p.alloc, .NonNullExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            try nn.setChild(p.alloc, "expression", expr);
            expr = nn;
            continue;
        }
        // RecordExpression: MyRecord { x: 1, y: 2 }
        if (p.options.enableRecords && !p.cur().lineTerminatorBefore && p.isPunct("{") &&
            (expr.kind == .Identifier || expr.kind == .MemberExpression) &&
            expr.name.len > 0 && expr.name[0] >= 'A' && expr.name[0] <= 'Z')
        {
            const recProps = try parseObjectExpression(p);
            const rPropsWrap = try AstNode.createWithLoc(p.alloc, .RecordExpressionProperties, recProps.loc, recProps.range);
            try rPropsWrap.setChildList(p.alloc, "properties", recProps.getChildList("properties"));
            const recExpr = try AstNode.createWithLoc(p.alloc, .RecordExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            try recExpr.setChild(p.alloc, "recordConstructor", expr);
            try recExpr.setChild(p.alloc, "typeArguments", null);
            try recExpr.setChild(p.alloc, "properties", rPropsWrap);
            expr = recExpr;
            continue;
        }
        break;
    }

    if (hasOptionalChain) {
        const chain = try AstNode.createWithLoc(p.alloc, .ChainExpression, expr.loc, expr.range);
        try chain.setChild(p.alloc, "expression", expr);
        return chain;
    }
    return expr;
}

fn parseCallArguments(p: *ParserState): anyerror![]*AstNode {
    try p.expectPunct("(");
    let args = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct(")")) {
        const aStart = p.startLoc();
        const aRng = p.startRange();
        if (p.eatPunct("...")) {
            const arg = try parseAssignmentExpression(p);
            const sp = try AstNode.createWithLoc(p.alloc, .SpreadElement, p.finishLoc(aStart), p.finishRange(aRng));
            try sp.setChild(p.alloc, "argument", arg);
            try args.append(p.alloc, sp);
        } else {
            const arg = try parseAssignmentExpression(p);
            try args.append(p.alloc, arg);
        }
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(")");
    return args.items;
}

fn parseImportExpressionAfterKeyword(p: *ParserState, startLoc: SourceLocation, startRng: Range): anyerror!*AstNode {
    try p.expectPunct("(");
    const source = try parseAssignmentExpression(p);
    let opts: (*AstNode)? = null;
    if (p.eatPunct(",") && !p.isPunct(")")) {
        opts = try parseAssignmentExpression(p);
    }
    try p.expectPunct(")");
    const node = try AstNode.createWithLoc(p.alloc, .ImportExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "source", source);
    try node.setChild(p.alloc, "options", opts);
    return node;
}

fn parsePrimaryExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const tok = p.cur();

    if (tok.kind == .String || tok.kind == .Numeric || tok.kind == .BigInt ||
        tok.kind == .Boolean || tok.kind == .Null || tok.kind == .RegularExpression)
    {
        return p.parseLiteralNode();
    }

    if (tok.kind == .Template) {
        return parseTemplateLiteral(p);
    }

    if (p.isKeyword("this")) {
        * = p.advance();
        return AstNode.createWithLoc(p.alloc, .ThisExpression, tok.loc, tok.range);
    }
    if (p.isKeyword("super")) {
        * = p.advance();
        return AstNode.createWithLoc(p.alloc, .Super, tok.loc, tok.range);
    }

    if (p.isKeyword("new")) {
        * = p.advance();
        if (p.eatPunct(".")) {
            const meta = try AstNode.createWithLoc(p.alloc, .Identifier, tok.loc, tok.range);
            meta.name = "new";
            const prop = try p.parseIdentifierNode();
            const mp = try AstNode.createWithLoc(p.alloc, .MetaProperty, p.finishLoc(startLoc), p.finishRange(startRng));
            try mp.setChild(p.alloc, "meta", meta);
            try mp.setChild(p.alloc, "property", prop);
            return mp;
        }
        const callee = try parsePrimaryExpression(p);
        let typeArgs: (*AstNode)? = null;
        if (p.enableTypes && p.isPunct("<")) {
            typeArgs = try parseTypeParameterInstantiation(p);
        }
        let emptyArgs = std.ArrayListUnmanaged(*AstNode).empty;
        let args: []*AstNode = emptyArgs.items;
        if (p.isPunct("(")) {
            args = try parseCallArguments(p);
        }
        const node = try AstNode.createWithLoc(p.alloc, .NewExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "callee", callee);
        try node.setChild(p.alloc, "typeArguments", typeArgs);
        try node.setChildList(p.alloc, "arguments", args);
        return node;
    }

    if (p.isKeyword("import")) {
        * = p.advance();
        if (p.eatPunct(".")) {
            const meta = try AstNode.createWithLoc(p.alloc, .Identifier, tok.loc, tok.range);
            meta.name = "import";
            const prop = try p.parseIdentifierNode();
            const mp = try AstNode.createWithLoc(p.alloc, .MetaProperty, p.finishLoc(startLoc), p.finishRange(startRng));
            try mp.setChild(p.alloc, "meta", meta);
            try mp.setChild(p.alloc, "property", prop);
            return mp;
        }
        return parseImportExpressionAfterKeyword(p, startLoc, startRng);
    }

    if (p.isKeyword("function")) {
        return parseFunctionExpression(p, false);
    }
    if (p.isIdentVal("async") && p.peekAt(1).kind == .Keyword && std.mem.eql(u8, p.peekAt(1).value, "function") && !p.peekAt(1).lineTerminatorBefore) {
        * = p.advance();
        return parseFunctionExpression(p, true);
    }
    if (p.isKeyword("class")) {
        return parseClassNode(p, .ClassExpression, &.{});
    }

    if (p.options.enableExperimentalFlowMatchSyntax && p.isIdentVal("match") && p.peekPunctAt(1, "(")) {
        return parseMatchExpression(p);
    }

    if (p.isPunct("[")) return parseArrayExpression(p);
    if (p.isPunct("{")) return parseObjectExpression(p);

    // Parenthesized expression or Flow TypeCastExpression `(expr: Type)`
    if (p.eatPunct("(")) {
        const inner = try parseExpression(p);
        if (p.enableTypes && p.isPunct(":")) {
            const ta = try parseTypeAnnotation(p);
            try p.expectPunct(")");
            const cast = try AstNode.createWithLoc(p.alloc, .TypeCastExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            try cast.setChild(p.alloc, "expression", inner);
            try cast.setChild(p.alloc, "typeAnnotation", ta);
            return cast;
        }
        try p.expectPunct(")");
        return inner;
    }

    // JSXElement or JSXFragment
    if (p.isPunct("<")) {
        return parseJSXElementOrFragment(p);
    }

    if (p.isIdent()) {
        return p.parseIdentifierNode();
    }

    try p.addError("Unexpected token in expression");
    if (!p.isEof()) * = p.advance();
    const errId = try AstNode.createWithLoc(p.alloc, .Identifier, p.finishLoc(startLoc), p.finishRange(startRng));
    errId.name = "";
    return errId;
}

fn parseFunctionExpression(p: *ParserState, isAsync: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("function");
    const isGen = p.eatPunct("*");
    let id: (*AstNode)? = null;
    if (p.isIdent()) id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.enableTypes && p.isPunct("<")) typeParams = try parseTypeParameterDeclaration(p);
    const params = try parseFunctionParams(p);
    let returnType: (*AstNode)? = null;
    if (p.enableTypes && p.isPunct(":")) returnType = try parseTypeAnnotation(p);
    p.inFunction += 1;
    const body = try parseBlockStatement(p);
    p.inFunction -= 1;

    const node = try AstNode.createWithLoc(p.alloc, .FunctionExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    node.setFlag(FLAG_ASYNC, isAsync);
    node.setFlag(FLAG_GENERATOR, isGen);
    try node.setChild(p.alloc, "id", id);
    try node.setChildList(p.alloc, "params", params);
    try node.setChild(p.alloc, "body", body);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "returnType", returnType);
    return node;
}

fn parseArrayExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("[");
    let elements = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("]")) {
        if (p.eatPunct(",")) continue;
        const eStart = p.startLoc();
        const eRng = p.startRange();
        if (p.eatPunct("...")) {
            const arg = try parseAssignmentExpression(p);
            const sp = try AstNode.createWithLoc(p.alloc, .SpreadElement, p.finishLoc(eStart), p.finishRange(eRng));
            try sp.setChild(p.alloc, "argument", arg);
            try elements.append(p.alloc, sp);
        } else {
            const el = try parseAssignmentExpression(p);
            try elements.append(p.alloc, el);
        }
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct("]");
    const node = try AstNode.createWithLoc(p.alloc, .ArrayExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "elements", elements.items);
    return node;
}

fn parseObjectExpression(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("{");
    let props = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("}")) {
        const pStart = p.startLoc();
        const pRng = p.startRange();
        if (p.eatPunct("...")) {
            const arg = try parseAssignmentExpression(p);
            const sp = try AstNode.createWithLoc(p.alloc, .SpreadElement, p.finishLoc(pStart), p.finishRange(pRng));
            try sp.setChild(p.alloc, "argument", arg);
            try props.append(p.alloc, sp);
            if (!p.eatPunct(",")) break;
            continue;
        }
        let propKind: []const u8 = "init";
        let isAsync = false;
        let isGen = false;
        if (p.isIdentVal("async") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, ",") && !p.peekPunctAt(1, "}") && !p.peekPunctAt(1, "(")) {
            * = p.advance();
            isAsync = true;
        }
        if (p.eatPunct("*")) isGen = true;
        if ((p.isIdentVal("get") || p.isIdentVal("set")) && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, ",") && !p.peekPunctAt(1, "}") && !p.peekPunctAt(1, "(")) {
            propKind = p.advance().value;
        }

        let computed = false;
        let key: *AstNode = undefined;
        if (p.eatPunct("[")) {
            computed = true;
            key = try parseAssignmentExpression(p);
            try p.expectPunct("]");
        } else if (p.cur().kind == .String || p.cur().kind == .Numeric) {
            key = try p.parseLiteralNode();
        } else {
            key = try p.parseIdentifierNode();
        }

        let val: *AstNode = undefined;
        let shorthand = false;
        let isMethod = false;

        if (p.isPunct("(") || (p.enableTypes && p.isPunct("<"))) {
            isMethod = true;
            let tparams: (*AstNode)? = null;
            if (p.enableTypes && p.isPunct("<")) tparams = try parseTypeParameterDeclaration(p);
            const params = try parseFunctionParams(p);
            let retType: (*AstNode)? = null;
            if (p.enableTypes && p.isPunct(":")) retType = try parseTypeAnnotation(p);
            const body = try parseBlockStatement(p);
            const fnExpr = try AstNode.createWithLoc(p.alloc, .FunctionExpression, p.finishLoc(pStart), p.finishRange(pRng));
            fnExpr.setFlag(FLAG_ASYNC, isAsync);
            fnExpr.setFlag(FLAG_GENERATOR, isGen);
            try fnExpr.setChildList(p.alloc, "params", params);
            try fnExpr.setChild(p.alloc, "body", body);
            try fnExpr.setChild(p.alloc, "typeParameters", tparams);
            try fnExpr.setChild(p.alloc, "returnType", retType);
            val = fnExpr;
        } else if (p.eatPunct(":")) {
            val = try parseAssignmentExpression(p);
        } else {
            shorthand = true;
            const copy = try AstNode.createWithLoc(p.alloc, .Identifier, key.loc, key.range);
            copy.name = key.name;
            val = copy;
        }

        const prop = try AstNode.createWithLoc(p.alloc, .Property, p.finishLoc(pStart), p.finishRange(pRng));
        prop.kindStr = propKind;
        prop.setFlag(FLAG_COMPUTED, computed);
        prop.setFlag(FLAG_SHORTHAND, shorthand);
        prop.setFlag(FLAG_METHOD, isMethod);
        try prop.setChild(p.alloc, "key", key);
        try prop.setChild(p.alloc, "value", val);
        try props.append(p.alloc, prop);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct("}");
    const node = try AstNode.createWithLoc(p.alloc, .ObjectExpression, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "properties", props.items);
    return node;
}

fn parseTemplateLiteral(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let quasis = std.ArrayListUnmanaged(*AstNode).empty;
    let expressions = std.ArrayListUnmanaged(*AstNode).empty;

    while (!p.isEof() && p.cur().kind == .Template) {
        const tok = p.advance();
        const isTail = tok.raw.len > 0 && tok.raw[tok.raw.len - 1] == '`';
        const elem = try AstNode.createWithLoc(p.alloc, .TemplateElement, tok.loc, tok.range);
        elem.strValue = tok.value;
        elem.raw = tok.raw;
        elem.setFlag(FLAG_TAIL, isTail);
        try quasis.append(p.alloc, elem);
        if (isTail) break;
        const expr = try parseExpression(p);
        try expressions.append(p.alloc, expr);
    }

    const node = try AstNode.createWithLoc(p.alloc, .TemplateLiteral, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "quasis", quasis.items);
    try node.setChildList(p.alloc, "expressions", expressions.items);
    return node;
}

// ---------------------------------------------------------------------------
// JSX Elements & Fragments
// ---------------------------------------------------------------------------

fn parseJSXElementOrFragment(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("<");

    // JSXFragment: <> ... </>
    if (p.eatPunct(">")) {
        const openFrag = try AstNode.createWithLoc(p.alloc, .JSXOpeningFragment, p.finishLoc(startLoc), p.finishRange(startRng));
        let children = std.ArrayListUnmanaged(*AstNode).empty;
        while (!p.isEof()) {
            if (p.isPunct("<") && p.peekPunctAt(1, "/") && p.peekPunctAt(2, ">")) {
                break;
            }
            const child = try parseJSXChild(p);
            try children.append(p.alloc, child);
        }
        const closeStart = p.startLoc();
        const closeRng = p.startRange();
        try p.expectPunct("<");
        try p.expectPunct("/");
        try p.expectPunct(">");
        const closeFrag = try AstNode.createWithLoc(p.alloc, .JSXClosingFragment, p.finishLoc(closeStart), p.finishRange(closeRng));
        const frag = try AstNode.createWithLoc(p.alloc, .JSXFragment, p.finishLoc(startLoc), p.finishRange(startRng));
        try frag.setChild(p.alloc, "openingFragment", openFrag);
        try frag.setChildList(p.alloc, "children", children.items);
        try frag.setChild(p.alloc, "closingFragment", closeFrag);
        return frag;
    }

    const tagName = try parseJSXElementName(p);
    let attrs = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct(">") && !p.isPunct("/")) {
        const aStart = p.startLoc();
        const aRng = p.startRange();
        if (p.eatPunct("{")) {
            try p.expectPunct("...");
            const arg = try parseAssignmentExpression(p);
            try p.expectPunct("}");
            const sp = try AstNode.createWithLoc(p.alloc, .JSXSpreadAttribute, p.finishLoc(aStart), p.finishRange(aRng));
            try sp.setChild(p.alloc, "argument", arg);
            try attrs.append(p.alloc, sp);
            continue;
        }
        const attrName = try parseJSXIdentifier(p);
        let attrVal: (*AstNode)? = null;
        if (p.eatPunct("=")) {
            if (p.eatPunct("{")) {
                const expr = try parseExpression(p);
                try p.expectPunct("}");
                const cont = try AstNode.createWithLoc(p.alloc, .JSXExpressionContainer, expr.loc, expr.range);
                try cont.setChild(p.alloc, "expression", expr);
                attrVal = cont;
            } else {
                attrVal = try p.parseLiteralNode();
            }
        }
        const attr = try AstNode.createWithLoc(p.alloc, .JSXAttribute, p.finishLoc(aStart), p.finishRange(aRng));
        try attr.setChild(p.alloc, "name", attrName);
        try attr.setChild(p.alloc, "value", attrVal);
        try attrs.append(p.alloc, attr);
    }

    const selfClosing = p.eatPunct("/");
    try p.expectPunct(">");

    const openEl = try AstNode.createWithLoc(p.alloc, .JSXOpeningElement, p.finishLoc(startLoc), p.finishRange(startRng));
    openEl.setFlag(FLAG_SELF_CLOSING, selfClosing);
    try openEl.setChild(p.alloc, "name", tagName);
    try openEl.setChildList(p.alloc, "attributes", attrs.items);
    try openEl.setChild(p.alloc, "typeArguments", null);

    let children = std.ArrayListUnmanaged(*AstNode).empty;
    let closeEl: (*AstNode)? = null;
    if (!selfClosing) {
        while (!p.isEof()) {
            if (p.isPunct("<") && p.peekPunctAt(1, "/")) break;
            const before = p.pos;
            const child = try parseJSXChild(p);
            try children.append(p.alloc, child);
            if (p.pos == before && !p.isEof()) * = p.advance();
        }
        const cStart = p.startLoc();
        const cRng = p.startRange();
        try p.expectPunct("<");
        try p.expectPunct("/");
        const closeName = try parseJSXElementName(p);
        try p.expectPunct(">");
        const ce = try AstNode.createWithLoc(p.alloc, .JSXClosingElement, p.finishLoc(cStart), p.finishRange(cRng));
        try ce.setChild(p.alloc, "name", closeName);
        closeEl = ce;
    }

    const elem = try AstNode.createWithLoc(p.alloc, .JSXElement, p.finishLoc(startLoc), p.finishRange(startRng));
    try elem.setChild(p.alloc, "openingElement", openEl);
    try elem.setChildList(p.alloc, "children", children.items);
    try elem.setChild(p.alloc, "closingElement", closeEl);
    return elem;
}

fn parseJSXChild(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    if (p.isPunct("<")) {
        return parseJSXElementOrFragment(p);
    }
    if (p.eatPunct("{")) {
        if (p.eatPunct("}")) {
            const empty = try AstNode.createWithLoc(p.alloc, .JSXEmptyExpression, p.finishLoc(startLoc), p.finishRange(startRng));
            const cont = try AstNode.createWithLoc(p.alloc, .JSXExpressionContainer, p.finishLoc(startLoc), p.finishRange(startRng));
            try cont.setChild(p.alloc, "expression", empty);
            return cont;
        }
        const expr = try parseExpression(p);
        try p.expectPunct("}");
        const cont = try AstNode.createWithLoc(p.alloc, .JSXExpressionContainer, p.finishLoc(startLoc), p.finishRange(startRng));
        try cont.setChild(p.alloc, "expression", expr);
        return cont;
    }
    const tok = p.advance();
    const txt = try AstNode.createWithLoc(p.alloc, .JSXText, tok.loc, tok.range);
    txt.strValue = tok.value;
    txt.raw = tok.raw;
    return txt;
}

fn parseJSXIdentifier(p: *ParserState): anyerror!*AstNode {
    const tok = p.advance();
    const node = try AstNode.createWithLoc(p.alloc, .JSXIdentifier, tok.loc, tok.range);
    node.name = tok.value;
    return node;
}

fn parseJSXElementName(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let cur = try parseJSXIdentifier(p);
    if (p.eatPunct(":")) {
        const right = try parseJSXIdentifier(p);
        const ns = try AstNode.createWithLoc(p.alloc, .JSXNamespacedName, p.finishLoc(startLoc), p.finishRange(startRng));
        try ns.setChild(p.alloc, "namespace", cur);
        try ns.setChild(p.alloc, "name", right);
        return ns;
    }
    while (p.eatPunct(".")) {
        const prop = try parseJSXIdentifier(p);
        const mem = try AstNode.createWithLoc(p.alloc, .JSXMemberExpression, p.finishLoc(startLoc), p.finishRange(startRng));
        try mem.setChild(p.alloc, "object", cur);
        try mem.setChild(p.alloc, "property", prop);
        cur = mem;
    }
    return cur;
}

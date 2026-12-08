// flow-parser/src/transformsAdvanced.cp — TransformComponentSyntax & TransformMatchSyntax
const std = @import("std");
import {
    AstNode,
    FlowParserError,
    LiteralKind,
    NodeKind,
    ParserOptions,
    ReactRuntimeTarget,
    FLAG_COMPUTED,
    FLAG_SHORTHAND,
} from "./types.cp";
import {
    SimpleTransform,
    TransformResult,
    shallowCloneNode,
} from "./traverse.cp";
import {
    GenID,
    NodeBuildInfo,
    arrayExpression,
    assignmentExpression,
    binaryExpression,
    blockStatement,
    booleanLiteral,
    callExpression,
    conjunction,
    disjunction,
    expressionStatement,
    ident,
    ifStatement,
    iife,
    logicalExpression,
    memberExpression,
    nullLiteral,
    numberLiteral,
    objectExpression,
    property,
    returnStatement,
    stringLiteral,
    throwStatement,
    typeofExpression,
    unaryExpression,
    variableDeclaration,
} from "./utils.cp";

// ---------------------------------------------------------------------------
// 1. TransformComponentSyntax (port of dist/estree/TransformComponentSyntax.js)
// ---------------------------------------------------------------------------

fn isRefParam(param: *AstNode): bool {
    if (param.kind != .ComponentParameter) return false;
    if (nameNode := param.getChild("name")) {
        if (nameNode.kind == .Identifier && std.mem.eql(u8, nameNode.name, "ref")) return true;
        if (nameNode.kind == .Literal && std.mem.eql(u8, nameNode.strValue, "ref")) return true;
    }
    return false;
}

fn mapComponentDeclaration(
    alloc: std.mem.Allocator,
    node: *AstNode,
    options: *const ParserOptions,
): ![]*AstNode {
    const id = node.getChild("id") orelse try ident(alloc, "Component", null);
    const params = node.getChildList("params");
    const body = node.getChild("body") orelse try blockStatement(alloc, &.{}, null);
    const isReact18 = options.reactRuntimeTarget == .v18;

    let propPatterns = std.ArrayListUnmanaged(*AstNode).empty;
    let refLocal: (*AstNode)? = null;

    for (param of params) {
        if (param.kind == .RestElement) {
            try propPatterns.append(alloc, param);
            continue;
        }
        if (param.kind == .ComponentParameter) {
            if (isReact18 && isRefParam(param)) {
                refLocal = param.getChild("local");
                continue;
            }
            const nameNode = param.getChild("name") orelse continue;
            const localNode = param.getChild("local") orelse nameNode;
            const shorthand = nameNode.kind == .Identifier && localNode.kind == .Identifier &&
                std.mem.eql(u8, nameNode.name, localNode.name);
            const prop = try property(alloc, nameNode, localNode, shorthand, false, NodeBuildInfo{ loc: param.loc, range: param.range });
            try propPatterns.append(alloc, prop);
        }
    }

    let fnParams = std.ArrayListUnmanaged(*AstNode).empty;
    if (propPatterns.items.len > 0) {
        const objPat = try AstNode.create(alloc, .ObjectPattern);
        try objPat.setChildList(alloc, "properties", propPatterns.items);
        try fnParams.append(alloc, objPat);
    } else if (refLocal != null) {
        const emptyObj = try AstNode.create(alloc, .ObjectPattern);
        try fnParams.append(alloc, emptyObj);
    }

    if (refL := refLocal) {
        try fnParams.append(alloc, refL);
    }

    if (isReact18 && refLocal != null) {
        // Wrap in React.forwardRef(function Name(props, ref) { ... })
        const innerFn = try AstNode.createWithLoc(alloc, .FunctionExpression, node.loc, node.range);
        const fnId = try ident(alloc, id.name, null);
        try innerFn.setChild(alloc, "id", fnId);
        try innerFn.setChildList(alloc, "params", fnParams.items);
        try innerFn.setChild(alloc, "body", body);
        try innerFn.setChild(alloc, "typeParameters", node.getChild("typeParameters"));
        try innerFn.setChild(alloc, "returnType", node.getChild("rendersType"));

        const reactId = try ident(alloc, "React", null);
        const fwdId = try ident(alloc, "forwardRef", null);
        const callee = try memberExpression(alloc, reactId, fwdId, false, null);
        const fwdArgs: [1]*AstNode = .{innerFn};
        const call = try callExpression(alloc, callee, &fwdArgs, null);

        const declId = try ident(alloc, id.name, null);
        const varDecl = try variableDeclaration(alloc, "const", declId, call, NodeBuildInfo{ loc: node.loc, range: node.range });

        // Component.displayName = "Name";
        const dnObj = try ident(alloc, id.name, null);
        const dnProp = try ident(alloc, "displayName", null);
        const dnLhs = try memberExpression(alloc, dnObj, dnProp, false, null);
        const dnRhs = try stringLiteral(alloc, id.name, null);
        const dnAssign = try assignmentExpression(alloc, "=", dnLhs, dnRhs, null);
        const dnStmt = try expressionStatement(alloc, dnAssign, null);

        let out = try alloc.alloc(*AstNode, 2);
        out[0] = varDecl;
        out[1] = dnStmt;
        return out;
    }

    // Standard React 19 / non-ref component -> function Name({ ...props }) { ... }
    const fnDecl = try AstNode.createWithLoc(alloc, .FunctionDeclaration, node.loc, node.range);
    try fnDecl.setChild(alloc, "id", id);
    try fnDecl.setChildList(alloc, "params", fnParams.items);
    try fnDecl.setChild(alloc, "body", body);
    try fnDecl.setChild(alloc, "typeParameters", node.getChild("typeParameters"));
    try fnDecl.setChild(alloc, "returnType", node.getChild("rendersType"));

    let out = try alloc.alloc(*AstNode, 1);
    out[0] = fnDecl;
    return out;
}

fn transformComponentCallback(alloc: std.mem.Allocator, ctxPtr: *anyopaque, node: *AstNode): anyerror!TransformResult {
    let options: *const ParserOptions = undefined;
    unsafe {
        options = @ptrCast(@alignCast(ctxPtr));
    }
    switch (node.kind) {
        .ComponentDeclaration => {
            const mapped = try mapComponentDeclaration(alloc, node, options);
            if (mapped.len == 1) return TransformResult.replace(mapped[0]);
            return TransformResult.replaceMany(mapped);
        },
        .ExportDefaultDeclaration => {
            if (decl := node.getChild("declaration")) {
                if (decl.kind == .ComponentDeclaration) {
                    const mapped = try mapComponentDeclaration(alloc, decl, options);
                    const cid = decl.getChild("id") orelse try ident(alloc, "Component", null);
                    const expClone = try shallowCloneNode(alloc, node, null);
                    try expClone.setChild(alloc, "declaration", try ident(alloc, cid.name, null));
                    let out = try alloc.alloc(*AstNode, mapped.len + 1);
                    let i: usize = 0;
                    while (i < mapped.len) {
                        out[i] = mapped[i];
                        i += 1;
                    }
                    out[mapped.len] = expClone;
                    return TransformResult.replaceMany(out);
                }
            }
            return TransformResult.keep();
        },
        else => return TransformResult.keep(),
    }
}

pub fn transformComponentSyntax(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
    let opts = options;
    let st = SimpleTransform.init(alloc, null);
    let res: *AstNode = undefined;
    unsafe {
        res = try st.transformProgram(program, @ptrCast(&opts), &transformComponentCallback);
    }
    return res;
}

// ---------------------------------------------------------------------------
// 2. TransformMatchSyntax (port of dist/estree/TransformMatchSyntax.js)
// ---------------------------------------------------------------------------

struct MatchTransformCtx {
    gen: *GenID,
}

struct CompiledPattern {
    tests: std.ArrayListUnmanaged(*AstNode) = std.ArrayListUnmanaged(*AstNode).empty,
    bindings: std.ArrayListUnmanaged(*AstNode) = std.ArrayListUnmanaged(*AstNode).empty,
}

fn compileMatchMemberToExpr(alloc: std.mem.Allocator, node: *AstNode): anyerror!*AstNode {
    switch (node.kind) {
        .MatchIdentifierPattern => {
            const id = node.getChild("id") orelse try ident(alloc, "_", null);
            return ident(alloc, id.name, null);
        },
        .MatchMemberPattern => {
            const base = node.getChild("base") orelse return ident(alloc, "_", null);
            const prop = node.getChild("property") orelse return ident(alloc, "_", null);
            const baseExpr = try compileMatchMemberToExpr(alloc, base);
            const propExpr = if (prop.kind == .Identifier) try ident(alloc, prop.name, null) else prop;
            return memberExpression(alloc, baseExpr, propExpr, prop.kind != .Identifier, null);
        },
        else => return node,
    }
}

fn compileMatchPattern(
    alloc: std.mem.Allocator,
    pattern: *AstNode,
    argRef: *AstNode,
    out: *CompiledPattern,
): anyerror!void {
    switch (pattern.kind) {
        .MatchWildcardPattern => {
            // Always matches, no test or binding needed
        },
        .MatchLiteralPattern => {
            if (lit := pattern.getChild("literal")) {
                const eq = try binaryExpression(alloc, "===", argRef, lit, null);
                try out.tests.append(alloc, eq);
            }
        },
        .MatchUnaryPattern => {
            if (lit := pattern.getChild("argument")) {
                const u = try unaryExpression(alloc, pattern.operator, lit, null);
                const eq = try binaryExpression(alloc, "===", argRef, u, null);
                try out.tests.append(alloc, eq);
            }
        },
        .MatchIdentifierPattern, .MatchMemberPattern => {
            const targetExpr = try compileMatchMemberToExpr(alloc, pattern);
            const eq = try binaryExpression(alloc, "===", argRef, targetExpr, null);
            try out.tests.append(alloc, eq);
        },
        .MatchBindingPattern => {
            if (id := pattern.getChild("id")) {
                const kind = if (pattern.kindStr.len > 0) pattern.kindStr else "const";
                const bindId = try ident(alloc, id.name, null);
                const decl = try variableDeclaration(alloc, kind, bindId, argRef, null);
                try out.bindings.append(alloc, decl);
            }
        },
        .MatchAsPattern => {
            if (inner := pattern.getChild("pattern")) {
                try compileMatchPattern(alloc, inner, argRef, out);
            }
            if (target := pattern.getChild("target")) {
                if (target.kind == .MatchBindingPattern) {
                    try compileMatchPattern(alloc, target, argRef, out);
                } else if (target.kind == .Identifier) {
                    const bindId = try ident(alloc, target.name, null);
                    const decl = try variableDeclaration(alloc, "const", bindId, argRef, null);
                    try out.bindings.append(alloc, decl);
                }
            }
        },
        .MatchOrPattern => {
            const subPats = pattern.getChildList("patterns");
            let branchTests = std.ArrayListUnmanaged(*AstNode).empty;
            for (sp of subPats) {
                let sub = CompiledPattern{};
                try compileMatchPattern(alloc, sp, argRef, &sub);
                if (sub.tests.items.len > 0) {
                    const conj = try conjunction(alloc, sub.tests.items);
                    try branchTests.append(alloc, conj);
                } else {
                    try branchTests.append(alloc, try booleanLiteral(alloc, true, null));
                }
            }
            if (branchTests.items.len > 0) {
                const disj = try disjunction(alloc, branchTests.items);
                try out.tests.append(alloc, disj);
            }
        },
        .MatchArrayPattern => {
            // Array.isArray(arg)
            const arrId = try ident(alloc, "Array", null);
            const isArrId = try ident(alloc, "isArray", null);
            const isArrMem = try memberExpression(alloc, arrId, isArrId, false, null);
            const isArrArgs: [1]*AstNode = .{argRef};
            try out.tests.append(alloc, try callExpression(alloc, isArrMem, &isArrArgs, null));

            const elems = pattern.getChildList("elements");
            const rest = pattern.getChild("rest");
            const lenProp = try ident(alloc, "length", null);
            const argLen = try memberExpression(alloc, argRef, lenProp, false, null);
            const expectedLen = try numberLiteral(alloc, @floatFromInt(elems.len), null);
            const lenOp: []const u8 = if (rest != null) ">=" else "===";
            try out.tests.append(alloc, try binaryExpression(alloc, lenOp, argLen, expectedLen, null));

            let i: usize = 0;
            while (i < elems.len) {
                const idxLit = try numberLiteral(alloc, @floatFromInt(i), null);
                const elemAccess = try memberExpression(alloc, argRef, idxLit, true, null);
                try compileMatchPattern(alloc, elems[i], elemAccess, out);
                i += 1;
            }
            if (r := rest) {
                if (rArg := r.getChild("argument")) {
                    const sliceId = try ident(alloc, "slice", null);
                    const sliceMem = try memberExpression(alloc, argRef, sliceId, false, null);
                    const startLit = try numberLiteral(alloc, @floatFromInt(elems.len), null);
                    const sliceArgs: [1]*AstNode = .{startLit};
                    const sliced = try callExpression(alloc, sliceMem, &sliceArgs, null);
                    try compileMatchPattern(alloc, rArg, sliced, out);
                }
            }
        },
        .MatchObjectPattern => {
            // typeof arg === "object" && arg !== null
            try out.tests.append(alloc, try typeofExpression(alloc, argRef, "object"));
            try out.tests.append(alloc, try binaryExpression(alloc, "!==", argRef, try nullLiteral(alloc, null), null));

            const props = pattern.getChildList("properties");
            for (prop of props) {
                const key = prop.getChild("key") orelse continue;
                const pat = prop.getChild("pattern") orelse continue;
                const keyName = if (key.kind == .Identifier) key.name else key.strValue;
                const keyLit = try stringLiteral(alloc, keyName, null);
                try out.tests.append(alloc, try binaryExpression(alloc, "in", keyLit, argRef, null));
                const propAccess = try memberExpression(alloc, argRef, try ident(alloc, keyName, null), false, null);
                try compileMatchPattern(alloc, pat, propAccess, out);
            }
        },
        .MatchInstancePattern => {
            if (ctor := pattern.getChild("targetConstructor")) {
                const ctorExpr = try compileMatchMemberToExpr(alloc, ctor);
                try out.tests.append(alloc, try binaryExpression(alloc, "instanceof", argRef, ctorExpr, null));
            }
            if (instObj := pattern.getChild("properties")) {
                const props = instObj.getChildList("properties");
                for (prop of props) {
                    const key = prop.getChild("key") orelse continue;
                    const pat = prop.getChild("pattern") orelse continue;
                    const keyName = if (key.kind == .Identifier) key.name else key.strValue;
                    const propAccess = try memberExpression(alloc, argRef, try ident(alloc, keyName, null), false, null);
                    try compileMatchPattern(alloc, pat, propAccess, out);
                }
            }
        },
        else => {},
    }
}

fn buildMatchIfChain(
    alloc: std.mem.Allocator,
    cases: []const *AstNode,
    argIdentName: []const u8,
    isExpression: bool,
): !*AstNode {
    const fallbackMsg = try stringLiteral(alloc, "Match: No case succesfully matched. Make exhaustive or add a wildcard case using '_'.", null);
    let currentAlt: *AstNode = try throwStatement(alloc, fallbackMsg, null);

    let idx: usize = cases.len;
    while (idx > 0) {
        idx -= 1;
        const c = cases[idx];
        const pat = c.getChild("pattern") orelse continue;
        const argRef = try ident(alloc, argIdentName, null);
        let compiled = CompiledPattern{};
        try compileMatchPattern(alloc, pat, argRef, &compiled);

        if (guard := c.getChild("guard")) {
            try compiled.tests.append(alloc, guard);
        }

        let bodyStmts = std.ArrayListUnmanaged(*AstNode).empty;
        for (b of compiled.bindings.items) {
            try bodyStmts.append(alloc, b);
        }
        if (body := c.getChild("body")) {
            if (isExpression) {
                try bodyStmts.append(alloc, try returnStatement(alloc, body, null));
            } else if (body.kind == .BlockStatement) {
                for (st of body.getChildList("body")) {
                    try bodyStmts.append(alloc, st);
                }
            } else {
                try bodyStmts.append(alloc, body);
            }
        }
        const consBlock = try blockStatement(alloc, bodyStmts.items, null);

        if (compiled.tests.items.len == 0) {
            currentAlt = consBlock;
        } else {
            const cond = try conjunction(alloc, compiled.tests.items);
            currentAlt = try ifStatement(alloc, cond, consBlock, currentAlt, null);
        }
    }
    return currentAlt;
}

fn transformMatchCallback(alloc: std.mem.Allocator, ctxPtr: *anyopaque, node: *AstNode): anyerror!TransformResult {
    let ctx: *MatchTransformCtx = undefined;
    unsafe {
        ctx = @ptrCast(@alignCast(ctxPtr));
    }
    switch (node.kind) {
        .MatchStatement => {
            const arg = node.getChild("argument") orelse return TransformResult.keep();
            const cases = node.getChildList("cases");
            const tempName = try ctx.gen.id();
            const argDecl = try variableDeclaration(alloc, "const", try ident(alloc, tempName, null), arg, null);
            const chain = try buildMatchIfChain(alloc, cases, tempName, false);
            const stmts: [2]*AstNode = .{ argDecl, chain };
            const blk = try blockStatement(alloc, &stmts, NodeBuildInfo{ loc: node.loc, range: node.range });
            return TransformResult.replace(blk);
        },
        .MatchExpression => {
            const arg = node.getChild("argument") orelse return TransformResult.keep();
            const cases = node.getChildList("cases");
            const tempName = try ctx.gen.id();
            const paramId = try ident(alloc, tempName, null);
            const chain = try buildMatchIfChain(alloc, cases, tempName, true);
            const stmts: [1]*AstNode = .{chain};
            const params: [1]*AstNode = .{paramId};
            const args: [1]*AstNode = .{arg};
            const call = try iife(alloc, &stmts, &params, &args);
            return TransformResult.replace(call);
        },
        else => return TransformResult.keep(),
    }
}

pub fn transformMatchSyntax(alloc: std.mem.Allocator, program: *AstNode, _: ParserOptions): !*AstNode {
    let gen = try GenID.init(alloc, "match");
    defer gen.deinit();
    let ctx = MatchTransformCtx{ gen: &gen };
    let st = SimpleTransform.init(alloc, null);
    let res: *AstNode = undefined;
    unsafe {
        res = try st.transformProgram(program, @ptrCast(&ctx), &transformMatchCallback);
    }
    return res;
}

pub const runTransformComponentSyntax = transformComponentSyntax;
pub const runTransformMatchSyntax = transformMatchSyntax;

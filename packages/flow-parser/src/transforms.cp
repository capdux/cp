// flow-parser/src/transforms.cp — StripFlowTypes, StripFlowTypesForBabel, TransformEnumSyntax, TransformRecordSyntax, mutateESTreeASTForPrettier
const std = @import("std");
import {
    AstNode,
    FlowParserError,
    LiteralKind,
    NodeKind,
    ParserOptions,
    Range,
    FLAG_COMPUTED,
    FLAG_DECLARE,
    FLAG_DEFINITE,
    FLAG_METHOD,
    FLAG_OPTIONAL,
    FLAG_SHORTHAND,
    FLAG_STATIC,
} from "./types.cp";
import { CustomVisitorKeys } from "./visitorKeys.cp";
import {
    SimpleTransform,
    SimpleTraverser,
    TransformResult,
    TraverseAction,
    shallowCloneNode,
    setParentPointersInDirectChildren,
} from "./traverse.cp";
import {
    NodeBuildInfo,
    anyTypeAnnotation,
    arrayExpression,
    assignmentExpression,
    blockStatement,
    callExpression,
    expressionStatement,
    genericTypeAnnotation,
    ident,
    memberExpression,
    objectExpression,
    property,
    stringLiteral,
    typeAnnotationWrap,
    variableDeclaration,
} from "./utils.cp";

// ---------------------------------------------------------------------------
// 1. StripFlowTypes (port of dist/estree/StripFlowTypes.js)
// ---------------------------------------------------------------------------

fn stripFlowTypesCallback(alloc: std.mem.Allocator, _: *anyopaque, node: *AstNode): anyerror!TransformResult {
    switch (node.kind) {
        .AsExpression, .AsConstExpression, .TypeCastExpression, .NonNullExpression => {
            if (expr := node.getChild("expression")) {
                return TransformResult.replace(expr);
            }
            return TransformResult.keep();
        },
        .CallExpression, .NewExpression, .TaggedTemplateExpression => {
            if (node.getChild("typeArguments") != null) {
                const clone = try shallowCloneNode(alloc, node, null);
                try clone.setChild(alloc, "typeArguments", null);
                return TransformResult.replace(clone);
            }
            return TransformResult.keep();
        },
        .ObjectPattern, .ArrayPattern, .Identifier => {
            if (node.getChild("typeAnnotation") != null || node.getFlag(FLAG_OPTIONAL)) {
                const clone = try shallowCloneNode(alloc, node, null);
                try clone.setChild(alloc, "typeAnnotation", null);
                clone.setFlag(FLAG_OPTIONAL, false);
                return TransformResult.replace(clone);
            }
            return TransformResult.keep();
        },
        .VariableDeclarator => {
            if (node.getFlag(FLAG_DEFINITE)) {
                const clone = try shallowCloneNode(alloc, node, null);
                clone.setFlag(FLAG_DEFINITE, false);
                return TransformResult.replace(clone);
            }
            return TransformResult.keep();
        },
        .DeclareClass,
        .DeclareFunction,
        .DeclareInterface,
        .DeclareModule,
        .DeclareModuleExports,
        .DeclareNamespace,
        .DeclareOpaqueType,
        .DeclareTypeAlias,
        .DeclareVariable,
        .InterfaceDeclaration,
        .OpaqueType,
        .TypeAlias,
        => {
            return TransformResult.remove();
        },
        .FunctionDeclaration, .ArrowFunctionExpression, .FunctionExpression => {
            const curParams = node.getChildList("params");
            let hasThis = false;
            if (curParams.len > 0 && curParams[0].kind == .Identifier && std.mem.eql(u8, curParams[0].name, "this")) {
                hasThis = true;
            }
            const hasTypes = node.getChild("returnType") != null ||
                node.getChild("typeParameters") != null ||
                node.getChild("predicate") != null;
            if (!hasThis && !hasTypes) return TransformResult.keep();

            const clone = try shallowCloneNode(alloc, node, null);
            if (hasThis) {
                try clone.setChildList(alloc, "params", curParams[1..]);
            }
            try clone.setChild(alloc, "returnType", null);
            try clone.setChild(alloc, "typeParameters", null);
            try clone.setChild(alloc, "predicate", null);
            return TransformResult.replace(clone);
        },
        .ClassDeclaration, .ClassExpression => {
            const hasFlowClassFields = node.getChild("typeParameters") != null ||
                node.getChild("superTypeArguments") != null ||
                node.getChildList("implements").len > 0 ||
                node.getChildList("decorators").len > 0;
            if (!hasFlowClassFields) return TransformResult.keep();
            const clone = try shallowCloneNode(alloc, node, null);
            try clone.setChild(alloc, "typeParameters", null);
            try clone.setChild(alloc, "superTypeArguments", null);
            const emptyList = std.ArrayListUnmanaged(*AstNode).empty;
            try clone.setChildList(alloc, "implements", emptyList.items);
            try clone.setChildList(alloc, "decorators", emptyList.items);
            return TransformResult.replace(clone);
        },
        .PropertyDefinition => {
            const hasFlowProp = node.getChild("typeAnnotation") != null ||
                node.getChild("variance") != null ||
                node.getFlag(FLAG_DECLARE) ||
                node.getFlag(FLAG_OPTIONAL) ||
                node.getFlag(FLAG_DEFINITE);
            if (!hasFlowProp) return TransformResult.keep();
            const clone = try shallowCloneNode(alloc, node, null);
            try clone.setChild(alloc, "typeAnnotation", null);
            try clone.setChild(alloc, "variance", null);
            clone.setFlag(FLAG_DECLARE, false);
            clone.setFlag(FLAG_OPTIONAL, false);
            clone.setFlag(FLAG_DEFINITE, false);
            return TransformResult.replace(clone);
        },
        .ImportDeclaration => {
            if (std.mem.eql(u8, node.importKind, "type") || std.mem.eql(u8, node.importKind, "typeof")) {
                return TransformResult.remove();
            }
            const specs = node.getChildList("specifiers");
            let nonType = std.ArrayListUnmanaged(*AstNode).empty;
            for (s of specs) {
                const isTypeSpec = s.kind == .ImportSpecifier &&
                    (std.mem.eql(u8, s.importKind, "type") || std.mem.eql(u8, s.importKind, "typeof"));
                if (!isTypeSpec) {
                    try nonType.append(alloc, s);
                }
            }
            if (nonType.items.len == specs.len) return TransformResult.keep();
            if (nonType.items.len == 0) return TransformResult.remove();
            const clone = try shallowCloneNode(alloc, node, null);
            try clone.setChildList(alloc, "specifiers", nonType.items);
            return TransformResult.replace(clone);
        },
        .ExportAllDeclaration, .ExportDefaultDeclaration, .ExportNamedDeclaration => {
            if (std.mem.eql(u8, node.exportKind, "type")) {
                return TransformResult.remove();
            }
            return TransformResult.keep();
        },
        else => return TransformResult.keep(),
    }
}

pub fn stripFlowTypes(alloc: std.mem.Allocator, program: *AstNode, _: ParserOptions): !*AstNode {
    let dummy: u8 = 0;
    let st = SimpleTransform.init(alloc, null);
    let res: *AstNode = undefined;
    unsafe {
        res = try st.transformProgram(program, @ptrCast(&dummy), &stripFlowTypesCallback);
    }
    return res;
}

// ---------------------------------------------------------------------------
// 2. StripFlowTypesForBabel (port of dist/estree/StripFlowTypesForBabel.js)
// ---------------------------------------------------------------------------

fn mapQualifiedTypeofToType(alloc: std.mem.Allocator, node: *AstNode): anyerror!*AstNode {
    const out = try AstNode.createWithLoc(alloc, .QualifiedTypeIdentifier, node.loc, node.range);
    out.parent = node.parent;
    if (qual := node.getChild("qualification")) {
        const mappedQual = if (qual.kind == .QualifiedTypeofIdentifier)
            try mapQualifiedTypeofToType(alloc, qual)
        else
            qual;
        try out.setChild(alloc, "qualification", mappedQual);
    }
    try out.setChild(alloc, "id", node.getChild("id"));
    return out;
}

fn mapDeclareToVariable(alloc: std.mem.Allocator, node: *AstNode): !*AstNode {
    const body = node.getChild("body") orelse node;
    const anyT = try anyTypeAnnotation(alloc, NodeBuildInfo{ loc: body.loc, range: body.range });
    const ta = try typeAnnotationWrap(alloc, anyT, NodeBuildInfo{ loc: body.loc, range: body.range });
    const origId = node.getChild("id") orelse try ident(alloc, "", null);
    const idClone = try shallowCloneNode(alloc, origId, null);
    try idClone.setChild(alloc, "typeAnnotation", ta);

    const declarator = try AstNode.createWithLoc(alloc, .VariableDeclarator, node.loc, node.range);
    try declarator.setChild(alloc, "id", idClone);
    try declarator.setChild(alloc, "init", null);

    const declVar = try AstNode.createWithLoc(alloc, .DeclareVariable, node.loc, node.range);
    declVar.kindStr = "const";
    declVar.parent = node.parent;
    try declVar.appendChild(alloc, "declarations", declarator);
    return declVar;
}

fn stripFlowTypesForBabelCallback(alloc: std.mem.Allocator, _: *anyopaque, node: *AstNode): anyerror!TransformResult {
    const info = NodeBuildInfo{ loc: node.loc, range: node.range, parent: node.parent };
    switch (node.kind) {
        .SymbolTypeAnnotation => {
            const g = try genericTypeAnnotation(alloc, "symbol", info);
            return TransformResult.replace(g);
        },
        .BigIntTypeAnnotation => {
            const g = try genericTypeAnnotation(alloc, "bigint", info);
            return TransformResult.replace(g);
        },
        .ObjectTypeAnnotation => {
            const props = node.getChildList("properties");
            for (prop of props) {
                if (prop.kind == .ObjectTypeMappedTypeProperty) {
                    const a = try anyTypeAnnotation(alloc, info);
                    return TransformResult.replace(a);
                }
            }
            return TransformResult.keep();
        },
        .ObjectTypeMappedTypeProperty => {
            return FlowParserError.SyntaxError;
        },
        .IndexedAccessType,
        .OptionalIndexedAccessType,
        .KeyofTypeAnnotation,
        .ConditionalTypeAnnotation,
        .InferTypeAnnotation,
        .TupleTypeLabeledElement,
        .TupleTypeSpreadElement,
        .ComponentTypeAnnotation,
        .HookTypeAnnotation,
        .TypeOperator,
        .TypePredicate,
        => {
            const a = try anyTypeAnnotation(alloc, info);
            return TransformResult.replace(a);
        },
        .QualifiedTypeofIdentifier => {
            const q = try mapQualifiedTypeofToType(alloc, node);
            return TransformResult.replace(q);
        },
        .DeclareEnum, .DeclareNamespace => {
            const dv = try mapDeclareToVariable(alloc, node);
            return TransformResult.replace(dv);
        },
        .FunctionDeclaration, .FunctionExpression => {
            const params = node.getChildList("params");
            if (params.len > 0 && params[0].kind == .Identifier && std.mem.eql(u8, params[0].name, "this")) {
                const clone = try shallowCloneNode(alloc, node, null);
                try clone.setChildList(alloc, "params", params[1..]);
                return TransformResult.replace(clone);
            }
            return TransformResult.keep();
        },
        else => return TransformResult.keep(),
    }
}

pub fn stripFlowTypesForBabel(alloc: std.mem.Allocator, program: *AstNode, _: ParserOptions): !*AstNode {
    let dummy: u8 = 0;
    let st = SimpleTransform.init(alloc, null);
    let res: *AstNode = undefined;
    unsafe {
        res = try st.transformProgram(program, @ptrCast(&dummy), &stripFlowTypesForBabelCallback);
    }
    return res;
}

// ---------------------------------------------------------------------------
// 3. TransformEnumSyntax (port of dist/estree/TransformEnumSyntax.js)
// ---------------------------------------------------------------------------

fn mapEnumDeclaration(alloc: std.mem.Allocator, node: *AstNode, options: *const ParserOptions): !*AstNode {
    const body = node.getChild("body") orelse return node;
    const members = body.getChildList("members");

    let enumModule: *AstNode = undefined;
    if (options.transformOptions.useCustomEnumRuntime && options.transformOptions.customEnumRuntimeIdent.len > 0) {
        enumModule = try ident(alloc, options.transformOptions.customEnumRuntimeIdent, null);
    } else {
        const reqId = try ident(alloc, "require", null);
        const modStr = try stringLiteral(alloc, options.transformOptions.enumRuntimeModule, null);
        const reqArgs: [1]*AstNode = .{modStr};
        enumModule = try callExpression(alloc, reqId, &reqArgs, null);
    }

    let allDefaulted = true;
    for (m of members) {
        if (m.kind != .EnumDefaultedMember) {
            allDefaulted = false;
            break;
        }
    }
    const isStringOrImplicit = body.explicitType.len == 0 || std.mem.eql(u8, body.explicitType, "string");
    const mirrored = isStringOrImplicit && allDefaulted;

    let enumExpr: *AstNode = undefined;
    if (mirrored) {
        const mirroredProp = try ident(alloc, "Mirrored", null);
        const callee = try memberExpression(alloc, enumModule, mirroredProp, false, null);
        let elems = std.ArrayListUnmanaged(*AstNode).empty;
        for (m of members) {
            const mid = m.getChild("id") orelse continue;
            const label = if (mid.kind == .Identifier) mid.name else mid.strValue;
            const sLit = try stringLiteral(alloc, label, null);
            try elems.append(alloc, sLit);
        }
        const arr = try arrayExpression(alloc, elems.items, null);
        const callArgs: [1]*AstNode = .{arr};
        enumExpr = try callExpression(alloc, callee, &callArgs, null);
    } else {
        let props = std.ArrayListUnmanaged(*AstNode).empty;
        for (m of members) {
            const mid = m.getChild("id") orelse continue;
            let valNode: *AstNode = undefined;
            if (m.kind == .EnumDefaultedMember) {
                const symId = try ident(alloc, "Symbol", null);
                const label = if (mid.kind == .Identifier) mid.name else mid.strValue;
                const sLit = try stringLiteral(alloc, label, null);
                const symArgs: [1]*AstNode = .{sLit};
                valNode = try callExpression(alloc, symId, &symArgs, null);
            } else {
                valNode = m.getChild("init") orelse try stringLiteral(alloc, "", null);
            }
            const prop = try property(alloc, mid, valNode, false, false, null);
            try props.append(alloc, prop);
        }
        const obj = try objectExpression(alloc, props.items, null);
        const callArgs: [1]*AstNode = .{obj};
        enumExpr = try callExpression(alloc, enumModule, &callArgs, null);
    }

    const enumId = node.getChild("id") orelse try ident(alloc, "Enum", null);
    return variableDeclaration(alloc, "const", enumId, enumExpr, NodeBuildInfo{ loc: node.loc, range: node.range });
}

fn transformEnumCallback(alloc: std.mem.Allocator, ctxPtr: *anyopaque, node: *AstNode): anyerror!TransformResult {
    let options: *const ParserOptions = undefined;
    unsafe {
        options = @ptrCast(@alignCast(ctxPtr));
    }
    switch (node.kind) {
        .EnumDeclaration => {
            const mapped = try mapEnumDeclaration(alloc, node, options);
            return TransformResult.replace(mapped);
        },
        .ExportDefaultDeclaration => {
            if (decl := node.getChild("declaration")) {
                if (decl.kind == .EnumDeclaration) {
                    const enumDecl = try mapEnumDeclaration(alloc, decl, options);
                    const enumId = decl.getChild("id") orelse try ident(alloc, "Enum", null);
                    const expClone = try shallowCloneNode(alloc, node, null);
                    const refId = try ident(alloc, enumId.name, null);
                    try expClone.setChild(alloc, "declaration", refId);
                    let pair = try alloc.alloc(*AstNode, 2);
                    pair[0] = enumDecl;
                    pair[1] = expClone;
                    return TransformResult.replaceMany(pair);
                }
            }
            return TransformResult.keep();
        },
        else => return TransformResult.keep(),
    }
}

pub fn transformEnumSyntax(alloc: std.mem.Allocator, program: *AstNode, options: ParserOptions): !*AstNode {
    let opts = options;
    let st = SimpleTransform.init(alloc, null);
    let res: *AstNode = undefined;
    unsafe {
        res = try st.transformProgram(program, @ptrCast(&opts), &transformEnumCallback);
    }
    return res;
}

// ---------------------------------------------------------------------------
// 4. TransformRecordSyntax (port of dist/estree/TransformRecordSyntax.js)
// ---------------------------------------------------------------------------

fn mapRecordDeclaration(alloc: std.mem.Allocator, node: *AstNode): !*AstNode {
    const id = node.getChild("id") orelse try ident(alloc, "Record", null);
    const body = node.getChild("body");
    const elements = if (b := body) b.getChildList("elements") else &.{};

    let classMembers = std.ArrayListUnmanaged(*AstNode).empty;
    let ctorStmts = std.ArrayListUnmanaged(*AstNode).empty;
    const paramName = try ident(alloc, "$$recordProps", null);

    for (el of elements) {
        if (el.kind == .RecordDeclarationProperty) {
            const key = el.getChild("key") orelse continue;
            // Class property definition
            const pdef = try AstNode.createWithLoc(alloc, .PropertyDefinition, el.loc, el.range);
            try pdef.setChild(alloc, "key", key);
            try pdef.setChild(alloc, "value", null);
            try pdef.setChild(alloc, "typeAnnotation", el.getChild("typeAnnotation"));
            try classMembers.append(alloc, pdef);

            // this.<key> = $$recordProps.<key> ?? <defaultValue>
            const thisNode = try AstNode.create(alloc, .ThisExpression);
            const lhsKey = try ident(alloc, key.name, null);
            const lhs = try memberExpression(alloc, thisNode, lhsKey, false, null);
            const paramRef = try ident(alloc, "$$recordProps", null);
            const propKey = try ident(alloc, key.name, null);
            let rhs = try memberExpression(alloc, paramRef, propKey, false, null);
            if (defVal := el.getChild("defaultValue")) {
                const nullish = try AstNode.create(alloc, .LogicalExpression);
                nullish.operator = "??";
                try nullish.setChild(alloc, "left", rhs);
                try nullish.setChild(alloc, "right", defVal);
                rhs = nullish;
            }
            const assign = try assignmentExpression(alloc, "=", lhs, rhs, null);
            const stmt = try expressionStatement(alloc, assign, null);
            try ctorStmts.append(alloc, stmt);
        } else if (el.kind == .RecordDeclarationStaticProperty) {
            const key = el.getChild("key") orelse continue;
            const pdef = try AstNode.createWithLoc(alloc, .PropertyDefinition, el.loc, el.range);
            pdef.setFlag(FLAG_STATIC, true);
            try pdef.setChild(alloc, "key", key);
            try pdef.setChild(alloc, "value", el.getChild("value"));
            try pdef.setChild(alloc, "typeAnnotation", el.getChild("typeAnnotation"));
            try classMembers.append(alloc, pdef);
        }
    }

    // Object.freeze(this);
    const objId = try ident(alloc, "Object", null);
    const freezeId = try ident(alloc, "freeze", null);
    const freezeMember = try memberExpression(alloc, objId, freezeId, false, null);
    const thisArg = try AstNode.create(alloc, .ThisExpression);
    const freezeArgs: [1]*AstNode = .{thisArg};
    const freezeCall = try callExpression(alloc, freezeMember, &freezeArgs, null);
    try ctorStmts.append(alloc, try expressionStatement(alloc, freezeCall, null));

    const ctorBody = try blockStatement(alloc, ctorStmts.items, null);
    const ctorFn = try AstNode.create(alloc, .FunctionExpression);
    const ctorParams: [1]*AstNode = .{paramName};
    try ctorFn.setChildList(alloc, "params", &ctorParams);
    try ctorFn.setChild(alloc, "body", ctorBody);

    const ctorKey = try ident(alloc, "constructor", null);
    const ctorMethod = try AstNode.create(alloc, .MethodDefinition);
    ctorMethod.kindStr = "constructor";
    try ctorMethod.setChild(alloc, "key", ctorKey);
    try ctorMethod.setChild(alloc, "value", ctorFn);
    try classMembers.append(alloc, ctorMethod);

    const classBody = try AstNode.create(alloc, .ClassBody);
    try classBody.setChildList(alloc, "body", classMembers.items);

    const classDecl = try AstNode.createWithLoc(alloc, .ClassDeclaration, node.loc, node.range);
    try classDecl.setChild(alloc, "id", id);
    try classDecl.setChild(alloc, "typeParameters", node.getChild("typeParameters"));
    try classDecl.setChild(alloc, "body", classBody);
    return classDecl;
}

fn mapRecordExpression(alloc: std.mem.Allocator, node: *AstNode): !*AstNode {
    const ctor = node.getChild("recordConstructor") orelse try ident(alloc, "Record", null);
    const propsWrap = node.getChild("properties");
    const props = if (pw := propsWrap) pw.getChildList("properties") else &.{};
    const obj = try objectExpression(alloc, props, null);
    const newExpr = try AstNode.createWithLoc(alloc, .NewExpression, node.loc, node.range);
    try newExpr.setChild(alloc, "callee", ctor);
    try newExpr.setChild(alloc, "typeArguments", node.getChild("typeArguments"));
    const args: [1]*AstNode = .{obj};
    try newExpr.setChildList(alloc, "arguments", &args);
    return newExpr;
}

fn transformRecordCallback(alloc: std.mem.Allocator, _: *anyopaque, node: *AstNode): anyerror!TransformResult {
    switch (node.kind) {
        .RecordDeclaration => {
            const mapped = try mapRecordDeclaration(alloc, node);
            return TransformResult.replace(mapped);
        },
        .RecordExpression => {
            const mapped = try mapRecordExpression(alloc, node);
            return TransformResult.replace(mapped);
        },
        else => return TransformResult.keep(),
    }
}

pub fn transformRecordSyntax(alloc: std.mem.Allocator, program: *AstNode, _: ParserOptions): !*AstNode {
    let dummy: u8 = 0;
    let st = SimpleTransform.init(alloc, null);
    let res: *AstNode = undefined;
    unsafe {
        res = try st.transformProgram(program, @ptrCast(&dummy), &transformRecordCallback);
    }
    return res;
}

// ---------------------------------------------------------------------------
// 5. mutateESTreeASTForPrettier (port of dist/utils/mutateESTreeASTForPrettier.js)
// ---------------------------------------------------------------------------

fn transformChainExprForPrettier(alloc: std.mem.Allocator, node: *AstNode): anyerror!*AstNode {
    switch (node.kind) {
        .CallExpression => {
            const clone = try shallowCloneNode(alloc, node, null);
            clone.kind = .OptionalCallExpression;
            if (callee := clone.getChild("callee")) {
                const newCallee = try transformChainExprForPrettier(alloc, callee);
                try clone.setChild(alloc, "callee", newCallee);
            }
            return clone;
        },
        .MemberExpression => {
            const clone = try shallowCloneNode(alloc, node, null);
            clone.kind = .OptionalMemberExpression;
            if (obj := clone.getChild("object")) {
                const newObj = try transformChainExprForPrettier(alloc, obj);
                try clone.setChild(alloc, "object", newObj);
            }
            return clone;
        },
        else => return node,
    }
}

fn prettierMutateCallback(alloc: std.mem.Allocator, _: *anyopaque, node: *AstNode): anyerror!TransformResult {
    node.parent = null;
    if (node.kind == .ChainExpression) {
        if (expr := node.getChild("expression")) {
            const converted = try transformChainExprForPrettier(alloc, expr);
            for (c of node.comments.items) {
                try converted.comments.append(alloc, c);
            }
            return TransformResult.replace(converted);
        }
    }
    if (node.kind == .ObjectTypeProperty) {
        if (!node.getFlag(FLAG_METHOD) && std.mem.eql(u8, node.kindStr, "init")) {
            if (val := node.getChild("value")) {
                if ((node.range.start == 0 || node.range.start == 1) && val.range.start == node.range.start) {
                    const valClone = try shallowCloneNode(alloc, val, null);
                    valClone.range = Range{ start: node.range.start + 1, end: val.range.end };
                    try node.setChild(alloc, "value", valClone);
                }
            }
        }
        return TransformResult.keep();
    }
    if (node.kind == .ImportSpecifier) {
        const locNode = node.getChild("local");
        let impNode = node.getChild("imported");
        if (locNode != null && impNode != null) {
            if (std.mem.eql(u8, locNode.?.name, impNode.?.name)) {
                impNode.?.range = locNode.?.range;
            }
        }
        return TransformResult.keep();
    }
    if (node.kind == .ExportSpecifier) {
        const locNode = node.getChild("local");
        let expNode = node.getChild("exported");
        if (locNode != null && expNode != null) {
            if (std.mem.eql(u8, locNode.?.name, expNode.?.name)) {
                expNode.?.range = locNode.?.range;
            }
        }
        return TransformResult.keep();
    }
    return TransformResult.keep();
}

struct PrettierRenameCtx {
    alloc: std.mem.Allocator,
}

fn prettierRenameEnter(_: *anyopaque, _: *AstNode, _: (*AstNode)?): TraverseAction {
    return .continue_;
}

fn prettierRenameLeave(ctxPtr: *anyopaque, node: *AstNode, _: (*AstNode)?): TraverseAction {
    let ctx: *PrettierRenameCtx = undefined;
    unsafe {
        ctx = @ptrCast(@alignCast(ctxPtr));
    }
    switch (node.kind) {
        .GenericTypeAnnotation, .InterfaceExtends, .ClassImplements => {
            if (node.hasKey("typeArguments")) {
                const ta = node.getChild("typeArguments");
                node.setChild(ctx.alloc, "typeParameters", ta) catch {};
                * = node.removeKey("typeArguments");
            }
        },
        else => {},
    }
    return .continue_;
}

fn isPrettierV3_10OrHigher(version: []const u8): bool {
    let dotIdx: usize? = null;
    let i: usize = 0;
    while (i < version.len) {
        if (version[i] == '.') {
            dotIdx = i;
            break;
        }
        i += 1;
    }
    const d1 = dotIdx orelse return false;
    const major = std.fmt.parseInt(u32, version[0..d1], 10) catch return false;
    let d2: usize = d1 + 1;
    while (d2 < version.len && version[d2] != '.') {
        d2 += 1;
    }
    const minor = std.fmt.parseInt(u32, version[d1 + 1 .. d2], 10) catch return false;
    return major > 3 || (major == 3 && minor >= 10);
}

pub fn mutateESTreeASTForPrettier(
    alloc: std.mem.Allocator,
    rootNode: *AstNode,
    visitorKeys: CustomVisitorKeys?,
    prettierVersion: ([]const u8)?,
): !void {
    let dummy: u8 = 0;
    let st = SimpleTransform.init(alloc, visitorKeys);
    unsafe {
        * = try st.transform(rootNode, @ptrCast(&dummy), &prettierMutateCallback);
    }

    if (ver := prettierVersion) {
        if (isPrettierV3_10OrHigher(ver)) return;
    }

    let rctx = PrettierRenameCtx{ alloc: alloc };
    let traverser = SimpleTraverser.init(visitorKeys);
    unsafe {
        traverser.traverse(rootNode, @ptrCast(&rctx), &prettierRenameEnter, &prettierRenameLeave);
    }
}

pub const runStripFlowTypes = stripFlowTypes;
pub const runStripFlowTypesForBabel = stripFlowTypesForBabel;
pub const runTransformEnumSyntax = transformEnumSyntax;
pub const runTransformRecordSyntax = transformRecordSyntax;

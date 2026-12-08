// flow-parser/src/parserTypes.cp — Flow Type Annotation Recursive-Descent Parser
const std = @import("std");
import {
    AstNode,
    LiteralKind,
    NodeKind,
    TokenType,
    FLAG_EXACT,
    FLAG_INEXACT,
    FLAG_METHOD,
    FLAG_OPTIONAL,
    FLAG_PROTO,
    FLAG_STATIC,
} from "./types.cp";
import { ParserState } from "./parserCore.cp";
import { parseNumberValue } from "./lexer.cp";

pub fn parseTypeAnnotation(p: *ParserState): !*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct(":");
    const inner = try parseType(p);
    const node = try AstNode.createWithLoc(p.alloc, .TypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "typeAnnotation", inner);
    return node;
}

pub fn parseType(p: *ParserState): anyerror!*AstNode {
    return parseConditionalType(p);
}

fn parseConditionalType(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const checkType = try parseUnionType(p);
    if (p.eatKeyword("extends")) {
        const extendsType = try parseUnionType(p);
        try p.expectPunct("?");
        const trueType = try parseType(p);
        try p.expectPunct(":");
        const falseType = try parseType(p);
        const node = try AstNode.createWithLoc(p.alloc, .ConditionalTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "checkType", checkType);
        try node.setChild(p.alloc, "extendsType", extendsType);
        try node.setChild(p.alloc, "trueType", trueType);
        try node.setChild(p.alloc, "falseType", falseType);
        return node;
    }
    return checkType;
}

fn parseUnionType(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatPunct("|");
    const first = try parseIntersectionType(p);
    if (!p.isPunct("|")) return first;
    let types = std.ArrayListUnmanaged(*AstNode).empty;
    try types.append(p.alloc, first);
    while (p.eatPunct("|")) {
        const nextT = try parseIntersectionType(p);
        try types.append(p.alloc, nextT);
    }
    const node = try AstNode.createWithLoc(p.alloc, .UnionTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "types", types.items);
    return node;
}

fn parseIntersectionType(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatPunct("&");
    const first = try parsePrefixType(p);
    if (!p.isPunct("&")) return first;
    let types = std.ArrayListUnmanaged(*AstNode).empty;
    try types.append(p.alloc, first);
    while (p.eatPunct("&")) {
        const nextT = try parsePrefixType(p);
        try types.append(p.alloc, nextT);
    }
    const node = try AstNode.createWithLoc(p.alloc, .IntersectionTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "types", types.items);
    return node;
}

fn parsePrefixType(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();

    if (p.eatPunct("?")) {
        const inner = try parsePrefixType(p);
        const node = try AstNode.createWithLoc(p.alloc, .NullableTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "typeAnnotation", inner);
        return node;
    }

    if (p.isKeyword("typeof")) {
        * = p.advance();
        const arg = try parseQualifiedTypeofIdentifier(p);
        let typeArgs: (*AstNode)? = null;
        if (p.isPunct("<")) {
            typeArgs = try parseTypeParameterInstantiation(p);
        }
        const node = try AstNode.createWithLoc(p.alloc, .TypeofTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "argument", arg);
        try node.setChild(p.alloc, "typeArguments", typeArgs);
        return node;
    }

    if (p.isIdentVal("keyof")) {
        * = p.advance();
        const arg = try parsePrefixType(p);
        const node = try AstNode.createWithLoc(p.alloc, .KeyofTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "argument", arg);
        return node;
    }

    if (p.isIdentVal("infer")) {
        * = p.advance();
        const tp = try parseSingleTypeParameter(p);
        const node = try AstNode.createWithLoc(p.alloc, .InferTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "typeParameter", tp);
        return node;
    }

    if (p.isIdentVal("readonly") || p.isIdentVal("renders")) {
        const opTok = p.advance();
        let opStr = opTok.value;
        if (std.mem.eql(u8, opStr, "renders")) {
            if (p.eatPunct("?")) {
                opStr = "renders?";
            } else if (p.eatPunct("*")) {
                opStr = "renders*";
            }
        }
        const inner = try parsePrefixType(p);
        const node = try AstNode.createWithLoc(p.alloc, .TypeOperator, p.finishLoc(startLoc), p.finishRange(startRng));
        node.operator = opStr;
        try node.setChild(p.alloc, "typeAnnotation", inner);
        return node;
    }

    if (p.isIdentVal("hook") && (p.peekPunctAt(1, "(") || p.peekPunctAt(1, "<"))) {
        * = p.advance();
        return parseFunctionOrHookType(p, startLoc, startRng, .HookTypeAnnotation);
    }

    if (p.isIdentVal("component") && (p.peekPunctAt(1, "(") || p.peekPunctAt(1, "<"))) {
        * = p.advance();
        return parseComponentTypeAnnotation(p, startLoc, startRng);
    }

    if (p.isIdentVal("interface") && (p.peekPunctAt(1, "{") || p.peekAt(1).kind == .Keyword)) {
        * = p.advance();
        return parseInterfaceTypeAnnotation(p, startLoc, startRng);
    }

    return parsePostfixType(p);
}

fn parsePostfixType(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let base = try parsePrimaryType(p);

    while (!p.isEof()) {
        if (p.isPunct("[") && p.peekPunctAt(1, "]")) {
            * = p.advance();
            * = p.advance();
            const arr = try AstNode.createWithLoc(p.alloc, .ArrayTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
            try arr.setChild(p.alloc, "elementType", base);
            base = arr;
            continue;
        }
        if (p.eatPunct("[")) {
            const idxType = try parseType(p);
            try p.expectPunct("]");
            const indexed = try AstNode.createWithLoc(p.alloc, .IndexedAccessType, p.finishLoc(startLoc), p.finishRange(startRng));
            try indexed.setChild(p.alloc, "objectType", base);
            try indexed.setChild(p.alloc, "indexType", idxType);
            base = indexed;
            continue;
        }
        if (p.isPunct("?.") && p.peekPunctAt(1, "[")) {
            * = p.advance();
            * = p.advance();
            const idxType = try parseType(p);
            try p.expectPunct("]");
            const indexed = try AstNode.createWithLoc(p.alloc, .OptionalIndexedAccessType, p.finishLoc(startLoc), p.finishRange(startRng));
            try indexed.setChild(p.alloc, "objectType", base);
            try indexed.setChild(p.alloc, "indexType", idxType);
            indexed.setFlag(FLAG_OPTIONAL, true);
            base = indexed;
            continue;
        }
        break;
    }
    return base;
}

fn parsePrimaryType(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const tok = p.cur();

    // Generic function type: <T>(x: T) => T
    if (p.isPunct("<")) {
        return parseFunctionOrHookType(p, startLoc, startRng, .FunctionTypeAnnotation);
    }

    // Parenthesized type or FunctionTypeAnnotation
    if (p.isPunct("(")) {
        if (looksLikeFunctionType(p)) {
            return parseFunctionOrHookType(p, startLoc, startRng, .FunctionTypeAnnotation);
        }
        * = p.advance();
        const inner = try parseType(p);
        try p.expectPunct(")");
        return inner;
    }

    // ObjectTypeAnnotation: { ... } or {| ... |}
    if (p.isPunct("{") || p.isPunct("{|")) {
        return parseObjectTypeAnnotation(p);
    }

    // TupleTypeAnnotation: [ ... ]
    if (p.isPunct("[")) {
        return parseTupleTypeAnnotation(p);
    }

    // ExistsTypeAnnotation: *
    if (p.eatPunct("*")) {
        return AstNode.createWithLoc(p.alloc, .ExistsTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    }

    // Negative number literal type: -1
    if (p.isPunct("-") && p.peekAt(1).kind == .Numeric) {
        * = p.advance();
        const numTok = p.advance();
        const node = try AstNode.createWithLoc(p.alloc, .NumberLiteralTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
        node.numValue = -parseNumberValue(numTok.raw);
        node.raw = try std.fmt.allocPrint(p.alloc, "-{s}", .{numTok.raw});
        return node;
    }

    // Literal types
    if (tok.kind == .String) {
        * = p.advance();
        const node = try AstNode.createWithLoc(p.alloc, .StringLiteralTypeAnnotation, tok.loc, tok.range);
        node.strValue = tok.value;
        node.raw = tok.raw;
        return node;
    }
    if (tok.kind == .Numeric) {
        * = p.advance();
        const node = try AstNode.createWithLoc(p.alloc, .NumberLiteralTypeAnnotation, tok.loc, tok.range);
        node.numValue = parseNumberValue(tok.raw);
        node.raw = tok.raw;
        return node;
    }
    if (tok.kind == .BigInt) {
        * = p.advance();
        const node = try AstNode.createWithLoc(p.alloc, .BigIntLiteralTypeAnnotation, tok.loc, tok.range);
        node.raw = tok.raw;
        node.strValue = tok.value;
        return node;
    }
    if (tok.kind == .Boolean) {
        * = p.advance();
        const node = try AstNode.createWithLoc(p.alloc, .BooleanLiteralTypeAnnotation, tok.loc, tok.range);
        node.boolValue = std.mem.eql(u8, tok.value, "true");
        node.raw = tok.raw;
        return node;
    }
    if (tok.kind == .Null) {
        * = p.advance();
        return AstNode.createWithLoc(p.alloc, .NullLiteralTypeAnnotation, tok.loc, tok.range);
    }

    // Built-in keyword & primitive type annotations
    if (tok.kind == .Keyword) {
        if (std.mem.eql(u8, tok.value, "void")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .VoidTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "this")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .ThisTypeAnnotation, tok.loc, tok.range);
        }
    }

    if (tok.kind == .Identifier) {
        if (std.mem.eql(u8, tok.value, "any")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .AnyTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "mixed")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .MixedTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "empty")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .EmptyTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "boolean") || std.mem.eql(u8, tok.value, "bool")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .BooleanTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "number")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .NumberTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "string")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .StringTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "symbol")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .SymbolTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "bigint")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .BigIntTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "undefined")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .UndefinedTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "never")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .NeverTypeAnnotation, tok.loc, tok.range);
        }
        if (std.mem.eql(u8, tok.value, "unknown")) {
            * = p.advance();
            return AstNode.createWithLoc(p.alloc, .UnknownTypeAnnotation, tok.loc, tok.range);
        }
        return parseGenericTypeAnnotation(p);
    }

    // Fallback error recovery
    try p.addError("Unexpected token in type annotation");
    if (!p.isEof()) * = p.advance();
    return AstNode.createWithLoc(p.alloc, .AnyTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
}

pub fn parseGenericTypeAnnotation(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const id = try parseQualifiedTypeIdentifier(p);
    let typeArgs: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeArgs = try parseTypeParameterInstantiation(p);
    }
    const node = try AstNode.createWithLoc(p.alloc, .GenericTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "typeArguments", typeArgs);
    return node;
}

pub fn parseQualifiedTypeIdentifier(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let cur = try p.parseIdentifierNode();
    while (p.eatPunct(".")) {
        const right = try p.parseIdentifierNode();
        const qual = try AstNode.createWithLoc(p.alloc, .QualifiedTypeIdentifier, p.finishLoc(startLoc), p.finishRange(startRng));
        try qual.setChild(p.alloc, "qualification", cur);
        try qual.setChild(p.alloc, "id", right);
        cur = qual;
    }
    return cur;
}

fn parseQualifiedTypeofIdentifier(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let cur = try p.parseIdentifierNode();
    while (p.eatPunct(".")) {
        const right = try p.parseIdentifierNode();
        const qual = try AstNode.createWithLoc(p.alloc, .QualifiedTypeofIdentifier, p.finishLoc(startLoc), p.finishRange(startRng));
        try qual.setChild(p.alloc, "qualification", cur);
        try qual.setChild(p.alloc, "id", right);
        cur = qual;
    }
    return cur;
}

fn looksLikeFunctionType(p: *ParserState): bool {
    let depth: i32 = 0;
    let i: usize = p.pos;
    while (i < p.tokens.len) {
        const t = p.tokens[i];
        if (t.kind == .Punctuator) {
            if (std.mem.eql(u8, t.value, "(")) {
                depth += 1;
            } else if (std.mem.eql(u8, t.value, ")")) {
                depth -= 1;
                if (depth == 0) {
                    if (i + 1 < p.tokens.len) {
                        const nxt = p.tokens[i + 1];
                        return nxt.kind == .Punctuator && std.mem.eql(u8, nxt.value, "=>");
                    }
                    return false;
                }
            }
        }
        i += 1;
    }
    return false;
}

fn parseFunctionOrHookType(p: *ParserState, startLoc: @TypeOf(p.startLoc()), startRng: @TypeOf(p.startRange()), kind: NodeKind): anyerror!*AstNode {
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    try p.expectPunct("(");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    let restParam: (*AstNode)? = null;
    let thisParam: (*AstNode)? = null;

    while (!p.isEof() && !p.isPunct(")")) {
        if (p.eatPunct("...")) {
            restParam = try parseFunctionTypeParam(p);
            * = p.eatPunct(",");
            break;
        }
        if (p.isKeyword("this") && p.peekPunctAt(1, ":")) {
            const tpStart = p.startLoc();
            const tpRng = p.startRange();
            * = p.advance();
            try p.expectPunct(":");
            const ta = try parseType(p);
            const tp = try AstNode.createWithLoc(p.alloc, .FunctionTypeParam, p.finishLoc(tpStart), p.finishRange(tpRng));
            try tp.setChild(p.alloc, "name", null);
            try tp.setChild(p.alloc, "typeAnnotation", ta);
            thisParam = tp;
        } else {
            const fp = try parseFunctionTypeParam(p);
            try params.append(p.alloc, fp);
        }
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(")");
    try p.expectPunct("=>");
    const retType = try parseType(p);

    const node = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "params", params.items);
    if (kind == .FunctionTypeAnnotation) {
        try node.setChild(p.alloc, "this", thisParam);
    }
    try node.setChild(p.alloc, "returnType", retType);
    try node.setChild(p.alloc, "rest", restParam);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    return node;
}

fn parseFunctionTypeParam(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let nameNode: (*AstNode)? = null;
    let optional = false;

    if (p.isIdentOrKeyword() && (p.peekPunctAt(1, ":") || (p.peekPunctAt(1, "?") && p.peekPunctAt(2, ":")))) {
        nameNode = try p.parseIdentifierNode();
        if (p.eatPunct("?")) {
            optional = true;
        }
        try p.expectPunct(":");
    }
    const ta = try parseType(p);
    const node = try AstNode.createWithLoc(p.alloc, .FunctionTypeParam, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "name", nameNode);
    try node.setChild(p.alloc, "typeAnnotation", ta);
    node.setFlag(FLAG_OPTIONAL, optional);
    return node;
}

fn parseComponentTypeAnnotation(p: *ParserState, startLoc: @TypeOf(p.startLoc()), startRng: @TypeOf(p.startRange())): anyerror!*AstNode {
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    try p.expectPunct("(");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    let restParam: (*AstNode)? = null;

    while (!p.isEof() && !p.isPunct(")")) {
        const pStart = p.startLoc();
        const pRng = p.startRange();
        const isRest = p.eatPunct("...");
        let nameNode: (*AstNode)? = null;
        let optional = false;
        if (p.isIdentOrKeyword() && (p.peekPunctAt(1, ":") || (p.peekPunctAt(1, "?") && p.peekPunctAt(2, ":")))) {
            nameNode = try p.parseIdentifierNode();
            if (p.eatPunct("?")) optional = true;
            try p.expectPunct(":");
        }
        const ta = try parseType(p);
        const param = try AstNode.createWithLoc(p.alloc, .ComponentTypeParameter, p.finishLoc(pStart), p.finishRange(pRng));
        try param.setChild(p.alloc, "name", nameNode);
        try param.setChild(p.alloc, "typeAnnotation", ta);
        param.setFlag(FLAG_OPTIONAL, optional);
        if (isRest) {
            restParam = param;
            * = p.eatPunct(",");
            break;
        }
        try params.append(p.alloc, param);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(")");

    let rendersType: (*AstNode)? = null;
    if (p.isIdentVal("renders")) {
        rendersType = try parsePrefixType(p);
    }

    const node = try AstNode.createWithLoc(p.alloc, .ComponentTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "params", params.items);
    try node.setChild(p.alloc, "rest", restParam);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "rendersType", rendersType);
    return node;
}

fn parseInterfaceTypeAnnotation(p: *ParserState, startLoc: @TypeOf(p.startLoc()), startRng: @TypeOf(p.startRange())): anyerror!*AstNode {
    let extendsList = std.ArrayListUnmanaged(*AstNode).empty;
    if (p.eatKeyword("extends")) {
        while (!p.isEof() && !p.isPunct("{")) {
            const eStart = p.startLoc();
            const eRng = p.startRange();
            const id = try parseQualifiedTypeIdentifier(p);
            let typeArgs: (*AstNode)? = null;
            if (p.isPunct("<")) {
                typeArgs = try parseTypeParameterInstantiation(p);
            }
            const ext = try AstNode.createWithLoc(p.alloc, .InterfaceExtends, p.finishLoc(eStart), p.finishRange(eRng));
            try ext.setChild(p.alloc, "id", id);
            try ext.setChild(p.alloc, "typeArguments", typeArgs);
            try extendsList.append(p.alloc, ext);
            if (!p.eatPunct(",")) break;
        }
    }
    const body = try parseObjectTypeAnnotation(p);
    const node = try AstNode.createWithLoc(p.alloc, .InterfaceTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "extends", extendsList.items);
    try node.setChild(p.alloc, "body", body);
    return node;
}

pub fn parseObjectTypeAnnotation(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const exact = p.eatPunct("{|");
    if (!exact) {
        try p.expectPunct("{");
    }

    let properties = std.ArrayListUnmanaged(*AstNode).empty;
    let indexers = std.ArrayListUnmanaged(*AstNode).empty;
    let callProperties = std.ArrayListUnmanaged(*AstNode).empty;
    let internalSlots = std.ArrayListUnmanaged(*AstNode).empty;
    let inexact = false;

    while (!p.isEof()) {
        if (exact && p.isPunct("|}")) break;
        if (!exact && p.isPunct("}")) break;

        if (p.eatPunct("...")) {
            if (p.isPunct(",") || p.isPunct(";") || p.isPunct("}") || p.isPunct("|}")) {
                inexact = true;
                * = p.eatPunct(",");
                * = p.eatPunct(";");
                continue;
            }
            const spStart = p.startLoc();
            const spRng = p.startRange();
            const arg = try parseType(p);
            const sp = try AstNode.createWithLoc(p.alloc, .ObjectTypeSpreadProperty, p.finishLoc(spStart), p.finishRange(spRng));
            try sp.setChild(p.alloc, "argument", arg);
            try properties.append(p.alloc, sp);
            * = p.eatPunct(",");
            * = p.eatPunct(";");
            continue;
        }

        const propStart = p.startLoc();
        const propRng = p.startRange();
        let isStatic = false;
        let isProto = false;
        if (p.isIdentVal("static") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "?") && !p.peekPunctAt(1, "(")) {
            * = p.advance();
            isStatic = true;
        }
        if (p.isIdentVal("proto") && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "?")) {
            * = p.advance();
            isProto = true;
        }

        let variance: (*AstNode)? = null;
        if (p.isPunct("+") || p.isPunct("-")) {
            const vTok = p.advance();
            const vNode = try AstNode.createWithLoc(p.alloc, .Variance, vTok.loc, vTok.range);
            vNode.kindStr = if (std.mem.eql(u8, vTok.value, "+")) "plus" else "minus";
            variance = vNode;
        }

        // Internal slot [[name]]: T
        if (p.isPunct("[") && p.peekPunctAt(1, "[")) {
            * = p.advance();
            * = p.advance();
            const id = try p.parseIdentifierNode();
            try p.expectPunct("]");
            try p.expectPunct("]");
            const optional = p.eatPunct("?");
            try p.expectPunct(":");
            const val = try parseType(p);
            const slot = try AstNode.createWithLoc(p.alloc, .ObjectTypeInternalSlot, p.finishLoc(propStart), p.finishRange(propRng));
            try slot.setChild(p.alloc, "id", id);
            try slot.setChild(p.alloc, "value", val);
            slot.setFlag(FLAG_OPTIONAL, optional);
            slot.setFlag(FLAG_STATIC, isStatic);
            try internalSlots.append(p.alloc, slot);
            * = p.eatPunct(",");
            * = p.eatPunct(";");
            continue;
        }

        // Indexer [key: K]: V or Mapped type [K in keyof T]: V
        if (p.eatPunct("[")) {
            let idxId: (*AstNode)? = null;
            if (p.isIdent() && p.peekAt(1).kind == .Keyword && std.mem.eql(u8, p.peekAt(1).value, "in")) {
                // Mapped type property
                const tpStart = p.startLoc();
                const tpRng = p.startRange();
                const tpTok = p.advance();
                const keyTparam = try AstNode.createWithLoc(p.alloc, .TypeParameter, tpTok.loc, tpTok.range);
                keyTparam.name = tpTok.value;
                * = tpStart;
                * = tpRng;
                * = p.advance(); // 'in'
                const sourceType = try parseType(p);
                try p.expectPunct("]");
                const optional = p.eatPunct("?");
                try p.expectPunct(":");
                const propType = try parseType(p);
                const mapped = try AstNode.createWithLoc(p.alloc, .ObjectTypeMappedTypeProperty, p.finishLoc(propStart), p.finishRange(propRng));
                try mapped.setChild(p.alloc, "keyTparam", keyTparam);
                try mapped.setChild(p.alloc, "sourceType", sourceType);
                try mapped.setChild(p.alloc, "propType", propType);
                try mapped.setChild(p.alloc, "variance", variance);
                mapped.setFlag(FLAG_OPTIONAL, optional);
                try properties.append(p.alloc, mapped);
                * = p.eatPunct(",");
                * = p.eatPunct(";");
                continue;
            }
            if (p.isIdentOrKeyword() && p.peekPunctAt(1, ":")) {
                idxId = try p.parseIdentifierNode();
                try p.expectPunct(":");
            }
            const keyType = try parseType(p);
            try p.expectPunct("]");
            try p.expectPunct(":");
            const valType = try parseType(p);
            const idx = try AstNode.createWithLoc(p.alloc, .ObjectTypeIndexer, p.finishLoc(propStart), p.finishRange(propRng));
            try idx.setChild(p.alloc, "id", idxId);
            try idx.setChild(p.alloc, "key", keyType);
            try idx.setChild(p.alloc, "value", valType);
            try idx.setChild(p.alloc, "variance", variance);
            idx.setFlag(FLAG_STATIC, isStatic);
            try indexers.append(p.alloc, idx);
            * = p.eatPunct(",");
            * = p.eatPunct(";");
            continue;
        }

        // Call property: (a: T): R
        if (p.isPunct("(") || p.isPunct("<")) {
            const fnType = try parseObjectMethodType(p, propStart, propRng);
            const cp = try AstNode.createWithLoc(p.alloc, .ObjectTypeCallProperty, p.finishLoc(propStart), p.finishRange(propRng));
            try cp.setChild(p.alloc, "value", fnType);
            cp.setFlag(FLAG_STATIC, isStatic);
            try callProperties.append(p.alloc, cp);
            * = p.eatPunct(",");
            * = p.eatPunct(";");
            continue;
        }

        // Named property or method
        let propKind: []const u8 = "init";
        if ((p.isIdentVal("get") || p.isIdentVal("set")) && !p.peekPunctAt(1, ":") && !p.peekPunctAt(1, "?") && !p.peekPunctAt(1, "(")) {
            propKind = p.advance().value;
        }

        const key = if (p.cur().kind == .String || p.cur().kind == .Numeric)
            try p.parseLiteralNode()
        else
            try p.parseIdentifierNode();

        const optional = p.eatPunct("?");
        let isMethod = false;
        let valNode: *AstNode = undefined;
        if (p.isPunct("(") || p.isPunct("<")) {
            isMethod = true;
            valNode = try parseObjectMethodType(p, propStart, propRng);
        } else {
            try p.expectPunct(":");
            valNode = try parseType(p);
        }

        const prop = try AstNode.createWithLoc(p.alloc, .ObjectTypeProperty, p.finishLoc(propStart), p.finishRange(propRng));
        prop.kindStr = propKind;
        prop.setFlag(FLAG_OPTIONAL, optional);
        prop.setFlag(FLAG_METHOD, isMethod);
        prop.setFlag(FLAG_STATIC, isStatic);
        prop.setFlag(FLAG_PROTO, isProto);
        try prop.setChild(p.alloc, "key", key);
        try prop.setChild(p.alloc, "value", valNode);
        try prop.setChild(p.alloc, "variance", variance);
        try properties.append(p.alloc, prop);

        if (!p.eatPunct(",")) {
            * = p.eatPunct(";");
        }
    }

    if (exact) {
        try p.expectPunct("|}");
    } else {
        try p.expectPunct("}");
    }

    const node = try AstNode.createWithLoc(p.alloc, .ObjectTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    node.setFlag(FLAG_EXACT, exact);
    node.setFlag(FLAG_INEXACT, inexact);
    try node.setChildList(p.alloc, "properties", properties.items);
    try node.setChildList(p.alloc, "indexers", indexers.items);
    try node.setChildList(p.alloc, "callProperties", callProperties.items);
    try node.setChildList(p.alloc, "internalSlots", internalSlots.items);
    return node;
}

fn parseObjectMethodType(p: *ParserState, startLoc: @TypeOf(p.startLoc()), startRng: @TypeOf(p.startRange())): anyerror!*AstNode {
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    try p.expectPunct("(");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    let restParam: (*AstNode)? = null;
    while (!p.isEof() && !p.isPunct(")")) {
        if (p.eatPunct("...")) {
            restParam = try parseFunctionTypeParam(p);
            * = p.eatPunct(",");
            break;
        }
        const fp = try parseFunctionTypeParam(p);
        try params.append(p.alloc, fp);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(")");
    try p.expectPunct(":");
    const retType = try parseType(p);
    const fnNode = try AstNode.createWithLoc(p.alloc, .FunctionTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try fnNode.setChildList(p.alloc, "params", params.items);
    try fnNode.setChild(p.alloc, "this", null);
    try fnNode.setChild(p.alloc, "returnType", retType);
    try fnNode.setChild(p.alloc, "rest", restParam);
    try fnNode.setChild(p.alloc, "typeParameters", typeParams);
    return fnNode;
}

fn parseTupleTypeAnnotation(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("[");
    let elements = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct("]")) {
        const eStart = p.startLoc();
        const eRng = p.startRange();
        if (p.eatPunct("...")) {
            let label: (*AstNode)? = null;
            if (p.isIdentOrKeyword() && p.peekPunctAt(1, ":")) {
                label = try p.parseIdentifierNode();
                try p.expectPunct(":");
            }
            const ta = try parseType(p);
            const spread = try AstNode.createWithLoc(p.alloc, .TupleTypeSpreadElement, p.finishLoc(eStart), p.finishRange(eRng));
            try spread.setChild(p.alloc, "label", label);
            try spread.setChild(p.alloc, "typeAnnotation", ta);
            try elements.append(p.alloc, spread);
        } else if (p.isIdentOrKeyword() && (p.peekPunctAt(1, ":") || (p.peekPunctAt(1, "?") && p.peekPunctAt(2, ":")))) {
            const label = try p.parseIdentifierNode();
            const optional = p.eatPunct("?");
            try p.expectPunct(":");
            const elemType = try parseType(p);
            const labeled = try AstNode.createWithLoc(p.alloc, .TupleTypeLabeledElement, p.finishLoc(eStart), p.finishRange(eRng));
            try labeled.setChild(p.alloc, "label", label);
            try labeled.setChild(p.alloc, "elementType", elemType);
            labeled.setFlag(FLAG_OPTIONAL, optional);
            try elements.append(p.alloc, labeled);
        } else {
            const elemType = try parseType(p);
            try elements.append(p.alloc, elemType);
        }
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct("]");
    const node = try AstNode.createWithLoc(p.alloc, .TupleTypeAnnotation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "elementTypes", elements.items);
    return node;
}

pub fn parseTypeParameterDeclaration(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("<");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct(">")) {
        const tp = try parseSingleTypeParameter(p);
        try params.append(p.alloc, tp);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(">");
    const node = try AstNode.createWithLoc(p.alloc, .TypeParameterDeclaration, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "params", params.items);
    return node;
}

pub fn parseSingleTypeParameter(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let variance: (*AstNode)? = null;
    if (p.isPunct("+") || p.isPunct("-")) {
        const vTok = p.advance();
        const vNode = try AstNode.createWithLoc(p.alloc, .Variance, vTok.loc, vTok.range);
        vNode.kindStr = if (std.mem.eql(u8, vTok.value, "+")) "plus" else "minus";
        variance = vNode;
    }
    const nameTok = p.advance();
    let bound: (*AstNode)? = null;
    if (p.isPunct(":")) {
        bound = try parseTypeAnnotation(p);
    }
    let defaultType: (*AstNode)? = null;
    if (p.eatPunct("=")) {
        defaultType = try parseType(p);
    }
    const node = try AstNode.createWithLoc(p.alloc, .TypeParameter, p.finishLoc(startLoc), p.finishRange(startRng));
    node.name = nameTok.value;
    try node.setChild(p.alloc, "variance", variance);
    try node.setChild(p.alloc, "bound", bound);
    try node.setChild(p.alloc, "default", defaultType);
    return node;
}

pub fn parseTypeParameterInstantiation(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectPunct("<");
    let params = std.ArrayListUnmanaged(*AstNode).empty;
    while (!p.isEof() && !p.isPunct(">")) {
        const t = try parseType(p);
        try params.append(p.alloc, t);
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct(">");
    const node = try AstNode.createWithLoc(p.alloc, .TypeParameterInstantiation, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChildList(p.alloc, "params", params.items);
    return node;
}

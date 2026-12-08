// flow-parser/src/parserFlow.cp — Flow TypeAlias, OpaqueType, Interface, Enum, and Match Pattern Parsers
const std = @import("std");
import {
    AstNode,
    NodeKind,
    FLAG_HAS_UNKNOWN_MEMBERS,
    FLAG_SHORTHAND,
} from "./types.cp";
import { ParserState } from "./parserCore.cp";
import {
    parseObjectTypeAnnotation,
    parseQualifiedTypeIdentifier,
    parseType,
    parseTypeParameterDeclaration,
    parseTypeParameterInstantiation,
} from "./parserTypes.cp";

pub fn parseTypeAlias(p: *ParserState, isDeclare: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("type");
    const id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    try p.expectPunct("=");
    const right = try parseType(p);
    p.eatSemicolon();
    const kind: NodeKind = if (isDeclare) .DeclareTypeAlias else .TypeAlias;
    const node = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "right", right);
    return node;
}

pub fn parseOpaqueType(p: *ParserState, isDeclare: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("opaque");
    * = p.eatIdentVal("type");
    const id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    let supertype: (*AstNode)? = null;
    if (p.eatPunct(":")) {
        supertype = try parseType(p);
    }
    let impltype: (*AstNode)? = null;
    if (p.eatPunct("=")) {
        impltype = try parseType(p);
    }
    p.eatSemicolon();
    const kind: NodeKind = if (isDeclare) .DeclareOpaqueType else .OpaqueType;
    const node = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChild(p.alloc, "supertype", supertype);
    try node.setChild(p.alloc, "impltype", impltype);
    return node;
}

pub fn parseInterfaceDeclaration(p: *ParserState, isDeclare: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    * = p.eatIdentVal("interface");
    const id = try p.parseIdentifierNode();
    let typeParams: (*AstNode)? = null;
    if (p.isPunct("<")) {
        typeParams = try parseTypeParameterDeclaration(p);
    }
    let extendsList = std.ArrayListUnmanaged(*AstNode).empty;
    if (p.eatKeyword("extends")) {
        while (!p.isEof() && !p.isPunct("{")) {
            const eStart = p.startLoc();
            const eRng = p.startRange();
            const eid = try parseQualifiedTypeIdentifier(p);
            let targs: (*AstNode)? = null;
            if (p.isPunct("<")) {
                targs = try parseTypeParameterInstantiation(p);
            }
            const ext = try AstNode.createWithLoc(p.alloc, .InterfaceExtends, p.finishLoc(eStart), p.finishRange(eRng));
            try ext.setChild(p.alloc, "id", eid);
            try ext.setChild(p.alloc, "typeArguments", targs);
            try extendsList.append(p.alloc, ext);
            if (!p.eatPunct(",")) break;
        }
    }
    const body = try parseObjectTypeAnnotation(p);
    const kind: NodeKind = if (isDeclare) .DeclareInterface else .InterfaceDeclaration;
    const node = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "typeParameters", typeParams);
    try node.setChildList(p.alloc, "extends", extendsList.items);
    try node.setChild(p.alloc, "body", body);
    return node;
}

pub fn parseEnumDeclaration(p: *ParserState, isDeclare: bool): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    try p.expectKeyword("enum");
    const id = try p.parseIdentifierNode();
    let explicitType: []const u8 = "";
    if (p.eatIdentVal("of")) {
        explicitType = p.advance().value;
    }
    const bodyStart = p.startLoc();
    const bodyRng = p.startRange();
    try p.expectPunct("{");
    let members = std.ArrayListUnmanaged(*AstNode).empty;
    let hasUnknown = false;
    while (!p.isEof() && !p.isPunct("}")) {
        if (p.eatPunct("...")) {
            hasUnknown = true;
            * = p.eatPunct(",");
            break;
        }
        const mStart = p.startLoc();
        const mRng = p.startRange();
        const mid = try p.parseIdentifierNode();
        if (p.eatPunct("=")) {
            const initVal = try p.parseLiteralNode();
            const mKind: NodeKind = switch (initVal.literalKind) {
                .string => .EnumStringMember,
                .numeric => .EnumNumberMember,
                .boolean => .EnumBooleanMember,
                .bigint => .EnumBigIntMember,
                else => .EnumStringMember,
            };
            const mem = try AstNode.createWithLoc(p.alloc, mKind, p.finishLoc(mStart), p.finishRange(mRng));
            try mem.setChild(p.alloc, "id", mid);
            try mem.setChild(p.alloc, "init", initVal);
            try members.append(p.alloc, mem);
        } else {
            const mem = try AstNode.createWithLoc(p.alloc, .EnumDefaultedMember, p.finishLoc(mStart), p.finishRange(mRng));
            try mem.setChild(p.alloc, "id", mid);
            try members.append(p.alloc, mem);
        }
        if (!p.eatPunct(",")) break;
    }
    try p.expectPunct("}");
    const body = try AstNode.createWithLoc(p.alloc, .EnumBody, p.finishLoc(bodyStart), p.finishRange(bodyRng));
    body.explicitType = explicitType;
    body.setFlag(FLAG_HAS_UNKNOWN_MEMBERS, hasUnknown);
    try body.setChildList(p.alloc, "members", members.items);

    const kind: NodeKind = if (isDeclare) .DeclareEnum else .EnumDeclaration;
    const node = try AstNode.createWithLoc(p.alloc, kind, p.finishLoc(startLoc), p.finishRange(startRng));
    try node.setChild(p.alloc, "id", id);
    try node.setChild(p.alloc, "body", body);
    return node;
}

pub fn parseMatchPattern(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    let pat = try parseMatchSubPattern(p);

    if (p.isPunct("|")) {
        let patterns = std.ArrayListUnmanaged(*AstNode).empty;
        try patterns.append(p.alloc, pat);
        while (p.eatPunct("|")) {
            const nxt = try parseMatchSubPattern(p);
            try patterns.append(p.alloc, nxt);
        }
        const orPat = try AstNode.createWithLoc(p.alloc, .MatchOrPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try orPat.setChildList(p.alloc, "patterns", patterns.items);
        pat = orPat;
    }

    if (p.eatIdentVal("as")) {
        let target: *AstNode = undefined;
        if (p.isKeyword("const") || p.isIdentVal("let") || p.isKeyword("var")) {
            target = try parseMatchBindingPattern(p);
        } else {
            target = try p.parseIdentifierNode();
        }
        const asPat = try AstNode.createWithLoc(p.alloc, .MatchAsPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try asPat.setChild(p.alloc, "pattern", pat);
        try asPat.setChild(p.alloc, "target", target);
        return asPat;
    }

    return pat;
}

pub fn parseMatchBindingPattern(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();
    const kindTok = p.advance();
    const id = try p.parseIdentifierNode();
    const node = try AstNode.createWithLoc(p.alloc, .MatchBindingPattern, p.finishLoc(startLoc), p.finishRange(startRng));
    node.kindStr = kindTok.value;
    try node.setChild(p.alloc, "id", id);
    return node;
}

pub fn parseMatchSubPattern(p: *ParserState): anyerror!*AstNode {
    const startLoc = p.startLoc();
    const startRng = p.startRange();

    if (p.isIdentVal("_")) {
        const tok = p.advance();
        return AstNode.createWithLoc(p.alloc, .MatchWildcardPattern, tok.loc, tok.range);
    }
    if (p.isKeyword("const") || p.isIdentVal("let") || p.isKeyword("var")) {
        return parseMatchBindingPattern(p);
    }
    if (p.isPunct("-") || p.isPunct("+")) {
        const op = p.advance().value;
        const lit = try p.parseLiteralNode();
        const node = try AstNode.createWithLoc(p.alloc, .MatchUnaryPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        node.operator = op;
        try node.setChild(p.alloc, "argument", lit);
        return node;
    }
    const tok = p.cur();
    if (tok.kind == .String || tok.kind == .Numeric || tok.kind == .Boolean || tok.kind == .Null || tok.kind == .BigInt) {
        const lit = try p.parseLiteralNode();
        const node = try AstNode.createWithLoc(p.alloc, .MatchLiteralPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChild(p.alloc, "literal", lit);
        return node;
    }
    if (p.eatPunct("[")) {
        let elements = std.ArrayListUnmanaged(*AstNode).empty;
        let rest: (*AstNode)? = null;
        while (!p.isEof() && !p.isPunct("]")) {
            if (p.eatPunct("...")) {
                const rStart = p.startLoc();
                const rRng = p.startRange();
                let rArg: (*AstNode)? = null;
                if (!p.isPunct("]") && !p.isPunct(",")) {
                    rArg = try parseMatchBindingPattern(p);
                }
                const rNode = try AstNode.createWithLoc(p.alloc, .MatchRestPattern, p.finishLoc(rStart), p.finishRange(rRng));
                try rNode.setChild(p.alloc, "argument", rArg);
                rest = rNode;
                * = p.eatPunct(",");
                break;
            }
            const el = try parseMatchPattern(p);
            try elements.append(p.alloc, el);
            if (!p.eatPunct(",")) break;
        }
        try p.expectPunct("]");
        const node = try AstNode.createWithLoc(p.alloc, .MatchArrayPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChildList(p.alloc, "elements", elements.items);
        try node.setChild(p.alloc, "rest", rest);
        return node;
    }
    if (p.eatPunct("{")) {
        let props = std.ArrayListUnmanaged(*AstNode).empty;
        let rest: (*AstNode)? = null;
        while (!p.isEof() && !p.isPunct("}")) {
            if (p.eatPunct("...")) {
                const rStart = p.startLoc();
                const rRng = p.startRange();
                let rArg: (*AstNode)? = null;
                if (!p.isPunct("}") && !p.isPunct(",")) {
                    rArg = try parseMatchBindingPattern(p);
                }
                const rNode = try AstNode.createWithLoc(p.alloc, .MatchRestPattern, p.finishLoc(rStart), p.finishRange(rRng));
                try rNode.setChild(p.alloc, "argument", rArg);
                rest = rNode;
                * = p.eatPunct(",");
                break;
            }
            const pStart = p.startLoc();
            const pRng = p.startRange();
            if (p.isKeyword("const") || p.isIdentVal("let") || p.isKeyword("var")) {
                const bp = try parseMatchBindingPattern(p);
                const key = bp.getChild("id").?;
                const prop = try AstNode.createWithLoc(p.alloc, .MatchObjectPatternProperty, p.finishLoc(pStart), p.finishRange(pRng));
                prop.setFlag(FLAG_SHORTHAND, true);
                try prop.setChild(p.alloc, "key", key);
                try prop.setChild(p.alloc, "pattern", bp);
                try props.append(p.alloc, prop);
            } else {
                const key = if (p.cur().kind == .String || p.cur().kind == .Numeric) try p.parseLiteralNode() else try p.parseIdentifierNode();
                try p.expectPunct(":");
                const pat = try parseMatchPattern(p);
                const prop = try AstNode.createWithLoc(p.alloc, .MatchObjectPatternProperty, p.finishLoc(pStart), p.finishRange(pRng));
                prop.setFlag(FLAG_SHORTHAND, false);
                try prop.setChild(p.alloc, "key", key);
                try prop.setChild(p.alloc, "pattern", pat);
                try props.append(p.alloc, prop);
            }
            if (!p.eatPunct(",")) break;
        }
        try p.expectPunct("}");
        const node = try AstNode.createWithLoc(p.alloc, .MatchObjectPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try node.setChildList(p.alloc, "properties", props.items);
        try node.setChild(p.alloc, "rest", rest);
        return node;
    }

    const id = try p.parseIdentifierNode();
    let cur = try AstNode.createWithLoc(p.alloc, .MatchIdentifierPattern, id.loc, id.range);
    try cur.setChild(p.alloc, "id", id);
    while (p.eatPunct(".")) {
        const prop = try p.parseIdentifierNode();
        const mem = try AstNode.createWithLoc(p.alloc, .MatchMemberPattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try mem.setChild(p.alloc, "base", cur);
        try mem.setChild(p.alloc, "property", prop);
        cur = mem;
    }
    if (p.isPunct("{")) {
        const objPat = try parseMatchSubPattern(p);
        const instObj = try AstNode.createWithLoc(p.alloc, .MatchInstanceObjectPattern, objPat.loc, objPat.range);
        try instObj.setChildList(p.alloc, "properties", objPat.getChildList("properties"));
        try instObj.setChild(p.alloc, "rest", objPat.getChild("rest"));
        const inst = try AstNode.createWithLoc(p.alloc, .MatchInstancePattern, p.finishLoc(startLoc), p.finishRange(startRng));
        try inst.setChild(p.alloc, "targetConstructor", cur);
        try inst.setChild(p.alloc, "properties", instObj);
        return inst;
    }
    return cur;
}

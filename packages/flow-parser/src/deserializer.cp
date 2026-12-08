// flow-parser/src/deserializer.cp — Binary AST Serializer & Deserializer (Flow/Hermes wire protocol)
const std = @import("std");
import {
    AstNode,
    Comment,
    CommentType,
    FlowParserError,
    LiteralKind,
    NodeKind,
    ParseError,
    ParserOptions,
    Position,
    Range,
    SourceLocation,
    Token,
    TokenType,
} from "./types.cp";
import { decodeUTF8String } from "./utils.cp";

pub const WIRE_MAGIC_ESTREE_PROGRAM: u32 = 0;
pub const WIRE_MAGIC_EXTENDED: u32 = 1;
pub const LOCATION_IDENTIFIER_NAME: u32 = 1 << 0;

pub struct BinaryAstBuffer {
    pub programWords: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,
    pub positionWords: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,
    pub stringBytes: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    pub positionCount: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.programWords.deinit(alloc);
        _.positionWords.deinit(alloc);
        _.stringBytes.deinit(alloc);
    }

    pub fn byteSize(): usize {
        return _.programWords.items.len * 4 + _.positionWords.items.len * 4 + _.stringBytes.items.len;
    }
}

pub struct DeserializedProgram {
    pub program: *AstNode,
    pub comments: []Comment,
    pub tokens: []Token,
    pub errors: []ParseError,
}

// ---------------------------------------------------------------------------
// FlowParserSerializer — Encodes ESTree Program & AST into BinaryAstBuffer
// ---------------------------------------------------------------------------

pub struct FlowParserSerializer {
    pub alloc: std.mem.Allocator,
    pub buf: BinaryAstBuffer = BinaryAstBuffer{},

    pub static fn init(alloc: std.mem.Allocator): FlowParserSerializer {
        return FlowParserSerializer{ alloc: alloc };
    }

    pub fn writeWord(*_, w: u32): !void {
        try _.buf.programWords.append(_.alloc, w);
    }

    pub fn writeF64(*_, val: f64): !void {
        const bits: u64 = @bitCast(val);
        try _.writeWord(@intCast(bits & 0xffffffff));
        try _.writeWord(@intCast((bits >> 32) & 0xffffffff));
    }

    pub fn writeString(*_, s: ([]const u8)?): !void {
        if (str := s) {
            const offset: u32 = @intCast(_.buf.stringBytes.items.len);
            try _.buf.stringBytes.appendSlice(_.alloc, str);
            try _.writeWord(offset + 1);
            try _.writeWord(@intCast(str.len));
        } else {
            try _.writeWord(0);
        }
    }

    pub fn writeLoc(*_, loc: SourceLocation, range: Range): !u32 {
        const locId = _.buf.positionCount;
        _.buf.positionCount += 1;
        // Position buffer entry: [startOffset, endOffset, startLine, startCol, endLine, endCol]
        try _.buf.positionWords.append(_.alloc, range.start);
        try _.buf.positionWords.append(_.alloc, range.end);
        try _.buf.positionWords.append(_.alloc, loc.start.line);
        try _.buf.positionWords.append(_.alloc, loc.start.column);
        try _.buf.positionWords.append(_.alloc, loc.end.line);
        try _.buf.positionWords.append(_.alloc, loc.end.column);
        try _.writeWord(locId);
        return locId;
    }

    pub fn serializeNode(*_, maybeNode: (*const AstNode)?): anyerror!void {
        const node = maybeNode orelse {
            try _.writeWord(0); // null node sentinel
            return;
        };
        // Node kind tag (1-based so 0 is null sentinel)
        try _.writeWord(@as(u32, node.kind.id()) + 1);
        * = try _.writeLoc(node.loc, node.range);
        try _.writeWord(node.flags);
        try _.writeWord(@intFromEnum(node.literalKind));
        try _.writeWord(if (node.boolValue) 1 else 0);
        try _.writeF64(node.numValue);
        try _.writeString(if (node.name.len > 0) node.name else null);
        try _.writeString(if (node.raw.len > 0) node.raw else null);
        try _.writeString(if (node.strValue.len > 0) node.strValue else null);
        try _.writeString(if (node.operator.len > 0) node.operator else null);
        try _.writeString(if (node.kindStr.len > 0) node.kindStr else null);
        try _.writeString(if (node.importKind.len > 0) node.importKind else null);
        try _.writeString(if (node.exportKind.len > 0) node.exportKind else null);
        try _.writeString(if (node.explicitType.len > 0) node.explicitType else null);
        try _.writeString(if (node.regexPattern.len > 0) node.regexPattern else null);
        try _.writeString(if (node.regexFlags.len > 0) node.regexFlags else null);

        // Child slots
        try _.writeWord(@intCast(node.slots.items.len));
        for (slot of node.slots.items) {
            try _.writeString(slot.key);
            if (slot.isList) {
                try _.writeWord(1);
                try _.writeWord(@intCast(slot.list.items.len));
                for (child of slot.list.items) {
                    try _.serializeNode(child);
                }
            } else {
                try _.writeWord(0);
                try _.serializeNode(slot.single);
            }
        }
    }

    pub fn serializeProgram(
        *_,
        program: *const AstNode,
        comments: []const Comment,
        tokens: []const Token,
        errors: []const ParseError,
    ): !BinaryAstBuffer {
        // ESTree program magic header = 0
        try _.writeWord(WIRE_MAGIC_ESTREE_PROGRAM);
        * = try _.writeLoc(program.loc, program.range);

        // Body list
        const body = program.getChildList("body");
        try _.writeWord(@intCast(body.len));
        for (stmt of body) {
            try _.serializeNode(stmt);
        }

        // Comments
        try _.writeWord(@intCast(comments.len));
        for (c of comments) {
            try _.writeWord(if (c.kind == .Block) 0 else 1);
            * = try _.writeLoc(c.loc, c.range);
            try _.writeString(c.value);
        }

        // Interpreter directive
        try _.serializeNode(program.getChild("interpreter"));

        // Tokens
        try _.writeWord(@intCast(tokens.len));
        for (t of tokens) {
            try _.writeWord(@intFromEnum(t.kind));
            * = try _.writeLoc(t.loc, t.range);
            try _.writeString(t.value);
            try _.writeString(t.raw);
        }

        // Errors
        try _.writeWord(@intCast(errors.len));
        for (e of errors) {
            * = try _.writeLoc(e.loc, e.range);
            try _.writeString(e.message);
        }

        return _.buf;
    }
}

// ---------------------------------------------------------------------------
// FlowParserDeserializer — Decodes BinaryAstBuffer back into ESTree AST
// ---------------------------------------------------------------------------

pub struct DeserializedOptNode {
    pub node: (*AstNode)? = null,
}

pub struct FlowParserDeserializer {
    pub alloc: std.mem.Allocator,
    pub programWords: []const u32,
    pub positionWords: []const u32,
    pub stringBytes: []const u8,
    pub options: ParserOptions,
    pub idx: usize = 0,

    pub static fn init(
        alloc: std.mem.Allocator,
        buf: *const BinaryAstBuffer,
        options: ParserOptions,
    ): FlowParserDeserializer {
        return FlowParserDeserializer{
            alloc: alloc,
            programWords: buf.programWords.items,
            positionWords: buf.positionWords.items,
            stringBytes: buf.stringBytes.items,
            options: options,
        };
    }

    pub fn next(*_): !u32 {
        if (_.idx >= _.programWords.len) return FlowParserError.InvalidBinaryBuffer;
        const w = _.programWords[_.idx];
        _.idx += 1;
        return w;
    }

    pub fn nextF64(*_): !f64 {
        const lo: u64 = try _.next();
        const hi: u64 = try _.next();
        const bits: u64 = lo | (hi << 32);
        return @bitCast(bits);
    }

    pub fn readString(*_): !([]const u8)? {
        const encodedOffset = try _.next();
        if (encodedOffset == 0) return null;
        const byteLen = try _.next();
        const offset: usize = encodedOffset - 1;
        if (offset + byteLen > _.stringBytes.len) return FlowParserError.InvalidBinaryBuffer;
        return try decodeUTF8String(_.alloc, offset, byteLen, _.stringBytes);
    }

    pub fn readStringOrEmpty(*_): ![]const u8 {
        if (s := try _.readString()) return s;
        return "";
    }

    pub fn lookupLoc(locId: u32): !SourceLocation {
        const base: usize = @as(usize, locId) * 6;
        if (base + 6 > _.positionWords.len) return FlowParserError.InvalidBinaryBuffer;
        return SourceLocation{
            start: Position{ line: _.positionWords[base + 2], column: _.positionWords[base + 3] },
            end: Position{ line: _.positionWords[base + 4], column: _.positionWords[base + 5] },
            source: _.options.sourceFilename,
        };
    }

    pub fn lookupRange(locId: u32): !Range {
        const base: usize = @as(usize, locId) * 6;
        if (base + 6 > _.positionWords.len) return FlowParserError.InvalidBinaryBuffer;
        return Range{
            start: _.positionWords[base],
            end: _.positionWords[base + 1],
        };
    }

    pub fn deserializeNode(*_): !DeserializedOptNode {
        const tag = try _.next();
        if (tag == 0) return DeserializedOptNode{ node: null };
        const kind = NodeKind.fromId(@intCast(tag - 1)) orelse return FlowParserError.UnsupportedNodeKind;
        const locId = try _.next();
        const loc = try _.lookupLoc(locId);
        const rng = try _.lookupRange(locId);

        const node = try AstNode.createWithLoc(_.alloc, kind, loc, rng);
        node.flags = try _.next();
        const litIdx = try _.next();
        node.literalKind = switch (litIdx) {
            1 => .string,
            2 => .numeric,
            3 => .boolean,
            4 => .null_,
            5 => .regexp,
            6 => .bigint,
            else => .none,
        };
        node.boolValue = (try _.next()) != 0;
        node.numValue = try _.nextF64();
        node.name = try _.readStringOrEmpty();
        node.raw = try _.readStringOrEmpty();
        node.strValue = try _.readStringOrEmpty();
        node.operator = try _.readStringOrEmpty();
        node.kindStr = try _.readStringOrEmpty();
        node.importKind = try _.readStringOrEmpty();
        node.exportKind = try _.readStringOrEmpty();
        node.explicitType = try _.readStringOrEmpty();
        node.regexPattern = try _.readStringOrEmpty();
        node.regexFlags = try _.readStringOrEmpty();

        const slotCount = try _.next();
        let i: u32 = 0;
        while (i < slotCount) {
            const key = try _.readStringOrEmpty();
            const isList = (try _.next()) != 0;
            if (isList) {
                const count = try _.next();
                let list = std.ArrayListUnmanaged(*AstNode).empty;
                let j: u32 = 0;
                while (j < count) {
                    const childRes = try _.deserializeNode();
                    if (child := childRes.node) {
                        try list.append(_.alloc, child);
                    }
                    j += 1;
                }
                try node.setChildList(_.alloc, key, list.items);
            } else {
                const childRes = try _.deserializeNode();
                try node.setChild(_.alloc, key, childRes.node);
            }
            i += 1;
        }
        return DeserializedOptNode{ node: node };
    }

    pub fn deserialize(*_): !DeserializedProgram {
        const magic = try _.next();
        if (magic != WIRE_MAGIC_ESTREE_PROGRAM) {
            return FlowParserError.InvalidBinaryBuffer;
        }
        const progLocId = try _.next();
        const progLoc = try _.lookupLoc(progLocId);
        const progRange = try _.lookupRange(progLocId);

        const program = try AstNode.createWithLoc(_.alloc, .Program, progLoc, progRange);

        // Body
        const bodyCount = try _.next();
        let body = std.ArrayListUnmanaged(*AstNode).empty;
        let i: u32 = 0;
        while (i < bodyCount) {
            const stmtRes = try _.deserializeNode();
            if (stmt := stmtRes.node) {
                try body.append(_.alloc, stmt);
            }
            i += 1;
        }
        try program.setChildList(_.alloc, "body", body.items);

        // Comments
        const commentCount = try _.next();
        let comments = std.ArrayListUnmanaged(Comment).empty;
        i = 0;
        while (i < commentCount) {
            const cTypeWord = try _.next();
            const cLocId = try _.next();
            const cVal = try _.readStringOrEmpty();
            const cType: CommentType = if (cTypeWord == 0) .Block else .Line;
            try comments.append(_.alloc, Comment.init(cType, cVal, try _.lookupLoc(cLocId), try _.lookupRange(cLocId)));
            i += 1;
        }

        // Interpreter
        const interpRes = try _.deserializeNode();
        const interp = interpRes.node;
        if (interp != null) {
            try program.setChild(_.alloc, "interpreter", interp);
        }

        // Tokens
        const tokenCount = try _.next();
        let tokens = std.ArrayListUnmanaged(Token).empty;
        i = 0;
        while (i < tokenCount) {
            const tKindWord = try _.next();
            const tLocId = try _.next();
            const tVal = try _.readStringOrEmpty();
            const tRaw = try _.readStringOrEmpty();
            if (_.options.tokens) {
                try tokens.append(_.alloc, Token.init(
                    TokenType.fromIndex(tKindWord),
                    tVal,
                    tRaw,
                    try _.lookupLoc(tLocId),
                    try _.lookupRange(tLocId),
                    false,
                ));
            }
            i += 1;
        }

        // Errors
        const errCount = try _.next();
        let errors = std.ArrayListUnmanaged(ParseError).empty;
        i = 0;
        while (i < errCount) {
            const eLocId = try _.next();
            const eMsg = try _.readStringOrEmpty();
            try errors.append(_.alloc, ParseError.init(eMsg, try _.lookupLoc(eLocId), try _.lookupRange(eLocId)));
            i += 1;
        }

        return DeserializedProgram{
            program: program,
            comments: comments.items,
            tokens: tokens.items,
            errors: errors.items,
        };
    }
}

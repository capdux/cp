// flow-parser/src/parserCore.cp — Shared ParserState cursor, ASI, error recovery, and basic literal/ident helpers
const std = @import("std");
import {
    AstNode,
    Comment,
    FlowParserError,
    LiteralKind,
    NodeKind,
    ParseError,
    ParserOptions,
    Position,
    Range,
    SourceLocation,
    SourceType,
    Token,
    TokenType,
    FLAG_OPTIONAL,
} from "./types.cp";
import { parseNumberValue } from "./lexer.cp";

pub struct ParserState {
    pub alloc: std.mem.Allocator,
    pub source: []const u8,
    pub tokens: []const Token,
    pub comments: []const Comment,
    pub pos: usize = 0,
    pub errors: std.ArrayListUnmanaged(ParseError) = std.ArrayListUnmanaged(ParseError).empty,
    pub options: ParserOptions = ParserOptions{},
    pub enableTypes: bool = true,
    pub hasFlowPragma: bool = false,
    pub detectedModule: bool = false,
    pub inFunction: u32 = 0,
    pub inAsync: u32 = 0,
    pub inGenerator: u32 = 0,
    pub noIn: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        source: []const u8,
        tokens: []const Token,
        comments: []const Comment,
        options: ParserOptions,
        enableTypes: bool,
        hasFlowPragma: bool,
    ): ParserState {
        return ParserState{
            alloc: alloc,
            source: source,
            tokens: tokens,
            comments: comments,
            options: options,
            enableTypes: enableTypes,
            hasFlowPragma: hasFlowPragma,
        };
    }

    pub fn isEof(): bool {
        return _.pos >= _.tokens.len;
    }

    pub fn cur(): Token {
        if (_.pos >= _.tokens.len) {
            return Token{
                kind: .Punctuator,
                value: "",
                raw: "",
                loc: _.eofLoc(),
                range: _.eofRange(),
            };
        }
        return _.tokens[_.pos];
    }

    pub fn peekAt(offset: usize): Token {
        const idx = _.pos + offset;
        if (idx >= _.tokens.len) {
            return Token{
                kind: .Punctuator,
                value: "",
                raw: "",
                loc: _.eofLoc(),
                range: _.eofRange(),
            };
        }
        return _.tokens[idx];
    }

    pub fn prev(): Token {
        if (_.pos == 0 || _.tokens.len == 0) {
            return Token{
                kind: .Punctuator,
                value: "",
                raw: "",
                loc: SourceLocation{ start: Position.default(), end: Position.default(), source: _.options.sourceFilename },
                range: Range{ start: 0, end: 0 },
            };
        }
        const idx = if (_.pos <= _.tokens.len) _.pos - 1 else _.tokens.len - 1;
        return _.tokens[idx];
    }

    pub fn eofLoc(): SourceLocation {
        if (_.tokens.len > 0) {
            const last = _.tokens[_.tokens.len - 1];
            return SourceLocation{
                start: last.loc.end,
                end: last.loc.end,
                source: _.options.sourceFilename,
            };
        }
        return SourceLocation{
            start: Position.default(),
            end: Position.default(),
            source: _.options.sourceFilename,
        };
    }

    pub fn eofRange(): Range {
        const end: u32 = @intCast(_.source.len);
        return Range{ start: end, end: end };
    }

    pub fn advance(*_): Token {
        const tok = _.cur();
        if (_.pos < _.tokens.len) {
            _.pos += 1;
        }
        return tok;
    }

    pub fn startLoc(): SourceLocation {
        return _.cur().loc;
    }

    pub fn startRange(): Range {
        return _.cur().range;
    }

    pub fn finishLoc(start: SourceLocation): SourceLocation {
        const p = _.prev();
        return SourceLocation{
            start: start.start,
            end: p.loc.end,
            source: _.options.sourceFilename,
        };
    }

    pub fn finishRange(start: Range): Range {
        const p = _.prev();
        const endOff = if (p.range.end >= start.start) p.range.end else start.start;
        return Range{
            start: start.start,
            end: endOff,
        };
    }

    pub fn isPunct(val: []const u8): bool {
        if (_.isEof()) return false;
        const t = _.cur();
        return t.kind == .Punctuator && std.mem.eql(u8, t.value, val);
    }

    pub fn peekPunctAt(offset: usize, val: []const u8): bool {
        if (_.pos + offset >= _.tokens.len) return false;
        const t = _.tokens[_.pos + offset];
        return t.kind == .Punctuator && std.mem.eql(u8, t.value, val);
    }

    pub fn isKeyword(val: []const u8): bool {
        if (_.isEof()) return false;
        const t = _.cur();
        return t.kind == .Keyword && std.mem.eql(u8, t.value, val);
    }

    pub fn isIdent(): bool {
        if (_.isEof()) return false;
        return _.cur().kind == .Identifier;
    }

    pub fn isIdentVal(val: []const u8): bool {
        if (_.isEof()) return false;
        const t = _.cur();
        return t.kind == .Identifier && std.mem.eql(u8, t.value, val);
    }

    pub fn isIdentOrKeyword(): bool {
        if (_.isEof()) return false;
        const k = _.cur().kind;
        return k == .Identifier || k == .Keyword || k == .Boolean || k == .Null;
    }

    pub fn eatPunct(*_, val: []const u8): bool {
        if (_.isPunct(val)) {
            * = _.advance();
            return true;
        }
        return false;
    }

    pub fn eatKeyword(*_, val: []const u8): bool {
        if (_.isKeyword(val)) {
            * = _.advance();
            return true;
        }
        return false;
    }

    pub fn eatIdentVal(*_, val: []const u8): bool {
        if (_.isIdentVal(val)) {
            * = _.advance();
            return true;
        }
        return false;
    }

    pub fn addError(*_, msg: []const u8): !void {
        const t = _.cur();
        try _.errors.append(_.alloc, ParseError.init(msg, t.loc, t.range));
    }

    pub fn expectPunct(*_, val: []const u8): !void {
        if (_.eatPunct(val)) return;
        const msg = try std.fmt.allocPrint(_.alloc, "Expected '{s}'", .{val});
        try _.addError(msg);
    }

    pub fn expectKeyword(*_, val: []const u8): !void {
        if (_.eatKeyword(val)) return;
        const msg = try std.fmt.allocPrint(_.alloc, "Expected keyword '{s}'", .{val});
        try _.addError(msg);
    }

    pub fn canInsertSemicolon(): bool {
        if (_.isEof()) return true;
        if (_.isPunct(";")) return true;
        if (_.isPunct("}")) return true;
        return _.cur().lineTerminatorBefore;
    }

    pub fn eatSemicolon(*_) {
        if (_.eatPunct(";")) return;
        // ASI: allow implicit semicolon at newline, '}', or EOF
    }

    pub fn parseIdentifierNode(*_): !*AstNode {
        const tok = _.advance();
        const node = try AstNode.createWithLoc(_.alloc, .Identifier, tok.loc, tok.range);
        node.name = tok.value;
        node.setFlag(FLAG_OPTIONAL, false);
        try node.setChild(_.alloc, "typeAnnotation", null);
        return node;
    }

    pub fn parsePrivateIdentifierNode(*_): !*AstNode {
        const tok = _.advance();
        const node = try AstNode.createWithLoc(_.alloc, .PrivateIdentifier, tok.loc, tok.range);
        if (tok.value.len > 0 && tok.value[0] == '#') {
            node.name = tok.value[1..];
        } else {
            node.name = tok.value;
        }
        return node;
    }

    pub fn parseLiteralNode(*_): !*AstNode {
        const tok = _.advance();
        const node = try AstNode.createWithLoc(_.alloc, .Literal, tok.loc, tok.range);
        node.raw = tok.raw;
        switch (tok.kind) {
            .String => {
                node.literalKind = .string;
                node.strValue = tok.value;
            },
            .Numeric => {
                node.literalKind = .numeric;
                node.numValue = parseNumberValue(tok.raw);
            },
            .BigInt => {
                node.literalKind = .bigint;
                node.strValue = if (tok.raw.len > 0 && tok.raw[tok.raw.len - 1] == 'n') tok.raw[0 .. tok.raw.len - 1] else tok.raw;
            },
            .Boolean => {
                node.literalKind = .boolean;
                node.boolValue = std.mem.eql(u8, tok.value, "true");
            },
            .Null => {
                node.literalKind = .null_;
            },
            .RegularExpression => {
                node.literalKind = .regexp;
                // Split /pattern/flags
                if (tok.raw.len >= 2 && tok.raw[0] == '/') {
                    let lastSlash = tok.raw.len - 1;
                    while (lastSlash > 0 && tok.raw[lastSlash] != '/') {
                        lastSlash -= 1;
                    }
                    if (lastSlash > 0) {
                        node.regexPattern = tok.raw[1..lastSlash];
                        node.regexFlags = tok.raw[lastSlash + 1 ..];
                    }
                }
            },
            else => {
                node.literalKind = .string;
                node.strValue = tok.value;
            },
        }
        return node;
    }
}

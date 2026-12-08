// Error and Expected diagnostic types for pear parser combinator library.
// Mirrors crates.io/pear src/error.rs, src/expected.rs, and src/result.rs.

const std = @import("std");

pub const PearErr = error{
    ParseFailed,
    UnexpectedToken,
    UnexpectedSlice,
    ExpectedEof,
    UnexpectedEof,
    CustomError,
};

/// Metadata describing a parser invocation (mirrors `pear::input::ParserInfo`).
pub struct ParserInfo {
    pub name: string;
    pub raw: bool;

    pub static fn init(name: string, raw: bool): ParserInfo {
        return ParserInfo{ .name = name, .raw = raw };
    }
}

/// Source location context attached to a ParseError.
pub struct SpanContext {
    pub file: string;
    pub offset: usize;
    pub line: usize;
    pub col: usize;
    pub snippet: string;

    pub static fn empty(): SpanContext {
        return SpanContext{
            .file = "",
            .offset = 0,
            .line = 1,
            .col = 1,
            .snippet = "",
        };
    }

    pub static fn at(offset: usize, line: usize, col: usize, snippet: string): SpanContext {
        return SpanContext{
            .file = "",
            .offset = offset,
            .line = line,
            .col = col,
            .snippet = snippet,
        };
    }

    pub static fn atFile(file: string, offset: usize, line: usize, col: usize, snippet: string): SpanContext {
        return SpanContext{
            .file = file,
            .offset = offset,
            .line = line,
            .col = col,
            .snippet = snippet,
        };
    }

    pub fn format(buf: []u8): string {
        if (_.file.len > 0) {
            return std.fmt.bufPrint(buf, "{s}:{d}:{d}", .{ _.file, _.line, _.col }) catch "?:?:?";
        }
        return std.fmt.bufPrint(buf, "line {d}, col {d} (offset {d})", .{ _.line, _.col, _.offset }) catch "line ?, col ?";
    }
}

pub enum ExpectedKind {
    Token,
    Slice,
    Eof,
    Other,
    Elided,
}

/// Describes what a parser expected versus what it actually found.
pub struct Expected {
    pub kind: ExpectedKind;
    expectedBuf: [128]u8;
    expectedLen: usize;
    foundBuf: [128]u8;
    foundLen: usize;
    pub hasExpected: bool;
    pub hasFound: bool;

    pub static fn elided(): Expected {
        return Expected{
            .kind = .Elided,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
    }

    pub static fn token(expectedTok: string?, foundTok: string?): Expected {
        let e = Expected{
            .kind = .Token,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
        if (exp := expectedTok) {
            e.setExpected(exp);
        }
        if (fnd := foundTok) {
            e.setFound(fnd);
        }
        return e;
    }

    pub static fn tokenChar(expectedCh: u21?, foundCh: u21?): Expected {
        let e = Expected{
            .kind = .Token,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
        if (ec := expectedCh) {
            let tmp: [8]u8 = undefined;
            const n = std.unicode.utf8Encode(ec, &tmp) catch 0;
            if (n > 0) {
                e.setExpected(tmp[0..n]);
            }
        }
        if (fc := foundCh) {
            let tmp: [8]u8 = undefined;
            const n = std.unicode.utf8Encode(fc, &tmp) catch 0;
            if (n > 0) {
                e.setFound(tmp[0..n]);
            }
        }
        return e;
    }

    pub static fn tokenByte(expectedB: u8?, foundB: u8?): Expected {
        let e = Expected{
            .kind = .Token,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
        if (eb := expectedB) {
            let tmp: [8]u8 = undefined;
            const s = std.fmt.bufPrint(&tmp, "0x{X:0>2}", .{eb}) catch "?";
            e.setExpected(s);
        }
        if (fb := foundB) {
            let tmp: [8]u8 = undefined;
            const s = std.fmt.bufPrint(&tmp, "0x{X:0>2}", .{fb}) catch "?";
            e.setFound(s);
        }
        return e;
    }

    pub static fn slice(expectedSlice: string?, foundSlice: string?): Expected {
        let e = Expected{
            .kind = .Slice,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
        if (exp := expectedSlice) {
            e.setExpected(exp);
        }
        if (fnd := foundSlice) {
            e.setFound(fnd);
        }
        return e;
    }

    pub static fn eof(foundTok: string?): Expected {
        let e = Expected{
            .kind = .Eof,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
        if (fnd := foundTok) {
            e.setFound(fnd);
        }
        return e;
    }

    pub static fn other(msg: string): Expected {
        let e = Expected{
            .kind = .Other,
            .expectedBuf = undefined,
            .expectedLen = 0,
            .foundBuf = undefined,
            .foundLen = 0,
            .hasExpected = false,
            .hasFound = false,
        };
        e.setExpected(msg);
        return e;
    }

    fn setExpected(*_, s: string) {
        const n = @min(s.len, _.expectedBuf.len);
        std.mem.copyForwards(u8, _.expectedBuf[0..n], s[0..n]);
        _.expectedLen = n;
        _.hasExpected = true;
    }

    fn setFound(*_, s: string) {
        const n = @min(s.len, _.foundBuf.len);
        std.mem.copyForwards(u8, _.foundBuf[0..n], s[0..n]);
        _.foundLen = n;
        _.hasFound = true;
    }

    pub fn expectedStr(): string? {
        if (!_.hasExpected) {
            return null;
        }
        return _.expectedBuf[0.._.expectedLen];
    }

    pub fn foundStr(): string? {
        if (!_.hasFound) {
            return null;
        }
        return _.foundBuf[0.._.foundLen];
    }

    pub fn format(buf: []u8): string {
        return switch (_.kind) {
            .Elided => std.fmt.bufPrint(buf, "elided", .{}) catch "elided",
            .Other => std.fmt.bufPrint(buf, "{s}", .{_.expectedBuf[0.._.expectedLen]}) catch "error",
            .Eof => if (_.hasFound)
                (std.fmt.bufPrint(buf, "expected EOF, found '{s}'", .{_.foundBuf[0.._.foundLen]}) catch "expected EOF")
            else
                (std.fmt.bufPrint(buf, "expected EOF", .{}) catch "expected EOF"),
            .Token => {
                if (_.hasExpected and _.hasFound) {
                    return std.fmt.bufPrint(buf, "expected token '{s}', found '{s}'", .{ _.expectedBuf[0.._.expectedLen], _.foundBuf[0.._.foundLen] }) catch "token mismatch";
                } else if (_.hasExpected) {
                    return std.fmt.bufPrint(buf, "expected token '{s}', found EOF", .{_.expectedBuf[0.._.expectedLen]}) catch "unexpected EOF";
                } else if (_.hasFound) {
                    return std.fmt.bufPrint(buf, "unexpected token '{s}'", .{_.foundBuf[0.._.foundLen]}) catch "unexpected token";
                }
                return std.fmt.bufPrint(buf, "unexpected EOF", .{}) catch "unexpected EOF";
            },
            .Slice => {
                if (_.hasExpected and _.hasFound) {
                    return std.fmt.bufPrint(buf, "expected slice \"{s}\", found \"{s}\"", .{ _.expectedBuf[0.._.expectedLen], _.foundBuf[0.._.foundLen] }) catch "slice mismatch";
                } else if (_.hasExpected) {
                    return std.fmt.bufPrint(buf, "expected slice \"{s}\", found EOF", .{_.expectedBuf[0.._.expectedLen]}) catch "unexpected EOF";
                } else if (_.hasFound) {
                    return std.fmt.bufPrint(buf, "unexpected slice \"{s}\"", .{_.foundBuf[0.._.foundLen]}) catch "unexpected slice";
                }
                return std.fmt.bufPrint(buf, "unexpected EOF", .{}) catch "unexpected EOF";
            },
        };
    }
}

/// Structured parse error carrying parser info, expected/found diagnostic, and source context.
pub struct ParseError {
    pub parser: ParserInfo;
    pub expected: Expected;
    pub context: SpanContext?;
    pub hasError: bool;

    pub static fn none(): ParseError {
        return ParseError{
            .parser = ParserInfo.init("", false),
            .expected = Expected.elided(),
            .context = null,
            .hasError = false,
        };
    }

    pub static fn init(parser: ParserInfo, expected: Expected, context: SpanContext?): ParseError {
        return ParseError{
            .parser = parser,
            .expected = expected,
            .context = context,
            .hasError = true,
        };
    }

    pub fn format(buf: []u8): string {
        let expBuf: [256]u8 = undefined;
        const expStr = _.expected.format(&expBuf);
        if (ctx := _.context) {
            let ctxBuf: [128]u8 = undefined;
            const ctxStr = ctx.format(&ctxBuf);
            return std.fmt.bufPrint(buf, "parse error in {s} at {s}: {s}", .{ _.parser.name, ctxStr, expStr }) catch "parse error";
        }
        return std.fmt.bufPrint(buf, "parse error in {s}: {s}", .{ _.parser.name, expStr }) catch "parse error";
    }
}

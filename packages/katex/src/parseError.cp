// KaTeX ParseError
// Ported from src/ParseError.ts
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { SourceLocation } from "./sourceLocation.cp";
import { Token } from "./token.cp";
import { ErrorCode } from "./types.cp";

pub struct ParseErrorInfo {
    code: ErrorCode = .none,
    rawMessage: []const u8 = "",
    message: []const u8 = "",
    position: usize? = null,
    length: usize = 0,
    ownedMessage: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ownedMessage && _.message.len > 0) {
            unsafe { allocator.free(_.message); }
            _.message = "";
            _.ownedMessage = false;
        }
    }

    pub static fn create(
        allocator: std.mem.Allocator,
        code: ErrorCode,
        rawMessage: []const u8,
        loc: SourceLocation?,
    ): !ParseErrorInfo {
        let out = OwnedBytes.init(allocator);

        try out.appendSlice("KaTeX parse error: ");
        try out.appendSlice(rawMessage);

        let pos: usize? = null;
        let len: usize = 0;

        if (l := loc) {
            pos = l.start;
            len = l.len();
            const input = l.input;
            const start = if (l.start <= input.len) l.start else input.len;
            const end = if (l.end <= input.len) l.end else input.len;

            let posBuf: [32]u8 = undefined;
            const posStr = try std.fmt.bufPrint(&posBuf, " at position {d}: ", .{start + 1});
            try out.appendSlice(posStr);

            // Context window around error position (up to 15 bytes before/after)
            const ctxStart = if (start > 15) start - 15 else 0;
            const ctxEnd = if (end + 15 < input.len) end + 15 else input.len;

            if (ctxStart > 0) {
                try out.appendSlice("...");
            }
            if (ctxStart < start) {
                try out.appendSlice(input[ctxStart..start]);
            }
            // Underline the offending span with combining low line or markers
            try out.appendSlice("»");
            if (start < end) {
                try out.appendSlice(input[start..end]);
            }
            try out.appendSlice("«");
            if (end < ctxEnd) {
                try out.appendSlice(input[end..ctxEnd]);
            }
            if (ctxEnd < input.len) {
                try out.appendSlice("...");
            }
        }

        const msg = try out.toOwnedSlice();
        return ParseErrorInfo{
            code: code,
            rawMessage: rawMessage,
            message: msg,
            position: pos,
            length: len,
            ownedMessage: true,
        };
    }

    pub static fn fromToken(
        allocator: std.mem.Allocator,
        code: ErrorCode,
        rawMessage: []const u8,
        token: Token?,
    ): !ParseErrorInfo {
        const loc = if (t := token) t.loc else null;
        return try ParseErrorInfo.create(allocator, code, rawMessage, loc);
    }

    pub static fn simple(code: ErrorCode, rawMessage: []const u8): ParseErrorInfo {
        return ParseErrorInfo{
            code: code,
            rawMessage: rawMessage,
            message: rawMessage,
            position: null,
            length: 0,
            ownedMessage: false,
        };
    }
}

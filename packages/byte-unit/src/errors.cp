// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (src/errors.rs)

const std = @import("std");
import { Decimal } from "./decimal.cp";

/// The error type returned when a value exceeds the valid representation range.
pub struct ExceededBoundsError {
    pub static fn init(): ExceededBoundsError {
        return ExceededBoundsError {};
    }

    pub fn message(): []const u8 {
        return "value exceeds the valid range";
    }

    pub fn eql(other: ExceededBoundsError): bool {
        * = other;
        return true;
    }
}

/// The error type returned when parsing numeric values.
pub const ValueParseError = union(enum) {
    ExceededBounds: Decimal,
    NotNumber: u21,
    NoValue: void,
    NumberTooLong: void,

    pub fn eql(other: ValueParseError): bool {
        if (std.meta.activeTag(_.*) != std.meta.activeTag(other)) return false;
        return switch (_.*) {
            .ExceededBounds => |d| d.eql(other.ExceededBounds),
            .NotNumber => |c| c == other.NotNumber,
            .NoValue => true,
            .NumberTooLong => true,
        };
    }

    /// Formats a human-readable error message matching Rust `Display for ValueParseError`.
    pub fn formatBuf(buf: []u8): []const u8 {
        return switch (_.*) {
            .ExceededBounds => |val| {
                let d_buf: [64]u8 = undefined;
                const ds = val.formatBuf(&d_buf);
                return std.fmt.bufPrint(buf, "the value {s} exceeds the valid range", .{ds}) catch "";
            },
            .NotNumber => |c| {
                let ch_buf: [4]u8 = undefined;
                const ch_len = std.unicode.utf8Encode(c, &ch_buf) catch 1;
                return std.fmt.bufPrint(buf, "the character '{s}' is not a number", .{ch_buf[0..ch_len]}) catch "";
            },
            .NoValue => std.fmt.bufPrint(buf, "no value can be found", .{}) catch "",
            .NumberTooLong => std.fmt.bufPrint(buf, "value number is too long", .{}) catch "",
        };
    }
};

/// The error type returned when parsing unit strings.
pub struct UnitParseError {
    pub character: u21,
    pub expected_characters: []const u8,
    pub also_expect_no_character: bool,

    pub static fn init(character: u21, expected_characters: []const u8, also_expect_no_character: bool): UnitParseError {
        return UnitParseError {
            character: character,
            expected_characters: expected_characters,
            also_expect_no_character: also_expect_no_character,
        };
    }

    pub fn eql(other: UnitParseError): bool {
        return _.character == other.character
            && std.mem.eql(u8, _.expected_characters, other.expected_characters)
            && _.also_expect_no_character == other.also_expect_no_character;
    }

    /// Formats a human-readable error message matching Rust `Display for UnitParseError`.
    pub fn formatBuf(buf: []u8): []const u8 {
        let pos: usize = 0;
        let ch_buf: [4]u8 = undefined;
        const ch_len = std.unicode.utf8Encode(_.character, &ch_buf) catch 1;

        const head = std.fmt.bufPrint(buf[pos..], "the character '{s}' is incorrect", .{ch_buf[0..ch_len]}) catch return "";
        pos += head.len;

        const expected_len = _.expected_characters.len;
        if (expected_len == 0) {
            const tail = std.fmt.bufPrint(buf[pos..], " (no character is expected)", .{}) catch return "";
            pos += tail.len;
            return buf[0..pos];
        }

        const first = std.fmt.bufPrint(buf[pos..], " ('{c}'", .{_.expected_characters[0]}) catch return "";
        pos += first.len;

        if (expected_len > 1) {
            let idx: usize = 1;
            while (idx + 1 < expected_len) : (idx += 1) {
                const mid = std.fmt.bufPrint(buf[pos..], ", '{c}'", .{_.expected_characters[idx]}) catch return "";
                pos += mid.len;
            }
            const last = std.fmt.bufPrint(buf[pos..], " or '{c}'", .{_.expected_characters[expected_len - 1]}) catch return "";
            pos += last.len;
        }

        if (_.also_expect_no_character) {
            const nc = std.fmt.bufPrint(buf[pos..], " or no character", .{}) catch return "";
            pos += nc.len;
        }

        const end_s = std.fmt.bufPrint(buf[pos..], " is expected)", .{}) catch return "";
        pos += end_s.len;
        return buf[0..pos];
    }
}

/// The error type returned when parsing a value with a unit.
pub const ParseError = union(enum) {
    Value: ValueParseError,
    Unit: UnitParseError,

    pub static fn fromValue(err: ValueParseError): ParseError {
        return ParseError { .Value = err };
    }

    pub static fn fromUnit(err: UnitParseError): ParseError {
        return ParseError { .Unit = err };
    }

    pub fn eql(other: ParseError): bool {
        if (std.meta.activeTag(_.*) != std.meta.activeTag(other)) return false;
        return switch (_.*) {
            .Value => |v| v.eql(other.Value),
            .Unit => |u| u.eql(other.Unit),
        };
    }

    pub fn formatBuf(buf: []u8): []const u8 {
        return switch (_.*) {
            .Value => |v| v.formatBuf(buf),
            .Unit => |u| u.formatBuf(buf),
        };
    }
};

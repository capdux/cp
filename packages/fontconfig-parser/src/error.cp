// packages/fontconfig-parser/src/error.cp — Error types for fontconfig-parser
// 1:1 port of crates.io/fontconfig-parser@0.5.9 `src/error.rs`

const std = @import("std");

/// Discriminant for all errors produced while parsing Fontconfig XML configurations.
pub enum ParseErrorKind {
    None,
    Xml,
    NoFontconfig,
    InvalidFormat,
    IoError,
    ParseEnumError,
    ParseIntError,
    ParseFloatError,
    ParseBoolError,
    OutOfMemory,
}

/// Detailed error payload matching `fontconfig_parser::Error`.
pub struct ParseError {
    kind: ParseErrorKind = ParseErrorKind.None;
    type_name: []const u8 = "";
    detail: []const u8 = "";

    pub static fn ok(): ParseError {
        return ParseError{ kind: ParseErrorKind.None };
    }

    pub static fn xml(detail: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.Xml, detail: detail };
    }

    pub static fn noFontconfig(): ParseError {
        return ParseError{ kind: ParseErrorKind.NoFontconfig, detail: "Can't find fontconfig element" };
    }

    pub static fn invalidFormat(msg: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.InvalidFormat, detail: msg };
    }

    pub static fn ioError(msg: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.IoError, detail: msg };
    }

    pub static fn parseEnum(ty: []const u8, val: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.ParseEnumError, type_name: ty, detail: val };
    }

    pub static fn parseInt(val: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.ParseIntError, detail: val };
    }

    pub static fn parseFloat(val: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.ParseFloatError, detail: val };
    }

    pub static fn parseBool(val: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.ParseBoolError, detail: val };
    }

    pub static fn outOfMemory(): ParseError {
        return ParseError{ kind: ParseErrorKind.OutOfMemory, detail: "Out of memory" };
    }

    pub fn isOk(): bool {
        return _.kind == ParseErrorKind.None;
    }

    pub fn formatMessage(out: []u8): []const u8 {
        return switch (_.kind) {
            .None => out[0..0],
            .Xml => std.fmt.bufPrint(out, "XML error: {s}", .{_.detail}) catch out[0..0],
            .NoFontconfig => std.fmt.bufPrint(out, "Can't find fontconfig element", .{}) catch out[0..0],
            .InvalidFormat => std.fmt.bufPrint(out, "Config format is invalid: {s}", .{_.detail}) catch out[0..0],
            .IoError => std.fmt.bufPrint(out, "IO error: {s}", .{_.detail}) catch out[0..0],
            .ParseEnumError => std.fmt.bufPrint(out, "Unknown variant for {s}: {s}", .{ _.type_name, _.detail }) catch out[0..0],
            .ParseIntError => std.fmt.bufPrint(out, "Invalid integer: {s}", .{_.detail}) catch out[0..0],
            .ParseFloatError => std.fmt.bufPrint(out, "Invalid float: {s}", .{_.detail}) catch out[0..0],
            .ParseBoolError => std.fmt.bufPrint(out, "Invalid bool: {s}", .{_.detail}) catch out[0..0],
            .OutOfMemory => std.fmt.bufPrint(out, "Out of memory", .{}) catch out[0..0],
        };
    }
}

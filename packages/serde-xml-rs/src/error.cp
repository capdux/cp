// Error types and rich diagnostics for serde-xml-rs (1:1 port of serde-xml-rs/src/error.rs)
const std = @import("std");

/// Error set returned by serde-xml-rs serialization, deserialization, and XML event operations.
pub const SerdeXmlError = error {
    /// Operation not supported by XML representation (e.g. unnamed root sequence).
    Unsupported,
    /// Unexpected XML event or value kind during deserialization.
    Unexpected,
    /// An attribute was serialized after a child element had already been emitted.
    AttributesMustComeBeforeElements,
    /// Custom user-defined serialization/deserialization error.
    Custom,
    /// Underlying XML reader syntax or structure error.
    Reader,
    /// Underlying XML writer state or I/O error.
    Writer,
    /// Invalid UTF-8 byte sequence.
    FromUtf8,
    /// Failed to parse XML boolean (`true`, `false`, `1`, `0`).
    ParseBool,
    /// Failed to parse integer value.
    ParseInt,
    /// Failed to parse floating-point value.
    ParseFloat,
    /// Reached end of input before closing all open elements.
    UnexpectedEof,
    /// Closing tag name did not match the currently open element.
    MismatchedTag,
    /// Malformed XML syntax (missing `>`, unquoted attribute, bad declaration).
    MalformedXml,
    /// Invalid or unrecognized XML character/entity reference.
    InvalidEntity,
    /// Nesting depth exceeded configured `ParserConfig.max_depth`.
    MaxDepthExceeded,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Discriminant mirroring every variant of Rust `serde_xml_rs::Error`.
pub enum ErrorKind {
    Unsupported,
    Unexpected,
    AttributesMustComeBeforeElements,
    Custom,
    Reader,
    Writer,
    FromUtf8,
    ParseBool,
    ParseInt,
    ParseFloat,
    UnexpectedEof,
    MismatchedTag,
    MalformedXml,
    InvalidEntity,
    MaxDepthExceeded,
    OutOfMemory,

    /// Map an `ErrorKind` back to its corresponding `SerdeXmlError` error value.
    pub fn toError(): SerdeXmlError {
        return switch (_) {
            .Unsupported => error.Unsupported,
            .Unexpected => error.Unexpected,
            .AttributesMustComeBeforeElements => error.AttributesMustComeBeforeElements,
            .Custom => error.Custom,
            .Reader => error.Reader,
            .Writer => error.Writer,
            .FromUtf8 => error.FromUtf8,
            .ParseBool => error.ParseBool,
            .ParseInt => error.ParseInt,
            .ParseFloat => error.ParseFloat,
            .UnexpectedEof => error.UnexpectedEof,
            .MismatchedTag => error.MismatchedTag,
            .MalformedXml => error.MalformedXml,
            .InvalidEntity => error.InvalidEntity,
            .MaxDepthExceeded => error.MaxDepthExceeded,
            .OutOfMemory => error.OutOfMemory,
        };
    }

    /// Short human-readable label for this error kind.
    pub fn label(): []const u8 {
        return switch (_) {
            .Unsupported => "Unsupported",
            .Unexpected => "Unexpected",
            .AttributesMustComeBeforeElements => "AttributesMustComeBeforeElements",
            .Custom => "Custom",
            .Reader => "Reader",
            .Writer => "Writer",
            .FromUtf8 => "FromUtf8",
            .ParseBool => "ParseBool",
            .ParseInt => "ParseInt",
            .ParseFloat => "ParseFloat",
            .UnexpectedEof => "UnexpectedEof",
            .MismatchedTag => "MismatchedTag",
            .MalformedXml => "MalformedXml",
            .InvalidEntity => "InvalidEntity",
            .MaxDepthExceeded => "MaxDepthExceeded",
            .OutOfMemory => "OutOfMemory",
        };
    }
}

/// Rich diagnostic payload capturing location and context for a `SerdeXmlError`.
pub struct ErrorDetail {
    kind: ErrorKind = ErrorKind.Custom,
    message: []const u8 = "",
    expected: []const u8 = "",
    but_got: []const u8 = "",
    element_name: []const u8 = "",
    attribute_name: []const u8 = "",
    line: usize = 1,
    column: usize = 1,

    pub static fn unsupported(op: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.Unsupported,
            message: op,
        };
    }

    pub static fn unexpected(expected_str: []const u8, got_str: []const u8, line_num: usize, col_num: usize): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.Unexpected,
            expected: expected_str,
            but_got: got_str,
            line: line_num,
            column: col_num,
        };
    }

    pub static fn attributesAfterElements(elem: []const u8, attr: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.AttributesMustComeBeforeElements,
            element_name: elem,
            attribute_name: attr,
        };
    }

    pub static fn custom(msg: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.Custom,
            message: msg,
        };
    }

    pub static fn readerAt(kind: ErrorKind, msg: []const u8, line_num: usize, col_num: usize): ErrorDetail {
        return ErrorDetail {
            kind: kind,
            message: msg,
            line: line_num,
            column: col_num,
        };
    }

    /// Format a human-readable diagnostic string. Caller owns the returned buffer.
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Unsupported => std.fmt.allocPrint(alloc, "Unsupported operation {s}", .{_.message}),
            .Unexpected => std.fmt.allocPrint(
                alloc,
                "Expected {s} but got {s} at {d}:{d}",
                .{ _.expected, _.but_got, _.line, _.column },
            ),
            .AttributesMustComeBeforeElements => std.fmt.allocPrint(
                alloc,
                "In '{s}', attribute '{s}' comes after at least one element. All attributes must come before any elements.",
                .{ _.element_name, _.attribute_name },
            ),
            .Custom => std.fmt.allocPrint(alloc, "Custom: {s}", .{_.message}),
            else => std.fmt.allocPrint(
                alloc,
                "{s}: {s} at {d}:{d}",
                .{ _.kind.label(), _.message, _.line, _.column },
            ),
        };
    }
}

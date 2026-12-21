// Error definitions for serde-plain (crates.io/serde_plain@1.0.2)
const std = @import("std");

/// Error set returned by plain-text serialization and deserialization operations.
pub err SerdePlainError {
    ImpossibleSerialization,
    ImpossibleDeserialization,
    ParseError,
    InvalidUnit,
    InvalidEnumVariant,
    InvalidChar,
    CustomMessage,
    BufferTooSmall,
    OutOfMemory,
}

/// Discriminant for detailed `Error` values.
pub enum ErrorKind {
    ImpossibleSerialization,
    ImpossibleDeserialization,
    Parse,
    Custom,
}

pub const PlainError = Error;

/// Detailed error mirroring `serde_plain::Error`.
pub struct Error {
    kind: ErrorKind,
    type_name: []const u8,
    detail: []const u8,
    owned_detail: bool,

    pub static fn impossibleSerialization(ty: []const u8): Error {
        return Error {
            kind: ErrorKind.ImpossibleSerialization,
            type_name: ty,
            detail: "",
            owned_detail: false,
        };
    }

    pub static fn impossibleDeserialization(ty: []const u8): Error {
        return Error {
            kind: ErrorKind.ImpossibleDeserialization,
            type_name: ty,
            detail: "",
            owned_detail: false,
        };
    }

    pub static fn parse(ty: []const u8, msg: []const u8): Error {
        return Error {
            kind: ErrorKind.Parse,
            type_name: ty,
            detail: msg,
            owned_detail: false,
        };
    }

    pub static fn parseOwned(alloc: std.mem.Allocator, ty: []const u8, msg: []const u8): std.mem.Allocator.Error!Error {
        const duped = try unsafe { alloc.dupe(u8, msg) };
        return Error {
            kind: ErrorKind.Parse,
            type_name: ty,
            detail: duped,
            owned_detail: true,
        };
    }

    pub static fn custom(msg: []const u8): Error {
        return Error {
            kind: ErrorKind.Custom,
            type_name: "",
            detail: msg,
            owned_detail: false,
        };
    }

    pub static fn customOwned(alloc: std.mem.Allocator, msg: []const u8): std.mem.Allocator.Error!Error {
        const duped = try unsafe { alloc.dupe(u8, msg) };
        return Error {
            kind: ErrorKind.Custom,
            type_name: "",
            detail: duped,
            owned_detail: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_detail && _.detail.len > 0) {
            unsafe { alloc.free(_.detail); }
            _.detail = "";
            _.owned_detail = false;
        }
    }

    /// Formats the error message matching Rust `fmt::Display for serde_plain::Error`.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            ErrorKind.ImpossibleSerialization => std.fmt.allocPrint(
                alloc,
                "cannot serialize non primitive type {s}",
                .{_.type_name},
            ),
            ErrorKind.ImpossibleDeserialization => std.fmt.allocPrint(
                alloc,
                "cannot deserialize to non primitive type {s}",
                .{_.type_name},
            ),
            ErrorKind.Parse => std.fmt.allocPrint(
                alloc,
                "cannot parse {s}: {s}",
                .{ _.type_name, _.detail },
            ),
            ErrorKind.Custom => unsafe { alloc.dupe(u8, _.detail) },
        };
    }

    pub fn isImpossibleSerialization(): bool {
        return _.kind == ErrorKind.ImpossibleSerialization;
    }

    pub fn isImpossibleDeserialization(): bool {
        return _.kind == ErrorKind.ImpossibleDeserialization;
    }

    pub fn isParse(): bool {
        return _.kind == ErrorKind.Parse;
    }

    pub fn isCustom(): bool {
        return _.kind == ErrorKind.Custom;
    }

    pub fn toErrorCode(): SerdePlainError {
        return switch (_.kind) {
            ErrorKind.ImpossibleSerialization => SerdePlainError.ImpossibleSerialization,
            ErrorKind.ImpossibleDeserialization => SerdePlainError.ImpossibleDeserialization,
            ErrorKind.Parse => SerdePlainError.ParseError,
            ErrorKind.Custom => SerdePlainError.CustomMessage,
        };
    }
}

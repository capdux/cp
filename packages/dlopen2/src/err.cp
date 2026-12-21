// Error types and diagnostic helpers mirroring `dlopen2/src/err.rs`.

const std = @import("std");

pub const DlopenError = error{
    NullCharacter,
    OpeningLibraryError,
    SymbolGettingError,
    NullSymbol,
    AddrNotMatchingDll,
    InvalidSymbolSize,
    LibraryAlreadyClosed,
    SymbolNotBound,
    OutOfMemory,
};

pub enum ErrorKind {
    NullCharacter,
    OpeningLibrary,
    SymbolGetting,
    NullSymbol,
    AddrNotMatchingDll,
}

pub struct ErrorDetail {
    pub kind: ErrorKind,
    pub message: []u8,

    pub static fn init(allocator: std.mem.Allocator, kind: ErrorKind, msg: []const u8): !ErrorDetail {
        return .{ .kind = kind, .message = try unsafe { allocator.dupe(u8, msg) } };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
    }

    pub fn formatDisplay(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .NullCharacter => unsafe { allocator.dupe(u8, "String had a null character") },
            .OpeningLibrary => std.fmt.allocPrint(allocator, "Could not open library: {s}", .{_.message}),
            .SymbolGetting => std.fmt.allocPrint(allocator, "Could not obtain symbol from the library: {s}", .{_.message}),
            .NullSymbol => unsafe { allocator.dupe(u8, "The symbol is NULL") },
            .AddrNotMatchingDll => unsafe { allocator.dupe(u8, "Address does not match any dynamic link library") },
        };
    }

    pub fn toError(): DlopenError {
        return switch (_.kind) {
            .NullCharacter => DlopenError.NullCharacter,
            .OpeningLibrary => DlopenError.OpeningLibraryError,
            .SymbolGetting => DlopenError.SymbolGettingError,
            .NullSymbol => DlopenError.NullSymbol,
            .AddrNotMatchingDll => DlopenError.AddrNotMatchingDll,
        };
    }
}

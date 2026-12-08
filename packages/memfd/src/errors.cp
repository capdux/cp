// Error handling for Linux memfd operations.
const std = @import("std");

pub const MemfdError = error{
    CreateFailed,
    AddSealsFailed,
    GetSealsFailed,
    NotMemfd,
    UnsupportedPlatform,
    InvalidName,
    IoFailed,
    OutOfMemory,
};

pub const ErrorKind = enum {
    create,
    add_seals,
    get_seals,
};

pub struct ErrorInfo {
    pub kind: ErrorKind,
    pub errno: i32,

    pub static fn init(kind: ErrorKind, errno: i32): ErrorInfo {
        return ErrorInfo{ .kind = kind, .errno = errno };
    }

    pub fn message(): []const u8 {
        return switch (_.kind) {
            .create => "cannot create a memfd",
            .add_seals => "cannot add seals to the memfd",
            .get_seals => "cannot read seals for a memfd",
        };
    }
}

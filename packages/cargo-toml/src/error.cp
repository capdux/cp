// Error types for cargo-toml (1:1 port of crates.io/cargo_toml@1.0.1 src/error.rs)

const std = @import("std");

/// Error set returned by cargo-toml parsing, workspace inheritance, and filesystem operations.
pub err CargoTomlError {
    Parse,
    Io,
    Workspace,
    InheritedUnknownValue,
    WorkspaceIntegrity,
    InvalidUtf8,
    InvalidField,
    NotFound,
    Unsupported,
    OutOfMemory,
    Other,
}

/// Discriminant matching upstream `cargo_toml::Error` variants.
pub enum ErrorKind {
    Parse,
    Io,
    Workspace,
    InheritedUnknownValue,
    WorkspaceIntegrity,
    Other,
}

/// Structured error value carrying kind, diagnostic message, and optional manifest path.
pub struct Error {
    kind: ErrorKind = .Other,
    message: []const u8 = "",
    path: ([]const u8)? = null,
    owned_message: bool = false,
    owned_path: bool = false,

    pub static fn parse(msg: []const u8): Error {
        return Error { kind: .Parse, message: msg };
    }

    pub static fn parseOwned(alloc: std.mem.Allocator, msg: []const u8): !Error {
        return Error { kind: .Parse, message: try unsafe { alloc.dupe(u8, msg) }, owned_message: true };
    }

    pub static fn io(msg: []const u8): Error {
        return Error { kind: .Io, message: msg };
    }

    pub static fn workspace(alloc: std.mem.Allocator, msg: []const u8, ws_path: ([]const u8)?): !Error {
        const msg_dup = try unsafe { alloc.dupe(u8, msg) };
        errdefer { unsafe { alloc.free(msg_dup); } }
        let path_dup: ([]const u8)? = null;
        if (p := ws_path) { path_dup = try unsafe { alloc.dupe(u8, p) }; }
        return Error {
            kind: .Workspace,
            message: msg_dup,
            path: path_dup,
            owned_message: true,
            owned_path: path_dup != null,
        };
    }

    pub static fn inheritedUnknownValue(): Error {
        return Error { kind: .InheritedUnknownValue, message: "value from workspace hasn't been set" };
    }

    pub static fn workspaceIntegrity(msg: []const u8): Error {
        return Error { kind: .WorkspaceIntegrity, message: msg };
    }

    pub static fn other(msg: []const u8): Error {
        return Error { kind: .Other, message: msg };
    }

    pub fn toErrorCode(): CargoTomlError {
        return switch (_.kind) {
            .Parse => CargoTomlError.Parse,
            .Io => CargoTomlError.Io,
            .Workspace => CargoTomlError.Workspace,
            .InheritedUnknownValue => CargoTomlError.InheritedUnknownValue,
            .WorkspaceIntegrity => CargoTomlError.WorkspaceIntegrity,
            .Other => CargoTomlError.Other,
        };
    }

    pub fn formatTo(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Parse | .Io | .Other | .WorkspaceIntegrity => try unsafe { alloc.dupe(u8, _.message) },
            .InheritedUnknownValue => try unsafe { alloc.dupe(u8, "value from workspace hasn't been set") },
            .Workspace => {
                if (p := _.path) {
                    return try std.fmt.allocPrint(alloc, "can't load root workspace at {s}: {s}", .{ p, _.message });
                }
                return try std.fmt.allocPrint(alloc, "can't load root workspace: {s}", .{ _.message });
            },
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !Error {
        const msg_dup = try unsafe { alloc.dupe(u8, _.message) };
        errdefer { unsafe { alloc.free(msg_dup); } }
        let path_dup: ([]const u8)? = null;
        if (p := _.path) { path_dup = try unsafe { alloc.dupe(u8, p) }; }
        return Error {
            kind: _.kind,
            message: msg_dup,
            path: path_dup,
            owned_message: true,
            owned_path: path_dup != null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_message && _.message.len > 0) unsafe { alloc.free(_.message); }
        if (_.owned_path) {
            if (p := _.path) {
                if (p.len > 0) unsafe { alloc.free(p); }
            }
        }
        _.message = "";
        _.path = null;
        _.owned_message = false;
        _.owned_path = false;
    }
}

/// Alias for `Error` to avoid collisions with built-in `Error` identifiers.
pub type CargoError = Error;

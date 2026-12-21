// error-chain/src/example_generated.cp — Port of upstream example_generated.rs and mock helpers
const std = @import("std");
import { ChainError } from "./chain.cp";
import { ErrorChainDef } from "./registry.cp";

/// Build the upstream `example_generated::inner` schema.
pub fn buildInnerExampleDef(alloc: std.mem.Allocator): !ErrorChainDef {
    let def = try ErrorChainDef.init(alloc);
    errdefer def.deinit(alloc);
    * = try def.addCustomError(
        alloc,
        "InnerFailure",
        "inner failure",
        "inner failure: {}",
    );
    return def;
}

/// Build the upstream `example_generated` outer schema demonstrating `links`, `foreign_links`,
/// and custom `errors` (including `InvalidToolchainName` and `HttpStatus`).
pub fn buildOuterExampleDef(alloc: std.mem.Allocator): !ErrorChainDef {
    let def = try ErrorChainDef.init(alloc);
    errdefer def.deinit(alloc);
    try def.addChainLink(alloc, "Inner", "inner::Error", "inner::ErrorKind");
    try def.addForeignLink(alloc, "Io", "::std::io::Error");
    try def.addForeignLink(alloc, "Fmt", "::std::fmt::Error");
    * = try def.addCustomError(
        alloc,
        "InvalidToolchainName",
        "invalid toolchain name",
        "invalid toolchain name: '{}'",
    );
    * = try def.addCustomError(
        alloc,
        "HttpStatus",
        "unexpected HTTP status",
        "unexpected HTTP status: {}",
    );
    return def;
}

/// Convenience mock error constructors mirroring `error_chain::mock`.
pub struct MockError {
    pub static fn ioNotFound(alloc: std.mem.Allocator, path: []const u8): !ChainError {
        const msg = try std.fmt.allocPrint(alloc, "entity not found: {s}", .{path});
        defer { unsafe { alloc.free(msg); } }
        return ChainError.fromForeign(alloc, "Io", "std::io::Error", msg, 2);
    }

    pub static fn ioPermissionDenied(alloc: std.mem.Allocator, path: []const u8): !ChainError {
        const msg = try std.fmt.allocPrint(alloc, "permission denied: {s}", .{path});
        defer { unsafe { alloc.free(msg); } }
        return ChainError.fromForeign(alloc, "Io", "std::io::Error", msg, 13);
    }

    pub static fn chainedPipeline(alloc: std.mem.Allocator): !ChainError {
        let e = try MockError.ioNotFound(alloc, "/etc/app.conf");
        errdefer e.deinit(alloc);
        try e.chainMsg(alloc, "failed to load configuration file");
        try e.chainMsg(alloc, "service startup aborted");
        return e;
    }
}

// Convenience error types for `fern` initialization.
// Ported from Rust `fern` v0.7.1 (`src/errors.rs`).

const std = @import("std");
import { SetLoggerError } from "./log_types";

/// Unified error set combining I/O failures and global logger registration errors.
pub error FernError {
    IoError,
    LoggerAlreadySet,
    InvalidFormat,
    InvalidPath,
    OutOfMemory,
}

/// Kind tag for `InitError`, mirroring upstream `fern::InitError` enum.
pub enum InitErrorKind: u8 {
    /// An I/O error occurred (for example while opening a log file).
    io,
    /// The global logger was already initialized when trying to call `apply()`.
    set_logger,
}

/// Convenience error value combining possible errors which could occur while
/// initializing logging (`io` error or `SetLoggerError`).
///
/// Mirrors Rust `fern::InitError`.
pub struct InitError {
    kind: InitErrorKind,
    detail: []const u8,

    /// Construct an `InitError` representing an I/O failure.
    pub static fn fromIo(detail: []const u8): InitError {
        return InitError {
            kind: .io,
            detail: detail,
        };
    }

    /// Construct an `InitError` from a `SetLoggerError`.
    pub static fn fromSetLogger(_err: SetLoggerError): InitError {
        * = _err;
        return InitError {
            kind: .set_logger,
            detail: "attempted to set a logger after the logging system was already initialized",
        };
    }

    /// Returns `true` if this error originated from an I/O operation.
    pub fn isIo(): bool {
        return _.kind == .io;
    }

    /// Returns `true` if this error originated from `SetLoggerError`.
    pub fn isSetLogger(): bool {
        return _.kind == .set_logger;
    }

    /// Return a short static description matching upstream `error::Error::description`.
    pub fn description(): []const u8 {
        switch (_.kind) {
            .io => return "IO error while initializing logging",
            .set_logger => return "logging system already initialized with different logger",
        }
    }

    /// Return the underlying detail string.
    pub fn detailMessage(): []const u8 {
        return _.detail;
    }

    /// Format this `InitError` into `buf` matching upstream `fmt::Display`.
    pub fn formatDisplay(buf: []u8): ![]const u8 {
        switch (_.kind) {
            .io => return std.fmt.bufPrint(buf, "IO Error initializing logger: {s}", .{_.detail}),
            .set_logger => return std.fmt.bufPrint(buf, "logging initialization failed: {s}", .{_.detail}),
        }
    }

    /// Allocate and format this `InitError` as an owned string.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        switch (_.kind) {
            .io => return std.fmt.allocPrint(alloc, "IO Error initializing logger: {s}", .{_.detail}),
            .set_logger => return std.fmt.allocPrint(alloc, "logging initialization failed: {s}", .{_.detail}),
        }
    }

    /// Map this `InitError` into the `FernError` error set.
    pub fn toError(): FernError {
        switch (_.kind) {
            .io => return FernError.IoError,
            .set_logger => return FernError.LoggerAlreadySet,
        }
    }
}

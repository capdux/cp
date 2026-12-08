// Fallback implementation for unsupported operating systems.
const std = @import("std");
import { Svma, Avma, Bias, IterationControl, SharedLibraryId } from "./types.cp";

/// A placeholder segment for unsupported platforms (never instantiated).
pub const UnsupportedSegment = struct {
    name_str: []const u8,
    svma: usize,
    seg_len: usize,

    pub fn name(): []const u8 {
        return _.name_str;
    }

    pub fn isCode(): bool {
        return false;
    }

    pub fn isLoad(): bool {
        return _.isCode();
    }

    pub fn statedVirtualMemoryAddress(): Svma {
        return Svma.from(_.svma);
    }

    pub fn len(): usize {
        return _.seg_len;
    }

    pub fn actualVirtualMemoryAddress(shlib: *const UnsupportedSharedLibrary): Avma {
        return _.statedVirtualMemoryAddress().addBias(shlib.virtualMemoryBias());
    }

    pub fn containsSvma(address: Svma): bool {
        const start = _.svma;
        const end = start +% _.seg_len;
        return start <= address.value and address.value < end;
    }

    pub fn containsAvma(shlib: *const UnsupportedSharedLibrary, address: Avma): bool {
        const start = _.actualVirtualMemoryAddress(shlib).value;
        const end = start +% _.seg_len;
        return start <= address.value and address.value < end;
    }
};

/// An empty segment iterator for unsupported platforms.
pub const UnsupportedSegmentIter = struct {
    pub fn next(*_): UnsupportedSegment? {
        return null;
    }
};

/// A placeholder shared library for unsupported platforms.
pub const UnsupportedSharedLibrary = struct {
    lib_name: []const u8,

    pub fn name(): []const u8 {
        return _.lib_name;
    }

    pub fn debugName(): ([]const u8)? {
        return null;
    }

    pub fn id(): SharedLibraryId? {
        return null;
    }

    pub fn debugId(): SharedLibraryId? {
        return _.id();
    }

    pub fn segments(): UnsupportedSegmentIter {
        return UnsupportedSegmentIter {};
    }

    pub fn virtualMemoryBias(): Bias {
        return Bias.default();
    }

    pub fn actualLoadAddr(): Avma {
        return Avma.from(std.math.maxInt(usize));
    }

    pub fn statedLoadAddr(): Svma {
        return Svma.from(std.math.maxInt(usize));
    }

    pub fn len(): usize {
        return 0;
    }

    pub fn avmaToSvma(address: Avma): Svma {
        return address.subBias(_.virtualMemoryBias());
    }

    /// Invokes callback for each shared library (no-op on unsupported platforms).
    pub static fn each(comptime Context: type, ctx: *Context, callback: fn (*Context, *const UnsupportedSharedLibrary) IterationControl) {
        * = ctx;
        * = callback;
    }
};

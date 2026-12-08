// Argument extraction and validation helpers for filters, tests, functions, and macros.
// Ported from `minijinja@3.1.0/src/value/argtypes.rs`.

const std = @import("std");
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ValueKind, MapEntry } from "./value_core.cp";
import { Kwargs } from "./value_containers.cp";

/// Represents split positional arguments and optional trailing `Kwargs` from a call site.
pub struct SplitArgs {
    positional: []const Value = &.{},
    kwargs: Kwargs = Kwargs.empty(),

    /// Splits a raw argument slice into positional args + trailing `Kwargs` (if last arg is kwargs).
    pub static fn fromSlice(args: []const Value): SplitArgs {
        if (args.len > 0 && args[args.len - 1].isKwargs()) {
            return SplitArgs{
                positional: args[0 .. args.len - 1],
                kwargs: Kwargs.fromValue(args[args.len - 1]),
            };
        }
        return SplitArgs{
            positional: args,
            kwargs: Kwargs.empty(),
        };
    }

    /// Returns the number of positional arguments.
    pub fn posLen(): usize {
        return _.positional.len;
    }

    /// Returns the positional argument at `idx`, or `null` if out of bounds.
    pub fn posAt(idx: usize): Value? {
        if (idx >= _.positional.len) return null;
        return _.positional[idx];
    }

    /// Returns `true` if there are no positional or keyword arguments.
    pub fn isEmpty(): bool {
        return _.positional.len == 0 && _.kwargs.isEmpty();
    }

    /// Validates that positional argument count is at most `max_pos`.
    pub fn expectMaxPos(max_pos: usize): MjError? {
        if (_.positional.len > max_pos) {
            return MjError.tooManyArguments("too many positional arguments");
        }
        return null;
    }

    /// Validates that positional argument count is at least `min_pos`.
    pub fn expectMinPos(min_pos: usize): MjError? {
        if (_.positional.len < min_pos) {
            return MjError.missingArgument("missing required positional argument");
        }
        return null;
    }

    /// Validates that positional argument count is within `[min_pos, max_pos]`.
    pub fn expectPosRange(min_pos: usize, max_pos: usize): MjError? {
        if (_.positional.len < min_pos) {
            return MjError.missingArgument("missing required positional argument");
        }
        if (_.positional.len > max_pos) {
            return MjError.tooManyArguments("too many positional arguments");
        }
        return null;
    }

    /// Extracts positional arg `idx` as a string, or falls back to `kw_name` in kwargs.
    pub fn getStrArg(*_, idx: usize, kw_name: ([]const u8)?): ([]const u8)? {
        if (idx < _.positional.len) {
            return _.positional[idx].asStr();
        }
        if (kn := kw_name) {
            return _.kwargs.getStr(kn);
        }
        return null;
    }

    /// Extracts positional arg `idx` as a bool, or falls back to `kw_name` in kwargs.
    pub fn getBoolArg(*_, idx: usize, kw_name: ([]const u8)?): bool? {
        if (idx < _.positional.len) {
            const v = _.positional[idx];
            if (b := v.asBool()) return b;
            return v.isTrue();
        }
        if (kn := kw_name) {
            return _.kwargs.getBool(kn);
        }
        return null;
    }

    /// Extracts positional arg `idx` as an `i64`, or falls back to `kw_name` in kwargs.
    pub fn getI64Arg(*_, idx: usize, kw_name: ([]const u8)?): i64? {
        if (idx < _.positional.len) {
            return _.positional[idx].asI64();
        }
        if (kn := kw_name) {
            return _.kwargs.getI64(kn);
        }
        return null;
    }

    /// Extracts positional arg `idx` as a `usize`, or falls back to `kw_name` in kwargs.
    pub fn getUsizeArg(*_, idx: usize, kw_name: ([]const u8)?): usize? {
        if (idx < _.positional.len) {
            return _.positional[idx].asUsize();
        }
        if (kn := kw_name) {
            return _.kwargs.getUsize(kn);
        }
        return null;
    }

    /// Extracts positional arg `idx` as a `Value`, or falls back to `kw_name` in kwargs.
    pub fn getValueArg(*_, idx: usize, kw_name: ([]const u8)?): Value? {
        if (idx < _.positional.len) {
            return _.positional[idx];
        }
        if (kn := kw_name) {
            return _.kwargs.get(kn);
        }
        return null;
    }

    /// Verifies all keyword arguments were consumed.
    pub fn assertNoExtraKwargs(alloc: std.mem.Allocator): MjError? {
        return _.kwargs.assertAllUsed(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.kwargs.deinit(alloc);
    }
}

/// Extracts a required string from `val`, returning `InvalidOperation` if not a string.
pub fn requireStr(val: Value): Result([]const u8) {
    if (s := val.asStr()) {
        return Result([]const u8){ .Ok = s };
    }
    return Result([]const u8){ .Err = MjError.invalidOperation("expected string argument") };
}

/// Extracts a required `i64` from `val`, returning `InvalidOperation` if not an integer.
pub fn requireI64(val: Value): Result(i64) {
    if (n := val.asI64()) {
        return Result(i64){ .Ok = n };
    }
    return Result(i64){ .Err = MjError.invalidOperation("expected integer argument") };
}

/// Extracts a required `usize` from `val`, returning `InvalidOperation` if negative or non-integer.
pub fn requireUsize(val: Value): Result(usize) {
    if (n := val.asUsize()) {
        return Result(usize){ .Ok = n };
    }
    return Result(usize){ .Err = MjError.invalidOperation("expected non-negative integer argument") };
}

/// Extracts a required `f64` from `val`, returning `InvalidOperation` if non-numeric.
pub fn requireF64(val: Value): Result(f64) {
    if (f := val.asF64()) {
        return Result(f64){ .Ok = f };
    }
    return Result(f64){ .Err = MjError.invalidOperation("expected numeric argument") };
}

/// Extracts a required `bool` from `val`.
pub fn requireBool(val: Value): Result(bool) {
    if (b := val.asBool()) {
        return Result(bool){ .Ok = b };
    }
    return Result(bool){ .Err = MjError.invalidOperation("expected boolean argument") };
}

/// Extracts a required sequence slice from `val`.
pub fn requireSeq(val: Value): Result([]const Value) {
    if (s := val.asSeqSlice()) {
        return Result([]const Value){ .Ok = s };
    }
    return Result([]const Value){ .Err = MjError.invalidOperation("expected sequence argument") };
}

/// Extracts a required map entries slice from `val`.
pub fn requireMap(val: Value): Result([]const MapEntry) {
    if (m := val.asMapEntries()) {
        return Result([]const MapEntry){ .Ok = m };
    }
    return Result([]const MapEntry){ .Err = MjError.invalidOperation("expected map argument") };
}

/// Checks that `args.len` is exactly `expected`.
pub fn checkExactArgs(args: []const Value, expected: usize): MjError? {
    if (args.len < expected) {
        return MjError.missingArgument("missing required argument");
    }
    if (args.len > expected) {
        return MjError.tooManyArguments("too many arguments");
    }
    return null;
}

/// Checks that `args.len` is within `[min_n, max_n]`.
pub fn checkArgRange(args: []const Value, min_n: usize, max_n: usize): MjError? {
    if (args.len < min_n) {
        return MjError.missingArgument("missing required argument");
    }
    if (args.len > max_n) {
        return MjError.tooManyArguments("too many arguments");
    }
    return null;
}

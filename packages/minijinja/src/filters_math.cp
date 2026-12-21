// Mathematical and statistical filters for MiniJinja templates:
// `floor`, `ceil`, `sqrt`, `mean`, `median`, `variance`, `stddev`, `product`,
// `cumsum`, `percentile`, `format_percent`, `format_currency`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { MjError, ErrorKind, Result } from "./error.cp";
import { Value, SeqData } from "./value/value_core.cp";
import { SplitArgs } from "./value/value_argtypes.cp";
import { PrintfSpec, appendFloatFixed } from "./formatting.cp";

/// Floor of a number (`floor`).
pub fn filterFloor(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("floor takes no arguments") };
    const f = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("floor requires a number") };
    return Result(Value){ .Ok = Value.fromI64(@intFromFloat(@floor(f))) };
}

/// Ceiling of a number (`ceil`).
pub fn filterCeil(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("ceil takes no arguments") };
    const f = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("ceil requires a number") };
    return Result(Value){ .Ok = Value.fromI64(@intFromFloat(@ceil(f))) };
}

/// Square root of a non-negative number (`sqrt`).
pub fn filterSqrt(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("sqrt takes no arguments") };
    const f = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("sqrt requires a number") };
    if (f < 0.0) return Result(Value){ .Err = MjError.invalidOperation("sqrt of negative number") };
    return Result(Value){ .Ok = Value.fromF64(@sqrt(f)) };
}

/// Extracts numeric values from a sequence `Value` into an owned `f64` list.
fn extractNumbers(alloc: std.mem.Allocator, val: Value): Result([]f64) {
    const items = val.asSeqSlice() ?? return Result([]f64){ .Err = MjError.invalidOperation("expected sequence of numbers") };
    let out = unsafe { alloc.alloc(f64, items.len) } catch return Result([]f64){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const f_opt = items[i].asF64();
        if (f_opt == null) {
            unsafe { alloc.free(out); }
            return Result([]f64){ .Err = MjError.invalidOperation("non-numeric element in sequence") };
        }
        out[i] = f_opt.?;
    }
    return Result([]f64){ .Ok = out };
}

/// Arithmetic mean of a sequence of numbers (`mean`).
pub fn filterMean(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("mean takes no arguments") };
    const nums_res = extractNumbers(alloc, val);
    if (nums_res.isErr()) return Result(Value){ .Err = nums_res.unwrapErr() };
    const nums = nums_res.unwrap();
    defer { unsafe { alloc.free(nums); } }
    if (nums.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };

    let total: f64 = 0.0;
    let i: usize = 0;
    while (i < nums.len) : (i += 1) total += nums[i];
    const denom: f64 = @floatFromInt(nums.len);
    return Result(Value){ .Ok = Value.fromF64(total / denom) };
}

/// Median of a sequence of numbers (`median`).
pub fn filterMedian(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("median takes no arguments") };
    const nums_res = extractNumbers(alloc, val);
    if (nums_res.isErr()) return Result(Value){ .Err = nums_res.unwrapErr() };
    let nums = nums_res.unwrap();
    defer { unsafe { alloc.free(nums); } }
    if (nums.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };

    sortF64InPlace(nums);
    const mid = nums.len / 2;
    if (nums.len % 2 == 1) {
        return Result(Value){ .Ok = Value.fromF64(nums[mid]) };
    }
    return Result(Value){ .Ok = Value.fromF64((nums[mid - 1] + nums[mid]) / 2.0) };
}

/// Population variance of a sequence of numbers (`variance`).
pub fn filterVariance(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("variance takes no arguments") };
    const nums_res = extractNumbers(alloc, val);
    if (nums_res.isErr()) return Result(Value){ .Err = nums_res.unwrapErr() };
    const nums = nums_res.unwrap();
    defer { unsafe { alloc.free(nums); } }
    if (nums.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };

    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < nums.len) : (i += 1) sum += nums[i];
    const n: f64 = @floatFromInt(nums.len);
    const mu = sum / n;

    let sq_diff: f64 = 0.0;
    let j: usize = 0;
    while (j < nums.len) : (j += 1) {
        const d = nums[j] - mu;
        sq_diff += d * d;
    }
    return Result(Value){ .Ok = Value.fromF64(sq_diff / n) };
}

/// Population standard deviation of a sequence of numbers (`stddev`).
pub fn filterStddev(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    const v_res = filterVariance(alloc, val, args);
    if (v_res.isErr()) return v_res;
    const v = v_res.unwrap();
    if (v.isUndefined()) return Result(Value){ .Ok = v };
    return Result(Value){ .Ok = Value.fromF64(@sqrt(v.asF64() ?? 0.0)) };
}

/// Product of a sequence of numbers (`product`).
pub fn filterProduct(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("product takes no arguments") };
    const nums_res = extractNumbers(alloc, val);
    if (nums_res.isErr()) return Result(Value){ .Err = nums_res.unwrapErr() };
    const nums = nums_res.unwrap();
    defer { unsafe { alloc.free(nums); } }

    let acc: f64 = 1.0;
    let i: usize = 0;
    while (i < nums.len) : (i += 1) acc *= nums[i];
    return Result(Value){ .Ok = Value.fromF64(acc) };
}

/// Cumulative sum of a sequence of numbers (`cumsum`).
pub fn filterCumsum(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("cumsum takes no arguments") };
    const nums_res = extractNumbers(alloc, val);
    if (nums_res.isErr()) return Result(Value){ .Err = nums_res.unwrapErr() };
    const nums = nums_res.unwrap();
    defer { unsafe { alloc.free(nums); } }

    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let running: f64 = 0.0;
    let i: usize = 0;
    while (i < nums.len) : (i += 1) {
        running += nums[i];
        unsafe {
            seq.push(alloc, Value.fromF64(running)) catch {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Linearly interpolated percentile `p` (`0..=100`) of a sequence of numbers (`percentile(p)`).
pub fn filterPercentile(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len != 1) return Result(Value){ .Err = MjError.missingArgument("percentile requires p argument (0..100)") };
    const p = args[0].asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("percentile p must be a number") };
    if (p < 0.0 || p > 100.0) return Result(Value){ .Err = MjError.invalidOperation("percentile p must be in [0, 100]") };

    const nums_res = extractNumbers(alloc, val);
    if (nums_res.isErr()) return Result(Value){ .Err = nums_res.unwrapErr() };
    let nums = nums_res.unwrap();
    defer { unsafe { alloc.free(nums); } }
    if (nums.len == 0) return Result(Value){ .Ok = Value.undefinedVal() };
    if (nums.len == 1) return Result(Value){ .Ok = Value.fromF64(nums[0]) };

    sortF64InPlace(nums);
    const max_idx: f64 = @floatFromInt(nums.len - 1);
    const rank = (p / 100.0) * max_idx;
    const lo: usize = @intFromFloat(@floor(rank));
    const hi: usize = @intFromFloat(@ceil(rank));
    const frac = rank - @floor(rank);
    const interp = nums[lo] + (nums[hi] - nums[lo]) * frac;
    return Result(Value){ .Ok = Value.fromF64(interp) };
}

/// Formats a ratio `0.1234` as a percentage string (`"12.3%"`, `format_percent(decimals=1)`).
pub fn filterFormatPercent(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const decimals = sa.getUsizeArg(0, "decimals") ?? 1;
    const f = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("format_percent requires a number") };

    let out = OwnedBytes.init(alloc);
    appendFloatFixed(alloc, *out, f * 100.0, decimals, PrintfSpec{}) catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    out.appendByte('%') catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

/// Formats a number as currency (`"$1,234.56"`, `format_currency(symbol="$", decimals=2)`).
pub fn filterFormatCurrency(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const symbol = sa.getStrArg(0, "symbol") ?? "$";
    const decimals = sa.getUsizeArg(1, "decimals") ?? 2;
    const f = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("format_currency requires a number") };

    const neg = f < 0.0;
    const mag = if (neg) -f else f;

    let raw = OwnedBytes.init(alloc);
    appendFloatFixed(alloc, *raw, mag, decimals, PrintfSpec{}) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };

    // Split integer and fractional parts
    let dot_pos = raw.items.len;
    let i: usize = 0;
    while (i < raw.items.len) : (i += 1) {
        if (raw.items[i] == '.') {
            dot_pos = i;
            break;
        }
    }
    const int_part = raw.items[0..dot_pos];
    const frac_part = raw.items[dot_pos..];

    let out = OwnedBytes.init(alloc);
    if (neg) out.appendByte('-') catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    out.appendSlice(symbol) catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    let k: usize = 0;
    while (k < int_part.len) : (k += 1) {
        if (k > 0 && (int_part.len - k) % 3 == 0) {
            out.appendByte(',') catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        out.appendByte(int_part[k]) catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    out.appendSlice(frac_part) catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(owned) };
}

fn sortF64InPlace(arr: []f64) {
    let i: usize = 1;
    while (i < arr.len) : (i += 1) {
        const cur = arr[i];
        let j = i;
        while (j > 0 && arr[j - 1] > cur) {
            arr[j] = arr[j - 1];
            j -= 1;
        }
        arr[j] = cur;
    }
}

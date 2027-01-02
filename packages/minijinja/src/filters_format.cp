// Numeric, conversion, formatting filters (`default`/`d`, `abs`, `int`, `float`, `round`,
// `bool`, `pprint`, `tojson`, `filesizeformat`), higher-order filters (`map`, `select`,
// `reject`, `selectattr`, `rejectattr`), `FilterRegistry`, and unified built-in filter dispatch.
// Ported from `minijinja@3.1.0/src/filters.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "./error.cp";
import { parseIntLiteral, parseFloatLiteral } from "./utils.cp";
import { Value, ValueKind, NumberKind, SeqData } from "./value/value_core.cp";
import { SplitArgs } from "./value/value_argtypes.cp";
import { valueToJsonAlloc, JsonSerializeOptions } from "./value/value_serde.cp";
import { pprintValueAlloc } from "./formatting.cp";
import {
    filterLower,
    filterUpper,
    filterTitle,
    filterCapitalize,
    filterTrim,
    filterReplace,
    filterSplit,
    filterLines,
    filterIndent,
    filterUrlencode,
    filterEscape,
    filterSafe,
    filterString,
    filterFormat,
    filterTruncate,
    filterCenter,
    filterStriptags,
} from "./filters_str.cp";
import {
    filterLength,
    filterReverse,
    filterFirst,
    filterLast,
    filterJoin,
    filterList,
    filterItems,
    filterSort,
    filterDictsort,
    filterUnique,
    filterAttr,
    filterBatch,
    filterSlice,
    filterMin,
    filterMax,
    filterSum,
    filterChain,
    filterZip,
    filterGroupby,
    filterMapAttr,
    filterSelectTruthy,
    lookupAttrPath,
} from "./filters_coll.cp";
import { performBuiltinTest } from "./tests.cp";
import {
    filterWordwrap,
    filterWordcount,
    filterXmlattr,
    filterPluralize,
    filterLstrip,
    filterRstrip,
    filterPadLeft,
    filterPadRight,
    filterEscapeJs,
    filterEscapeCsv,
    filterSlugify,
    filterFlatten,
    filterTake,
    filterSkip,
    filterEnumerate,
    filterPick,
    filterOmit,
    filterClamp,
    filterRadixFormat,
} from "./filters_extended.cp";
import {
    filterDatetimeFormat,
    filterDateFormat,
    filterTimeFormat,
} from "./filters_datetime.cp";
import {
    filterFloor,
    filterCeil,
    filterSqrt,
    filterMean,
    filterMedian,
    filterVariance,
    filterStddev,
    filterProduct,
    filterCumsum,
    filterPercentile,
    filterFormatPercent,
    filterFormatCurrency,
} from "./filters_math.cp";

/// Custom filter callback signature (`fn(alloc, val, args) -> Result(Value)`).
pub type CustomFilterFn = *const fn (alloc: std.mem.Allocator, val: Value, args: []const Value) Result(Value);

/// Registered custom filter entry.
pub struct CustomFilterEntry {
    name: []const u8 = "",
    func: CustomFilterFn,
}

/// Registry holding user-defined custom filters registered on an `Environment`.
pub struct FilterRegistry {
    entries: ManagedVec<CustomFilterEntry>,

    pub static fn init(): FilterRegistry {
        return FilterRegistry{ entries: ManagedVec<CustomFilterEntry>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): FilterRegistry {
        return FilterRegistry{ entries: ManagedVec<CustomFilterEntry>.init(alloc) };
    }

    pub fn add(*_, alloc: std.mem.Allocator, flt_name: []const u8, func: CustomFilterFn)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, flt_name)) {
                _.entries.items[i].func = func;
                return;
            }
        }
        const dup = unsafe { alloc.dupe(u8, flt_name) }?;
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(CustomFilterEntry{ name: dup, func: func }) catch e => {
            unsafe { alloc.free(dup); }
            return e;
        };
    }

    pub fn get(flt_name: []const u8): CustomFilterFn? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, flt_name)) return _.entries.items[i].func;
        }
        return null;
    }

    pub fn has(flt_name: []const u8): bool {
        return _.get(flt_name) != null;
    }

    pub fn invoke(alloc: std.mem.Allocator, flt_name: []const u8, val: Value, args: []const Value): Result(Value)? {
        if (func := _.get(flt_name)) {
            return func(alloc, val, args);
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            unsafe { alloc.free(_.entries.items[i].name); }
        }
        _.entries.deinit();
    }
}

/// Returns `val` if defined (or truthy when `boolean=true`), else `default_value` (`default` / `d`).
pub fn filterDefault(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(2)) return Result(Value){ .Err = err };

    const default_val = sa.getValueArg(0, "default_value") ?? Value.fromStr("");
    const use_bool = sa.getBoolArg(1, "boolean") ?? false;

    const use_default = if (use_bool) !val.isTrue() else val.isUndefined();
    const chosen = if (use_default) default_val else val;
    const cloned = chosen.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = cloned };
}

/// Returns the absolute value of a number (`abs`).
pub fn filterAbs(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("abs takes no arguments") };
    if (val.kind_val != ValueKind.Number) {
        return Result(Value){ .Err = MjError.invalidOperation("abs requires a number") };
    }
    switch (val.num_kind) {
        .I64 => return Result(Value){ .Ok = Value.fromI64(if (val.i64_val < 0) -val.i64_val else val.i64_val) },
        .U64 => return Result(Value){ .Ok = val },
        .F64 => return Result(Value){ .Ok = Value.fromF64(@abs(val.f64_val)) },
    }
}

/// Converts a value to a 64-bit integer (`int`).
pub fn filterInt(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("int takes no arguments") };
    switch (val.kind_val) {
        .Number => {
            switch (val.num_kind) {
                .I64 => return Result(Value){ .Ok = Value.fromI64(val.i64_val) },
                .U64 => return Result(Value){ .Ok = Value.fromI64(val.u64_val as i64) },
                .F64 => return Result(Value){ .Ok = Value.fromI64(@intFromFloat(val.f64_val)) },
            }
        },
        .Bool => return Result(Value){ .Ok = Value.fromI64(if (val.bool_val) 1 else 0) },
        .String => {
            if (n := parseIntLiteral(val.str_val)) {
                return Result(Value){ .Ok = Value.fromI64(n) };
            }
            if (f := parseFloatLiteral(val.str_val)) {
                return Result(Value){ .Ok = Value.fromI64(@intFromFloat(f)) };
            }
            return Result(Value){ .Err = MjError.invalidOperation("cannot convert string to integer") };
        },
        else => return Result(Value){ .Err = MjError.invalidOperation("cannot convert value to integer") },
    }
}

/// Converts a value to a 64-bit floating-point number (`float`).
pub fn filterFloat(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("float takes no arguments") };
    switch (val.kind_val) {
        .Number => return Result(Value){ .Ok = Value.fromF64(val.asF64() ?? 0.0) },
        .Bool => return Result(Value){ .Ok = Value.fromF64(if (val.bool_val) 1.0 else 0.0) },
        .String => {
            if (f := parseFloatLiteral(val.str_val)) {
                return Result(Value){ .Ok = Value.fromF64(f) };
            }
            return Result(Value){ .Err = MjError.invalidOperation("cannot convert string to float") };
        },
        else => return Result(Value){ .Err = MjError.invalidOperation("cannot convert value to float") },
    }
}

/// Rounds a number (`round(precision=0, method="common")`).
pub fn filterRound(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(2)) return Result(Value){ .Err = err };

    const prec = sa.getI64Arg(0, "precision") ?? 0;
    const method = sa.getStrArg(1, "method") ?? "common";

    const f = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("round requires a number") };
    let factor: f64 = 1.0;
    if (prec > 0) {
        let i: i64 = 0;
        while (i < prec) : (i += 1) factor *= 10.0;
    } else if (prec < 0) {
        let i: i64 = 0;
        while (i < -prec) : (i += 1) factor /= 10.0;
    }

    const scaled = f * factor;
    let rounded: f64 = 0.0;
    if (bytesEq(method, "ceil")) {
        rounded = @ceil(scaled);
    } else if (bytesEq(method, "floor")) {
        rounded = @floor(scaled);
    } else {
        rounded = @round(scaled);
    }
    return Result(Value){ .Ok = Value.fromF64(rounded / factor) };
}

/// Converts a value to boolean using Jinja2 truthiness (`bool`).
pub fn filterBool(val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("bool takes no arguments") };
    return Result(Value){ .Ok = Value.fromBool(val.isTrue()) };
}

/// Pretty-prints a value for debugging (`pprint`).
pub fn filterPprint(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    if (args.len > 0) return Result(Value){ .Err = MjError.tooManyArguments("pprint takes no arguments") };
    const s = pprintValueAlloc(alloc, val) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

/// Serializes a value to HTML-safe JSON and marks it `safe` (`tojson(indent=none)`).
pub fn filterTojson(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(1)) return Result(Value){ .Err = err };

    let indent_spaces: usize = 0;
    if (ind := sa.getValueArg(0, "indent")) {
        if (b := ind.asBool()) {
            indent_spaces = if (b) 2 else 0;
        } else if (n := ind.asUsize()) {
            indent_spaces = n;
        }
    }
    const json_str = valueToJsonAlloc(alloc, val, JsonSerializeOptions{
        indent_spaces: indent_spaces,
        html_safe: true,
        compact: indent_spaces == 0,
    }) catch return Result(Value){ .Err = MjError.new(ErrorKind.BadSerialization, "failed to serialize value to JSON") };
    return Result(Value){ .Ok = Value.fromSafeStrTake(json_str) };
}

/// Formats a byte count as a human-readable file size (`filesizeformat(binary=false)`).
pub fn filterFilesizeformat(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const binary = sa.getBoolArg(0, "binary") ?? false;
    const bytes = val.asF64() ?? return Result(Value){ .Err = MjError.invalidOperation("filesizeformat requires a number") };

    const base: f64 = if (binary) 1024.0 else 1000.0;
    if (bytes < base) {
        const n: i64 = @intFromFloat(bytes);
        const s = std.fmt.allocPrint(alloc, "{d} Byte{s}", .{ n, if (n == 1) "" else "s" }) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(Value){ .Ok = Value.fromStrTake(s) };
    }
    const units_dec: [5][]const u8 = ["kB", "MB", "GB", "TB", "PB"];
    const units_bin: [5][]const u8 = ["KiB", "MiB", "GiB", "TiB", "PiB"];
    let v = bytes / base;
    let idx: usize = 0;
    while (v >= base && idx < 4) : (idx += 1) {
        v /= base;
    }
    const unit = if (binary) units_bin[idx] else units_dec[idx];
    const scaled: i64 = @intFromFloat(@round(v * 10.0));
    const whole = @divTrunc(scaled, 10);
    const frac = @mod(if (scaled < 0) -scaled else scaled, 10);
    const s = std.fmt.allocPrint(alloc, "{d}.{d} {s}", .{ whole, frac, unit }) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(s) };
}

/// Higher-order `map` filter: supports `map(attribute="x", default=...)` or `map("filter_name", args...)`.
pub fn filterMap(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);

    if (attr_name := sa.kwargs.getStr("attribute")) {
        const def_opt = sa.kwargs.get("default");
        return filterMapAttr(alloc, val, attr_name, def_opt);
    }
    if (sa.positional.len == 0) {
        return Result(Value){ .Err = MjError.missingArgument("map requires a filter name or 'attribute' kwarg") };
    }
    const flt_name = sa.positional[0].asStr() ?? return Result(Value){ .Err = MjError.invalidOperation("map filter name must be a string") };
    const extra_args = if (args.len > 1) args[1..] else &.{};

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("map requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const res = applyBuiltinFilter(alloc, flt_name, src[i], extra_args);
        if (res.isErr()) {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return res;
        }
        unsafe {
            seq.push(alloc, res.unwrap()) catch {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Higher-order `select` / `reject` filter applying an optional test to each element.
pub fn filterSelectOrReject(alloc: std.mem.Allocator, val: Value, args: []const Value, invert: bool): Result(Value) {
    if (args.len == 0) {
        return filterSelectTruthy(alloc, val, invert);
    }
    const test_name = args[0].asStr() ?? return Result(Value){ .Err = MjError.invalidOperation("select/reject test name must be a string") };
    const test_args = if (args.len > 1) args[1..] else &.{};

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("select/reject requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const tres = performBuiltinTest(alloc, test_name, src[i], test_args);
        if (tres.isErr()) {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
            return Result(Value){ .Err = tres.unwrapErr() };
        }
        const matched = tres.unwrap();
        const keep = if (invert) !matched else matched;
        if (keep) {
            const c = src[i].clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, c) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Higher-order `selectattr` / `rejectattr` filter testing a named attribute on each element.
pub fn filterSelectOrRejectAttr(alloc: std.mem.Allocator, val: Value, args: []const Value, invert: bool): Result(Value) {
    if (args.len == 0) {
        return Result(Value){ .Err = MjError.missingArgument("selectattr/rejectattr requires an attribute name") };
    }
    const attr_name = args[0].asStr() ?? return Result(Value){ .Err = MjError.invalidOperation("attribute name must be a string") };
    const test_name_opt: ([]const u8)? = if (args.len >= 2) args[1].asStr() else null;
    const test_args = if (args.len > 2) args[2..] else &.{};

    const src = val.asSeqSlice() ?? return Result(Value){ .Err = MjError.invalidOperation("selectattr/rejectattr requires a sequence") };
    const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let attr_val = lookupAttrPath(alloc, src[i], attr_name);
        defer attr_val.deinit(alloc);

        let matched = false;
        if (tname := test_name_opt) {
            const tres = performBuiltinTest(alloc, tname, attr_val, test_args);
            if (tres.isErr()) {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = tres.unwrapErr() };
            }
            matched = tres.unwrap();
        } else {
            matched = attr_val.isTrue();
        }
        const keep = if (invert) !matched else matched;
        if (keep) {
            const c = src[i].clone(alloc) catch {
                unsafe {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                seq.push(alloc, c) catch {
                    seq.deinit(alloc);
                    unsafe { alloc.destroy(seq); }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
    }
    return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
}

/// Returns `true` if `name` is a built-in MiniJinja filter.
pub fn isBuiltinFilterName(name: []const u8): bool {
    return bytesEq(name, "lower") ||
        bytesEq(name, "upper") ||
        bytesEq(name, "title") ||
        bytesEq(name, "capitalize") ||
        bytesEq(name, "trim") ||
        bytesEq(name, "replace") ||
        bytesEq(name, "split") ||
        bytesEq(name, "lines") ||
        bytesEq(name, "indent") ||
        bytesEq(name, "urlencode") ||
        bytesEq(name, "escape") ||
        bytesEq(name, "e") ||
        bytesEq(name, "safe") ||
        bytesEq(name, "string") ||
        bytesEq(name, "format") ||
        bytesEq(name, "truncate") ||
        bytesEq(name, "center") ||
        bytesEq(name, "striptags") ||
        bytesEq(name, "filesizeformat") ||
        bytesEq(name, "length") ||
        bytesEq(name, "count") ||
        bytesEq(name, "reverse") ||
        bytesEq(name, "sort") ||
        bytesEq(name, "unique") ||
        bytesEq(name, "first") ||
        bytesEq(name, "last") ||
        bytesEq(name, "join") ||
        bytesEq(name, "list") ||
        bytesEq(name, "items") ||
        bytesEq(name, "dictsort") ||
        bytesEq(name, "attr") ||
        bytesEq(name, "batch") ||
        bytesEq(name, "slice") ||
        bytesEq(name, "groupby") ||
        bytesEq(name, "min") ||
        bytesEq(name, "max") ||
        bytesEq(name, "sum") ||
        bytesEq(name, "chain") ||
        bytesEq(name, "zip") ||
        bytesEq(name, "map") ||
        bytesEq(name, "select") ||
        bytesEq(name, "reject") ||
        bytesEq(name, "selectattr") ||
        bytesEq(name, "rejectattr") ||
        bytesEq(name, "default") ||
        bytesEq(name, "d") ||
        bytesEq(name, "abs") ||
        bytesEq(name, "int") ||
        bytesEq(name, "float") ||
        bytesEq(name, "round") ||
        bytesEq(name, "bool") ||
        bytesEq(name, "pprint") ||
        bytesEq(name, "tojson") ||
        bytesEq(name, "wordwrap") ||
        bytesEq(name, "wordcount") ||
        bytesEq(name, "xmlattr") ||
        bytesEq(name, "pluralize") ||
        bytesEq(name, "lstrip") ||
        bytesEq(name, "rstrip") ||
        bytesEq(name, "pad_left") ||
        bytesEq(name, "pad_right") ||
        bytesEq(name, "escape_js") ||
        bytesEq(name, "escape_csv") ||
        bytesEq(name, "slugify") ||
        bytesEq(name, "flatten") ||
        bytesEq(name, "take") ||
        bytesEq(name, "skip") ||
        bytesEq(name, "enumerate") ||
        bytesEq(name, "pick") ||
        bytesEq(name, "omit") ||
        bytesEq(name, "clamp") ||
        bytesEq(name, "hex") ||
        bytesEq(name, "bin") ||
        bytesEq(name, "oct") ||
        bytesEq(name, "datetimeformat") ||
        bytesEq(name, "dateformat") ||
        bytesEq(name, "timeformat") ||
        bytesEq(name, "floor") ||
        bytesEq(name, "ceil") ||
        bytesEq(name, "sqrt") ||
        bytesEq(name, "mean") ||
        bytesEq(name, "median") ||
        bytesEq(name, "variance") ||
        bytesEq(name, "stddev") ||
        bytesEq(name, "product") ||
        bytesEq(name, "cumsum") ||
        bytesEq(name, "percentile") ||
        bytesEq(name, "format_percent") ||
        bytesEq(name, "format_currency");
}

/// Dispatches any built-in MiniJinja filter by name.
pub fn applyBuiltinFilter(
    alloc: std.mem.Allocator,
    flt_name: []const u8,
    val: Value,
    args: []const Value,
): Result(Value) {
    // String filters
    if (bytesEq(flt_name, "lower")) return filterLower(alloc, val, args);
    if (bytesEq(flt_name, "upper")) return filterUpper(alloc, val, args);
    if (bytesEq(flt_name, "title")) return filterTitle(alloc, val, args);
    if (bytesEq(flt_name, "capitalize")) return filterCapitalize(alloc, val, args);
    if (bytesEq(flt_name, "trim")) return filterTrim(alloc, val, args);
    if (bytesEq(flt_name, "replace")) return filterReplace(alloc, val, args);
    if (bytesEq(flt_name, "split")) return filterSplit(alloc, val, args);
    if (bytesEq(flt_name, "lines")) return filterLines(alloc, val, args);
    if (bytesEq(flt_name, "indent")) return filterIndent(alloc, val, args);
    if (bytesEq(flt_name, "urlencode")) return filterUrlencode(alloc, val, args);
    if (bytesEq(flt_name, "escape") || bytesEq(flt_name, "e")) return filterEscape(alloc, val, args);
    if (bytesEq(flt_name, "safe")) return filterSafe(alloc, val, args);
    if (bytesEq(flt_name, "string")) return filterString(alloc, val, args);
    if (bytesEq(flt_name, "format")) return filterFormat(alloc, val, args);
    if (bytesEq(flt_name, "truncate")) return filterTruncate(alloc, val, args);
    if (bytesEq(flt_name, "center")) return filterCenter(alloc, val, args);
    if (bytesEq(flt_name, "striptags")) return filterStriptags(alloc, val, args);
    if (bytesEq(flt_name, "filesizeformat")) return filterFilesizeformat(alloc, val, args);

    // Collection filters
    if (bytesEq(flt_name, "length") || bytesEq(flt_name, "count")) return filterLength(val, args);
    if (bytesEq(flt_name, "reverse")) return filterReverse(alloc, val, args);
    if (bytesEq(flt_name, "sort")) return filterSort(alloc, val, args);
    if (bytesEq(flt_name, "unique")) return filterUnique(alloc, val, args);
    if (bytesEq(flt_name, "first")) return filterFirst(alloc, val, args);
    if (bytesEq(flt_name, "last")) return filterLast(alloc, val, args);
    if (bytesEq(flt_name, "join")) return filterJoin(alloc, val, args);
    if (bytesEq(flt_name, "list")) return filterList(alloc, val, args);
    if (bytesEq(flt_name, "items")) return filterItems(alloc, val, args);
    if (bytesEq(flt_name, "dictsort")) return filterDictsort(alloc, val, args);
    if (bytesEq(flt_name, "attr")) return filterAttr(alloc, val, args);
    if (bytesEq(flt_name, "batch")) return filterBatch(alloc, val, args);
    if (bytesEq(flt_name, "slice")) return filterSlice(alloc, val, args);
    if (bytesEq(flt_name, "groupby")) return filterGroupby(alloc, val, args);
    if (bytesEq(flt_name, "min")) return filterMin(alloc, val, args);
    if (bytesEq(flt_name, "max")) return filterMax(alloc, val, args);
    if (bytesEq(flt_name, "sum")) return filterSum(alloc, val, args);
    if (bytesEq(flt_name, "chain")) return filterChain(alloc, val, args);
    if (bytesEq(flt_name, "zip")) return filterZip(alloc, val, args);
    if (bytesEq(flt_name, "map")) return filterMap(alloc, val, args);
    if (bytesEq(flt_name, "select")) return filterSelectOrReject(alloc, val, args, false);
    if (bytesEq(flt_name, "reject")) return filterSelectOrReject(alloc, val, args, true);
    if (bytesEq(flt_name, "selectattr")) return filterSelectOrRejectAttr(alloc, val, args, false);
    if (bytesEq(flt_name, "rejectattr")) return filterSelectOrRejectAttr(alloc, val, args, true);

    // Numeric / conversion / formatting filters
    if (bytesEq(flt_name, "default") || bytesEq(flt_name, "d")) return filterDefault(alloc, val, args);
    if (bytesEq(flt_name, "abs")) return filterAbs(val, args);
    if (bytesEq(flt_name, "int")) return filterInt(val, args);
    if (bytesEq(flt_name, "float")) return filterFloat(val, args);
    if (bytesEq(flt_name, "round")) return filterRound(alloc, val, args);
    if (bytesEq(flt_name, "bool")) return filterBool(val, args);
    if (bytesEq(flt_name, "pprint")) return filterPprint(alloc, val, args);
    if (bytesEq(flt_name, "tojson")) return filterTojson(alloc, val, args);

    // Extended filters
    if (bytesEq(flt_name, "wordwrap")) return filterWordwrap(alloc, val, args);
    if (bytesEq(flt_name, "wordcount")) return filterWordcount(alloc, val, args);
    if (bytesEq(flt_name, "xmlattr")) return filterXmlattr(alloc, val, args);
    if (bytesEq(flt_name, "pluralize")) return filterPluralize(alloc, val, args);
    if (bytesEq(flt_name, "lstrip")) return filterLstrip(alloc, val, args);
    if (bytesEq(flt_name, "rstrip")) return filterRstrip(alloc, val, args);
    if (bytesEq(flt_name, "pad_left")) return filterPadLeft(alloc, val, args);
    if (bytesEq(flt_name, "pad_right")) return filterPadRight(alloc, val, args);
    if (bytesEq(flt_name, "escape_js")) return filterEscapeJs(alloc, val, args);
    if (bytesEq(flt_name, "escape_csv")) return filterEscapeCsv(alloc, val, args);
    if (bytesEq(flt_name, "slugify")) return filterSlugify(alloc, val, args);
    if (bytesEq(flt_name, "flatten")) return filterFlatten(alloc, val, args);
    if (bytesEq(flt_name, "take")) return filterTake(alloc, val, args);
    if (bytesEq(flt_name, "skip")) return filterSkip(alloc, val, args);
    if (bytesEq(flt_name, "enumerate")) return filterEnumerate(alloc, val, args);
    if (bytesEq(flt_name, "pick")) return filterPick(alloc, val, args);
    if (bytesEq(flt_name, "omit")) return filterOmit(alloc, val, args);
    if (bytesEq(flt_name, "clamp")) return filterClamp(val, args);
    if (bytesEq(flt_name, "hex")) return filterRadixFormat(alloc, val, 16);
    if (bytesEq(flt_name, "bin")) return filterRadixFormat(alloc, val, 2);
    if (bytesEq(flt_name, "oct")) return filterRadixFormat(alloc, val, 8);

    // DateTime & math filters
    if (bytesEq(flt_name, "datetimeformat")) return filterDatetimeFormat(alloc, val, args);
    if (bytesEq(flt_name, "dateformat")) return filterDateFormat(alloc, val, args);
    if (bytesEq(flt_name, "timeformat")) return filterTimeFormat(alloc, val, args);
    if (bytesEq(flt_name, "floor")) return filterFloor(val, args);
    if (bytesEq(flt_name, "ceil")) return filterCeil(val, args);
    if (bytesEq(flt_name, "sqrt")) return filterSqrt(val, args);
    if (bytesEq(flt_name, "mean")) return filterMean(alloc, val, args);
    if (bytesEq(flt_name, "median")) return filterMedian(alloc, val, args);
    if (bytesEq(flt_name, "variance")) return filterVariance(alloc, val, args);
    if (bytesEq(flt_name, "stddev")) return filterStddev(alloc, val, args);
    if (bytesEq(flt_name, "product")) return filterProduct(alloc, val, args);
    if (bytesEq(flt_name, "cumsum")) return filterCumsum(alloc, val, args);
    if (bytesEq(flt_name, "percentile")) return filterPercentile(alloc, val, args);
    if (bytesEq(flt_name, "format_percent")) return filterFormatPercent(alloc, val, args);
    if (bytesEq(flt_name, "format_currency")) return filterFormatCurrency(alloc, val, args);

    const err = MjError.unknownFilter(alloc, flt_name) catch MjError.new(ErrorKind.UnknownFilter, "unknown filter");
    return Result(Value){ .Err = err };
}

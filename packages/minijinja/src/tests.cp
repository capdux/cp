// All built-in Jinja2/MiniJinja tests (`is` / `is not` expressions) and `TestRegistry`.
// Supports: `defined`, `undefined`, `none`, `boolean`, `true`, `false`, `number`,
// `integer`, `float`, `string`, `sequence`, `mapping`, `iterable`, `startingwith`,
// `endingwith`, `odd`, `even`, `divisibleby`, `eq`/`==`/`equalto`, `ne`/`!=`,
// `lt`/`<`/`lessthan`, `le`/`<=`, `gt`/`>`/`greaterthan`, `ge`/`>=`, `in`,
// `lower`, `upper`, `escaped`, `safe`, `sameas`, `filter`, `test`.
// Ported from `minijinja@3.1.0/src/tests.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { isAlpha, toLowerByte, toUpperByte } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import { startsWith, endsWith } from "./utils.cp";
import { Value, ValueKind, ObjectKind } from "./value/value_core.cp";
import { opEq, opLt, opLe, opGt, opGe, opContains } from "./value/value_ops.cp";

/// Custom test callback signature (`fn(alloc, val, args) -> Result(bool)`).
pub type CustomTestFn = *const fn (alloc: std.mem.Allocator, val: Value, args: []const Value) Result(bool);

/// Registered custom test entry.
pub struct CustomTestEntry {
    name: OwnedBytes,
    func: CustomTestFn,
}

/// Registry holding user-defined custom tests registered on an `Environment`.
pub struct TestRegistry {
    entries: ManagedVec<CustomTestEntry>,

    pub static fn init(): TestRegistry {
        return TestRegistry{ entries: ManagedVec<CustomTestEntry>.init(std.heap.page_allocator) };
    }

    pub fn add(*_, alloc: std.mem.Allocator, test_name: []const u8, func: CustomTestFn)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name.asSlice(), test_name)) {
                _.entries.items[i].func = func;
                return;
            }
        }
        if (_.entries.len == 0 && _.entries.buf.len == 0) _.entries.alloc = alloc;
        let dup = OwnedBytes.fromSlice(alloc, test_name)?;
        _.entries.push(CustomTestEntry{ name: dup, func: func }) catch e => {
            dup.deinit();
            return e;
        };
    }

    pub fn get(test_name: []const u8): CustomTestFn? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name.asSlice(), test_name)) return _.entries.items[i].func;
        }
        return null;
    }

    pub fn has(test_name: []const u8): bool {
        return _.get(test_name) != null;
    }

    pub fn invoke(alloc: std.mem.Allocator, test_name: []const u8, val: Value, args: []const Value): Result(bool)? {
        if (func := _.get(test_name)) {
            return func(alloc, val, args);
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].name.deinit();
        }
        _.entries.deinit();
    }
}

/// Returns `true` if `name` is a built-in MiniJinja test.
pub fn isBuiltinTestName(name: []const u8): bool {
    return bytesEq(name, "defined") ||
        bytesEq(name, "undefined") ||
        bytesEq(name, "none") ||
        bytesEq(name, "boolean") ||
        bytesEq(name, "true") ||
        bytesEq(name, "false") ||
        bytesEq(name, "number") ||
        bytesEq(name, "integer") ||
        bytesEq(name, "int") ||
        bytesEq(name, "float") ||
        bytesEq(name, "string") ||
        bytesEq(name, "sequence") ||
        bytesEq(name, "mapping") ||
        bytesEq(name, "iterable") ||
        bytesEq(name, "startingwith") ||
        bytesEq(name, "endingwith") ||
        bytesEq(name, "odd") ||
        bytesEq(name, "even") ||
        bytesEq(name, "divisibleby") ||
        bytesEq(name, "eq") ||
        bytesEq(name, "equalto") ||
        bytesEq(name, "==") ||
        bytesEq(name, "ne") ||
        bytesEq(name, "!=") ||
        bytesEq(name, "lt") ||
        bytesEq(name, "lessthan") ||
        bytesEq(name, "<") ||
        bytesEq(name, "le") ||
        bytesEq(name, "<=") ||
        bytesEq(name, "gt") ||
        bytesEq(name, "greaterthan") ||
        bytesEq(name, ">") ||
        bytesEq(name, "ge") ||
        bytesEq(name, ">=") ||
        bytesEq(name, "in") ||
        bytesEq(name, "lower") ||
        bytesEq(name, "upper") ||
        bytesEq(name, "escaped") ||
        bytesEq(name, "safe") ||
        bytesEq(name, "sameas") ||
        bytesEq(name, "filter") ||
        bytesEq(name, "test");
}

/// Evaluates any built-in MiniJinja test by name.
/// Returns `UnknownTest` if `name` is not recognized.
pub fn performBuiltinTest(
    alloc: std.mem.Allocator,
    test_name: []const u8,
    val: Value,
    args: []const Value,
): Result(bool) {
    if (bytesEq(test_name, "defined")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("defined takes no arguments") };
        return Result(bool){ .Ok = !val.isUndefined() };
    }
    if (bytesEq(test_name, "undefined")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("undefined takes no arguments") };
        return Result(bool){ .Ok = val.isUndefined() };
    }
    if (bytesEq(test_name, "none")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("none takes no arguments") };
        return Result(bool){ .Ok = val.isNone() };
    }
    if (bytesEq(test_name, "boolean")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("boolean takes no arguments") };
        return Result(bool){ .Ok = val.isBool() };
    }
    if (bytesEq(test_name, "true")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("true takes no arguments") };
        return Result(bool){ .Ok = val.isBool() && val.bool_val };
    }
    if (bytesEq(test_name, "false")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("false takes no arguments") };
        return Result(bool){ .Ok = val.isBool() && !val.bool_val };
    }
    if (bytesEq(test_name, "number")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("number takes no arguments") };
        return Result(bool){ .Ok = val.isNumber() };
    }
    if (bytesEq(test_name, "integer") || bytesEq(test_name, "int")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("integer takes no arguments") };
        return Result(bool){ .Ok = val.isInteger() };
    }
    if (bytesEq(test_name, "float")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("float takes no arguments") };
        return Result(bool){ .Ok = val.isFloat() };
    }
    if (bytesEq(test_name, "string")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("string takes no arguments") };
        return Result(bool){ .Ok = val.isString() };
    }
    if (bytesEq(test_name, "sequence")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("sequence takes no arguments") };
        return Result(bool){ .Ok = val.isSeq() || (val.isObject() && val.obj_kind == ObjectKind.Range) };
    }
    if (bytesEq(test_name, "mapping")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("mapping takes no arguments") };
        return Result(bool){ .Ok = val.isMap() || (val.isObject() && (val.obj_kind == ObjectKind.Namespace || val.obj_kind == ObjectKind.Merge)) };
    }
    if (bytesEq(test_name, "iterable")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("iterable takes no arguments") };
        return Result(bool){
            .Ok = val.isSeq() || val.isMap() || val.isString() ||
                (val.isObject() && (val.obj_kind == ObjectKind.Range || val.obj_kind == ObjectKind.Merge)),
        };
    }
    if (bytesEq(test_name, "startingwith")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("startingwith requires 1 argument") };
        const s = val.asStr() ?? return Result(bool){ .Ok = false };
        const prefix = args[0].asStr() ?? return Result(bool){ .Err = MjError.invalidOperation("startingwith prefix must be a string") };
        return Result(bool){ .Ok = startsWith(s, prefix) };
    }
    if (bytesEq(test_name, "endingwith")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("endingwith requires 1 argument") };
        const s = val.asStr() ?? return Result(bool){ .Ok = false };
        const suffix = args[0].asStr() ?? return Result(bool){ .Err = MjError.invalidOperation("endingwith suffix must be a string") };
        return Result(bool){ .Ok = endsWith(s, suffix) };
    }
    if (bytesEq(test_name, "odd")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("odd takes no arguments") };
        const n = val.asI64() ?? return Result(bool){ .Ok = false };
        return Result(bool){ .Ok = @mod(n, 2) != 0 };
    }
    if (bytesEq(test_name, "even")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("even takes no arguments") };
        const n = val.asI64() ?? return Result(bool){ .Ok = false };
        return Result(bool){ .Ok = @mod(n, 2) == 0 };
    }
    if (bytesEq(test_name, "divisibleby")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("divisibleby requires 1 argument") };
        const n = val.asI64() ?? return Result(bool){ .Ok = false };
        const d = args[0].asI64() ?? return Result(bool){ .Err = MjError.invalidOperation("divisibleby divisor must be an integer") };
        if (d == 0) return Result(bool){ .Ok = false };
        return Result(bool){ .Ok = @mod(n, d) == 0 };
    }
    if (bytesEq(test_name, "eq") || bytesEq(test_name, "equalto") || bytesEq(test_name, "==")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("eq requires 1 argument") };
        return Result(bool){ .Ok = opEq(val, args[0]) };
    }
    if (bytesEq(test_name, "ne") || bytesEq(test_name, "!=")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("ne requires 1 argument") };
        return Result(bool){ .Ok = !opEq(val, args[0]) };
    }
    if (bytesEq(test_name, "lt") || bytesEq(test_name, "lessthan") || bytesEq(test_name, "<")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("lt requires 1 argument") };
        return opLt(val, args[0]);
    }
    if (bytesEq(test_name, "le") || bytesEq(test_name, "<=")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("le requires 1 argument") };
        return opLe(val, args[0]);
    }
    if (bytesEq(test_name, "gt") || bytesEq(test_name, "greaterthan") || bytesEq(test_name, ">")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("gt requires 1 argument") };
        return opGt(val, args[0]);
    }
    if (bytesEq(test_name, "ge") || bytesEq(test_name, ">=")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("ge requires 1 argument") };
        return opGe(val, args[0]);
    }
    if (bytesEq(test_name, "in")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("in test requires 1 argument") };
        return opContains(args[0], val);
    }
    if (bytesEq(test_name, "lower")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("lower test takes no arguments") };
        const s = val.asStr() ?? return Result(bool){ .Ok = false };
        let has_cased = false;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (isAlpha(s[i])) {
                has_cased = true;
                if (s[i] != toLowerByte(s[i])) return Result(bool){ .Ok = false };
            }
        }
        return Result(bool){ .Ok = has_cased };
    }
    if (bytesEq(test_name, "upper")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("upper test takes no arguments") };
        const s = val.asStr() ?? return Result(bool){ .Ok = false };
        let has_cased = false;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (isAlpha(s[i])) {
                has_cased = true;
                if (s[i] != toUpperByte(s[i])) return Result(bool){ .Ok = false };
            }
        }
        return Result(bool){ .Ok = has_cased };
    }
    if (bytesEq(test_name, "escaped") || bytesEq(test_name, "safe")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("safe/escaped takes no arguments") };
        return Result(bool){ .Ok = val.isSafe() };
    }
    if (bytesEq(test_name, "sameas")) {
        if (args.len != 1) return Result(bool){ .Err = MjError.missingArgument("sameas requires 1 argument") };
        return Result(bool){ .Ok = val.kind_val == args[0].kind_val && opEq(val, args[0]) };
    }
    if (bytesEq(test_name, "test")) {
        if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("test takes no arguments") };
        const s = val.asStr() ?? return Result(bool){ .Ok = false };
        return Result(bool){ .Ok = isBuiltinTestName(s) };
    }

    const err = MjError.unknownTest(alloc, test_name) catch MjError.new(ErrorKind.UnknownTest, "unknown test");
    return Result(bool){ .Err = err };
}

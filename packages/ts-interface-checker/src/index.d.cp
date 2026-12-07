// Type definitions for CP

import { ErrorDetail, VError, NoopContext, DetailContext, CheckContext } from "./util.cp";
import { TType, TFunc, NamedTypeEntry, TypeSuite, evaluateType } from "./types.cp";
export union CheckOutcome {
    ok: void,
    err: VError,
    fn isOk(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Checker {
    allocator: std.mem.Allocator,
    suite: &TypeSuite,
    ttype: TType,
    _path: &[]u8,
    fn init(allocator: std.mem.Allocator, suite: &TypeSuite, ttype: TType, path: &[]u8): Checker;
    fn setReportedPath(_: auto, path: &[]u8);
    fn reportedPath(): &[]u8;
    fn getType(): TType;
    fn testValue(value: std.json.Value): !bool;
    fn strictTest(value: std.json.Value): !bool;
    fn checkOutcome(allocator: std.mem.Allocator, value: std.json.Value): !CheckOutcome;
    fn strictCheckOutcome(allocator: std.mem.Allocator, value: std.json.Value): !CheckOutcome;
    fn check(value: std.json.Value): !void;
    fn strictCheck(value: std.json.Value): !void;
    fn validate(allocator: std.mem.Allocator, value: std.json.Value): !std.ArrayList(ErrorDetail)?;
    fn strictValidate(allocator: std.mem.Allocator, value: std.json.Value): !std.ArrayList(ErrorDetail)?;
    fn getProp(prop_name: &[]u8): !Checker;
    fn methodArgs(method_name: &[]u8): !Checker;
    fn methodResult(method_name: &[]u8): !Checker;
    fn getArgs(): !Checker;
    fn getResult(): !Checker;
    fn getMethod(method_name: &[]u8): !TFunc;
    fn doCheck(allocator: std.mem.Allocator, value: std.json.Value, strict: bool): !CheckOutcome;
    fn doValidate(allocator: std.mem.Allocator, value: std.json.Value, strict: bool): !std.ArrayList(ErrorDetail)?;
}

export class CheckerSuite {
    allocator: std.mem.Allocator,
    suite: &mut TypeSuite,
    checkers: std.StringHashMap(Checker),
    fn deinit(_: auto);
    fn get(type_name: &[]u8): Checker?;
    fn getPtr(_: auto, type_name: &[]u8): (&mut Checker)?;
}

export fn createCheckers(allocator: std.mem.Allocator, entries: &[]NamedTypeEntry): !CheckerSuite;

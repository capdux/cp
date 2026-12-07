// Type definitions for CP

import { ErrorCode, NodeError, errorCodeName, errorBaseName, formatAmbiguousArgument, formatInvalidArgType, formatInvalidArgValue, formatInvalidReturnValue, formatMissingArgs } from "./errors.cp";
import { ValueKind, Value, Entry, MapEntry, RegExpVal, ErrVal, objectIs, numberObjectIs, strictEqualVal, looseEqual, isDeepEqual, isDeepStrictEqual } from "./comparisons.cp";
import { DiffMode, AssertionErrorOptions, AssertionError, readableOperator, inspectValue, createErrDiff, generateMessage } from "./assertion_error.cp";
export fn makeFailure(alloc: std.mem.Allocator, actual: Value, expected: Value, operator: &[]u8, msg: (&[]u8)?): !AssertResult;
export fn ok(alloc: std.mem.Allocator, val: Value, msg: (&[]u8)?): !AssertResult;
export fn equal(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn notEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn strictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn notStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn deepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn notDeepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn deepStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn notDeepStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
export fn fail(alloc: std.mem.Allocator, msg: (&[]u8)?): !AssertResult;
export fn failWith(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?, operator: (&[]u8)?): !AssertResult;
export fn ifError(alloc: std.mem.Allocator, val: Value): !AssertResult;
export fn toLowerAscii(c: u8): u8;
export fn charEq(a: u8, b: u8, case_insensitive: bool): bool;
export fn isWordChar(c: u8): bool;
export fn isDigitChar(c: u8): bool;
export fn isSpaceChar(c: u8): bool;
export fn matchClass(pat: &[]u8, pi: usize, ch: u8, ci: bool): TokenMatch;
export fn atomEnd(pat: &[]u8, pi: usize): usize;
export fn matchAtom(pat: &[]u8, pi: usize, ch: u8, ci: bool): bool;
export fn matchHere(pat: &[]u8, pi: usize, text: &[]u8, ti: usize, ci: bool, depth: usize): bool;
export fn regexpTest(re: RegExpVal, text: &[]u8): bool;
export fn assertMatch(alloc: std.mem.Allocator, text: &[]u8, pattern: RegExpVal, msg: (&[]u8)?): !AssertResult;
export fn doesNotMatch(alloc: std.mem.Allocator, text: &[]u8, pattern: RegExpVal, msg: (&[]u8)?): !AssertResult;
export class ErrorExpectation {
    kind: ErrorExpectationKind,
    text: &[]u8,
    flags: &[]u8,
    fn any(): ErrorExpectation;
    fn name(n: &[]u8): ErrorExpectation;
    fn message(m: &[]u8): ErrorExpectation;
    fn regex(src: &[]u8, fl: &[]u8): ErrorExpectation;
    fn code(c: &[]u8): ErrorExpectation;
}

export fn matchesExpectedError(thrown: ErrVal, exp: ErrorExpectation): bool;
export fn throws(alloc: std.mem.Allocator, thrown: ErrVal?, expected: ErrorExpectation, msg: (&[]u8)?): !AssertResult;
export fn doesNotThrow(alloc: std.mem.Allocator, thrown: ErrVal?, expected: ErrorExpectation?, msg: (&[]u8)?): !AssertResult;
export fn rejects(alloc: std.mem.Allocator, rejected: ErrVal?, expected: ErrorExpectation, msg: (&[]u8)?): !AssertResult;
export fn doesNotReject(alloc: std.mem.Allocator, rejected: ErrVal?, expected: ErrorExpectation?, msg: (&[]u8)?): !AssertResult;
export class StrictAssert {
    fn ok(alloc: std.mem.Allocator, val: Value, msg: (&[]u8)?): !AssertResult;
    fn equal(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
    fn notEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
    fn deepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
    fn notDeepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;
}

export class TrackedCall {
    id: usize,
    name: &[]u8,
    expected: usize,
    actual: usize,
}

export class CallTracker {
    alloc: std.mem.Allocator,
    tracked: std.ArrayListUnmanaged(TrackedCall),
    fn init(alloc: std.mem.Allocator): CallTracker;
    fn deinit(_: auto);
    fn calls(_: auto, name: &[]u8, exact: usize): !usize;
    fn record(_: auto, id: usize): bool;
    fn report(alloc: std.mem.Allocator): ![]TrackedCall;
    fn verify(alloc: std.mem.Allocator): !AssertResult;
    fn reset(_: auto);
}


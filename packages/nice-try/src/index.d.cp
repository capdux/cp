// Type definitions for CP

export fn niceTry(comptime T: type, func: &() => T ! AnyErr): T?;
export fn niceTryWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr): T?;
export fn niceTryOr(comptime T: type, func: &() => T ! AnyErr, fallback: T): T;
export fn niceTryOrWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr, fallback: T): T;
export fn niceTryVoid(func: &() => void ! AnyErr): bool;

// Type definitions for CP

export enum NilKind {
    Null,
    Undefined,
    Value
}

export fn Nullable(comptime T: type): type;
export fn isNil(comptime T: type, value: T?): bool;
export fn isNilTagged(comptime T: type, value: Nullable(T)): bool;
export fn isNilKind(kind: NilKind): bool;

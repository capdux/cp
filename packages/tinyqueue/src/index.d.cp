// Type definitions for CP

export fn defaultCompare(comptime T: type, a: T, b: T): i32;
export fn TinyQueue(comptime T: type, comptime compare: (T, T) => i32): type;

// Type definitions for CP

export fn strictEqual(a: std.json.Value, b: std.json.Value): bool;
export fn shallowEqual(objA: std.json.Value, objB: std.json.Value, compare: CompareFn?, compareContext: (&mut anyopaque)?): bool;

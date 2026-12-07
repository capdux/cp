import { isNil, isNilTagged, isNilKind, Nullable, NilKind } from "../../packages/lodash.isnil/src/index.cp";
const std = @import("std");

fn main(): !void {
    const none: i32? = null;
    const some: i32? = 42;
    try std.testing.expect(isNil(i32, none));
    try std.testing.expect(!isNil(i32, some));

    const N = Nullable(f64);
    try std.testing.expect(isNilTagged(f64, N.null_val));
    try std.testing.expect(isNilTagged(f64, N.undefined_val));
    try std.testing.expect(!isNilTagged(f64, N{ .value = std.math.nan(f64) }));

    try std.testing.expect(isNilKind(NilKind.Null));
    try std.testing.expect(isNilKind(NilKind.Undefined));
    try std.testing.expect(!isNilKind(NilKind.Value));
}

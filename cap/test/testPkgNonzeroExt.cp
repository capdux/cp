import {
    NonZero,
    NonZeroU8,
    NonZeroU32,
    NonZeroI32,
    NonZeroUsize,
    intoNonZero,
    nonzero,
    filterNonZeros,
    allNonZero,
    countNonZero,
    nzU16,
    comptimeU32,
    comptimeI32,
} from "../../packages/nonzero-ext/src/index.cp";
const std = @import("std");

fn main(): !void {
    // Compile-time checked constructors
    const a = nonzero(u32, 20);
    const b = comptimeU32(5);
    const neg = comptimeI32(-7);
    try std.testing.expectEqual(@as(u32, 20), a.get());
    try std.testing.expectEqual(@as(u32, 5), b.get());
    try std.testing.expectEqual(@as(i32, -7), neg.get());

    // Runtime optional conversion
    try std.testing.expect(nzU16(0) == null);
    const ok16 = nzU16(42).?;
    try std.testing.expectEqual(@as(u16, 42), ok16.get());

    try std.testing.expect(intoNonZero(usize, 0) == null);
    const ok_usize: NonZeroUsize = intoNonZero(usize, 99).?;
    try std.testing.expectEqual(@as(usize, 99), ok_usize.get());

    // Arithmetic & bit ops
    const prod = a.checkedMul(b).?;
    try std.testing.expectEqual(@as(u32, 100), prod.get());
    const sum = a.checkedAdd(12).?;
    try std.testing.expectEqual(@as(u32, 32), sum.get());
    try std.testing.expect(sum.isPowerOfTwo());
    try std.testing.expect(!a.isPowerOfTwo());
    try std.testing.expectEqual(@as(i32, 7), neg.checkedAbs().?.get());
    try std.testing.expect(NonZeroI32.init(-1).?.checkedAdd(1) == null);

    // Slice filtering
    const raw: [5]u8 = [0, 20, 0, 5, 1];
    let out: [5]NonZeroU8 = undefined;
    const n = filterNonZeros(u8, &raw, &out);
    try std.testing.expectEqual(@as(usize, 3), n);
    try std.testing.expectEqual(@as(u8, 20), out[0].get());
    try std.testing.expectEqual(@as(u8, 5), out[1].get());
    try std.testing.expectEqual(@as(u8, 1), out[2].get());
    try std.testing.expect(!allNonZero(u8, &raw));
    try std.testing.expectEqual(@as(usize, 3), countNonZero(u8, &raw));
}

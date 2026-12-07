import { ScopedKey } from "../../packages/better-scoped-tls/src/index.cp";
const std = @import("std");

const TestKey = ScopedKey(i32, "better_scoped_tls::tests", "TESTTLS");

fn readCurrent(p: *const i32): i32 {
    return p.* * 2;
}

fn innerScope(): i32 {
    const nested: i32 = 100;
    const v1 = TestKey.with(i32, readCurrent);
    const v2 = TestKey.set(&nested, i32, readInner);
    const v3 = TestKey.with(i32, readCurrent);
    return v1 + v2 + v3;
}

fn readInner(): i32 {
    return TestKey.with(i32, readCurrent);
}

fn main(): !void {
    try std.testing.expect(!TestKey.isSet());
    try std.testing.expectError(error.ScopedKeyNotSet, TestKey.tryWith(i32, readCurrent));
    try std.testing.expectEqualStrings(
        "You should perform this operation in the closure passed to `set` of better_scoped_tls::tests::TESTTLS",
        TestKey.unsetMessage(),
    );

    const outer: i32 = 21;
    const sum = TestKey.set(&outer, i32, innerScope);
    // 42 + 200 + 42 = 284
    try std.testing.expectEqual(@as(i32, 284), sum);
    try std.testing.expect(!TestKey.isSet());
}

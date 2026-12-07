import { take, takeWithCtx, takeOrRecover, replace, Scope, runScope } from "../../packages/take-mut/src/index.cp";
const std = @import("std");

fn doubleInt(x: i32): i32 {
    return x * 2;
}

fn addCtx(delta: i32, x: i32): i32 {
    return x + delta;
}

fn recoverFallback(): i32 {
    return -1;
}

fn failTransform(_: i32): !i32 {
    return error.TransformFailed;
}

fn okTransform(x: i32): !i32 {
    return x + 100;
}

fn main(): !void {
    let v: i32 = 21;
    take(i32, &v, doubleInt);
    try std.testing.expectEqual(@as(i32, 42), v);

    takeWithCtx(i32, i32, &v, 8, addCtx);
    try std.testing.expectEqual(@as(i32, 50), v);

    try takeOrRecover(i32, &v, recoverFallback, okTransform);
    try std.testing.expectEqual(@as(i32, 150), v);

    try std.testing.expectError(error.TransformFailed, takeOrRecover(i32, &v, recoverFallback, failTransform));
    try std.testing.expectEqual(@as(i32, -1), v);

    const prev = replace(i32, &v, 99);
    try std.testing.expectEqual(@as(i32, -1), prev);
    try std.testing.expectEqual(@as(i32, 99), v);

    // Scoped multi-hole take + fill
    let a: i32 = 10;
    let b: i32 = 20;
    let sc = Scope.init();
    let ha = sc.take(i32, &a);
    let hb = sc.takeOrRecover(i32, &b, recoverFallback);
    try std.testing.expectEqual(@as(usize, 2), sc.activeHoles());
    ha.hole.fill(ha.value + 5);
    try std.testing.expectEqual(@as(usize, 1), sc.activeHoles());
    hb.hole.deinit(); // triggers recoverFallback -> -1
    try std.testing.expectEqual(@as(usize, 0), sc.activeHoles());
    try sc.verifyEmpty();
    try std.testing.expectEqual(@as(i32, 15), a);
    try std.testing.expectEqual(@as(i32, -1), b);
}

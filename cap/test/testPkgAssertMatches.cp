// Tests for assert-matches (crates.io/assert_matches@1.5.0)
const std = @import("std");
import {
    AssertMatchesError,
    debugAssertionsEnabled,
    formatMismatch,
    checkMatches,
    checkMatchesGuard,
    assertMatches,
    assertMatchesMsg,
    assertMatchesGuard,
    assertMatchesGuardMsg,
    assertMatchesTag,
    checkMatchesTag,
    checkMatchesAnyTag,
    debugAssertMatches,
    debugAssertMatchesMsg,
} from "assert-matches";

const FooTag = enum { A, B, C };
const Foo = union(FooTag) {
    A: i32,
    B: []const u8,
    C: []const u8,
};

fn main(): !void {
    const a = Foo { A: 123 };
    const b = Foo { B: "foobar" };
    const c = Foo { C: "baz" };

    // Basic match assertions
    assertMatches(a == .A, "Foo.A(123)", "Foo.A(_)");
    assertMatchesMsg(b == .B, "Foo.B(foobar)", "Foo.B(_)", "expected B variant");
    assertMatchesGuard(a == .A, a.A == 123, "Foo.A(123)", "Foo.A(i)", "i == 123");
    assertMatchesGuardMsg(a == .A, a.A > 0, "Foo.A(123)", "Foo.A(i)", "i > 0", "must be positive");

    // Tag-based matching
    assertMatchesTag(a, .A);
    assertMatchesTag(b, .B);
    try checkMatchesTag(c, .C);

    const allowed: [2]FooTag = [.A, .B];
    try checkMatchesAnyTag(a, &allowed);
    try checkMatchesAnyTag(b, &allowed);

    // Negative non-panicking checks
    let got_err1 = false;
    checkMatchesTag(c, .A) catch (e) {
        if (!std.mem.eql(u8, @errorName(e), "AssertionFailed")) return error.WrongError;
        got_err1 = true;
    };
    if (!got_err1) return error.ExpectedFailure;

    let got_err2 = false;
    checkMatchesAnyTag(c, &allowed) catch (e) {
        if (!std.mem.eql(u8, @errorName(e), "AssertionFailed")) return error.WrongError;
        got_err2 = true;
    };
    if (!got_err2) return error.ExpectedFailure;

    try checkMatches(true);
    try checkMatchesGuard(true, 123 > 0);
    let got_err3 = false;
    checkMatchesGuard(true, false) catch {
        got_err3 = true;
    };
    if (!got_err3) return error.ExpectedFailure;

    // Format mismatch diagnostics
    let buf: [256]u8 = undefined;
    const msg1 = formatMismatch(&buf, "Foo.C(\"baz\")", "Foo.A(_)", null);
    if (!std.mem.eql(u8, msg1, "assertion failed: `Foo.C(\"baz\")` does not match `Foo.A(_)`")) {
        return error.UnexpectedFormat1;
    }
    const msg2 = formatMismatch(&buf, "Foo.C(\"baz\")", "Foo.A(_)", "wrong variant");
    if (!std.mem.eql(u8, msg2, "assertion failed: `Foo.C(\"baz\")` does not match `Foo.A(_)`: wrong variant")) {
        return error.UnexpectedFormat2;
    }

    // Debug-only assertions
    * = debugAssertionsEnabled();
    debugAssertMatches(a == .A, "Foo.A(123)", "Foo.A(_)");
    debugAssertMatchesMsg(b == .B, "Foo.B(foobar)", "Foo.B(_)", "debug check");
}

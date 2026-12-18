import { test, expect_eq } from "cap:test";
import { HttpClient } from "cap:http";

error AlphaErr {
    Failed,
    Timeout,
}

error BetaErr {
    Failed,
    Denied,
}

fn lookupAlpha(mode: i32): (i32?) ! AlphaErr {
    if (mode == 0) return AlphaErr.Failed;
    if (mode == 1) return AlphaErr.Timeout;
    if (mode == 2) return null;
    return 100 + mode;
}

fn lookupBeta(mode: i32): ([]const u8)? ! BetaErr {
    if (mode == 0) return BetaErr.Failed;
    if (mode == 1) return BetaErr.Denied;
    if (mode == 2) return null;
    return "beta_ok";
}

fn combineOptionalErrors(a_mode: i32, b_mode: i32): (i32?) ! {
    const a_opt = lookupAlpha(a_mode)?;
    const b_opt = lookupBeta(b_mode)?;
    if (a_opt == null || b_opt == null) {
        return null;
    }
    return a_opt.? + (b_opt.?.len as i32);
}

fn propagateAlphaOnly(mode: i32): (i32?) ! AlphaErr {
    const val = lookupAlpha(mode)?;
    if (v := val) {
        return v * 2;
    }
    return null;
}

fn propagateBetaOnly(mode: i32): bool ! BetaErr {
    const val = lookupBeta(mode)?;
    if (s := val) {
        return s.len == 7;
    }
    return false;
}

fn main() {
    test("two error enums coexist with overlapping variant names", fn()! {
        const a_err = lookupAlpha(0) catch |e| blk: {
            expect_eq(e == AlphaErr.Failed, true);
            break :blk null;
        };
        expect_eq(a_err == null, true);

        const a_timeout = lookupAlpha(1) catch |e| blk: {
            expect_eq(e == AlphaErr.Timeout, true);
            break :blk null;
        };
        expect_eq(a_timeout == null, true);

        const b_err = lookupBeta(0) catch |e| blk: {
            expect_eq(e == BetaErr.Failed, true);
            break :blk null;
        };
        expect_eq(b_err == null, true);

        const b_denied = lookupBeta(1) catch |e| blk: {
            expect_eq(e == BetaErr.Denied, true);
            break :blk null;
        };
        expect_eq(b_denied == null, true);
    });

    test("ErrorUnion(Optional) postfix ? propagation preserves null, value, and errors", fn()! {
        const some_sum = combineOptionalErrors(3, 3)?;
        expect_eq(some_sum != null, true);
        expect_eq(some_sum.?, 110);

        const null_from_a = combineOptionalErrors(2, 3)?;
        expect_eq(null_from_a == null, true);

        const null_from_b = combineOptionalErrors(3, 2)?;
        expect_eq(null_from_b == null, true);

        const doubled = propagateAlphaOnly(5)?;
        expect_eq(doubled != null, true);
        expect_eq(doubled.?, 210);

        const doubled_null = propagateAlphaOnly(2)?;
        expect_eq(doubled_null == null, true);

        const beta_ok = propagateBetaOnly(3)?;
        expect_eq(beta_ok, true);

        const beta_null = propagateBetaOnly(2)?;
        expect_eq(beta_null, false);

        const err_from_a = combineOptionalErrors(1, 3) catch |e| blk: {
            expect_eq(e == AlphaErr.Timeout, true);
            break :blk -1;
        };
        expect_eq(err_from_a != null, true);
        expect_eq(err_from_a.?, -1);

        const err_from_b = combineOptionalErrors(3, 1) catch |e| blk: {
            expect_eq(e == BetaErr.Denied, true);
            break :blk -2;
        };
        expect_eq(err_from_b != null, true);
        expect_eq(err_from_b.?, -2);
    });
}

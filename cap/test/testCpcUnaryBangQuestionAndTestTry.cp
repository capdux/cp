import { test, expect_eq } from "cap:test";

error CheckErr {
    NotAvailable,
    BadState,
}

fn isReadySpecific(ok: bool, val: bool): bool ! CheckErr {
    if (!ok) return CheckErr.NotAvailable;
    return val;
}

fn isReadyAny(ok: bool, val: bool): !bool {
    if (!ok) return CheckErr.BadState;
    return val;
}

fn getNumSpecific(ok: bool, n: i32): i32 ! CheckErr {
    if (!ok) return CheckErr.NotAvailable;
    return n;
}

fn checkNegatedSpecific(val: bool): bool ! CheckErr {
    if (!isReadySpecific(true, val)?) {
        return true;
    }
    return false;
}

fn checkNegatedAny(val: bool): !bool {
    const inverted = !isReadyAny(true, val)?;
    return inverted;
}

fn checkUnaryMinusAndBitNot(n: i32): i32 ! CheckErr {
    const neg = -getNumSpecific(true, n)?;
    return neg;
}

fn main() {
    test("prefix !expr? binds ? tighter than ! for T!E and !T", () => {
        expect_eq(checkNegatedSpecific(false)?, true);
        expect_eq(checkNegatedSpecific(true)?, false);
        expect_eq(checkNegatedAny(false)?, true);
        expect_eq(checkNegatedAny(true)?, false);
        expect_eq(checkUnaryMinusAndBitNot(7)?, -7);

        // Directly inside test() arrow lambda without `: !void`:
        expect_eq(!isReadySpecific(true, false)?, true);
        expect_eq(!isReadySpecific(true, true)?, false);
        expect_eq(!isReadyAny(true, false)?, true);
        expect_eq(!isReadyAny(true, true)?, false);

        if (!isReadySpecific(true, false)?) {
            expect_eq(1, 1);
        } else {
            expect_eq(1, 0);
        }
    });

    test("try / ? on T ! SpecificError directly inside plain () => test lambda", () => {
        const v1 = getNumSpecific(true, 42)?;
        expect_eq(v1, 42);

        const v2 = try getNumSpecific(true, 99);
        expect_eq(v2, 99);

        const err_caught = isReadySpecific(false, true) catch |e| blk: {
            expect_eq(e == CheckErr.NotAvailable, true);
            break :blk true;
        };
        expect_eq(err_caught, true);
    });

    test("question-fallback and conditional expressions have no regression", () => {
        const flag: bool = false;
        const cond_val: i32 = if (!flag) 1 else 2;
        expect_eq(cond_val, 1);

        const fb_val: i32 = getNumSpecific(false, 10) ? 123;
        expect_eq(fb_val, 123);

        const ok_val: i32 = getNumSpecific(true, 10) ? 123;
        expect_eq(ok_val, 10);

        const opt_none: i32? = null;
        const coalesced: i32 = opt_none ?? 77;
        expect_eq(coalesced, 77);
    });
}

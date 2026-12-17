import { test, expect_eq } from "cap:test";

error FindErr {
    Failed,
}

fn maybeFind(ok: bool, want_val: bool): (i32?) ! FindErr {
    if (!ok) return FindErr.Failed;
    if (!want_val) return null;
    return 42;
}

fn maybeFindStr(mode: i32): ([]const u8)? ! FindErr {
    if (mode == 0) return FindErr.Failed;
    if (mode == 1) return null;
    return "found_ok";
}

fn checkPreserveNull(): bool ! FindErr {
    const x = maybeFind(true, false)?;
    if (x != null) return false;
    const s = maybeFindStr(1)?;
    if (s != null) return false;
    return true;
}

fn checkPreserveSome(): i32 ! FindErr {
    const x = maybeFind(true, true)?;
    if (x == null) return -1;
    let acc: i32 = x.?;
    if (v := maybeFind(true, true)?) {
        acc += v;
    } else {
        return -2;
    }
    if (v := maybeFind(true, false)?) {
        return -3 - v;
    }
    if (s := maybeFindStr(2)?) {
        if (s.len != 8) return -4;
    } else {
        return -5;
    }
    if (s := maybeFindStr(1)?) {
        * = s;
        return -6;
    }
    return acc;
}

fn checkErrorPropagation(): bool ! FindErr {
    const x = maybeFind(false, true)?;
    * = x;
    return false;
}

fn checkDoubleQuestionInOptFn(want_val: bool): (i32?) ! FindErr {
    const x = maybeFind(true, want_val)?;
    if (v := x) {
        return v + 1;
    }
    return null;
}

fn main() {
    test("postfix ? on (T?)!E preserves ?T for null and value", fn()! {
        const null_ok = checkPreserveNull()?;
        expect_eq(null_ok, true);

        const sum = checkPreserveSome()?;
        expect_eq(sum, 84);

        const opt_some = checkDoubleQuestionInOptFn(true)?;
        expect_eq(opt_some != null, true);
        expect_eq(opt_some.?, 43);

        const opt_none = checkDoubleQuestionInOptFn(false)?;
        expect_eq(opt_none == null, true);

        const err_hit = checkErrorPropagation() catch |e| blk: {
            expect_eq(e == FindErr.Failed, true);
            break :blk true;
        };
        expect_eq(err_hit, true);
    });

    test("fallible fn()! lambda uses ? directly inside non-fallible main", fn()! {
        const x = maybeFind(true, false)?;
        expect_eq(x == null, true);

        let captured: i32 = 0;
        if (v := maybeFind(true, true)?) {
            captured = v;
        }
        expect_eq(captured, 42);
    });

    test("fallible arrow () : !void => lambda uses ? inside non-fallible main", () : !void => {
        const s = maybeFindStr(2)?;
        expect_eq(s != null, true);
        expect_eq(s.?.len, 8);

        const none_s = maybeFindStr(1)?;
        expect_eq(none_s == null, true);
    });
}

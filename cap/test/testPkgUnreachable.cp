// Tests for unreachable (crates.io/unreachable@1.0.0)
import { test, expect } from "cap:test";
import { Result, UncheckedOptionExt, UncheckedResultExt } from "unreachable";

test("unreachable: UncheckedOptionExt uncheckedUnwrap & uncheckedUnwrapNone", () => {
    const someVal: i32? = 42;
    const extSome = UncheckedOptionExt<i32>.from(someVal);
    expect(extSome.uncheckedUnwrap()).toBe(42);

    const noneVal: i32? = null;
    const extNone = UncheckedOptionExt<i32>.from(noneVal);
    extNone.uncheckedUnwrapNone();
});

test("unreachable: UncheckedResultExt uncheckedUnwrapOk & uncheckedUnwrapErr", () => {
    const okRes = Result<i32, u8>{ ok: 123 };
    const extOk = UncheckedResultExt<i32, u8>.from(okRes);
    expect(extOk.uncheckedUnwrapOk()).toBe(123);

    const errRes = Result<i32, u8>{ err: 7 };
    const extErr = UncheckedResultExt<i32, u8>.from(errRes);
    expect(extErr.uncheckedUnwrapErr()).toBe(7);
});

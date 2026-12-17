import { test, expect_eq, expect_true, expect_false } from "cap:test";

test("cap:test expect_true and expect_false basic assertions", () => {
    expect_true(true);
    expect_false(false);
    expect_true(1 + 1 == 2);
    expect_false(1 + 1 == 3);
    expect_eq(true, !false);
});

test("cap:test expect_false with boolean expressions", () => {
    const is_empty: bool = false;
    const is_valid: bool = true;
    expect_false(is_empty);
    expect_true(is_valid);
    expect_false(is_empty && is_valid);
    expect_true(!is_empty && is_valid);
});

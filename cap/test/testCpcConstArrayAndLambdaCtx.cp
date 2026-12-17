// cap/test/testCpcConstArrayAndLambdaCtx.cp
// Regression tests for:
// 1. Untyped `const` array literals (`cp_array_lit` returning `[]const T`)
// 2. Lambda wrapper internal `ctx` hygiene (`__cp_lambda_ctx`)

import { test, expect_eq } from "cap:test";

fn main() {
    test("1. untyped const string array literal", () => {
        const strs = ["alpha", "beta", "gamma"];
        expect_eq(strs.len, 3);
        expect_eq(strs[0], "alpha");
        expect_eq(strs[1], "beta");
        expect_eq(strs[2], "gamma");
    });

    test("2. untyped const int array literal", () => {
        const nums = [10, 20, 30];
        expect_eq(nums.len, 3);
        expect_eq(nums[0], 10);
        expect_eq(nums[1], 20);
        expect_eq(nums[2], 30);
    });

    test("3. const ctx local inside test lambda", () => {
        const ctx = 99;
        expect_eq(ctx, 99);
    });

    test("4. mutable let ctx local inside test lambda", () => {
        let ctx: i32 = 100;
        ctx += 23;
        expect_eq(ctx, 123);
    });
}

// Tests for compare-versions (npm compare-versions@6.1.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    CompareError,
    CompareOperator,
    ALLOWED_OPERATORS,
    ParsedSemver,
    validateAndParse,
    compareSegments,
    compareVersions,
    compare,
    compareOp,
    satisfies,
    validate,
    validateStrict,
} from "../../packages/compare-versions/src/index.cp";

test("compareVersions basic ordering and partial versions", () => {
    expect((try compareVersions("10.1.8", "10.0.4")) == 1);
    expect((try compareVersions("10.0.1", "10.0.1")) == 0);
    expect((try compareVersions("10.1.1", "10.2.2")) == -1);
    expect((try compareVersions("1.0.0", "1.0")) == 0);
    expect((try compareVersions("1.0.0", "1")) == 0);
    expect((try compareVersions("v2.0.0", "1.9.9")) == 1);
    expect((try compareVersions("1.0.0.1", "1.0.0.0")) == 1);
});

test("compareVersions pre-release and build metadata", () => {
    expect((try compareVersions("1.0.0-alpha", "1.0.0")) == -1);
    expect((try compareVersions("1.0.0", "1.0.0-alpha")) == 1);
    expect((try compareVersions("1.0.0-alpha", "1.0.0-alpha.1")) == -1);
    expect((try compareVersions("1.0.0-alpha.1", "1.0.0-alpha.beta")) == -1);
    expect((try compareVersions("1.0.0-beta", "1.0.0-beta.2")) == -1);
    expect((try compareVersions("1.0.0-beta.2", "1.0.0-beta.11")) == -1);
    expect((try compareVersions("1.0.0-beta.11", "1.0.0-rc.1")) == -1);
    expect((try compareVersions("1.0.0+build.1", "1.0.0+build.2")) == 0);
});

test("compare and compareOp operators", () => {
    expect(try compare("10.1.8", "10.0.4", ">"));
    expect(try compare("10.0.1", "10.0.1", "="));
    expect(try compare("10.1.1", "10.2.2", "<"));
    expect(try compare("10.1.1", "10.2.2", "<="));
    expect(!(try compare("10.1.1", "10.2.2", ">=")));
    expect(try compare("1.0.0", "1.0.1", "!="));
    expect(try compareOp("2.0.0", "1.0.0", CompareOperator.Gte));
    expect(ALLOWED_OPERATORS.len == 6);
});

test("satisfies caret, tilde, wildcard, hyphen, and boolean ranges", () => {
    const alloc = std.testing.allocator;
    expect(try satisfies(alloc, "1.1.0", "^1.0.0"));
    expect(!(try satisfies(alloc, "2.0.0", "^1.0.0")));
    expect(try satisfies(alloc, "0.2.3", "^0.2.0"));
    expect(!(try satisfies(alloc, "0.3.0", "^0.2.0")));
    expect(!(try satisfies(alloc, "1.1.0", "~1.0.0")));
    expect(try satisfies(alloc, "1.0.5", "~1.0.0"));
    expect(try satisfies(alloc, "1.2.3", "1.2.x"));
    expect(try satisfies(alloc, "1.2.3", ">= 1.0.0 < 2.0.0"));
    expect(try satisfies(alloc, "1.5.0", "1.0.0 - 2.0.0"));
    expect(try satisfies(alloc, "3.0.0", "<1.0.0 || >=3.0.0"));
    expect(try satisfies(alloc, "1.0.0-alpha.2", "^1.0.0-alpha.1"));
    expect(!(try satisfies(alloc, "1.0.0-alpha.0", "^1.0.0-alpha.1")));
});

test("validate and validateStrict", () => {
    expect(validate("1.0.0-rc.1"));
    expect(validate("v1.2.3"));
    expect(validate("1.0"));
    expect(validate("1.x"));
    expect(!validate("1.0-rc.1"));
    expect(!validate("foo"));
    expect(!validate("^1.0.0"));

    expect(validateStrict("1.0.0"));
    expect(validateStrict("1.0.0-alpha.1+001"));
    expect(!validateStrict("v1.0.0"));
    expect(!validateStrict("1.0"));
    expect(!validateStrict("01.0.0"));
    expect(!validateStrict("1.0.0-01"));
});

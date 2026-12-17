// Source: cp/cap/test/test_feature_flags_production_deep.cp
import std from "std";
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { FeatureFlags, parseBoolEnv, parseUintEnv, parseBoolOr, parseUintOr } from "cap:cli";

test("feature_flags: default flags match Bun core defaults", () => {
    const f = FeatureFlags{};
    expect_eq(f.breaking_changes_1_4, false);
    expect_eq(f.enable_keepalive, true);
    expect_eq(f.unwrap_commonjs_to_esm, true);
    expect_eq(f.verbose_fs, false);
});

test("feature_flags: parseBoolEnv truthy, falsy, and invalid", () => {
    expect_eq(parseBoolEnv("1") ?? false, true);
    expect_eq(parseBoolEnv("TRUE") ?? false, true);
    expect_eq(parseBoolEnv(" yes ") ?? false, true);
    expect_eq(parseBoolEnv("on") ?? false, true);
    expect_eq(parseBoolEnv("0") ?? true, false);
    expect_eq(parseBoolEnv("False") ?? true, false);
    expect_eq(parseBoolEnv("off") ?? true, false);
    expect_eq(parseBoolEnv("maybe") == null, true);
    expect_eq(parseBoolEnv("") == null, true);
});

test("feature_flags: parseUintEnv & fallback defaults", () => {
    expect_eq(parseUintEnv("300") ?? 0, 300);
    expect_eq(parseUintEnv(" 42 ") ?? 0, 42);
    expect_eq(parseUintEnv("-5") == null, true);
    expect_eq(parseUintEnv("abc") == null, true);

    expect_eq(parseBoolOr(null, true), true);
    expect_eq(parseBoolOr("garbage", false), false);
    expect_eq(parseUintOr(null, 30), 30);
    expect_eq(parseUintOr("bad", 30), 30);
});

test("feature_flags: cap.feature_flags dynamic mount", () => {
    expect_eq(cap.cli.parseBoolOr("on", false), true);
    expect_eq(cap.cli.parseUintOr("1024", 0), 1024);
});

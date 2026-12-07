// cap/test/testPkgDifference.cp — Tests for difference package
import { test, expect } from "cap:test";
import {
    DifferenceKind,
    Difference,
    Changeset,
    lcs,
    merge,
    diff,
    checkDiffDistance,
    splitFromMode,
} from "difference";

const std = @import("std");

test("difference: lcs char, word, and line splits", () => {
    let r1 = lcs("test", "tost", "");
    defer r1.deinit();
    expect(r1.distance == 2).toBe(true);
    expect(std.mem.eql(u8, r1.asSlice(), "tst")).toBe(true);

    let r2 = lcs(
        "The quick brown fox jumps over the lazy dog",
        "The quick brown dog leaps over the lazy cat",
        " ",
    );
    defer r2.deinit();
    expect(r2.distance == 6).toBe(true);
    expect(std.mem.eql(u8, r2.asSlice(), "The quick brown over the lazy")).toBe(true);

    let r3 = lcs("", "a b c", "");
    defer r3.deinit();
    expect(r3.distance == 5).toBe(true);
    expect(std.mem.eql(u8, r3.asSlice(), "")).toBe(true);
});

test("difference: Changeset char-level and line-level diffs", () => {
    let ch = Changeset.new("test", "tent", "");
    defer ch.deinit();
    expect(ch.distance == 2).toBe(true);
    expect(ch.len() == 4).toBe(true);
    expect(ch.diffs.get(0).?.eqlParts(DifferenceKind.Same, "te")).toBe(true);
    expect(ch.diffs.get(1).?.eqlParts(DifferenceKind.Rem, "s")).toBe(true);
    expect(ch.diffs.get(2).?.eqlParts(DifferenceKind.Add, "n")).toBe(true);
    expect(ch.diffs.get(3).?.eqlParts(DifferenceKind.Same, "t")).toBe(true);

    const text1 = "Roses are red, violets are blue,\nI wrote this library,\njust for you.\n(It's true).";
    const text2 = "Roses are red, violets are blue,\nI wrote this documentation,\njust for you.\n(It's quite true).";
    let line_ch = diff(text1, text2, "\n");
    defer line_ch.deinit();
    expect(line_ch.distance == 4).toBe(true);
    expect(line_ch.len() == 6).toBe(true);
    expect(line_ch.diffs.get(0).?.eqlParts(DifferenceKind.Same, "Roses are red, violets are blue,")).toBe(true);
    expect(line_ch.diffs.get(1).?.eqlParts(DifferenceKind.Rem, "I wrote this library,")).toBe(true);
    expect(line_ch.diffs.get(2).?.eqlParts(DifferenceKind.Add, "I wrote this documentation,")).toBe(true);
    expect(line_ch.diffs.get(3).?.eqlParts(DifferenceKind.Same, "just for you.")).toBe(true);
});

test("difference: ANSI display formatting and helpers", () => {
    let ch = Changeset.new("Hello\nworld", "Ola\nworld", "\n");
    defer ch.deinit();
    let rendered = ch.toDisplayString();
    defer rendered.deinit();
    const expected = "\x1b[91mHello\x1b[0m\n\x1b[92mOla\x1b[0m\nworld\n";
    expect(std.mem.eql(u8, rendered.asSlice(), expected)).toBe(true);

    expect(checkDiffDistance("Roses are red", "Roses are green", " ", 2)).toBe(true);
    expect(std.mem.eql(u8, splitFromMode("char"), "")).toBe(true);
    expect(std.mem.eql(u8, splitFromMode("line"), "\n")).toBe(true);
});

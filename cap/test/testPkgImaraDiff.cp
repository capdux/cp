// Tests for imara-diff (crates.io/imara-diff@0.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Algorithm,
    InternedInput,
    Diff,
    Hunk,
    UnifiedDiffConfig,
    UnifiedDiffBuilder,
} from "imara-diff";

test("imara-diff: Histogram & Myers basic line diff and unified diff output", () => {
    const alloc = std.testing.allocator;
    const before =
        "fn foo() -> Bar {\n" ++
        "    let mut foo = 2;\n" ++
        "    foo *= 50;\n" ++
        "    println!(\"hello world\")\n" ++
        "}\n";
    const after =
        "// lorem ipsum\n" ++
        "fn foo() -> Bar {\n" ++
        "    let mut foo = 2;\n" ++
        "    foo *= 50;\n" ++
        "    println!(\"hello world\");\n" ++
        "    println!(\"{foo}\");\n" ++
        "}\n" ++
        "// foo\n";

    let input = try InternedInput.fromLines(alloc, before, after);
    defer input.deinit();

    let diff_hist = try Diff.compute(alloc, .histogram, &input);
    defer diff_hist.deinit();
    diff_hist.postprocessLines(&input);

    expect(diff_hist.countRemovals()).toBe(1);
    expect(diff_hist.countAdditions()).toBe(4);
    expect(diff_hist.isRemoved(0)).toBe(false);
    expect(diff_hist.isRemoved(3)).toBe(true);
    expect(diff_hist.isAdded(0)).toBe(true);

    const builder = diff_hist.unifiedDiff(&input, UnifiedDiffConfig.default());
    const unified = try builder.build(alloc);
    defer alloc.free(unified);

    const expected =
        "@@ -1,5 +1,8 @@\n" ++
        "+// lorem ipsum\n" ++
        " fn foo() -> Bar {\n" ++
        "     let mut foo = 2;\n" ++
        "     foo *= 50;\n" ++
        "-    println!(\"hello world\")\n" ++
        "+    println!(\"hello world\");\n" ++
        "+    println!(\"{foo}\");\n" ++
        " }\n" ++
        "+// foo\n";
    expect(std.mem.eql(u8, unified, expected)).toBe(true);

    // Myers and MyersMinimal must agree on edit counts
    let diff_myers = try Diff.compute(alloc, .myers, &input);
    defer diff_myers.deinit();
    diff_myers.postprocessLines(&input);
    expect(diff_myers.countRemovals()).toBe(1);
    expect(diff_myers.countAdditions()).toBe(4);

    let diff_min = try Diff.compute(alloc, .myers_minimal, &input);
    defer diff_min.deinit();
    expect(diff_min.countRemovals()).toBe(1);
    expect(diff_min.countAdditions()).toBe(4);
});

test("imara-diff: Hunk iteration, inversion, identical/disjoint inputs", () => {
    const alloc = std.testing.allocator;

    // Identical inputs
    let same = try InternedInput.fromLines(alloc, "a\nb\nc\n", "a\nb\nc\n");
    defer same.deinit();
    let d_same = try Diff.compute(alloc, .histogram, &same);
    defer d_same.deinit();
    expect(d_same.isEmpty()).toBe(true);
    let it_same = d_same.hunks();
    expect(it_same.next() == null).toBe(true);

    // Pure insertion + pure removal
    let input = try InternedInput.fromLines(alloc, "a\nb\nc\nd\n", "a\nx\nb\nd\n");
    defer input.deinit();
    let d = try Diff.compute(alloc, .myers, &input);
    defer d.deinit();

    let it = d.hunks();
    const h1 = it.next().?;
    expect(h1.isPureInsertion()).toBe(true);
    expect(h1.after.len()).toBe(1);

    const h2 = it.next().?;
    expect(h2.isPureRemoval()).toBe(true);
    expect(h2.before.len()).toBe(1);
    expect(it.next() == null).toBe(true);

    const inv = h1.invert();
    expect(inv.isPureRemoval()).toBe(true);

    const cnt = d.counter();
    expect(cnt.insertions).toBe(1);
    expect(cnt.removals).toBe(1);
    expect(cnt.total()).toBe(2);
});

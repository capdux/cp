// cap/test/testCapPatchAider.cp
// Unit tests for @cap/patch Aider SEARCH/REPLACE tolerant block patch engine.

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    AiderPatchError,
    parseAiderSearchReplaceBlocks,
    applyAiderSearchReplace,
    applyAiderSearchReplaceBlocks,
    parseV4aPatch,
} from "@cap/patch";

test("1. @cap/patch Aider — exact match single block", () => {
    const alloc = std.testing.allocator;
    const orig =
        "pub fn greet(name: []const u8): void {\n" ++
        "    const msg = \"hello\";\n" ++
        "    _ = name;\n" ++
        "    _ = msg;\n" ++
        "}\n";
    const block =
        "<<<<<<< SEARCH\n" ++
        "    const msg = \"hello\";\n" ++
        "=======\n" ++
        "    const msg = \"hi there\";\n" ++
        ">>>>>>> REPLACE";

    let maybe_out = applyAiderSearchReplace(alloc, orig, block);
    expect_eq(maybe_out != null, true);
    let out = maybe_out.?;
    defer out.deinit();

    const expected =
        "pub fn greet(name: []const u8): void {\n" ++
        "    const msg = \"hi there\";\n" ++
        "    _ = name;\n" ++
        "    _ = msg;\n" ++
        "}\n";
    expect_eq(std.mem.eql(u8, out.asSlice(), expected), true);
});

test("2. @cap/patch Aider — trailing-whitespace-tolerant fallback", () => {
    const alloc = std.testing.allocator;
    const orig =
        "fn calc(): i32 {   \n" ++
        "    let x: i32 = 1;\t \n" ++
        "    return x + 1;\n" ++
        "}\n";
    const block =
        "<<<<<<< SEARCH\n" ++
        "fn calc(): i32 {\n" ++
        "    let x: i32 = 1;\n" ++
        "=======\n" ++
        "fn calc(): i32 {\n" ++
        "    let x: i32 = 41;\n" ++
        ">>>>>>> REPLACE";

    let maybe_out = applyAiderSearchReplace(alloc, orig, block);
    expect_eq(maybe_out != null, true);
    let out = maybe_out.?;
    defer out.deinit();

    expect_eq(std.mem.indexOf(u8, out.asSlice(), "let x: i32 = 41;") != null, true);
    expect_eq(std.mem.indexOf(u8, out.asSlice(), "return x + 1;") != null, true);
});

test("3. @cap/patch Aider — multi-block sequential edit with exact & fuzzy counts", () => {
    const alloc = std.testing.allocator;
    const orig =
        "const A = 1;\n" ++
        "const B = 2;   \n" ++
        "const B2 = 22;\n" ++
        "const C = 3;\n";
    const edits =
        "Some LLM explanation text...\n" ++
        "<<<<<<< SEARCH\n" ++
        "const A = 1;\n" ++
        "=======\n" ++
        "const A = 10;\n" ++
        ">>>>>>> REPLACE\n" ++
        "\n" ++
        "<<<<<<< SEARCH\n" ++
        "const B = 2;\n" ++
        "const B2 = 22;\n" ++
        "=======\n" ++
        "const B = 20;\n" ++
        "const B2 = 220;\n" ++
        ">>>>>>> REPLACE\n" ++
        "<<<<<<< SEARCH\n" ++
        "const C = 3;\n" ++
        "=======\n" ++
        ">>>>>>> REPLACE\n";

    let res = try applyAiderSearchReplaceBlocks(alloc, orig, edits);
    defer res.deinit();

    expect_eq(res.blocks_applied, 3);
    expect_eq(res.exact_matches, 2);
    expect_eq(res.fuzzy_matches, 1);
    expect_eq(std.mem.indexOf(u8, res.asSlice(), "const A = 10;") != null, true);
    expect_eq(std.mem.indexOf(u8, res.asSlice(), "const B = 20;") != null, true);
    expect_eq(std.mem.indexOf(u8, res.asSlice(), "const C = 3;") == null, true);
});

test("4. @cap/patch Aider — unmatched search & malformed block errors (0-leak)", () => {
    const alloc = std.testing.allocator;
    const orig = "const X = 1;\n";

    const missing_block =
        "<<<<<<< SEARCH\n" ++
        "const NON_EXISTENT = 999;\n" ++
        "=======\n" ++
        "const Y = 2;\n" ++
        ">>>>>>> REPLACE";

    const single_res = applyAiderSearchReplace(alloc, orig, missing_block);
    expect_eq(single_res == null, true);

    let got_not_found = false;
    let multi_res = applyAiderSearchReplaceBlocks(alloc, orig, missing_block) catch |e| {
        if (e == AiderPatchError.SearchBlockNotFound) {
            got_not_found = true;
        }
        null
    };
    expect_eq(multi_res == null, true);
    expect_eq(got_not_found, true);

    // Malformed block (missing REPLACE marker)
    const malformed =
        "<<<<<<< SEARCH\n" ++
        "const X = 1;\n" ++
        "=======\n" ++
        "const X = 2;\n";
    let got_malformed = false;
    let bad_blocks = parseAiderSearchReplaceBlocks(alloc, malformed) catch |e| {
        if (e == AiderPatchError.MalformedBlock) {
            got_malformed = true;
        }
        null
    };
    expect_eq(bad_blocks == null, true);
    expect_eq(got_malformed, true);
});

test("5. @cap/patch backward compatibility — existing V4A API unaffected", () => {
    const alloc = std.testing.allocator;
    const v4a =
        "*** Begin Patch\n" ++
        "*** Add File: hello.txt\n" ++
        "+hello world\n" ++
        "*** End Patch\n";
    let parsed = try parseV4aPatch(alloc, v4a);
    defer parsed.deinit();
    expect_eq(parsed.opCount(), 1);
});

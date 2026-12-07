// Tests for help-me (npm/help-me@5.0.0)
const std = @import("std");
import { mkdirAll, writeFile, rmdirRecursive } from "cap:sys";
import {
    HelpMe,
    HelpMeOptions,
    HelpMeError,
    isDirectory,
    matchHelpPattern,
    helpMe,
    help,
} from "../../packages/help-me/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Validation errors
    try std.testing.expectError(HelpMeError.MissingDir, helpMe(HelpMeOptions {}));
    try std.testing.expectError(HelpMeError.NotADirectory, helpMe(HelpMeOptions { dir: "/nonexistent_help_me_dir_xyz" }));
    try std.testing.expect(!isDirectory("/nonexistent_help_me_dir_xyz"));

    // Pattern matching
    const p1: [1][]const u8 = ["hel"];
    try std.testing.expect(matchHelpPattern("hello.txt", p1[0..1]));
    const p2: [2][]const u8 = ["sub", "cmd"];
    try std.testing.expect(matchHelpPattern("subcommand cmdline.txt", p2[0..2]));
    try std.testing.expect(!matchHelpPattern("other.txt", p1[0..1]));

    // Temporary help directory fixture
    const tmp_path = "/tmp/cp_test_help_me_dir";
    rmdirRecursive(tmp_path) catch {};
    try mkdirAll(tmp_path, 0o755);
    defer rmdirRecursive(tmp_path) catch {};

    try writeFile("/tmp/cp_test_help_me_dir/help.txt", "Default help content\n", 0o644);
    try writeFile("/tmp/cp_test_help_me_dir/hello.txt", "Hello help!\n", 0o644);
    try writeFile("/tmp/cp_test_help_me_dir/hello world.txt", "Hello world help!\n", 0o644);
    try writeFile("/tmp/cp_test_help_me_dir/alpha.txt", "Alpha\n", 0o644);
    try writeFile("/tmp/cp_test_help_me_dir/alphabet.txt", "Alphabet\n", 0o644);

    const hm = try helpMe(HelpMeOptions { dir: tmp_path });

    // Default help when args empty
    const empty: [0][]const u8 = [];
    const def_out = try hm.createOutput(alloc, empty[0..0]);
    defer alloc.free(def_out);
    try std.testing.expectEqualStrings("Default help content\n", def_out);

    // Exact match disambiguation: "hello" matches "hello.txt" and "hello world.txt", picks exact "hello.txt"
    const exact_out = try hm.createOutputFromStr(alloc, "hello");
    defer alloc.free(exact_out);
    try std.testing.expectEqualStrings("Hello help!\n", exact_out);

    // Multi-word match
    const multi_out = try hm.createOutputFromStr(alloc, "hello world");
    defer alloc.free(multi_out);
    try std.testing.expectEqualStrings("Hello world help!\n", multi_out);

    // Ambiguous prefix without exact match -> disambiguation list
    const amb_out = try hm.createOutputFromStr(alloc, "alp");
    defer alloc.free(amb_out);
    try std.testing.expect(std.mem.indexOf(u8, amb_out, "There are 2 help pages") != null);
    try std.testing.expect(std.mem.indexOf(u8, amb_out, "  * alpha\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, amb_out, "  * alphabet\n") != null);

    // Missing help file -> NoSuchHelpFile from createOutput, fallback from toString / help()
    const missing: [1][]const u8 = ["nonexistent"];
    try std.testing.expectError(HelpMeError.NoSuchHelpFile, hm.createOutput(alloc, missing[0..1]));
    const fallback_out = try help(alloc, HelpMeOptions { dir: tmp_path }, missing[0..1]);
    defer alloc.free(fallback_out);
    try std.testing.expectEqualStrings("no such help file: nonexistent.\n\nDefault help content\n", fallback_out);
}

// Source: cp/cap/test/test_shell_parser_production_deep.cp
const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import cap from "cap";
import {
    ShellError,
    PosixTokenKind,
    deinitTokens,
    tokenize,
    RedirectKind,
    ListOp,
    parseScript,
    posixNeedsQuoting,
    quoteArg,
    joinCommand,
} from "cap:shell";

fn test_case_1(): void! {
    const alloc = std.testing.allocator;
    const input = "FOO=bar BAZ=\"hello \\\"world\\\" $USER\" 'a b' c\\ d # comment\n";
    const tokens = try tokenize(alloc, input);
    defer deinitTokens(alloc, tokens);

    expect_eq(tokens.len, 4);
    expect_eq(tokens[0].kind, PosixTokenKind.Word);
    expect_eq(std.mem.eql(u8, tokens[0].value, "FOO=bar"), true);
    expect_eq(tokens[0].quoted, false);
    expect_eq(tokens[0].has_var, false);

    expect_eq(std.mem.eql(u8, tokens[1].value, "BAZ=hello \"world\" $USER"), true);
    expect_eq(tokens[1].quoted, true);
    expect_eq(tokens[1].has_var, true);

    expect_eq(std.mem.eql(u8, tokens[2].value, "a b"), true);
    expect_eq(tokens[2].quoted, true);
    expect_eq(tokens[2].has_var, false);

    expect_eq(std.mem.eql(u8, tokens[3].value, "c d"), true);
    expect_eq(tokens[3].quoted, false);
}
test("shell_parser: lexer quotes, escapes, vars and assignments", () => {
    test_case_1() catch { expect_true(false); };
});

fn test_case_2(): void! {
    const alloc = std.testing.allocator;
    const input = "FOO=bar BAZ=\"1 2\" cmd arg1 > out.txt 2>&1 | grep ok && echo done || echo fail; sleep 1 &";
    let script = try parseScript(alloc, input);
    defer script.deinit(alloc);

    expect_eq(script.items.len, 4);

    // Item 0: FOO=bar BAZ="1 2" cmd arg1 > out.txt 2>&1 | grep ok &&
    const item0 = script.items[0];
    expect_eq(item0.op ?? unreachable, ListOp.And);
    expect_eq(item0.pipeline.background, false);
    expect_eq(item0.pipeline.commands.len, 2);

    const cmd0 = item0.pipeline.commands[0];
    expect_eq(cmd0.assignments.len, 2);
    expect_eq(std.mem.eql(u8, cmd0.assignments[0].name, "FOO"), true);
    expect_eq(std.mem.eql(u8, cmd0.assignments[0].value, "bar"), true);
    expect_eq(std.mem.eql(u8, cmd0.assignments[1].name, "BAZ"), true);
    expect_eq(std.mem.eql(u8, cmd0.assignments[1].value, "1 2"), true);

    expect_eq(cmd0.argv.len, 2);
    expect_eq(std.mem.eql(u8, cmd0.argv[0], "cmd"), true);
    expect_eq(std.mem.eql(u8, cmd0.argv[1], "arg1"), true);

    expect_eq(cmd0.redirects.len, 2);
    expect_eq(cmd0.redirects[0].kind, RedirectKind.Out);
    expect_eq(std.mem.eql(u8, cmd0.redirects[0].target, "out.txt"), true);
    expect_eq(cmd0.redirects[1].kind, RedirectKind.ErrToOut);

    const cmd1 = item0.pipeline.commands[1];
    expect_eq(cmd1.argv.len, 2);
    expect_eq(std.mem.eql(u8, cmd1.argv[0], "grep"), true);
    expect_eq(std.mem.eql(u8, cmd1.argv[1], "ok"), true);

    // Item 1: echo done ||
    expect_eq(script.items[1].op ?? unreachable, ListOp.Or);
    expect_eq(std.mem.eql(u8, script.items[1].pipeline.commands[0].argv[1], "done"), true);

    // Item 2: echo fail;
    expect_eq(script.items[2].op ?? unreachable, ListOp.Seq);
    expect_eq(std.mem.eql(u8, script.items[2].pipeline.commands[0].argv[1], "fail"), true);

    // Item 3: sleep 1 &
    expect_eq(script.items[3].op ?? unreachable, ListOp.Seq);
    expect_eq(script.items[3].pipeline.background, true);
    expect_eq(std.mem.eql(u8, script.items[3].pipeline.commands[0].argv[0], "sleep"), true);
}
test("shell_parser: AST pipeline, redirects and list operators", () => {
    test_case_2() catch { expect_true(false); };
});

fn test_case_3(): void! {
    const alloc = std.testing.allocator;

    try std.testing.expectError(ShellError.UnterminatedQuote, tokenize(alloc, "echo 'unclosed"));
    try std.testing.expectError(ShellError.UnterminatedQuote, tokenize(alloc, "echo \"unclosed"));
    try std.testing.expectError(ShellError.TrailingEscape, tokenize(alloc, "echo hello\\"));

    try std.testing.expectError(ShellError.UnexpectedToken, parseScript(alloc, "a | | b"));
    try std.testing.expectError(ShellError.UnexpectedToken, parseScript(alloc, "| a"));
    try std.testing.expectError(ShellError.UnexpectedToken, parseScript(alloc, "a &&"));
    try std.testing.expectError(ShellError.UnexpectedToken, parseScript(alloc, "echo >"));
}
test("shell_parser: error handling for quotes, trailing escape and invalid syntax", () => {
    test_case_3() catch { expect_true(false); };
});

fn test_case_4(): void! {
    const alloc = std.testing.allocator;

    expect_eq(posixNeedsQuoting("safe_arg-1.txt"), false);
    expect_eq(posixNeedsQuoting("a b"), true);
    expect_eq(posixNeedsQuoting(""), true);

    const q_empty = try quoteArg(alloc, "");
    defer alloc.free(q_empty);
    expect_eq(std.mem.eql(u8, q_empty, "''"), true);

    const q_inject = try quoteArg(alloc, "it's $HOME; rm -rf /");
    defer alloc.free(q_inject);
    expect_eq(std.mem.eql(u8, q_inject, "'it'\\''s $HOME; rm -rf /'"), true);

    const args_arr: [4][]const u8 = [ "echo", "hello world", "it's", "" ];
    const args: []const []const u8 = args_arr[0..];
    const joined = try joinCommand(alloc, args);
    defer alloc.free(joined);
    expect_eq(std.mem.eql(u8, joined, "echo 'hello world' 'it'\\''s' ''"), true);

    const tokens = try tokenize(alloc, joined);
    defer deinitTokens(alloc, tokens);
    expect_eq(tokens.len, 4);
    expect_eq(std.mem.eql(u8, tokens[0].value, "echo"), true);
    expect_eq(std.mem.eql(u8, tokens[1].value, "hello world"), true);
    expect_eq(std.mem.eql(u8, tokens[2].value, "it's"), true);
    expect_eq(std.mem.eql(u8, tokens[3].value, ""), true);
}
test("shell_parser: quoteArg and joinCommand roundtrip", () => {
    test_case_4() catch { expect_true(false); };
});

fn test_case_5(): void! {
    const alloc = std.testing.allocator;
    let script = try cap.shell.parseScript(alloc, "cat < in.txt >> out.log 2>> err.log &> all.log");
    defer script.deinit(alloc);

    expect_eq(script.items.len, 1);
    const cmd = script.items[0].pipeline.commands[0];
    expect_eq(cmd.redirects.len, 4);
    expect_eq(cmd.redirects[0].kind, RedirectKind.In);
    expect_eq(cmd.redirects[1].kind, RedirectKind.Append);
    expect_eq(cmd.redirects[2].kind, RedirectKind.ErrAppend);
    expect_eq(cmd.redirects[3].kind, RedirectKind.BothOut);

    const q = try cap.shell.quoteArg(alloc, "a b");
    defer alloc.free(q);
    expect_eq(std.mem.eql(u8, q, "'a b'"), true);
}
test("shell_parser: cap.shell_parser dynamic mount and zero-leak check", () => {
    test_case_5() catch { expect_true(false); };
});

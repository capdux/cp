// cap/test/testPkgTerminalLink.cp — Tests for terminal-link package
import { test, expect } from "cap:test";
import {
    OSC,
    BEL,
    Target,
    Fallback,
    Options,
    TerminalEnv,
    supportsHyperlinksEnv,
    ansiLink,
    isSupported,
    isStderrSupported,
    terminalLink,
    terminalLinkDefault,
    terminalLinkStderr,
} from "terminal-link";

const std = @import("std");

fn customFallback(allocator: std.mem.Allocator, text: []const u8, url: []const u8): anyerror![]u8 {
    return std.fmt.allocPrint(allocator, "{s} ({s})", .{ text, url });
}

test("terminal-link: supported terminal emits OSC 8 hyperlink", () => {
    const alloc = std.heap.page_allocator;
    const linked = try terminalLink(alloc, "My Website", "https://sindresorhus.com", Options{
        supported_override: true,
    });
    defer alloc.free(linked);

    const expected = "\x1b]8;;https://sindresorhus.com\x07My Website\x1b]8;;\x07";
    expect(std.mem.eql(u8, linked, expected)).toBe(true);

    const direct = try ansiLink(alloc, "Docs", "https://example.com");
    defer alloc.free(direct);
    expect(std.mem.startsWith(u8, direct, OSC)).toBe(true);
    expect(std.mem.endsWith(u8, direct, BEL)).toBe(true);
});

test("terminal-link: unsupported fallback modes (default, disabled, custom)", () => {
    const alloc = std.heap.page_allocator;

    const def_out = try terminalLink(alloc, "My Website", "https://sindresorhus.com", Options{
        supported_override: false,
    });
    defer alloc.free(def_out);
    expect(std.mem.eql(u8, def_out, "My Website https://sindresorhus.com")).toBe(true);

    const disabled_out = try terminalLink(alloc, "My Website", "https://sindresorhus.com", Options{
        fallback: Fallback.disabled,
        supported_override: false,
    });
    defer alloc.free(disabled_out);
    expect(std.mem.eql(u8, disabled_out, "My Website")).toBe(true);

    const custom_out = try terminalLink(alloc, "My Website", "https://sindresorhus.com", Options{
        fallback: Fallback{ custom: &customFallback },
        supported_override: false,
    });
    defer alloc.free(custom_out);
    expect(std.mem.eql(u8, custom_out, "My Website (https://sindresorhus.com)")).toBe(true);
});

test("terminal-link: stderr helper and environment capability detection", () => {
    const alloc = std.heap.page_allocator;

    const err_link = try terminalLinkStderr(alloc, "Err", "https://err.example", Options{
        supported_override: true,
    });
    defer alloc.free(err_link);
    expect(std.mem.eql(u8, err_link, "\x1b]8;;https://err.example\x07Err\x1b]8;;\x07")).toBe(true);

    const def_call = try terminalLinkDefault(alloc, "Plain", "https://plain.example");
    defer alloc.free(def_call);
    expect(def_call.len > 0).toBe(true);
    expect(isSupported() == false || isSupported() == true).toBe(true);
    expect(isStderrSupported() == false || isStderrSupported() == true).toBe(true);

    expect(supportsHyperlinksEnv(TerminalEnv{ force_hyperlink: "1" })).toBe(true);
    expect(supportsHyperlinksEnv(TerminalEnv{ force_hyperlink: "0", is_tty: true, wt_session: "1" })).toBe(false);
    expect(supportsHyperlinksEnv(TerminalEnv{ is_tty: true, term_program: "WezTerm" })).toBe(true);
    expect(supportsHyperlinksEnv(TerminalEnv{ is_tty: true, term_program: "iTerm.app", term_program_version: "3.4.0" })).toBe(true);
    expect(supportsHyperlinksEnv(TerminalEnv{ is_tty: true, term_program: "iTerm.app", term_program_version: "3.0.9" })).toBe(false);
    expect(supportsHyperlinksEnv(TerminalEnv{ is_tty: true, vte_version: "5201" })).toBe(true);
    expect(supportsHyperlinksEnv(TerminalEnv{ is_tty: false, term_program: "WezTerm" })).toBe(false);
});

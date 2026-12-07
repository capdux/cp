// Tests for has-ansi (npm has-ansi@6.0.2 1:1 port)

import { test, expect } from "cap:test";
import { hasAnsi } from "../../packages/has-ansi/src/index.cp";

test("1. has-ansi — detects CSI / SGR / OSC / C1 ANSI escape codes", () => {
    expect(hasAnsi("\x1b[4mUnicorn\x1b[0m")).toBe(true);
    expect(hasAnsi("\x1b[31mred\x1b[39m")).toBe(true);
    expect(hasAnsi("\x1b[1;32mbold green\x1b[0m")).toBe(true);
    expect(hasAnsi("hello \x1b]8;;https://example.com\x07link\x1b]8;;\x07")).toBe(true);
    expect(hasAnsi("\x9b31mC1 CSI\x9b0m")).toBe(true);
});

test("2. has-ansi — returns false for plain text and empty string", () => {
    expect(hasAnsi("")).toBe(false);
    expect(hasAnsi("plain text")).toBe(false);
    expect(hasAnsi("cake [31m without esc")).toBe(false);
    expect(hasAnsi("Unicode 🦄 日本語")).toBe(false);
});

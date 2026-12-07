// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export enum Stream {
    Stdout,
    Stderr
}

export fn getEnv(name: [*:0]&u8!): (&[]u8)?;
export fn envEq(val: (&[]u8)?, expected: &[]u8): bool;
export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn isATty(stream: Stream): bool;
export fn on(stream: Stream): bool;
export fn supportsUnicodeFromEnv(is_windows: bool, has_ci: bool, has_wt: bool, conemu_task: (&[]u8)?, term_program: (&[]u8)?, term: (&[]u8)?, lc_all: (&[]u8)?, lc_ctype: (&[]u8)?, lang: (&[]u8)?): bool;
export fn supportsUnicode(): bool;

// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export fn getEnv(name: [:0:const]u8): (&[]u8)?;
export fn hasUnicodeWithEnv(is_win: bool, lc_all: (&[]u8)?, lc_ctype: (&[]u8)?, lang: (&[]u8)?): bool;
export fn hasUnicode(): bool;

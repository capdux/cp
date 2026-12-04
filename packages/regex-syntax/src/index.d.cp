// Type definitions for CP

import { ParseResult, Parser } from "./parser.cp";
import { isUnicodeWordCharacter } from "./unicode.cp";
import { isMetaCharacter } from "./legacy.cp";
export fn parse(pattern: string): ParseResult;
export fn isWordCharacter(c: u32): bool;
export fn tryIsWordCharacter(c: u32): bool?;
export fn isEscapeableCharacter(c: u32): bool;

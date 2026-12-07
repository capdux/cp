// Type definitions for CP

import { UNICODE_VERSION_MAJOR, UNICODE_VERSION_MINOR, UNICODE_VERSION_PATCH, CharRange, ID_START_TABLE, ID_CONTINUE_TABLE, bsearchRangeTable, derivedIdStart, derivedIdContinue } from "./tables.cp";
export fn isIdStart(c: u21): bool;
export fn isIdContinue(c: u21): bool;
export fn isAsciiIdStart(b: u8): bool;
export fn isAsciiIdContinue(b: u8): bool;
export fn isValidIdentifier(s: &[]u8): bool;
export class UnicodeID {
    fn isIdStartChar(c: u21): bool;
    fn isIdContinueChar(c: u21): bool;
}


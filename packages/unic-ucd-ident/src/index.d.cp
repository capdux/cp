// Type definitions for CP

import { BinaryProperty, BinaryPropertyConfig, CharSetRangeEntry, CharSetTable, binaryAbbrName, binaryHumanName, binaryLongName, parseBinaryStr } from "unic-char-property";
import { UnicodeVersion, UNICODE_VERSION as UCD_VERSION } from "unic-ucd-version";
import { isIdStart as uidIsIdStart, isIdContinue as uidIsIdContinue } from "unicode-id";
import { isXidStart as uxidIsXidStart, isXidContinue as uxidIsXidContinue } from "unicode-xid";
export fn PredicateBinaryProperty(comptime abbr: &[]u8, comptime long: &[]u8, comptime human: &[]u8, comptime pred: (u32) => bool): type;
export fn xidStartPred(ch: u32): bool;
export fn xidContinuePred(ch: u32): bool;
export fn isXidStart(ch: u32): bool;
export fn isXidContinue(ch: u32): bool;
export fn idStartPred(ch: u32): bool;
export fn idContinuePred(ch: u32): bool;
export fn isIdStart(ch: u32): bool;
export fn isIdContinue(ch: u32): bool;
export fn isPatternSyntax(ch: u32): bool;
export fn isPatternWhitespace(ch: u32): bool;

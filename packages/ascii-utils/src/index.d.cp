// Type definitions for CP

import { isAscii as capIsAscii, isAlpha as capIsAlpha, isDigit as capIsDigit, isAlnum as capIsAlnum, isHexDigit as capIsHexDigit, isSpace as capIsSpace, isControl as capIsControl, isPrintable as capIsPrintable, toLowerByte as capToLowerByte, toUpperByte as capToUpperByte, trimStart as capTrimStart, trimEnd as capTrimEnd, trim as capTrim, toLower as capToLower, toUpper as capToUpper, eqIgnoreCase as capEqIgnoreCase } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import { AsciiError } from "./errors.cp";
export class Check {
    fn isLetter(b: u8): bool;
    fn isLower(b: u8): bool;
    fn isUpper(b: u8): bool;
    fn isDigit(b: u8): bool;
    fn isSpace(b: u8): bool;
    fn isControl(b: u8): bool;
    fn isPrintable(b: u8): bool;
    fn isUsAscii(b: u8): bool;
    fn isExtended(b: u8): bool;
    fn isLetterChar(cp: u32): bool;
    fn isLowerChar(cp: u32): bool;
    fn isUpperChar(cp: u32): bool;
    fn isDigitChar(cp: u32): bool;
    fn isSpaceChar(cp: u32): bool;
    fn isControlChar(cp: u32): bool;
    fn isPrintableChar(cp: u32): bool;
    fn isUsAsciiChar(cp: u32): bool;
    fn isExtendedChar(cp: u32): bool;
}

export fn checkAsciiPrintable(name: &[]u8): AsciiError?;
export fn isAscii(s: &[]u8): bool;
export fn isAlnum(b: u8): bool;
export fn isHexDigit(b: u8): bool;
export fn trimStart(s: &[]u8): &[]u8;
export fn trimEnd(s: &[]u8): &[]u8;
export fn trim(s: &[]u8): &[]u8;
export fn toLowerByte(b: u8): u8;
export fn toUpperByte(b: u8): u8;
export fn toLower(s: &[]u8, out: []u8): usize;
export fn toUpper(s: &[]u8, out: []u8): usize;
export fn eqIgnoreCase(a: &[]u8, b: &[]u8): bool;

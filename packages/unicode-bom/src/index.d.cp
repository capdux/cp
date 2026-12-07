// Type definitions for CP

import { exists, readFileSync } from "cap:fs";
export fn compareTailWithLen(slice: &[]u8, min_len: usize, expected: &[]u8, from_idx: usize): bool;
export fn compareTailFrom(slice: &[]u8, expected: &[]u8, from_idx: usize): bool;
export fn compareTail(slice: &[]u8, expected: &[]u8): bool;
export enum Bom {
    Null,
    Bocu1,
    Gb18030,
    Scsu,
    UtfEbcdic,
    Utf1,
    Utf7,
    Utf8,
    Utf16Be,
    Utf16Le,
    Utf32Be,
    Utf32Le
}

export fn detectBom(slice: &[]u8): Bom;
export fn detectBomFromPath(path: &[]u8): !Bom;
export fn stripBom(slice: &[]u8): &[]u8;

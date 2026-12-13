// Type definitions for CP

import { VERSION as TZ_VERSION, TZNAME_COUNT, TZNAME_TO_OFFSET, TzNameOffset } from "./tzname.cp";
export enum Ordering {
    Less,
    Equal,
    Greater
}

export class TimeZoneEntry {
    name: string,
    data: &[]u8,
}

export fn toAsciiLower(b: u8): u8;
export fn cmpIgnoreAsciiCase(s1: string, s2: string): Ordering;
export fn findIndex(query_name: string): usize?;
export fn get(name: string): TimeZoneEntry?;
export fn contains(name: string): bool;
export fn count(): usize;
export fn rawDatabase(): &[]u8;
export class TimeZoneNameIter {
    pos: usize,
    fn init(): TimeZoneNameIter;
    fn next(_: auto): string?;
    fn remaining(): usize;
    fn count(_: auto): usize;
    fn clone(): TimeZoneNameIter;
}

export fn available(): TimeZoneNameIter;

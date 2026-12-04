// Type definitions for CP

import { isDigit, strEq, findByte } from "cap:ascii";
export enum Ordering {
    Less,
    Equal,
    Greater
}

export class Error {
    _unused: u8,
    fn new(): Error;
    fn message(): string;
}

export class SystemTime {
    secs: u64,
    nanos: u32,
    fn fromUnixSecs(secs: u64): SystemTime;
    fn fromUnixDuration(secs: u64, nanos: u32): SystemTime;
    fn durationSinceEpoch(): u64;
    fn addSecs(delta: u64): SystemTime;
    fn subSecs(delta: u64): SystemTime?;
    fn cmp(other: SystemTime): Ordering;
    fn partialCmp(other: SystemTime): Ordering?;
}

export class ParseDateResult {
    ok: bool,
    time: SystemTime,
    err: Error,
}

export trait From {
    fn from(val: T): Self;
}

export trait TryFrom {
    fn tryFrom(val: T): Self?;
}

export trait FromStr {
    fn fromStr(s: string): Self?;
}

export trait Ord {
    fn cmp(other: Self): Ordering;
}

export trait PartialOrd {
    fn partialCmp(other: Self): Ordering?;
}

export trait Display {
    fn fmt(): &[]u8;
}

export trait Default {
    fn default(): Self;
}

export class HttpDate {
    sec: u8,
    min: u8,
    hour: u8,
    day: u8,
    mon: u8,
    year: u16,
    wday: u8,
    fn eq(other: HttpDate): bool;
    fn isValid(): bool;
    fn fromSystemTime(v: SystemTime): HttpDate;
    fn toSystemTime(): SystemTime;
    fn fromStr(s: string): HttpDate?;
    fn formatInto(out: []u8): usize;
    fn formatFixed(): [29]u8;
    fn cmp(other: HttpDate): Ordering;
    fn partialCmp(other: HttpDate): Ordering?;
    fn toHttpDateTime(): HttpDateTime;
    fn fromHttpDateTime(dt: HttpDateTime): HttpDate?;
}

export class HttpDateTime {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    weekday: u8,
    valid: bool,
}

export fn invalidDateTime(): HttpDateTime;
export fn isOws(b: u8): bool;
export fn isAsciiWhitespace(b: u8): bool;
export fn isAsciiStr(s: string): bool;
export fn trimAsciiWhitespace(input: string): string;
export fn isLeapYear(y: u16): bool;
export fn monthCumulativeDays(mon: u8): u64;
export fn daysInMonth(y: u16, m: u8): u8;
export fn daysFromCivil(year: u16, month: u8, day: u8): u64;
export fn buildValidated(year: i32, month: i32, day: i32, hour: i32, minute: i32, second: i32): HttpDateTime;
export fn parse2Digits(s: string, pos: usize): i32;
export fn parse4Digits(s: string, pos: usize): i32;
export fn parseMonth(s: string, pos: usize): i32;
export fn parseShortWeekdayIso(s: string, pos: usize): u8;
export fn parseLongWeekdayIso(s: string): u8;
export fn isShortWeekday(s: string, pos: usize): bool;
export fn isLongWeekday(s: string): bool;
export fn parseImfFixdateStrict(s: string): HttpDate?;
export fn parseRfc850Strict(s: string): HttpDate?;
export fn parseAsctimeStrict(s: string): HttpDate?;
export fn parseImfFixdate(s: string): HttpDateTime;
export fn parseRfc850(s: string): HttpDateTime;
export fn parseAsctime(s: string): HttpDateTime;
export fn parse_http_date(s: string): SystemTime?;
export fn parse_http_date_result(s: string): ParseDateResult;
export fn fmt_http_date(d: SystemTime): [29]u8;
export fn fmt_http_date_into(d: SystemTime, out: []u8): usize;
export fn parseHttpDate(input: string): HttpDateTime;
export fn toUnixSeconds(dt: HttpDateTime): i64;
export fn fromUnixSeconds(ts: i64): HttpDateTime;
export fn weekdayName(wd: u8): string;
export fn isoWeekdayName(wday: u8): string;
export fn monthName(m: u8): string;
export fn formatImfFixdate(dt: HttpDateTime, out: []u8): usize;
export fn formatUnixHttpDate(ts: i64, out: []u8): usize;
export fn parseUnixSeconds(input: string): i64;

// Type definitions for CP

import { Options, DateCode, parseDateCode, writeDate, isDate, isGeneral } from "./date.cp";
import { FracResult, frac, commaify, generalFmtInt, generalFmtNum, writeNum } from "./number.cp";
export union Value {
    number: f64,
    text: &[]u8,
    boolean: bool,
    empty: void,
}

export class FormatTable {
    entries: [392](&[]u8)?,
    fn init(): FormatTable;
    fn initDefaults(_: auto);
    fn load(_: auto, fmt: &[]u8, idx: usize?): usize;
    fn resolve(idx: usize): &[]u8;
}

export fn defaultMap(idx: usize): usize;
export fn defaultStr(idx: usize): (&[]u8)?;
export fn splitFmt(allocator: std.mem.Allocator, fmt: &[]u8): ![]&[]u8;
export class ChosenFmt {
    flen: usize,
    fmt: &[]u8,
}

export fn checkCondition(v: f64, section: &[]u8): bool?;
export fn chooseFmt(allocator: std.mem.Allocator, f: &[]u8, v: Value): !ChosenFmt;
export class Token {
    kind: u8,
    text: &[]u8,
}

export fn evalFmt(allocator: std.mem.Allocator, fmt: &[]u8, v: Value, opts: Options, flen: usize): ![]u8;
export fn generalFmt(allocator: std.mem.Allocator, v: Value): ![]u8;
export fn format(allocator: std.mem.Allocator, fmt: &[]u8, v: Value, opts: Options): ![]u8;
export fn formatId(allocator: std.mem.Allocator, table: &FormatTable, fmtId: usize, v: Value, opts: Options): ![]u8;

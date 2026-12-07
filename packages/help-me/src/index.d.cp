// Type definitions for CP

import { endsWith, isAlnum, strEq } from "cap:ascii";
import { DirIterator, readFile, write, FD } from "cap:sys";
export class HelpMeOptions {
    dir: &[]u8,
    ext: &[]u8,
    help_name: &[]u8,
    platform: &[]u8,
}

export class HelpFileEntry {
    file: []u8,
    relative: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isDirectory(path: &[]u8): bool;
export fn matchHelpPattern(relative: &[]u8, args: &[]&[]u8): bool;
export fn matchFrom(s: &[]u8, pos: usize, args: &[]&[]u8, arg_idx: usize): bool;
export fn normalizeDir(alloc: std.mem.Allocator, dir: &[]u8, platform: &[]u8): []u8 ! HelpMeError;
export class HelpMe {
    dir: &[]u8,
    ext: &[]u8,
    help_name: &[]u8,
    platform: &[]u8,
    fn init(opts: HelpMeOptions): HelpMe ! HelpMeError;
    fn createOutput(alloc: std.mem.Allocator, args: &[]&[]u8): []u8 ! HelpMeError;
    fn createOutputFromStr(alloc: std.mem.Allocator, arg_str: &[]u8): []u8 ! HelpMeError;
    fn toString(alloc: std.mem.Allocator, args: &[]&[]u8): []u8 ! HelpMeError;
    fn toStdout(alloc: std.mem.Allocator, args: &[]&[]u8): void ! HelpMeError;
}

export fn helpMe(opts: HelpMeOptions): HelpMe ! HelpMeError;
export fn help(alloc: std.mem.Allocator, opts: HelpMeOptions, args: &[]&[]u8): []u8 ! HelpMeError;

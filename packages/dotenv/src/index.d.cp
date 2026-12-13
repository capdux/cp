// Type definitions for CP

import { exists, isDirectory, readFileSync } from "cap:fs";
import { DotenvError } from "./errors.cp";
import { Iter, getProcessEnv } from "./iter.cp";
import { Finder, FindPathResult } from "./find.cp";
export class VarResult {
    value: string,
    err: DotenvError,
    alloc: std.mem.Allocator,
    fn isOk(): bool;
    fn deinit(_: auto);
}

export fn fromPath(alloc: std.mem.Allocator, path: string): DotenvError;
export fn fromPathIter(alloc: std.mem.Allocator, path: string): Iter?;
export fn fromRead(alloc: std.mem.Allocator, content: string): Iter;
export fn fromFilenameIn(alloc: std.mem.Allocator, start_dir: string, filename: string): FindPathResult;
export fn fromFilename(alloc: std.mem.Allocator, filename: string): FindPathResult;
export fn dotenv(alloc: std.mem.Allocator): FindPathResult;
export fn getVar(alloc: std.mem.Allocator, key: string): VarResult;

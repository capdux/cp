// Source: crates.io/dotenv@0.15.0 (https://github.com/dotenv-rs/dotenv, MIT) | Upstream LOC: 645 -> CP LOC: 653 (101.2%)
// A dotenv configuration loader: .env parser, escape handling, variable substitution, and env loader.

const std = @import("std");
import { exists, isDirectory, readFileSync } from "cap:fs";

export { DotenvError, DotenvErrorKind } from "./errors.cp";
export { EnvEntry, SubstitutionMap, ParsedLine, parseLine } from "./parse.cp";
export { Iter, getProcessEnv, setProcessEnv } from "./iter.cp";
export { FindPathResult, FinderResult, Finder, find } from "./find.cp";

import { DotenvError } from "./errors.cp";
import { Iter, getProcessEnv } from "./iter.cp";
import { Finder, FindPathResult } from "./find.cp";

let g_dotenv_started: bool = false;

/// Result of `var()` lookup.
pub struct VarResult {
    pub value: string = "";
    pub err: DotenvError = DotenvError {};
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_) {
        if (_.value.len > 0) {
            unsafe { _.alloc.free(_.value); }
            _.value = "";
        }
        _.err.deinit();
    }
}

/// Loads the `.env` file at the specified file path into the current process environment.
pub fn fromPath(alloc: std.mem.Allocator, path: string): DotenvError {
    if (!exists(path) or isDirectory(path)) {
        return DotenvError.ioNotFound("file not found");
    }
    const content = readFileSync(path);
    let it = Iter.fromStr(alloc, content);
    defer it.deinit();
    return it.load();
}

/// Like `fromPath`, but returns an `Iter` over parsed variables instead of loading into env.
pub fn fromPathIter(alloc: std.mem.Allocator, path: string): Iter? {
    if (!exists(path) or isDirectory(path)) {
        return null;
    }
    const content = readFileSync(path);
    const dup = unsafe { alloc.dupe(u8, content) } catch return null;
    return Iter.fromOwned(alloc, dup);
}

/// Create an iterator directly from `.env` text content.
pub fn fromRead(alloc: std.mem.Allocator, content: string): Iter {
    return Iter.fromStr(alloc, content);
}

/// Loads `filename` from `start_dir` or its parent directories in sequence.
pub fn fromFilenameIn(alloc: std.mem.Allocator, start_dir: string, filename: string): FindPathResult {
    let finder = Finder.new();
    * = finder.filename(filename);
    let res = finder.findIn(alloc, start_dir);
    if (!res.isOk()) {
        const e = res.err;
        res.err = DotenvError.ok();
        res.deinit();
        return FindPathResult { err: e, alloc: alloc };
    }
    const load_err = res.iter.load();
    if (!load_err.isOk()) {
        res.deinit();
        return FindPathResult { err: load_err, alloc: alloc };
    }
    const out_path = res.path;
    res.path = "";
    res.deinit();
    return FindPathResult { path: out_path, alloc: alloc };
}

/// Loads the specified filename from the current working directory or its parents.
pub fn fromFilename(alloc: std.mem.Allocator, filename: string): FindPathResult {
    const cwd = std.process.getCwdAlloc(alloc) catch return FindPathResult {
        err: DotenvError.ioOther("cannot get current working directory"),
        alloc: alloc,
    };
    defer { unsafe { alloc.free(cwd); } }
    return fromFilenameIn(alloc, cwd, filename);
}

/// Loads `.env` from the current working directory or its parent directories.
pub fn dotenv(alloc: std.mem.Allocator): FindPathResult {
    return fromFilename(alloc, ".env");
}

/// After loading `.env` once, fetches the environment variable `key` from the current process.
pub fn getVar(alloc: std.mem.Allocator, key: string): VarResult {
    if (!g_dotenv_started) {
        g_dotenv_started = true;
        let r = dotenv(alloc);
        r.deinit();
    }
    if (val := getProcessEnv(alloc, key)) {
        const dup = unsafe { alloc.dupe(u8, val) } catch "";
        return VarResult { value: dup, alloc: alloc };
    }
    return VarResult {
        err: DotenvError.envVarNotPresent(),
        alloc: alloc,
    };
}

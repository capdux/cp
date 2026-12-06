// Type definitions for CP

import { cp_oxlint_version, cp_oxlint_lint, cp_oxlint_free } from "./_oxlint.cp";
import { VinylFile, TaskPlugin } from "cap:task";
export error OxlintError { InternalError, LintViolationsFound, OutOfMemory }

export class LintResult {
    count: usize,
    report_json: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn lint(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LintResult;
export fn oxlintVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;
export fn oxlintPlugin(): TaskPlugin;

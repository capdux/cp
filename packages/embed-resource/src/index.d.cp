// Type definitions for CP

import {  } from "./compiler.cp";
import {  } from "./windows_msvc.cp";
export class RustcVersion {
    major: u32,
    minor: u32,
    patch: u32,
    fn init(major: u32, minor: u32, patch: u32): RustcVersion;
    fn atLeast(major: u32, minor: u32, patch: u32): bool;
}

export enum CompilationStatus {
    NotWindows,
    Ok,
    NotAttempted,
    Failed
}

export class CompilationResult {
    status: CompilationStatus,
    detail: &[]u8,
    fn notWindows(): CompilationResult;
    fn ok(): CompilationResult;
    fn notAttempted(reason: &[]u8): CompilationResult;
    fn failed(err_msg: &[]u8): CompilationResult;
    fn manifestOptional(): !void;
    fn manifestRequired(): !void;
    fn isOk(): bool;
    fn isNotWindows(): bool;
    fn display(allocator: std.mem.Allocator): ![]u8;
}

export enum LinkScope {
    Default,
    Bins,
    NamedBins,
    Tests,
    Benchmarks,
    Examples,
    Cdylib,
    Everything
}

export class BuildConfig {
    target_triple: &[]u8,
    out_dir: &[]u8,
    rc_override: (&[]u8)?,
    mingw_chost: (&[]u8)?,
    has_bins: bool,
    rustc_version: RustcVersion,
    fn init(target_triple: &[]u8, out_dir: &[]u8): BuildConfig;
    fn isWindowsTarget(): bool;
    fn selectCompiler(allocator: std.mem.Allocator): !Compiler?;
}

export class CompilePlan {
    result: CompilationResult,
    prefix: &[]u8,
    out_file: ([]u8)?,
    directives: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn directiveCount(): usize;
}

export fn planCompile(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileFor(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, for_bins: &[]&[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileForTests(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileForBenchmarks(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileForExamples(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileForCdylib(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileForEverything(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;
export fn planCompileWithScope(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, scope: LinkScope, named_bins: &[]&[]u8, params: ParameterBundle): !CompilePlan;
export fn rerunIfChangedDirective(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;
export fn findWindowsSdkTool(tool_name: &[]u8): (&[]u8)?;
export fn manifestDeclaresBins(cargo_toml_text: &[]u8): bool;
export fn buildPreprocessorHeader(allocator: std.mem.Allocator, params: ParameterBundle): ![]u8;

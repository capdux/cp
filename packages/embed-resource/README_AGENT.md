# embed-resource@3.0.12 (Agent Quickref)

> Build-script library for compiling and linking Windows .rc resource files across MSVC RC.EXE, LLVM-RC, and GNU/LLVM windres (migrated from crates.io/embed-resource) | License: MIT
> Import: `import { ... } from "embed-resource";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CompilationStatus`
- `export enum LinkScope`

## Functions
- `export fn planCompile(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileFor(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, for_bins: &[]&[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileForTests(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileForBenchmarks(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileForExamples(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileForCdylib(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileForEverything(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn planCompileWithScope(allocator: std.mem.Allocator, cfg: BuildConfig, resource_file: &[]u8, scope: LinkScope, named_bins: &[]&[]u8, params: ParameterBundle): !CompilePlan;`
- `export fn rerunIfChangedDirective(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;`
- `export fn findWindowsSdkTool(tool_name: &[]u8): (&[]u8)?;`
- `export fn manifestDeclaresBins(cargo_toml_text: &[]u8): bool;`
- `export fn buildPreprocessorHeader(allocator: std.mem.Allocator, params: ParameterBundle): ![]u8;`

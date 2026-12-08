// Source: crates.io/embed-resource@3.0.12 (https://github.com/nabijaczleweli/rust-embed-resource, MIT) | Upstream LOC: 1227 -> CP LOC: 1004 (81.8%)
// Build-script Windows resource (.rc) compilation planner and Cargo linker-directive emitter.

const std = @import("std");
import * as compiler_mod from "./compiler.cp";
import * as msvc_mod from "./windows_msvc.cp";

pub const MsvcSdkEnv = msvc_mod.MsvcSdkEnv;
pub const VersionInfo = msvc_mod.VersionInfo;
pub const extractLocalIncludes = msvc_mod.extractLocalIncludes;
pub const buildRerunDirectives = msvc_mod.buildRerunDirectives;
pub const normalizePathSlashes = msvc_mod.normalizePathSlashes;

pub const CompilerKind = compiler_mod.CompilerKind;
pub const TargetKind = compiler_mod.TargetKind;
pub const ParameterBundle = compiler_mod.ParameterBundle;
pub const MacroDef = compiler_mod.MacroDef;
pub const Compiler = compiler_mod.Compiler;

pub const classifyTarget = compiler_mod.classifyTarget;
pub const targetArch = compiler_mod.targetArch;
pub const windresTargetForTriple = compiler_mod.windresTargetForTriple;
pub const mingwWindresName = compiler_mod.mingwWindresName;
pub const rcEnvVarCandidates = compiler_mod.rcEnvVarCandidates;
pub const detectCompilerVariant = compiler_mod.detectCompilerVariant;
pub const resourceStem = compiler_mod.resourceStem;
pub const resourceDirOrCurrent = compiler_mod.resourceDirOrCurrent;
pub const pickLatestSdkVersion = compiler_mod.pickLatestSdkVersion;
pub const compareDottedVersion = compiler_mod.compareDottedVersion;
pub const windowsSdkArchDir = compiler_mod.windowsSdkArchDir;
pub const formatWindowsSdkToolPath = compiler_mod.formatWindowsSdkToolPath;
pub const freeArgv = compiler_mod.freeArgv;

const EMPTY_STRS_IDX: [1][]const u8 = .{""};

/// Empty parameter slice matching upstream `embed_resource::NONE`.
pub const NONE: []const []const u8 = EMPTY_STRS_IDX[0..0];

/// Semantic version triple for checking rustc linker-flag support (`1.50.0`, `1.55.0`, `1.60.0`, `1.61.0`).
pub struct RustcVersion {
    pub major: u32,
    pub minor: u32,
    pub patch: u32,

    pub static fn init(major: u32, minor: u32, patch: u32): RustcVersion {
        return RustcVersion{ .major = major, .minor = minor, .patch = patch };
    }

    pub fn atLeast(major: u32, minor: u32, patch: u32): bool {
        if (_.major != major) return _.major > major;
        if (_.minor != minor) return _.minor > minor;
        return _.patch >= patch;
    }
}

/// Outcome of `compile` / `compileFor*` matching upstream `CompilationResult`.
pub enum CompilationStatus {
    NotWindows,
    Ok,
    NotAttempted,
    Failed,
}

pub struct CompilationResult {
    pub status: CompilationStatus,
    pub detail: []const u8,

    pub static fn notWindows(): CompilationResult {
        return CompilationResult{ .status = CompilationStatus.NotWindows, .detail = "" };
    }

    pub static fn ok(): CompilationResult {
        return CompilationResult{ .status = CompilationStatus.Ok, .detail = "" };
    }

    pub static fn notAttempted(reason: []const u8): CompilationResult {
        return CompilationResult{ .status = CompilationStatus.NotAttempted, .detail = reason };
    }

    pub static fn failed(err_msg: []const u8): CompilationResult {
        return CompilationResult{ .status = CompilationStatus.Failed, .detail = err_msg };
    }

    /// `Ok` if `NotWindows`, `Ok`, or `NotAttempted`; error if `Failed`.
    pub fn manifestOptional(): !void {
        return switch (_.status) {
            .NotWindows, .Ok, .NotAttempted => {},
            .Failed => error.ResourceCompilationFailed,
        };
    }

    /// `Ok` if `NotWindows` or `Ok`; error if `NotAttempted` or `Failed`.
    pub fn manifestRequired(): !void {
        return switch (_.status) {
            .NotWindows, .Ok => {},
            .NotAttempted => error.ResourceCompilerMissing,
            .Failed => error.ResourceCompilationFailed,
        };
    }

    pub fn isOk(): bool {
        return _.status == CompilationStatus.Ok;
    }

    pub fn isNotWindows(): bool {
        return _.status == CompilationStatus.NotWindows;
    }

    /// Format matching upstream `Display for CompilationResult`.
    pub fn display(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.status) {
            .NotWindows => allocator.dupe(u8, "embed-resource: not building for windows"),
            .Ok => allocator.dupe(u8, "embed-resource: OK"),
            .NotAttempted => {
                if (std.mem.indexOfScalar(u8, _.detail, ' ') == null) {
                    return std.fmt.allocPrint(allocator, "embed-resource: compilation not attempted: missing compiler: {s}", .{_.detail});
                }
                return std.fmt.allocPrint(allocator, "embed-resource: compilation not attempted: {s}", .{_.detail});
            },
            .Failed => std.fmt.allocPrint(allocator, "embed-resource: {s}", .{_.detail}),
        };
    }
}

/// Target scope for emitted Cargo linker directives.
pub enum LinkScope {
    Default,
    Bins,
    NamedBins,
    Tests,
    Benchmarks,
    Examples,
    Cdylib,
    Everything,
}

/// Build environment configuration for planning and executing Windows resource compilation.
pub struct BuildConfig {
    pub target_triple: []const u8,
    pub out_dir: []const u8,
    pub rc_override: ([]const u8)?,
    pub mingw_chost: ([]const u8)?,
    pub has_bins: bool,
    pub rustc_version: RustcVersion,

    pub static fn init(target_triple: []const u8, out_dir: []const u8): BuildConfig {
        return BuildConfig{
            .target_triple = target_triple,
            .out_dir = out_dir,
            .rc_override = null,
            .mingw_chost = null,
            .has_bins = true,
            .rustc_version = RustcVersion.init(1, 80, 0),
        };
    }

    pub fn isWindowsTarget(): bool {
        return classifyTarget(_.target_triple) != TargetKind.NonWindows;
    }

    pub fn selectCompiler(allocator: std.mem.Allocator): !(Compiler?) {
        const kind = classifyTarget(_.target_triple);
        if (kind == TargetKind.NonWindows) return null;

        if (rc_path := _.rc_override) {
            if (std.mem.indexOf(u8, rc_path, "windres") != null) {
                const wt = _.mingw_chost orelse windresTargetForTriple(_.target_triple);
                return Compiler.windres(try allocator.dupe(u8, rc_path), wt);
            }
            if (std.mem.indexOf(u8, rc_path, "llvm-rc") != null) {
                return Compiler.llvmRc(try allocator.dupe(u8, rc_path), true);
            }
            return Compiler.msvcRc(try allocator.dupe(u8, rc_path));
        }

        return switch (kind) {
            .WindowsMsvc => Compiler.llvmRc(try allocator.dupe(u8, "llvm-rc"), true),
            .WindowsGnu, .WindowsGnuLlvm => {
                const exe = try mingwWindresName(allocator, _.target_triple);
                const wt = _.mingw_chost orelse windresTargetForTriple(_.target_triple);
                return Compiler.windres(exe, wt);
            },
            .NonWindows => null,
        };
    }
}

/// Planned compilation artifact and Cargo metadata directives.
pub struct CompilePlan {
    pub result: CompilationResult,
    pub prefix: []const u8,
    pub out_file: ([]u8)?,
    pub directives: std.ArrayListUnmanaged([]u8),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (f := _.out_file) {
            allocator.free(f);
            _.out_file = null;
        }
        let i: usize = 0;
        while (i < _.directives.items.len) {
            allocator.free(_.directives.items[i]);
            i += 1;
        }
        _.directives.deinit(allocator);
    }

    pub fn directiveCount(): usize {
        return _.directives.items.len;
    }
}

/// Plan resource compilation for default binary/library linkage (mirrors `embed_resource::compile`).
pub fn planCompile(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.Default, NONE, params);
}

/// Plan resource compilation for explicit named binaries (mirrors `embed_resource::compile_for`).
pub fn planCompileFor(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    for_bins: []const []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.NamedBins, for_bins, params);
}

/// Plan resource compilation for test binaries (mirrors `embed_resource::compile_for_tests`).
pub fn planCompileForTests(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.Tests, NONE, params);
}

/// Plan resource compilation for benchmarks (mirrors `embed_resource::compile_for_benchmarks`).
pub fn planCompileForBenchmarks(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.Benchmarks, NONE, params);
}

/// Plan resource compilation for examples (mirrors `embed_resource::compile_for_examples`).
pub fn planCompileForExamples(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.Examples, NONE, params);
}

/// Plan resource compilation for cdylibs (mirrors `embed_resource::compile_for_cdylib`).
pub fn planCompileForCdylib(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.Cdylib, NONE, params);
}

/// Plan resource compilation for every artifact (mirrors `embed_resource::compile_for_everything`).
pub fn planCompileForEverything(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    params: ParameterBundle,
): !CompilePlan {
    return planCompileWithScope(allocator, cfg, resource_file, LinkScope.Everything, NONE, params);
}

/// Core planner emitting the exact Cargo `cargo:rustc-link-arg*` directives for `scope`.
pub fn planCompileWithScope(
    allocator: std.mem.Allocator,
    cfg: BuildConfig,
    resource_file: []const u8,
    scope: LinkScope,
    named_bins: []const []const u8,
    params: ParameterBundle,
): !CompilePlan {
    * = params;
    let directives: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < directives.items.len) {
            allocator.free(directives.items[i]);
            i += 1;
        }
        directives.deinit(allocator);
    }

    const kind = classifyTarget(cfg.target_triple);
    if (kind == TargetKind.NonWindows) {
        return CompilePlan{
            .result = CompilationResult.notWindows(),
            .prefix = "",
            .out_file = null,
            .directives = directives,
        };
    }

    if (resource_file.len == 0) {
        return CompilePlan{
            .result = CompilationResult.failed("empty resource file path"),
            .prefix = "",
            .out_file = null,
            .directives = directives,
        };
    }

    const prefix = resourceStem(resource_file);
    const is_gnu = kind == TargetKind.WindowsGnu or kind == TargetKind.WindowsGnuLlvm;
    const out_file = if (is_gnu)
        try std.fmt.allocPrint(allocator, "{s}/lib{s}.a", .{ cfg.out_dir, prefix })
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}.lib", .{ cfg.out_dir, prefix });
    errdefer allocator.free(out_file);

    switch (scope) {
        .Default => {
            if (cfg.has_bins and cfg.rustc_version.atLeast(1, 50, 0)) {
                try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-bins={s}", .{out_file}));
            } else {
                try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-search=native={s}", .{cfg.out_dir}));
                try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-lib=dylib={s}", .{prefix}));
            }
        },
        .Bins => {
            try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-bins={s}", .{out_file}));
        },
        .NamedBins => {
            let i: usize = 0;
            while (i < named_bins.len) {
                try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-bin={s}={s}", .{ named_bins[i], out_file }));
                i += 1;
            }
        },
        .Tests => {
            try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-tests={s}", .{out_file}));
        },
        .Benchmarks => {
            try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-benches={s}", .{out_file}));
        },
        .Examples => {
            try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-examples={s}", .{out_file}));
        },
        .Cdylib => {
            try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg-cdylib={s}", .{out_file}));
        },
        .Everything => {
            try directives.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rustc-link-arg={s}", .{out_file}));
        },
    }

    return CompilePlan{
        .result = CompilationResult.ok(),
        .prefix = prefix,
        .out_file = out_file,
        .directives = directives,
    };
}

/// Generate a `cargo:rerun-if-changed=<path>` directive for a resource file or included asset.
pub fn rerunIfChangedDirective(allocator: std.mem.Allocator, file_path: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "cargo:rerun-if-changed={s}", .{file_path});
}

/// Return `null` on non-Windows hosts (matching upstream `find_windows_sdk_tool` on Linux/macOS).
pub fn findWindowsSdkTool(tool_name: []const u8): ([]const u8)? {
    * = tool_name;
    return null;
}

/// Helper to check whether a Cargo.toml manifest text declares any `[[bin]]` targets.
pub fn manifestDeclaresBins(cargo_toml_text: []const u8): bool {
    return std.mem.indexOf(u8, cargo_toml_text, "[[bin]]") != null;
}

/// Expand a `.rc` file's C-preprocessor header lines with `#define RC_INVOKED` and user macros.
pub fn buildPreprocessorHeader(allocator: std.mem.Allocator, params: ParameterBundle): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "#define RC_INVOKED 1\n");
    let i: usize = 0;
    while (i < params.macros.len) {
        const md = MacroDef.parse(params.macros[i]);
        if (v := md.value) {
            const line = try std.fmt.allocPrint(allocator, "#define {s} {s}\n", .{ md.name, v });
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
        } else {
            const line = try std.fmt.allocPrint(allocator, "#define {s}\n", .{md.name});
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

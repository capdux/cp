// Resource compiler discovery, target classification, and CLI argument generation for `embed-resource`.

const std = @import("std");

/// Kind of Windows resource compiler selected for the target triple.
pub enum CompilerKind {
    LlvmRc,
    WindRes,
    MsvcRc,
}

/// Target triple family relevant to Windows resource compilation.
pub enum TargetKind {
    WindowsMsvc,
    WindowsGnu,
    WindowsGnuLlvm,
    NonWindows,
}

const EMPTY_STRS_BACKING: [1][]const u8 = .{""};
const EMPTY_STRS: []const []const u8 = EMPTY_STRS_BACKING[0..0];

/// Macro (`-D`/`/D`) and include-directory (`-I`/`/I`) parameter bundle.
pub struct ParameterBundle {
    pub macros: []const []const u8,
    pub include_dirs: []const []const u8,

    pub static fn empty(): ParameterBundle {
        return ParameterBundle{ .macros = EMPTY_STRS, .include_dirs = EMPTY_STRS };
    }

    pub static fn fromMacros(macros: []const []const u8): ParameterBundle {
        return ParameterBundle{ .macros = macros, .include_dirs = EMPTY_STRS };
    }

    pub static fn fromIncludeDirs(include_dirs: []const []const u8): ParameterBundle {
        return ParameterBundle{ .macros = EMPTY_STRS, .include_dirs = include_dirs };
    }

    pub static fn fromMacrosAndIncludeDirs(
        macros: []const []const u8,
        include_dirs: []const []const u8,
    ): ParameterBundle {
        return ParameterBundle{ .macros = macros, .include_dirs = include_dirs };
    }

    pub fn isEmpty(): bool {
        return _.macros.len == 0 and _.include_dirs.len == 0;
    }

    pub fn totalParams(): usize {
        return _.macros.len + _.include_dirs.len;
    }
}

/// Parsed macro definition (`NAME` or `NAME=VALUE`).
pub struct MacroDef {
    pub name: []const u8,
    pub value: ([]const u8)?,

    pub static fn parse(raw: []const u8): MacroDef {
        if (eq_idx := std.mem.indexOfScalar(u8, raw, '=')) {
            return MacroDef{
                .name = raw[0..eq_idx],
                .value = raw[eq_idx + 1 ..],
            };
        }
        return MacroDef{ .name = raw, .value = null };
    }

    pub fn formatFlag(allocator: std.mem.Allocator, prefix: []const u8): ![]u8 {
        if (v := _.value) {
            return std.fmt.allocPrint(allocator, "{s}{s}={s}", .{ prefix, _.name, v });
        }
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, _.name });
    }
}

/// Resolved resource compiler specification.
pub struct Compiler {
    pub kind: CompilerKind,
    pub executable: []const u8,
    pub has_no_preprocess: bool,
    pub windres_target: []const u8,

    pub static fn llvmRc(executable: []const u8, has_no_preprocess: bool): Compiler {
        return Compiler{
            .kind = CompilerKind.LlvmRc,
            .executable = executable,
            .has_no_preprocess = has_no_preprocess,
            .windres_target = "",
        };
    }

    pub static fn windres(executable: []const u8, windres_target: []const u8): Compiler {
        return Compiler{
            .kind = CompilerKind.WindRes,
            .executable = executable,
            .has_no_preprocess = false,
            .windres_target = windres_target,
        };
    }

    pub static fn msvcRc(executable: []const u8): Compiler {
        return Compiler{
            .kind = CompilerKind.MsvcRc,
            .executable = executable,
            .has_no_preprocess = false,
            .windres_target = "",
        };
    }

    pub fn isLlvmRc(): bool {
        return _.kind == CompilerKind.LlvmRc;
    }

    pub fn isWindRes(): bool {
        return _.kind == CompilerKind.WindRes;
    }

    pub fn isMsvcRc(): bool {
        return _.kind == CompilerKind.MsvcRc;
    }

    /// Output archive/object filename produced inside `out_dir` for resource stem `prefix`.
    pub fn outputFilename(allocator: std.mem.Allocator, out_dir: []const u8, prefix: []const u8, windows_gnu: bool): ![]u8 {
        if (windows_gnu) {
            return std.fmt.allocPrint(allocator, "{s}/lib{s}.a", .{ out_dir, prefix });
        }
        return std.fmt.allocPrint(allocator, "{s}/{s}.lib", .{ out_dir, prefix });
    }

    /// Build the exact command-line argv vector for invoking this resource compiler.
    pub fn buildArgv(
        allocator: std.mem.Allocator,
        out_dir: []const u8,
        prefix: []const u8,
        resource_file: []const u8,
        out_file: []const u8,
        params: ParameterBundle,
        dash_style: bool,
    ): !std.ArrayListUnmanaged([]u8) {
        let argv: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < argv.items.len) {
                unsafe { allocator.free(argv.items[k]); }
                k += 1;
            }
            argv.deinit(allocator);
        }

        try argv.append(allocator, try unsafe { allocator.dupe(u8, _.executable) });

        switch (_.kind) {
            .LlvmRc => {
                const fo = if (dash_style) "-fo" else "/fo";
                const c_flag = if (dash_style) "-C" else "/C";
                const no_pre = if (dash_style) "-no-preprocess" else "/no-preprocess";
                const pre_path = try std.fmt.allocPrint(allocator, "{s}/{s}-preprocessed.rc", .{ out_dir, prefix });
                defer { unsafe { allocator.free(pre_path); } }

                try argv.append(allocator, try unsafe { allocator.dupe(u8, fo) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, out_file) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, c_flag) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "65001") });
                if (_.has_no_preprocess) {
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, no_pre) });
                }
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "--") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, pre_path) });
            },
            .WindRes => {
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "--input") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, resource_file) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "--output") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, out_file) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "--include-dir") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, out_dir) });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "--output-format=coff") });
                if (_.windres_target.len > 0) {
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "--target") });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, _.windres_target) });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "-c") });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "65001") });
                }
                let i: usize = 0;
                while (i < params.macros.len) {
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "-D") });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, params.macros[i]) });
                    i += 1;
                }
                let j: usize = 0;
                while (j < params.include_dirs.len) {
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "-I") });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, params.include_dirs[j]) });
                    j += 1;
                }
            },
            .MsvcRc => {
                const fo_arg = try std.fmt.allocPrint(allocator, "/fo{s}", .{out_file});
                try argv.append(allocator, fo_arg);
                try argv.append(allocator, try unsafe { allocator.dupe(u8, "/I") });
                try argv.append(allocator, try unsafe { allocator.dupe(u8, out_dir) });
                let i: usize = 0;
                while (i < params.macros.len) {
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "/D") });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, params.macros[i]) });
                    i += 1;
                }
                let j: usize = 0;
                while (j < params.include_dirs.len) {
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, "/I") });
                    try argv.append(allocator, try unsafe { allocator.dupe(u8, params.include_dirs[j]) });
                    j += 1;
                }
                try argv.append(allocator, try unsafe { allocator.dupe(u8, resource_file) });
            },
        }
        return argv;
    }
}

/// Classify a Rust/LLVM target triple (e.g. `"x86_64-pc-windows-msvc"`, `"x86_64-pc-windows-gnu"`).
pub fn classifyTarget(target_triple: []const u8): TargetKind {
    if (std.mem.endsWith(u8, target_triple, "-windows-msvc")) return TargetKind.WindowsMsvc;
    if (std.mem.endsWith(u8, target_triple, "-windows-gnullvm")) return TargetKind.WindowsGnuLlvm;
    if (std.mem.endsWith(u8, target_triple, "-windows-gnu")) return TargetKind.WindowsGnu;
    return TargetKind.NonWindows;
}

/// Extract the architecture prefix before the first `'-'` in a target triple (e.g. `"x86_64"`).
pub fn targetArch(target_triple: []const u8): []const u8 {
    if (dash := std.mem.indexOfScalar(u8, target_triple, '-')) {
        return target_triple[0..dash];
    }
    return target_triple;
}

/// Map a target triple to the corresponding GNU `windres --target` BFD name.
pub fn windresTargetForTriple(target_triple: []const u8): []const u8 {
    if (std.mem.startsWith(u8, target_triple, "x86_64")) return "pe-x86-64";
    if (std.mem.startsWith(u8, target_triple, "aarch64")) return "pe-aarch64-little";
    return "pe-i386";
}

/// Compute the default cross-compilation `windres` executable name for a MinGW target (`<arch>-w64-mingw32-windres`).
pub fn mingwWindresName(allocator: std.mem.Allocator, target_triple: []const u8): ![]u8 {
    const arch = targetArch(target_triple);
    return std.fmt.allocPrint(allocator, "{s}-w64-mingw32-windres", .{arch});
}

/// Build the prioritized list of environment variable names checked for overriding the RC compiler:
/// `RC_<target>`, `RC_<target_underscored>`, `RC`.
pub fn rcEnvVarCandidates(allocator: std.mem.Allocator, target_triple: []const u8): ![3][]u8 {
    const v0 = try std.fmt.allocPrint(allocator, "RC_{s}", .{target_triple});
    errdefer { unsafe { allocator.free(v0); } }

    let underscored = try unsafe { allocator.dupe(u8, target_triple) };
    defer { unsafe { allocator.free(underscored); } }
    let i: usize = 0;
    while (i < underscored.len) {
        if (underscored[i] == '-') underscored[i] = '_';
        i += 1;
    }
    const v1 = try std.fmt.allocPrint(allocator, "RC_{s}", .{underscored});
    errdefer { unsafe { allocator.free(v1); } }

    const v2 = try unsafe { allocator.dupe(u8, "RC") };
    return .{ v0, v1, v2 };
}

/// Guess the compiler variant from the stdout of `<rc> -V /?`.
pub fn detectCompilerVariant(stdout_bytes: []const u8, executable: []const u8): Compiler? {
    const nl = std.mem.indexOfScalar(u8, stdout_bytes, '\n') orelse stdout_bytes.len;
    const first_line = stdout_bytes[0..nl];
    if (std.mem.indexOf(u8, first_line, "GNU windres") != null or std.mem.indexOf(u8, first_line, "llvm-windres") != null) {
        return Compiler.windres(executable, "");
    }
    if (std.mem.indexOf(u8, first_line, "Resource Converter") != null or std.mem.indexOf(u8, first_line, "llvm-rc") != null) {
        const has_no_pre = std.mem.indexOf(u8, stdout_bytes, "no-preprocess") != null;
        return Compiler.llvmRc(executable, has_no_pre);
    }
    if (std.mem.indexOf(u8, first_line, "Microsoft") != null and std.mem.indexOf(u8, first_line, "Resource Compiler") != null) {
        return Compiler.msvcRc(executable);
    }
    return null;
}

/// Extract the file stem (basename without extension) of a resource path (e.g. `"assets/app.rc"` -> `"app"`).
pub fn resourceStem(resource_file: []const u8): []const u8 {
    const base = std.fs.path.basename(resource_file);
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (dot > 0) return base[0..dot];
    }
    return base;
}

/// Return the parent directory of `resource_file`, or `"."` if it has no directory component.
pub fn resourceDirOrCurrent(resource_file: []const u8): []const u8 {
    const dir = std.fs.path.dirname(resource_file) orelse "";
    if (dir.len == 0) return ".";
    return dir;
}

/// Probe the default Windows Kits SDK version subdirectories in descending order.
pub fn pickLatestSdkVersion(versions: []const []const u8): ([]const u8)? {
    if (versions.len == 0) return null;
    let best = versions[0];
    let i: usize = 1;
    while (i < versions.len) {
        if (compareDottedVersion(versions[i], best) > 0) {
            best = versions[i];
        }
        i += 1;
    }
    return best;
}

/// Compare two dotted numeric version strings (e.g. `"10.0.22621.0"` vs `"10.0.19041.0"`).
pub fn compareDottedVersion(a: []const u8, b: []const u8): i32 {
    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.len or ib < b.len) {
        let va: u64 = 0;
        while (ia < a.len and a[ia] != '.') {
            if (a[ia] >= '0' and a[ia] <= '9') va = va * 10 + (a[ia] - '0');
            ia += 1;
        }
        if (ia < a.len and a[ia] == '.') ia += 1;

        let vb: u64 = 0;
        while (ib < b.len and b[ib] != '.') {
            if (b[ib] >= '0' and b[ib] <= '9') vb = vb * 10 + (b[ib] - '0');
            ib += 1;
        }
        if (ib < b.len and b[ib] == '.') ib += 1;

        if (va < vb) return -1;
        if (va > vb) return 1;
    }
    return 0;
}

/// Map a Rust/MSVC target architecture to the Windows Kits `bin/<ver>/<arch>` folder name.
pub fn windowsSdkArchDir(target_triple: []const u8): []const u8 {
    if (std.mem.startsWith(u8, target_triple, "x86_64")) return "x64";
    if (std.mem.startsWith(u8, target_triple, "aarch64")) return "arm64";
    if (std.mem.startsWith(u8, target_triple, "arm")) return "arm";
    return "x86";
}

/// Build the Windows Kits SDK tool path (`<kit_root>/bin/<sdk_ver>/<arch>/<tool>`).
pub fn formatWindowsSdkToolPath(
    allocator: std.mem.Allocator,
    kit_root: []const u8,
    sdk_ver: []const u8,
    target_triple: []const u8,
    tool_name: []const u8,
): ![]u8 {
    const arch = windowsSdkArchDir(target_triple);
    return std.fmt.allocPrint(allocator, "{s}/bin/{s}/{s}/{s}", .{ kit_root, sdk_ver, arch, tool_name });
}

/// Free all heap-allocated strings inside an argv list returned by `Compiler.buildArgv`.
pub fn freeArgv(allocator: std.mem.Allocator, argv: *std.ArrayListUnmanaged([]u8)) {
    let i: usize = 0;
    while (i < argv.items.len) {
        unsafe { allocator.free(argv.items[i]); }
        i += 1;
    }
    argv.deinit(allocator);
}

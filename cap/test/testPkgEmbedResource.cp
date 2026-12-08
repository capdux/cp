const std = @import("std");
import * as er from "../../packages/embed-resource/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Target classification & Non-Windows no-op
    if (er.classifyTarget("x86_64-unknown-linux-gnu") != er.TargetKind.NonWindows) return error.BadLinuxTarget;
    if (er.classifyTarget("x86_64-pc-windows-msvc") != er.TargetKind.WindowsMsvc) return error.BadMsvcTarget;
    if (er.classifyTarget("x86_64-pc-windows-gnu") != er.TargetKind.WindowsGnu) return error.BadGnuTarget;

    const linux_cfg = er.BuildConfig.init("x86_64-unknown-linux-gnu", "/tmp/out");
    let linux_plan = try er.planCompile(allocator, linux_cfg, "app.rc", er.ParameterBundle.empty());
    defer linux_plan.deinit(allocator);
    if (!linux_plan.result.isNotWindows()) return error.ExpectedNotWindows;
    try linux_plan.result.manifestRequired();

    // 2. MSVC & GNU Windows planning + Cargo linker directives
    const msvc_cfg = er.BuildConfig.init("x86_64-pc-windows-msvc", "/tmp/out");
    const macros: [1][]const u8 = .{"VERSION=\"3.0.12\""};
    const incs: [1][]const u8 = .{"src/include"};
    const bundle = er.ParameterBundle.fromMacrosAndIncludeDirs(&macros, &incs);

    let msvc_plan = try er.planCompile(allocator, msvc_cfg, "assets/app.rc", bundle);
    defer msvc_plan.deinit(allocator);
    if (!msvc_plan.result.isOk() or msvc_plan.directiveCount() != 1) return error.BadMsvcPlan;
    if (!std.mem.eql(u8, msvc_plan.directives.items[0], "cargo:rustc-link-arg-bins=/tmp/out/app.lib")) return error.BadMsvcDirective;

    const bins: [2][]const u8 = .{ "cli", "gui" };
    let named_plan = try er.planCompileFor(allocator, msvc_cfg, "assets/app.rc", &bins, bundle);
    defer named_plan.deinit(allocator);
    if (named_plan.directiveCount() != 2) return error.BadNamedPlan;

    // 3. Compiler argv generation & variant detection
    const comp = er.Compiler.windres("x86_64-w64-mingw32-windres", "pe-x86-64");
    let argv = try comp.buildArgv(allocator, "/tmp/out", "app", "assets/app.rc", "/tmp/out/libapp.a", bundle, false);
    defer er.freeArgv(allocator, &argv);
    if (argv.items.len < 10) return error.BadWindresArgv;

    if (detected := er.detectCompilerVariant("GNU windres (GNU Binutils) 2.42\n", "windres")) {
        if (!detected.isWindRes()) return error.BadDetectWindres;
    } else return error.MissingDetect;

    // 4. SDK version sorting & preprocessor header
    const vers: [3][]const u8 = .{ "10.0.18362.0", "10.0.22621.0", "10.0.19041.0" };
    if (latest := er.pickLatestSdkVersion(&vers)) {
        if (!std.mem.eql(u8, latest, "10.0.22621.0")) return error.BadLatestSdk;
    } else return error.MissingLatestSdk;

    const pre_hdr = try er.buildPreprocessorHeader(allocator, bundle);
    defer allocator.free(pre_hdr);
    if (std.mem.indexOf(u8, pre_hdr, "#define RC_INVOKED 1") == null) return error.BadPreHeader;

    // 5. CompilationResult display & optional/required semantics
    const missing = er.CompilationResult.notAttempted("llvm-rc");
    try missing.manifestOptional();
    const disp = try missing.display(allocator);
    defer allocator.free(disp);
    if (std.mem.indexOf(u8, disp, "missing compiler: llvm-rc") == null) return error.BadDisplay;
}

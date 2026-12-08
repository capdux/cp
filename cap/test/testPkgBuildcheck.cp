import {
    BuildEnvironment,
    BuildCheckConfig,
    CheckOptions,
    CompileOutcome,
    LangType,
    CompilerKind,
    modernMSBuildPath,
    lookupModernVsSpec,
    isPackageMSBuild,
    isPackageVCTools,
    isPackageExpress,
    checkRequiredPackages,
    parseWinSdkPackage,
    versionStringCompare,
    parseVsVersionString,
    parseRegQueryOutput,
    normalizeHeader,
    stripHeaderDecoration,
    renderHeaders,
    makeDefine,
    formatDeclName,
    formatDeclUse,
    parseGnuClangProbeOutput,
    parseMsvcProbeOutput,
} from "../../packages/buildcheck/src/index.cp";
const std = @import("std");

fn mockCompile(_: LangType, code: []const u8, params: []const []const u8): CompileOutcome {
    if (std.mem.indexOf(u8, code, "#include <nonexistent.h>") != null) {
        return CompileOutcome{ ok: false, output: "fatal error: nonexistent.h: No such file" };
    }
    if (std.mem.indexOf(u8, code, "return pthread_create ()") != null) {
        for (p of params) {
            if (std.mem.eql(u8, p, "-lpthread")) return CompileOutcome{ ok: true };
        }
        return CompileOutcome{ ok: false, output: "undefined reference to pthread_create" };
    }
    return CompileOutcome{ ok: true };
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Visual Studio finder helpers
    {
        try std.testing.expectEqualStrings("MSBuild\\Current\\Bin\\amd64\\MSBuild.exe", modernMSBuildPath("x64"));
        try std.testing.expectEqualStrings("MSBuild\\Current\\Bin\\arm64\\MSBuild.exe", modernMSBuildPath("arm64"));
        const spec17 = lookupModernVsSpec(17, "x64").?;
        try std.testing.expectEqual(@as(u32, 2022), spec17.year);
        try std.testing.expectEqualStrings("v143", spec17.toolset);

        try std.testing.expect(isPackageMSBuild("Microsoft.VisualStudio.VC.MSBuild.Base"));
        try std.testing.expect(isPackageMSBuild("Microsoft.VisualStudio.VC.MSBuild.v17.Base"));
        try std.testing.expect(isPackageVCTools("Microsoft.VisualStudio.Component.VC.Tools.x86.x64"));
        try std.testing.expect(isPackageExpress("Microsoft.VisualStudio.WDExpress"));

        const pkgs: [2][]const u8 = .{
            "Microsoft.VisualStudio.VC.MSBuild.Base",
            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
        };
        try std.testing.expect(checkRequiredPackages(&pkgs));

        const sdk = (try parseWinSdkPackage(alloc, "Microsoft.VisualStudio.Component.Windows10SDK.19041.Desktop")).?;
        defer alloc.free(sdk.full_version);
        try std.testing.expectEqualStrings("10.0", sdk.version);
        try std.testing.expectEqualStrings("10.0.19041.0", sdk.full_version);

        try std.testing.expectEqual(@as(i32, -1), versionStringCompare("17.8.3", "16.11.2"));
        try std.testing.expectEqual(@as(i32, 1), versionStringCompare("10.0.18362.0", "10.0.19041.0"));
        try std.testing.expectEqual(@as(i32, 0), versionStringCompare("17.8", "17.8"));

        const vs_v = parseVsVersionString("17.8.34330.188").?;
        try std.testing.expectEqual(@as(u32, 17), vs_v.major);
        try std.testing.expectEqual(@as(u32, 8), vs_v.minor);

        const reg_out = "\r\nHKEY_LOCAL_MACHINE\\Software\\...\r\n    InstallationFolder    REG_SZ    C:\\Program Files (x86)\\Windows Kits\\10\\\r\n";
        const reg_val = parseRegQueryOutput(reg_out, "InstallationFolder").?;
        try std.testing.expectEqualStrings("C:\\Program Files (x86)\\Windows Kits\\10\\", reg_val);
    }

    // 2. Compiler probe parsing & header/define helpers
    {
        const gcc = parseGnuClangProbeOutput("__clang__ 13 2 0 __clang_major__ __clang_minor__ __clang_patchlevel__").?;
        try std.testing.expectEqual(CompilerKind.gnu, gcc.kind);
        try std.testing.expectEqual(@as(u32, 13), gcc.version.major);
        try std.testing.expectEqual(@as(u32, 2), gcc.version.minor);

        const clang = parseGnuClangProbeOutput("1 4 2 1 17 0 6").?;
        try std.testing.expectEqual(CompilerKind.clang, clang.kind);
        try std.testing.expectEqual(@as(u32, 17), clang.version.major);

        const msvc = parseMsvcProbeOutput("1938").?;
        try std.testing.expectEqual(CompilerKind.msvc, msvc.kind);
        try std.testing.expectEqual(@as(u32, 1938), msvc.version.major);

        const h1 = try normalizeHeader(alloc, "stdio.h");
        defer alloc.free(h1);
        try std.testing.expectEqualStrings("<stdio.h>", h1);
        try std.testing.expectEqualStrings("stdio.h", stripHeaderDecoration(h1));

        const def1 = try makeDefine(alloc, "sys/stat.h", true);
        defer alloc.free(def1);
        try std.testing.expectEqualStrings("HAVE_SYS_STAT_H=1", def1);

        const def2 = try makeDefine(alloc, "char*", false);
        defer alloc.free(def2);
        try std.testing.expectEqualStrings("CHARP", def2);

        try std.testing.expectEqualStrings("foo", formatDeclName("foo (int, char*)"));
        const du = try formatDeclUse(alloc, "foo(int, char*)");
        defer alloc.free(du);
        try std.testing.expectEqualStrings("foo((int) 0, ( char*) 0)", du);
    }

    // 3. BuildEnvironment checks, caching, defines(), libs(), strerror_r
    {
        let env = BuildEnvironment.init(BuildCheckConfig{
            compile_hook: mockCompile,
        });
        defer env.deinit(alloc);

        try std.testing.expect(try env.checkHeader(alloc, .c, "stdio.h"));
        try std.testing.expect(!(try env.checkHeader(alloc, .c, "nonexistent.h")));

        const search_libs: [2][]const u8 = .{ "m", "pthread" };
        try std.testing.expect(try env.checkFunction(alloc, .c, "pthread_create", CheckOptions{ search_libs: &search_libs }));
        // Cached second call
        try std.testing.expect(try env.checkFunction(alloc, .c, "pthread_create", CheckOptions{}));

        const sr = try env.checkFeatureStrerrorR(alloc);
        try std.testing.expect(sr.declared);
        try std.testing.expect(sr.returns_char_ptr);

        const defs = try env.defines(alloc, .c, true);
        defer {
            for (d of defs) alloc.free(d);
            alloc.free(defs);
        }
        let has_stdio = false;
        let has_pthread = false;
        let has_sr = false;
        for (d of defs) {
            if (std.mem.eql(u8, d, "HAVE_STDIO_H=1")) has_stdio = true;
            if (std.mem.eql(u8, d, "HAVE_PTHREAD_CREATE=1")) has_pthread = true;
            if (std.mem.eql(u8, d, "HAVE_STRERROR_R_CHAR_P=1")) has_sr = true;
        }
        try std.testing.expect(has_stdio);
        try std.testing.expect(has_pthread);
        try std.testing.expect(has_sr);

        const lib_flags = try env.libs(alloc, .c);
        defer {
            for (l of lib_flags) alloc.free(l);
            alloc.free(lib_flags);
        }
        try std.testing.expectEqual(@as(usize, 1), lib_flags.len);
        try std.testing.expectEqualStrings("-lpthread", lib_flags[0]);
    }

    std.debug.print("testPkgBuildcheck: PASS\n", .{});
}

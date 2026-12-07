// cap/test/testPkgGixPath.cp — Tests for gix-path package
import { test, expect } from "cap:test";
import { exists, mkdir, writeFileSync, remove } from "cap:fs";
import { symlinkCreate, symlinkRemove, emptyDepthFirst } from "gix-fs";
import {
    windowsDrivePrefix,
    isAbsolute,
    isBareProgramName,
    PathErrorKind,
    osStrIntoBstr,
    fromByteSlice,
    joinBstrUnixPathsep,
    toUnixSeparators,
    toWindowsSeparators,
    normalize,
    normalizeSaturating,
    normalizeAndClean,
    relativizeWithPrefix,
    realpathOpts,
    MAX_SYMLINKS,
    relativePathFromStr,
    firstFileFromConfigWithOrigin,
    configPathsFromConfigWithOrigin,
    configPathFromUnixExecutable,
    targetFromScoopShim,
    validateMsysPacmanDesc,
    validateMsysPacmanFiles,
    gitForWindowsRootFromCoreDir,
    windowsRootFromGitExe,
    WindowsEnvSnapshot,
    alternativeLocations,
    isScoopIgnoredVersionDir,
    msys2BinFromRegistry,
    RegistryUninstallEntry,
    windowsConfigFromExepath,
    shell,
    systemConfig,
    xdgConfigWith,
    interpolatePath,
} from "gix-path";

const std = @import("std");

test("gix-path: separators, drive prefixes, normalize, normalizeAndClean, and relativizeWithPrefix", () => {
    const alloc = std.heap.page_allocator;

    // Drive prefixes (including virtual Unicode drives created with subst)
    expect(std.mem.eql(u8, windowsDrivePrefix("C:\\repo").?, "C:")).toBe(true);
    expect(std.mem.eql(u8, windowsDrivePrefix("1:repo").?, "1:")).toBe(true);
    expect(windowsDrivePrefix("/usr/bin") == null).toBe(true);
    expect(isAbsolute("/usr/bin")).toBe(true);
    expect(isAbsolute("rel/path")).toBe(false);
    expect(isBareProgramName("git-upload-pack")).toBe(true);
    expect(isBareProgramName("a/b")).toBe(false);

    // Separator conversions
    let unix = toUnixSeparators(alloc, "dir\\subdir\\file");
    defer unix.deinit();
    expect(unix.eql("dir/subdir/file")).toBe(true);
    let win = toWindowsSeparators(alloc, "dir/subdir/file");
    defer win.deinit();
    expect(win.eql("dir\\subdir\\file")).toBe(true);

    let joined = joinBstrUnixPathsep(alloc, "base", "sub/file");
    defer joined.deinit();
    expect(joined.eql("base/sub/file")).toBe(true);

    // normalize cases from upstream doc examples
    let n1 = normalize(alloc, "a/./b/c/.././..", "/cwd").?;
    defer n1.deinit();
    expect(n1.eql("a")).toBe(true);

    let n2 = normalize(alloc, "/a/../b/..", "/cwd").?;
    defer n2.deinit();
    expect(n2.eql("/")).toBe(true);

    let n3 = normalize(alloc, "./a/..", "/cwd").?;
    defer n3.deinit();
    expect(n3.eql(".")).toBe(true);

    let n4 = normalize(alloc, "../../r", "/c");
    expect(n4 == null).toBe(true);

    let ns = normalizeSaturating(alloc, "../../r", "/c");
    defer ns.deinit();
    expect(ns.isOk() and ns.eql("/r")).toBe(true);

    let nc = normalizeAndClean(alloc, "a//./b/", "/cwd").?;
    defer nc.deinit();
    expect(nc.eql("a/b")).toBe(true);

    // relativizeWithPrefix
    let rel = relativizeWithPrefix(alloc, "/repo/m1", "/repo/a/b");
    defer rel.deinit();
    expect(rel.eql("../../m1")).toBe(true);
});

test("gix-path: realpathOpts with symlinks and RelativePath validation", () => {
    const alloc = std.heap.page_allocator;
    const root = "/tmp/cp_test_gix_path_rp";
    const real_sub = "/tmp/cp_test_gix_path_rp/real_dir";
    const link_sub = "/tmp/cp_test_gix_path_rp/link_dir";
    mkdir(root);
    mkdir(real_sub);
    * = symlinkRemove(alloc, link_sub);
    expect(symlinkCreate(alloc, "real_dir", link_sub) == .None).toBe(true);

    // realpathOpts resolves symlink and allows non-existent trailing component
    let rp = realpathOpts(alloc, "/tmp/cp_test_gix_path_rp/link_dir/nonexistent.txt", "/", MAX_SYMLINKS);
    defer rp.deinit();
    expect(rp.isOk()).toBe(true);
    expect(rp.eql("/tmp/cp_test_gix_path_rp/real_dir/nonexistent.txt")).toBe(true);

    // Empty path rejected
    let empty_rp = realpathOpts(alloc, "", "/", MAX_SYMLINKS);
    expect(!empty_rp.isOk() and empty_rp.err == PathErrorKind.EmptyPath).toBe(true);

    // RelativePath validation
    expect(relativePathFromStr("src/lib.rs").isOk()).toBe(true);
    expect(!relativePathFromStr("/abs/path").isOk()).toBe(true);
    expect(!relativePathFromStr("a/../b").isOk()).toBe(true);
    expect(!relativePathFromStr("a\\b").isOk()).toBe(true);

    * = symlinkRemove(alloc, link_sub);
    * = emptyDepthFirst(alloc, root);
});

test("gix-path: env git config parsing, unix/windows layout discovery, xdg, and interpolatePath", () => {
    const alloc = std.heap.page_allocator;

    // NUL-separated `git config -lz --show-scope --show-origin` parsing
    const sample = "unknown\x00file:/Library/Developer/CommandLineTools/usr/share/git-core/gitconfig\x00a.b\x00system\x00file:/etc/gitconfig\x00c.d\x00";
    const parsed = configPathsFromConfigWithOrigin(sample);
    expect(std.mem.eql(u8, parsed.installation.?, "/Library/Developer/CommandLineTools/usr/share/git-core/gitconfig")).toBe(true);
    expect(parsed.installation_is_system).toBe(false);
    expect(std.mem.eql(u8, parsed.system.?, "/etc/gitconfig")).toBe(true);

    const first = firstFileFromConfigWithOrigin("file:/etc/gitconfig\x00key\x00");
    expect(std.mem.eql(u8, first.?, "/etc/gitconfig")).toBe(true);

    // Unix Homebrew layout recognition
    let brew = configPathFromUnixExecutable(alloc, "/opt/homebrew/Cellar/git/2.45.0/bin/git").?;
    defer brew.deinit();
    expect(std.mem.eql(u8, brew.path, "/opt/homebrew/etc/gitconfig") and brew.is_system).toBe(true);

    // Windows Scoop shim & MSYS2 helpers
    const shim = "\xEF\xBB\xBFpath = \"C:\\Users\\me\\scoop\\apps\\git\\current\\cmd\\git.exe\"\r\n";
    expect(std.mem.eql(u8, targetFromScoopShim(shim).?, "C:\\Users\\me\\scoop\\apps\\git\\current\\cmd\\git.exe")).toBe(true);
    expect(targetFromScoopShim("path = \"C:\\git.exe\"\nargs = --help\n") == null).toBe(true);
    expect(isScoopIgnoredVersionDir("current") and isScoopIgnoredVersionDir("_2.40.old")).toBe(true);
    expect(!isScoopIgnoredVersionDir("2.45.0")).toBe(true);

    expect(validateMsysPacmanDesc("%NAME%\ngit\n%VERSION%\n2.45\n")).toBe(true);
    expect(validateMsysPacmanFiles("usr/bin/git.exe\nusr/lib/git-core/git.exe\n")).toBe(true);
    expect(std.mem.eql(u8, gitForWindowsRootFromCoreDir("C:/Program Files/Git/ucrt64/libexec/git-core").?, "C:/Program Files/Git")).toBe(true);
    expect(std.mem.eql(u8, windowsRootFromGitExe("C:\\Program Files\\Git\\cmd\\git.exe").?, "C:\\Program Files\\Git")).toBe(true);

    // Windows candidate discovery & registry
    const env_snap = WindowsEnvSnapshot {
        program_w6432: "C:\\Program Files",
        user_profile: "C:\\Users\\alice",
        exepath: "C:\\Program Files\\Git",
    };
    let cands = alternativeLocations(alloc, env_snap);
    defer cands.deinit();
    expect(cands.len() >= 4).toBe(true);
    const wcfg = windowsConfigFromExepath(alloc, env_snap).?;
    defer alloc.free(wcfg);
    expect(std.mem.eql(u8, wcfg, "C:/Program Files/Git/etc/gitconfig")).toBe(true);

    const mbin = msys2BinFromRegistry(alloc, RegistryUninstallEntry {
        display_name: "MSYS2",
        publisher: "The MSYS2 Developers",
        install_location: "C:\\msys64",
    }).?;
    defer alloc.free(mbin);
    expect(std.mem.eql(u8, mbin, "C:\\msys64\\usr\\bin")).toBe(true);

    // XDG config, shell, systemConfig, and interpolatePath
    expect(std.mem.eql(u8, shell(), "/bin/sh")).toBe(true);
    expect(std.mem.eql(u8, systemConfig().?, "/etc/gitconfig")).toBe(true);

    const xdg1 = xdgConfigWith(alloc, "config", "/custom/xdg", "/home/u").?;
    defer alloc.free(xdg1);
    expect(std.mem.eql(u8, xdg1, "/custom/xdg/git/config")).toBe(true);
    const xdg2 = xdgConfigWith(alloc, "ignore", null, "/home/u").?;
    defer alloc.free(xdg2);
    expect(std.mem.eql(u8, xdg2, "/home/u/.config/git/ignore")).toBe(true);

    let ip1 = interpolatePath(alloc, "~/docs/file", "/home/u", "/usr");
    defer ip1.deinit();
    expect(ip1.eql("/home/u/docs/file")).toBe(true);
    let ip2 = interpolatePath(alloc, "%(prefix)/etc/gitconfig", "/home/u", "/opt/git");
    defer ip2.deinit();
    expect(ip2.eql("/opt/git/etc/gitconfig")).toBe(true);
});

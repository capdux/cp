// cap_cp/src/projectOps.cp
// Stage 5 Project & Developer Commands:
// `init` (app|lib|web|page|capdux), `clean`, `info`, `brief`, `check`, `fix`, `fmt`, `lint`,
// `from`, `sniff`, `demangle`, and `task` — 100% Strict-RAII (zero raw manual heap).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { parseManifest } from "./manifest.cp";
import {
    joinPath2,
    ensureDir,
    readFileOwned,
    resolveCpcBin,
} from "./fastfs.cp";

pub err ProjectOpsError {
    OutOfMemory,
    IoFailed,
    PackageNotFound,
}

@c {
    fn system(command: [*c]const u8): c_int;
}

fn runShell(alloc: std.mem.Allocator, cmd: []const u8): bool!ProjectOpsError {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return ProjectOpsError.OutOfMemory;
    buf.appendByte(0) catch return ProjectOpsError.OutOfMemory;
    const rc = unsafe { system(@ptrCast(buf.asSlice().ptr)) };
    return rc == 0;
}

fn appendShellSingleQuoted(out: *OwnedBytes, s: []const u8): void!ProjectOpsError {
    out.appendByte('\'') catch return ProjectOpsError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '\'') {
            out.appendSlice("'\\''") catch return ProjectOpsError.OutOfMemory;
        } else {
            out.appendByte(s[i]) catch return ProjectOpsError.OutOfMemory;
        }
    }
    out.appendByte('\'') catch return ProjectOpsError.OutOfMemory;
}

fn findManifestForTarget(alloc: std.mem.Allocator, target: []const u8): OwnedBytes? {
    if (exists("cap.json")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("cap.json") catch return null;
        return out;
    }
    let cur = target;
    while (true) {
        const slash_opt = std.mem.lastIndexOfScalar(u8, cur, '/');
        if (slash_opt == null) break;
        const slash = slash_opt.?;
        if (slash == 0) {
            if (exists("/cap.json")) {
                let root_mf = OwnedBytes.init(alloc);
                root_mf.appendSlice("/cap.json") catch return null;
                return root_mf;
            }
            break;
        }
        cur = cur[0..slash];
        const cand = joinPath2(alloc, cur, "cap.json") catch return null;
        if (exists(cand.asSlice())) return cand;
    }
    return null;
}

/// Scaffolds a new CP project (`app`, `lib`, `web`, `page`, or `capdux`) in `target_dir`.
pub fn initProjectScaffold(
    alloc: std.mem.Allocator,
    target_dir: []const u8,
    proj_name: []const u8,
    proj_type: []const u8,
): void!ProjectOpsError {
    ensureDir(alloc, target_dir) catch return ProjectOpsError.IoFailed;
    const src_dir = joinPath2(alloc, target_dir, "src") catch return ProjectOpsError.OutOfMemory;
    const test_dir = joinPath2(alloc, target_dir, "test") catch return ProjectOpsError.OutOfMemory;
    ensureDir(alloc, src_dir.asSlice()) catch return ProjectOpsError.IoFailed;
    ensureDir(alloc, test_dir.asSlice()) catch return ProjectOpsError.IoFailed;

    const eff_type: []const u8 = if (proj_type.len > 0) proj_type else "app";
    let mf = OwnedBytes.init(alloc);
    mf.appendFmt(
        "{{\n  \"name\": \"{s}\",\n  \"ver\": \"0.1.0\",\n  \"type\": \"{s}\",\n  \"license\": \"MIT\",\n  \"main\": \"src/main.cp\",\n  \"scripts\": {{\n    \"test\": \"cap test -m --jobs 4\",\n    \"build\": \"cap build -r -f\"\n  }},\n  \"dep\": {{}},\n  \"build\": {{\n    \"entry\": \"src/main.cp\",\n    \"opt\": \"fast\",\n    \"out_dir\": \"bin\"\n  }}\n}}\n",
        .{ proj_name, eff_type },
    ) catch return ProjectOpsError.OutOfMemory;

    const mf_path = joinPath2(alloc, target_dir, "cap.json") catch return ProjectOpsError.OutOfMemory;
    writeFileSync(mf_path.asSlice(), mf.asSlice());

    const gi_path = joinPath2(alloc, target_dir, ".gitignore") catch return ProjectOpsError.OutOfMemory;
    if (!exists(gi_path.asSlice())) {
        writeFileSync(gi_path.asSlice(), "bin/\n.cap/\ncap_modules/\ntemp/\n.env\n.env.local\nSESSION.md\nSESSION_H.md\n");
    }

    const main_path = joinPath2(alloc, target_dir, "src/main.cp") catch return ProjectOpsError.OutOfMemory;
    if (!exists(main_path.asSlice())) {
        writeFileSync(main_path.asSlice(), "import { println } from \"cap:io\";\n\nfn main() {\n    println(\"Hello from CP!\");\n}\n");
    }

    const test_path = joinPath2(alloc, target_dir, "test/testMain.cp") catch return ProjectOpsError.OutOfMemory;
    if (!exists(test_path.asSlice())) {
        writeFileSync(test_path.asSlice(), "import { test, expect_eq } from \"cap:test\";\n\nfn main() {\n    test(\"smoke\", () => {\n        expect_eq(1 + 1, 2);\n    });\n}\n");
    }
}

/// Cleans `.cap/`, `bin/`, `zig-out/`, and `.zig-cache/` inside `project_root`.
pub fn cleanProjectArtifacts(alloc: std.mem.Allocator, project_root: []const u8): bool!ProjectOpsError {
    let cmd = OwnedBytes.init(alloc);
    cmd.appendFmt(
        "rm -rf '{s}/.cap' '{s}/bin' '{s}/zig-out' '{s}/.zig-cache'",
        .{ project_root, project_root, project_root, project_root },
    ) catch return ProjectOpsError.OutOfMemory;
    return runShell(alloc, cmd.asSlice());
}

/// Formats detailed package metadata for `cap info <pkg>` from local `packages/<pkg>/cap.json` or `registry.json`.
pub fn formatPackageInfo(
    alloc: std.mem.Allocator,
    cp_root: []const u8,
    pkg_name: []const u8,
): OwnedBytes!ProjectOpsError {
    const pkgs_root = joinPath2(alloc, cp_root, "packages") catch return ProjectOpsError.OutOfMemory;
    const pkg_dir = joinPath2(alloc, pkgs_root.asSlice(), pkg_name) catch return ProjectOpsError.OutOfMemory;
    const mf_path = joinPath2(alloc, pkg_dir.asSlice(), "cap.json") catch return ProjectOpsError.OutOfMemory;
    if (!exists(mf_path.asSlice())) return ProjectOpsError.PackageNotFound;

    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return ProjectOpsError.IoFailed;
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw.asSlice(), .{}) catch {
        return ProjectOpsError.IoFailed;
    };
    defer parsed.deinit();
    if (parsed.value != .object) return ProjectOpsError.IoFailed;
    const obj = parsed.value.object;

    let ver: []const u8 = "0.1.0";
    let lic: []const u8 = "MIT";
    let desc: []const u8 = "";
    if (v := (obj.get("ver") ?? obj.get("version"))) {
        if (v == .string) ver = v.string;
    }
    if (v := obj.get("license")) {
        if (v == .string) lic = v.string;
    }
    if (v := obj.get("description")) {
        if (v == .string) desc = v.string;
    }
    const has_bin_rel = obj.get("binary_release") != null;

    let out = OwnedBytes.init(alloc);
    out.appendFmt("Package : {s}@{s}\nLicense : {s}\nPath    : {s}\nDesc    : {s}\nBinary  : {s}\n", .{
        pkg_name,
        ver,
        lic,
        pkg_dir.asSlice(),
        desc,
        if (has_bin_rel) "GitHub Releases binary_release configured" else "Pure CP source package",
    }) catch return ProjectOpsError.OutOfMemory;
    return out;
}

/// Runs `cap brief`:
/// - If `target` starts with `cap:`, extracts public API outline from `<cp_root>/lib/<mod>`;
/// - If `target` ends with `.cp`, delegates to `cpc brief --strict-raii <target>`;
/// - Otherwise checks `<cp_root>/packages/<target>/src/`.
pub fn runBriefCommand(alloc: std.mem.Allocator, cp_root: []const u8, target: []const u8): bool!ProjectOpsError {
    const cpc_bin = resolveCpcBin(alloc);
    let cmd = OwnedBytes.init(alloc);
    if (std.mem.endsWith(u8, target, ".cp")) {
        cmd.appendFmt("'{s}' brief --strict-raii '{s}'", .{ cpc_bin.asSlice(), target }) catch return ProjectOpsError.OutOfMemory;
        return runShell(alloc, cmd.asSlice());
    }
    if (std.mem.startsWith(u8, target, "cap:")) {
        const mod = target["cap:".len..];
        cmd.appendFmt("rg -n '^pub (fn|struct|enum|err|const) ' '{s}/lib/{s}' 2>/dev/null | head -n 60", .{ cp_root, mod }) catch {
            return ProjectOpsError.OutOfMemory;
        };
        return runShell(alloc, cmd.asSlice());
    }
    cmd.appendFmt("rg -n '^pub (fn|struct|enum|err|const) ' '{s}/packages/{s}/src' 2>/dev/null | head -n 60", .{ cp_root, target }) catch {
        return ProjectOpsError.OutOfMemory;
    };
    return runShell(alloc, cmd.asSlice());
}

/// Options for `cap check` / `cap lint` forwarding to `cpc check`.
pub struct CheckOptions {
    pub incremental: bool,
    pub strict: bool,
    pub strict_raii: bool,
    pub json_output: bool,
    pub fix: bool,
}

pub fn defaultCheckOptions(): CheckOptions {
    return CheckOptions{
        incremental: true,
        strict: false,
        strict_raii: false,
        json_output: false,
        fix: false,
    };
}

/// Runs `cpc check --brief` with incremental caching by default (unless disabled or `--fix` is set),
/// automatically forwarding capability boundaries (`--caps`, `--deny-ffi`, `--deny-unsafe`) from `cap.json`.
pub fn runCheckCommandWithOptions(
    alloc: std.mem.Allocator,
    target: []const u8,
    opts: CheckOptions,
): bool!ProjectOpsError {
    const cpc_bin = resolveCpcBin(alloc);
    let cmd = OwnedBytes.init(alloc);
    appendShellSingleQuoted(&cmd, cpc_bin.asSlice())?;
    cmd.appendSlice(" check --brief") catch return ProjectOpsError.OutOfMemory;
    if (opts.incremental && !opts.fix) {
        cmd.appendSlice(" --incremental") catch return ProjectOpsError.OutOfMemory;
    }
    if (opts.strict) {
        cmd.appendSlice(" --strict") catch return ProjectOpsError.OutOfMemory;
    }
    if (opts.strict_raii) {
        cmd.appendSlice(" --strict-raii") catch return ProjectOpsError.OutOfMemory;
    }
    if (opts.json_output) {
        cmd.appendSlice(" --json") catch return ProjectOpsError.OutOfMemory;
    }
    if (opts.fix) {
        cmd.appendSlice(" --fix") catch return ProjectOpsError.OutOfMemory;
    }
    const mf_path_opt = findManifestForTarget(alloc, target);
    if (mf_path_opt != null) {
        let mf_path = mf_path_opt.?;
        defer mf_path.~init();
        const raw_opt = readFileOwned(alloc, mf_path.asSlice()) catch null;
        if (raw_opt != null) {
            let raw = raw_opt.?;
            defer raw.~init();
            const mf_opt = parseManifest(alloc, raw.asSlice()) catch null;
            if (mf_opt != null) {
                let mf = mf_opt.?;
                defer mf.~init();
                if (mf.has_caps) {
                    cmd.appendSlice(" --caps ") catch return ProjectOpsError.OutOfMemory;
                    appendShellSingleQuoted(&cmd, mf.caps_csv.asSlice())?;
                }
                if (!mf.allow_ffi) {
                    cmd.appendSlice(" --deny-ffi") catch return ProjectOpsError.OutOfMemory;
                }
                if (!mf.allow_unsafe) {
                    cmd.appendSlice(" --deny-unsafe") catch return ProjectOpsError.OutOfMemory;
                }
            }
        }
    }
    cmd.appendByte(' ') catch return ProjectOpsError.OutOfMemory;
    appendShellSingleQuoted(&cmd, target)?;
    return runShell(alloc, cmd.asSlice());
}

/// Forwards `cap map ...` to `cpc map ...`.
pub fn runMapCommand(
    alloc: std.mem.Allocator,
    args: *const ManagedVec<OwnedBytes>,
): bool!ProjectOpsError {
    const cpc_bin = resolveCpcBin(alloc);
    let cmd = OwnedBytes.init(alloc);
    appendShellSingleQuoted(&cmd, cpc_bin.asSlice())?;
    cmd.appendSlice(" map") catch return ProjectOpsError.OutOfMemory;
    let i: usize = 0;
    while (i < args.items.len) : (i += 1) {
        cmd.appendByte(' ') catch return ProjectOpsError.OutOfMemory;
        appendShellSingleQuoted(&cmd, args.items[i].asSlice())?;
    }
    return runShell(alloc, cmd.asSlice());
}

/// Forwards `cap show ...` to `cpc show ...`.
pub fn runShowCommand(
    alloc: std.mem.Allocator,
    args: *const ManagedVec<OwnedBytes>,
): bool!ProjectOpsError {
    const cpc_bin = resolveCpcBin(alloc);
    let cmd = OwnedBytes.init(alloc);
    appendShellSingleQuoted(&cmd, cpc_bin.asSlice())?;
    cmd.appendSlice(" show") catch return ProjectOpsError.OutOfMemory;
    let i: usize = 0;
    while (i < args.items.len) : (i += 1) {
        cmd.appendByte(' ') catch return ProjectOpsError.OutOfMemory;
        appendShellSingleQuoted(&cmd, args.items[i].asSlice())?;
    }
    return runShell(alloc, cmd.asSlice());
}

/// Runs `cpc check` / `cpc brief` / `zig fmt` / `from` / `sniff` / `demangle` toolchain diagnostics.
pub fn runCheckCommand(alloc: std.mem.Allocator, target: []const u8): bool!ProjectOpsError {
    return runCheckCommandWithOptions(alloc, target, defaultCheckOptions());
}

pub fn runSniffHardware(alloc: std.mem.Allocator): bool!ProjectOpsError {
    const cpc_bin = resolveCpcBin(alloc);
    let cmd = OwnedBytes.init(alloc);
    cmd.appendFmt("echo \"OS: $(uname -srm)\" && echo \"CPU cores: $(nproc)\" && echo \"Zig: $(zig version)\" && echo \"CPC: $('{s}' --version 2>/dev/null || echo installed)\"", .{cpc_bin.asSlice()}) catch {
        return ProjectOpsError.OutOfMemory;
    };
    return runShell(alloc, cmd.asSlice());
}

pub fn runFromConvert(alloc: std.mem.Allocator, src_file: []const u8): bool!ProjectOpsError {
    const cpc_bin = resolveCpcBin(alloc);
    let cmd = OwnedBytes.init(alloc);
    cmd.appendFmt("'{s}' from '{s}'", .{ cpc_bin.asSlice(), src_file }) catch return ProjectOpsError.OutOfMemory;
    return runShell(alloc, cmd.asSlice());
}

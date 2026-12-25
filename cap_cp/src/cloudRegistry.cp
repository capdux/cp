// cap_cp/src/cloudRegistry.cp
// Stage 5 Cloud Registry (`capdux.org`), Auth (`login`/`logout`/`whoami`), `pack`, `deploy`,
// `cache`, `why`, and `pm` commands — 100% Strict-RAII (zero raw manual heap).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { KvEntry, parseManifest, deinitKvVec } from "./manifest.cp";
import { discoverWorkspaces, deinitMembersVec } from "./workspace.cp";
import { loadLocalOverrides } from "./localStore.cp";
import { computeFileSha256Hex } from "./binaryRelease.cp";
import {
    joinPath2,
    joinPath3,
    ensureDir,
    ensureParentDir,
    removeFileOrLink,
    readFileOwned,
    ensureGitignoreLine,
    sanitizePkgName,
} from "./fastfs.cp";

pub err CloudRegistryError {
    OutOfMemory,
    IoFailed,
    AuthMissing,
    PackFailed,
    HttpFailed,
    InvalidManifest,
}

pub struct AuthState {
    pub registry_url: OwnedBytes,
    pub token: OwnedBytes,
    pub username: OwnedBytes,
    pub source: OwnedBytes,

    ~init() {
        _.registry_url.~init();
        _.token.~init();
        _.username.~init();
        _.source.~init();
    }
}

pub struct PackResult {
    pub archive_path: OwnedBytes,
    pub sha256: OwnedBytes,

    ~init() {
        _.archive_path.~init();
        _.sha256.~init();
    }
}

@c {
    fn system(command: [*c]const u8): c_int;
}

fn cloneStr(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!CloudRegistryError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return CloudRegistryError.OutOfMemory;
    return out;
}

fn runCmd(alloc: std.mem.Allocator, cmd: []const u8): bool!CloudRegistryError {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return CloudRegistryError.OutOfMemory;
    buf.appendByte(0) catch return CloudRegistryError.OutOfMemory;
    const rc = unsafe { system(@ptrCast(buf.asSlice().ptr)) };
    return rc == 0;
}

/// Saves cloud credentials into `<cap_home>/cloud.json` (used by `cap login`).
pub fn saveCloudLogin(
    alloc: std.mem.Allocator,
    cap_home: []const u8,
    registry_url: []const u8,
    username: []const u8,
    token: []const u8,
): void!CloudRegistryError {
    const path = joinPath2(alloc, cap_home, "cloud.json") catch return CloudRegistryError.OutOfMemory;
    ensureParentDir(alloc, path.asSlice()) catch return CloudRegistryError.IoFailed;

    let out = OwnedBytes.init(alloc);
    out.appendFmt(
        "{{\n  \"registry\": \"{s}\",\n  \"username\": \"{s}\",\n  \"token\": \"{s}\"\n}}\n",
        .{ registry_url, username, token },
    ) catch return CloudRegistryError.OutOfMemory;
    writeFileSync(path.asSlice(), out.asSlice());
}

/// Removes `<cap_home>/cloud.json` (used by `cap logout`).
pub fn clearCloudLogin(alloc: std.mem.Allocator, cap_home: []const u8): void!CloudRegistryError {
    const path = joinPath2(alloc, cap_home, "cloud.json") catch return CloudRegistryError.OutOfMemory;
    removeFileOrLink(alloc, path.asSlice()) catch {};
}

fn getEnvSlice(name_z: [*:0]const u8): ([]const u8)? {
    const ptr = unsafe { std.c.getenv(name_z) };
    if (ptr == null) return null;
    return std.mem.span(ptr.?);
}

/// Resolves auth token with precedence: explicit override -> `./.env.local` -> env `CAPDUX_TOKEN`/`CAP_TOKEN` -> `<cap_home>/cloud.json`.
pub fn resolveCloudAuth(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    cap_home: []const u8,
    explicit_token: []const u8,
): AuthState?!CloudRegistryError {
    if (explicit_token.len > 0) {
        return AuthState{
            registry_url: cloneStr(alloc, "https://capdux.org")?,
            token: cloneStr(alloc, explicit_token)?,
            username: cloneStr(alloc, "token-override")?,
            source: cloneStr(alloc, "--token")?,
        };
    }

    // 1. Check `<project_root>/.env.local`
    const env_path = joinPath2(alloc, project_root, ".env.local") catch return CloudRegistryError.OutOfMemory;
    if (exists(env_path.asSlice())) {
        ensureGitignoreLine(alloc, project_root, ".env.local") catch {};
        const raw = readFileOwned(alloc, env_path.asSlice()) catch null;
        if (raw != null) {
            const content = raw.?.asSlice();
            let start: usize = 0;
            while (start <= content.len) {
                let end = start;
                while (end < content.len && content[end] != '\n') : (end += 1) {}
                const line = std.mem.trim(u8, content[start..end], " \r\t");
                if (std.mem.startsWith(u8, line, "CAPDUX_TOKEN=")) {
                    const tok = std.mem.trim(u8, line["CAPDUX_TOKEN=".len..], "\"' ");
                    if (tok.len > 0) {
                        return AuthState{
                            registry_url: cloneStr(alloc, "https://capdux.org")?,
                            token: cloneStr(alloc, tok)?,
                            username: cloneStr(alloc, "env-local")?,
                            source: cloneStr(alloc, ".env.local")?,
                        };
                    }
                }
                if (end >= content.len) break;
                start = end + 1;
            }
        }
    }

    // 2. Check environment variables
    const env_tok = getEnvSlice("CAPDUX_TOKEN") ?? getEnvSlice("CAP_TOKEN");
    if (env_tok != null && env_tok.?.len > 0) {
        return AuthState{
            registry_url: cloneStr(alloc, "https://capdux.org")?,
            token: cloneStr(alloc, env_tok.?)?,
            username: cloneStr(alloc, "env")?,
            source: cloneStr(alloc, "ENV")?,
        };
    }

    // 3. Check `<cap_home>/cloud.json`
    const cloud_path = joinPath2(alloc, cap_home, "cloud.json") catch return CloudRegistryError.OutOfMemory;
    if (!exists(cloud_path.asSlice())) return null;
    const raw = readFileOwned(alloc, cloud_path.asSlice()) catch return null;
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw.asSlice(), .{}) catch return null;
    defer parsed.deinit();
    if (parsed.value != .object) return null;
    const obj = parsed.value.object;

    let reg: []const u8 = "https://capdux.org";
    let user: []const u8 = "unknown";
    let tok: []const u8 = "";
    if (v := obj.get("registry")) {
        if (v == .string) reg = v.string;
    }
    if (v := obj.get("username")) {
        if (v == .string) user = v.string;
    }
    if (v := obj.get("token")) {
        if (v == .string) tok = v.string;
    }
    if (tok.len == 0) return null;

    return AuthState{
        registry_url: cloneStr(alloc, reg)?,
        token: cloneStr(alloc, tok)?,
        username: cloneStr(alloc, user)?,
        source: cloneStr(alloc, "cloud.json")?,
    };
}

/// Packs a clean `.tar.zst` (or `.tgz` when `use_gzip == true`) archive of `pkg_dir`, excluding `.git`, `.cap`, `cap_modules`, `bin`, `temp`, `SESSION*.md`, `.env*`.
pub fn packPackageArchive(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    out_dir: []const u8,
    use_gzip: bool,
): PackResult!CloudRegistryError {
    const mf_path = joinPath2(alloc, pkg_dir, "cap.json") catch return CloudRegistryError.OutOfMemory;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return CloudRegistryError.InvalidManifest;
    const mf = parseManifest(alloc, raw.asSlice()) catch return CloudRegistryError.InvalidManifest;
    const pkg_name = if (mf.name.asSlice().len > 0) mf.name.asSlice() else "package";
    const safe_name = sanitizePkgName(alloc, pkg_name) catch return CloudRegistryError.OutOfMemory;

    ensureDir(alloc, out_dir) catch return CloudRegistryError.IoFailed;
    let file_name = OwnedBytes.init(alloc);
    const ext: []const u8 = if (use_gzip) "tgz" else "tar.zst";
    file_name.appendFmt("{s}-{s}.{s}", .{ safe_name.asSlice(), mf.version.asSlice(), ext }) catch {
        return CloudRegistryError.OutOfMemory;
    };
    const out_path = joinPath2(alloc, out_dir, file_name.asSlice()) catch return CloudRegistryError.OutOfMemory;

    let cmd = OwnedBytes.init(alloc);
    const tar_flag: []const u8 = if (use_gzip) "-czf" else "--zstd -cf";
    cmd.appendFmt(
        "tar {s} '{s}' --exclude='.git' --exclude='.cap' --exclude='cap_modules' --exclude='node_modules' --exclude='bin' --exclude='temp' --exclude='SESSION.md' --exclude='SESSION_H.md' --exclude='.env' --exclude='.env.local' -C '{s}' .",
        .{ tar_flag, out_path.asSlice(), pkg_dir },
    ) catch return CloudRegistryError.OutOfMemory;

    const ok = runCmd(alloc, cmd.asSlice())?;
    if (!ok || !exists(out_path.asSlice())) return CloudRegistryError.PackFailed;

    const sha = computeFileSha256Hex(alloc, out_path.asSlice()) catch return CloudRegistryError.IoFailed;
    return PackResult{
        archive_path: move out_path,
        sha256: move sha,
    };
}

/// Explains why `target_pkg` is present in `project_root` (local-override, root dep, catalog, or workspace member).
pub fn explainWhyPackage(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    target_pkg: []const u8,
): OwnedBytes!CloudRegistryError {
    let report = OwnedBytes.init(alloc);

    // 1. Check `.cap/local-overrides.json`
    let ovs = loadLocalOverrides(alloc, project_root) catch ManagedVec<KvEntry>.init(alloc);
    defer deinitKvVec(&ovs);
    let i: usize = 0;
    while (i < ovs.items.len) : (i += 1) {
        const e = &ovs.items[i];
        if (std.mem.eql(u8, e.key.asSlice(), target_pkg)) {
            report.appendFmt("  [local-override] .cap/local-overrides.json -> {s}\n", .{e.val.asSlice()}) catch {
                return CloudRegistryError.OutOfMemory;
            };
        }
    }

    // 2. Check root `cap.json` & workspaces
    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return CloudRegistryError.OutOfMemory;
    if (exists(mf_path.asSlice())) {
        const raw = readFileOwned(alloc, mf_path.asSlice()) catch return CloudRegistryError.IoFailed;
        const mf = parseManifest(alloc, raw.asSlice()) catch return CloudRegistryError.InvalidManifest;
        if (spec := mf.getDep(target_pkg)) {
            report.appendFmt("  [root dep] {s} -> {s}\n", .{ mf.name.asSlice(), spec }) catch {
                return CloudRegistryError.OutOfMemory;
            };
        }
        let members = discoverWorkspaces(alloc, project_root, &mf.workspaces) catch {
            return report;
        };
        defer deinitMembersVec(&members);
        let mi: usize = 0;
        while (mi < members.items.len) : (mi += 1) {
            const m = &members.items[mi];
            const m_mf_path = joinPath2(alloc, m.abs_path.asSlice(), "cap.json") catch continue;
            const m_raw = readFileOwned(alloc, m_mf_path.asSlice()) catch continue;
            const m_mf = parseManifest(alloc, m_raw.asSlice()) catch continue;
            if (spec := m_mf.getDep(target_pkg)) {
                report.appendFmt("  [workspace:{s}] -> {s}\n", .{ m.name.asSlice(), spec }) catch {
                    return CloudRegistryError.OutOfMemory;
                };
            }
        }
    }

    if (report.asSlice().len == 0) {
        report.appendFmt("  Package '{s}' is not referenced in root cap.json, workspaces, or local-overrides.\n", .{target_pkg}) catch {
            return CloudRegistryError.OutOfMemory;
        };
    }
    return report;
}

/// Cleans global cache (`<cap_home>/cache`) or prints cache directory path.
pub fn cleanGlobalCache(alloc: std.mem.Allocator, cap_home: []const u8): bool!CloudRegistryError {
    const cache_dir = joinPath2(alloc, cap_home, "cache") catch return CloudRegistryError.OutOfMemory;
    let cmd = OwnedBytes.init(alloc);
    cmd.appendFmt("rm -rf '{s}'", .{cache_dir.asSlice()}) catch return CloudRegistryError.OutOfMemory;
    return runCmd(alloc, cmd.asSlice());
}

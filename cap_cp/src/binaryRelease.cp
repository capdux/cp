// cap_cp/src/binaryRelease.cp
// GitHub Releases / remote prebuilt binary asset downloader, SHA-256 verifier & global cache
// for native `@cap/*` packages (e.g. `@cap/kicad`, `@cap/sculta`).
// 100% Strict-RAII (zero raw manual heap allocations).

import std from "std";
import { OwnedBytes } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import {
    joinPath2,
    joinPath3,
    ensureDir,
    ensureParentDir,
    atomicSymlinkSwap,
    removeFileOrLink,
    readFileOwned,
    sanitizePkgName,
} from "./fastfs.cp";

pub err BinaryReleaseError {
    OutOfMemory,
    IoFailed,
    InvalidManifest,
    UnsupportedPlatform,
    DownloadFailed,
    Sha256Mismatch,
    ExtractFailed,
}

pub struct BinaryAssetSpec {
    pub pkg_name: OwnedBytes,
    pub version: OwnedBytes,
    pub platform: OwnedBytes,
    pub asset_name: OwnedBytes,
    pub download_url: OwnedBytes,
    pub expected_sha256: OwnedBytes,

    ~init() {
        _.pkg_name.~init();
        _.version.~init();
        _.platform.~init();
        _.asset_name.~init();
        _.download_url.~init();
        _.expected_sha256.~init();
    }
}

pub struct BinaryFetchResult {
    pub cache_dir: OwnedBytes,
    pub cache_hit: bool,
    pub verified_sha256: OwnedBytes,

    ~init() {
        _.cache_dir.~init();
        _.verified_sha256.~init();
    }
}

@c {
    fn system(command: [*c]const u8): c_int;
}

fn cloneStr(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!BinaryReleaseError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return BinaryReleaseError.OutOfMemory;
    return out;
}

fn runShellCommand(alloc: std.mem.Allocator, cmd: []const u8): bool!BinaryReleaseError {
    let c_cmd = OwnedBytes.init(alloc);
    c_cmd.appendSlice(cmd) catch return BinaryReleaseError.OutOfMemory;
    c_cmd.appendByte(0) catch return BinaryReleaseError.OutOfMemory;
    const rc = unsafe { system(@ptrCast(c_cmd.asSlice().ptr)) };
    return rc == 0;
}

/// Returns the canonical CP platform key matching `cap.json` `binary_release` entries.
pub fn hostPlatformKey(): []const u8 {
    return "linux-x86_64";
}

/// Parses `binary_release` from a package's `cap.json` for `platform_key` (returns null if no `binary_release`).
pub fn parseBinaryReleaseSpec(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    platform_key: []const u8,
): BinaryAssetSpec?!BinaryReleaseError {
    const mf_path = joinPath2(alloc, pkg_dir, "cap.json") catch return BinaryReleaseError.OutOfMemory;
    if (!exists(mf_path.asSlice())) return null;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return BinaryReleaseError.InvalidManifest;

    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw.asSlice(), .{}) catch {
        return BinaryReleaseError.InvalidManifest;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return null;
    const root = parsed.value.object;
    const br_val = root.get("binary_release") ?? return null;
    if (br_val != .object) return null;
    const br = br_val.object;

    let pkg_name: []const u8 = "";
    let ver: []const u8 = "0.1.0";
    if (v := root.get("name")) {
        if (v == .string) pkg_name = v.string;
    }
    if (v := (root.get("ver") ?? root.get("version"))) {
        if (v == .string) ver = v.string;
    }
    if (pkg_name.len == 0) return BinaryReleaseError.InvalidManifest;

    const repo_val = br.get("repo") ?? return BinaryReleaseError.InvalidManifest;
    if (repo_val != .string) return BinaryReleaseError.InvalidManifest;
    const repo = repo_val.string;

    const plat_val = br.get(platform_key) ?? return BinaryReleaseError.UnsupportedPlatform;
    if (plat_val != .object) return BinaryReleaseError.UnsupportedPlatform;
    const plat = plat_val.object;

    const asset_val = plat.get("asset") ?? return BinaryReleaseError.InvalidManifest;
    const sha_val = plat.get("sha256") ?? return BinaryReleaseError.InvalidManifest;
    if (asset_val != .string || sha_val != .string) return BinaryReleaseError.InvalidManifest;

    let url = OwnedBytes.init(alloc);
    url.appendSlice(repo) catch return BinaryReleaseError.OutOfMemory;
    if (repo.len > 0 && repo[repo.len - 1] != '/') {
        url.appendByte('/') catch return BinaryReleaseError.OutOfMemory;
    }
    url.appendSlice(asset_val.string) catch return BinaryReleaseError.OutOfMemory;

    return BinaryAssetSpec{
        pkg_name: cloneStr(alloc, pkg_name)?,
        version: cloneStr(alloc, ver)?,
        platform: cloneStr(alloc, platform_key)?,
        asset_name: cloneStr(alloc, asset_val.string)?,
        download_url: move url,
        expected_sha256: cloneStr(alloc, sha_val.string)?,
    };
}

/// Computes lowercase hex SHA-256 of a file on disk using `std.crypto.hash.sha2.Sha256`.
pub fn computeFileSha256Hex(alloc: std.mem.Allocator, file_path: []const u8): OwnedBytes!BinaryReleaseError {
    const data = readFileOwned(alloc, file_path) catch return BinaryReleaseError.IoFailed;
    let digest: [32]u8 = [0; 32];
    std.crypto.hash.sha2.Sha256.hash(data.asSlice(), &digest, .{});
    const hex = std.fmt.bytesToHex(digest, .lower);
    return cloneStr(alloc, hex[0..]);
}

/// Downloads (if not cached), SHA-256 verifies, extracts, and caches a package's GitHub Release binary archive.
/// Cache layout: `<cap_home>/cache/bins/<safe_pkg>@<ver>/<platform>/` with `.sha256_ok` stamp.
pub fn ensureBinaryRelease(
    alloc: std.mem.Allocator,
    spec: &BinaryAssetSpec,
    cap_home: []const u8,
): BinaryFetchResult!BinaryReleaseError {
    const safe_pkg = sanitizePkgName(alloc, spec.pkg_name.asSlice()) catch return BinaryReleaseError.OutOfMemory;
    let tag = OwnedBytes.init(alloc);
    tag.appendFmt("{s}@{s}", .{ safe_pkg.asSlice(), spec.version.asSlice() }) catch return BinaryReleaseError.OutOfMemory;

    const base_dir = joinPath3(alloc, cap_home, "cache/bins", tag.asSlice()) catch return BinaryReleaseError.OutOfMemory;
    const cache_dir = joinPath2(alloc, base_dir.asSlice(), spec.platform.asSlice()) catch return BinaryReleaseError.OutOfMemory;
    const stamp_path = joinPath2(alloc, cache_dir.asSlice(), ".sha256_ok") catch return BinaryReleaseError.OutOfMemory;

    // 1. Fast cache hit check (verify stored `.sha256_ok` matches expected SHA-256)
    if (exists(stamp_path.asSlice())) {
        const stored_opt = readFileOwned(alloc, stamp_path.asSlice()) catch null;
        if (stored_opt != null) {
            const stored_trim = std.mem.trim(u8, stored_opt.?.asSlice(), " \r\n\t");
            if (std.mem.eql(u8, stored_trim, spec.expected_sha256.asSlice())) {
                return BinaryFetchResult{
                    cache_dir: cloneStr(alloc, cache_dir.asSlice())?,
                    cache_hit: true,
                    verified_sha256: cloneStr(alloc, spec.expected_sha256.asSlice())?,
                };
            }
        }
    }

    // 2. Download from GitHub Releases (follows 302 CDN redirects with retry)
    ensureDir(alloc, cache_dir.asSlice()) catch return BinaryReleaseError.IoFailed;
    const archive_path = joinPath2(alloc, cache_dir.asSlice(), spec.asset_name.asSlice()) catch return BinaryReleaseError.OutOfMemory;
    ensureParentDir(alloc, archive_path.asSlice()) catch return BinaryReleaseError.IoFailed;

    let dl_cmd = OwnedBytes.init(alloc);
    dl_cmd.appendFmt(
        "curl -fsSL --retry 3 --connect-timeout 15 -o '{s}' '{s}'",
        .{ archive_path.asSlice(), spec.download_url.asSlice() },
    ) catch return BinaryReleaseError.OutOfMemory;

    const dl_ok = runShellCommand(alloc, dl_cmd.asSlice())?;
    if (!dl_ok || !exists(archive_path.asSlice())) {
        removeFileOrLink(alloc, archive_path.asSlice()) catch {};
        return BinaryReleaseError.DownloadFailed;
    }

    // 3. Strict SHA-256 verification before extraction
    const actual_sha = computeFileSha256Hex(alloc, archive_path.asSlice())?;
    if (!std.mem.eql(u8, actual_sha.asSlice(), spec.expected_sha256.asSlice())) {
        removeFileOrLink(alloc, archive_path.asSlice()) catch {};
        return BinaryReleaseError.Sha256Mismatch;
    }

    // 4. Extract archive based on extension (`.tar.zst`, `.tar.gz`, `.tgz`)
    const asset_nm = spec.asset_name.asSlice();
    if (std.mem.endsWith(u8, asset_nm, ".tar.zst")) {
        let ex_cmd = OwnedBytes.init(alloc);
        ex_cmd.appendFmt(
            "tar --zstd -xf '{s}' -C '{s}'",
            .{ archive_path.asSlice(), cache_dir.asSlice() },
        ) catch return BinaryReleaseError.OutOfMemory;
        const ok = runShellCommand(alloc, ex_cmd.asSlice())?;
        if (!ok) return BinaryReleaseError.ExtractFailed;
        removeFileOrLink(alloc, archive_path.asSlice()) catch {};
    } else if (std.mem.endsWith(u8, asset_nm, ".tar.gz") || std.mem.endsWith(u8, asset_nm, ".tgz")) {
        let ex_cmd = OwnedBytes.init(alloc);
        ex_cmd.appendFmt(
            "tar -xzf '{s}' -C '{s}'",
            .{ archive_path.asSlice(), cache_dir.asSlice() },
        ) catch return BinaryReleaseError.OutOfMemory;
        const ok = runShellCommand(alloc, ex_cmd.asSlice())?;
        if (!ok) return BinaryReleaseError.ExtractFailed;
        removeFileOrLink(alloc, archive_path.asSlice()) catch {};
    }

    // 5. Write verified SHA-256 stamp
    writeFileSync(stamp_path.asSlice(), actual_sha.asSlice());

    return BinaryFetchResult{
        cache_dir: move cache_dir,
        cache_hit: false,
        verified_sha256: move actual_sha,
    };
}

/// Convenience helper: if `pkg_dir/cap.json` declares `binary_release`, ensures the prebuilt binary
/// is downloaded & SHA-256 verified in `<cap_home>/cache/bins/...` and links `<project_root>/.cap/bins/<safe_pkg>` -> cache_dir.
pub fn syncPackageBinaryRelease(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_dir: []const u8,
    cap_home: []const u8,
): BinaryFetchResult?!BinaryReleaseError {
    const spec_opt = parseBinaryReleaseSpec(alloc, pkg_dir, hostPlatformKey())?;
    if (spec_opt == null) return null;
    let spec = spec_opt.?;
    defer spec.~init();

    const fetched = ensureBinaryRelease(alloc, &spec, cap_home)?;
    const safe_pkg = sanitizePkgName(alloc, spec.pkg_name.asSlice()) catch return BinaryReleaseError.OutOfMemory;
    const proj_bin_link = joinPath3(alloc, project_root, ".cap/bins", safe_pkg.asSlice()) catch return BinaryReleaseError.OutOfMemory;
    atomicSymlinkSwap(alloc, fetched.cache_dir.asSlice(), proj_bin_link.asSlice()) catch return BinaryReleaseError.IoFailed;
    return fetched;
}

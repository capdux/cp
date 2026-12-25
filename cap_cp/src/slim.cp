// cap_cp/src/slim.cp
// `cap slim <file_or_dir> [--pack] [--manifest] [--upx]`
// Smart binary & shared library slimmer for CP native artifacts:
// - Shared libraries (`.so`, `.so.*`, `.dylib`): `strip --strip-unneeded -R .comment` (100% preserves exported symbols!)
// - ELF executables: `strip --strip-all -R .comment -R .note` (strips debug info, symtab & notes)
// - Optional `--pack`: zstd-19 `.tar.zst` archive + SHA-256 checksum
// - Optional `--manifest`: prints ready-to-paste `binary_release` JSON snippet for `cap.json`
// 100% Strict-RAII (zero raw manual heap allocations).

import std from "std";
import { OwnedBytes } from "cap:col";
import { exists, isDirectory, statSize } from "cap:fs";
import { computeFileSha256Hex, hostPlatformKey } from "./binaryRelease.cp";
import {
    joinPath2,
    ensureDir,
    listDirEntries,
    readFileOwned,
} from "./fastfs.cp";
import { deinitBytesVec } from "./manifest.cp";

pub err SlimError {
    OutOfMemory,
    NotFound,
    IoFailed,
    StripFailed,
    PackFailed,
}

pub enum BinaryKind {
    SharedLib,
    Executable,
    Other,
}

pub struct SlimOptions {
    pub pack_zst: bool,
    pub emit_manifest: bool,
    pub use_upx: bool,
    pub out_dir: []const u8,
}

pub fn defaultSlimOptions(): SlimOptions {
    return SlimOptions{
        pack_zst: false,
        emit_manifest: false,
        use_upx: false,
        out_dir: ".",
    };
}

pub struct SlimResult {
    pub files_slimmed: usize,
    pub bytes_before: u64,
    pub bytes_after: u64,
    pub archive_path: OwnedBytes,
    pub archive_bytes: u64,
    pub archive_sha256: OwnedBytes,

    ~init() {
        _.archive_path.~init();
        _.archive_sha256.~init();
    }
}

@c {
    fn system(command: [*c]const u8): c_int;
}

fn runShell(alloc: std.mem.Allocator, cmd: []const u8): bool!SlimError {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return SlimError.OutOfMemory;
    buf.appendByte(0) catch return SlimError.OutOfMemory;
    const rc = unsafe { system(@ptrCast(buf.asSlice().ptr)) };
    return rc == 0;
}

fn isSharedLibName(path: []const u8): bool {
    if (std.mem.endsWith(u8, path, ".so") || std.mem.endsWith(u8, path, ".dylib")) return true;
    if (std.mem.indexOf(u8, path, ".so.") != null) return true;
    return false;
}

/// Detects whether `file_path` is an ELF shared library, ELF executable, or non-ELF file.
pub fn detectBinaryKind(alloc: std.mem.Allocator, file_path: []const u8): BinaryKind {
    if (isSharedLibName(file_path)) return BinaryKind.SharedLib;
    const raw = readFileOwned(alloc, file_path) catch return BinaryKind.Other;
    const bytes = raw.asSlice();
    // ELF magic: 0x7F 'E' 'L' 'F'
    if (bytes.len >= 20 && bytes[0] == 0x7f && bytes[1] == 'E' && bytes[2] == 'L' && bytes[3] == 'F') {
        // e_type at offset 16 (little-endian u16): ET_EXEC=2, ET_DYN=3
        const e_type: u16 = @as(u16, bytes[16]) | (@as(u16, bytes[17]) << 8);
        if (e_type == 2 || e_type == 3) {
            return BinaryKind.Executable;
        }
    }
    return BinaryKind.Other;
}

fn fileSizeU64(path: []const u8): u64 {
    const sz = statSize(path);
    return if (sz > 0) @intCast(sz) else 0;
}

fn slimSingleFile(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    use_upx: bool,
    res: *SlimResult,
): void!SlimError {
    const kind = detectBinaryKind(alloc, file_path);
    if (kind == BinaryKind.Other) return;

    const before = fileSizeU64(file_path);
    let cmd = OwnedBytes.init(alloc);
    if (kind == BinaryKind.SharedLib) {
        cmd.appendFmt("strip --strip-unneeded -R .comment '{s}'", .{file_path}) catch return SlimError.OutOfMemory;
    } else {
        cmd.appendFmt("strip --strip-all -R .comment -R .note '{s}'", .{file_path}) catch return SlimError.OutOfMemory;
    }

    const ok = runShell(alloc, cmd.asSlice())?;
    if (!ok) return SlimError.StripFailed;

    if (use_upx && kind == BinaryKind.Executable) {
        let upx_cmd = OwnedBytes.init(alloc);
        upx_cmd.appendFmt("upx --best -q '{s}' >/dev/null 2>&1 || true", .{file_path}) catch return SlimError.OutOfMemory;
        * = runShell(alloc, upx_cmd.asSlice())?;
    }

    const after = fileSizeU64(file_path);
    res.files_slimmed += 1;
    res.bytes_before += before;
    res.bytes_after += after;
}

fn slimDirectoryRec(
    alloc: std.mem.Allocator,
    dir_path: []const u8,
    use_upx: bool,
    res: *SlimResult,
): void!SlimError {
    let entries = listDirEntries(alloc, dir_path) catch return SlimError.IoFailed;
    defer deinitBytesVec(&entries);

    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const name = entries.items[i].asSlice();
        const child = joinPath2(alloc, dir_path, name) catch return SlimError.OutOfMemory;
        if (isDirectory(child.asSlice())) {
            slimDirectoryRec(alloc, child.asSlice(), use_upx, res)?;
        } else {
            slimSingleFile(alloc, child.asSlice(), use_upx, res)?;
        }
    }
}

fn baseName(path: []const u8): []const u8 {
    let s = path;
    while (s.len > 1 && s[s.len - 1] == '/') {
        s = s[0 .. s.len - 1];
    }
    let last: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '/') last = i;
    }
    if (last != null) return s[last.? + 1 ..];
    return s;
}

fn parentDir(path: []const u8): []const u8 {
    let s = path;
    while (s.len > 1 && s[s.len - 1] == '/') {
        s = s[0 .. s.len - 1];
    }
    let last: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '/') last = i;
    }
    if (last == null) return ".";
    if (last.? == 0) return "/";
    return s[0..last.?];
}

/// Slims a binary file or directory of binaries, optionally packing into zstd-19 `.tar.zst` with SHA-256.
pub fn slimTarget(
    alloc: std.mem.Allocator,
    target_path: []const u8,
    opts: SlimOptions,
): SlimResult!SlimError {
    if (!exists(target_path)) return SlimError.NotFound;

    let res = SlimResult{
        files_slimmed: 0,
        bytes_before: 0,
        bytes_after: 0,
        archive_path: OwnedBytes.init(alloc),
        archive_bytes: 0,
        archive_sha256: OwnedBytes.init(alloc),
    };

    if (isDirectory(target_path)) {
        slimDirectoryRec(alloc, target_path, opts.use_upx, &res)?;
    } else {
        slimSingleFile(alloc, target_path, opts.use_upx, &res)?;
    }

    if (opts.pack_zst) {
        const plat = hostPlatformKey();
        const bname = baseName(target_path);
        const pdir = parentDir(target_path);
        ensureDir(alloc, opts.out_dir) catch return SlimError.IoFailed;

        let arch_name = OwnedBytes.init(alloc);
        arch_name.appendFmt("{s}-{s}.tar.zst", .{ bname, plat }) catch return SlimError.OutOfMemory;
        const arch_full = joinPath2(alloc, opts.out_dir, arch_name.asSlice()) catch return SlimError.OutOfMemory;

        let cmd = OwnedBytes.init(alloc);
        if (isDirectory(target_path)) {
            cmd.appendFmt("tar -cf - -C '{s}' . | zstd -19 -T0 -f -q -o '{s}'", .{ target_path, arch_full.asSlice() }) catch {
                return SlimError.OutOfMemory;
            };
        } else {
            cmd.appendFmt("tar -cf - -C '{s}' '{s}' | zstd -19 -T0 -f -q -o '{s}'", .{ pdir, bname, arch_full.asSlice() }) catch {
                return SlimError.OutOfMemory;
            };
        }
        const ok = runShell(alloc, cmd.asSlice())?;
        if (!ok || !exists(arch_full.asSlice())) return SlimError.PackFailed;

        const sha = computeFileSha256Hex(alloc, arch_full.asSlice()) catch return SlimError.IoFailed;
        res.archive_bytes = fileSizeU64(arch_full.asSlice());
        res.archive_path.appendSlice(arch_full.asSlice()) catch return SlimError.OutOfMemory;
        res.archive_sha256.appendSlice(sha.asSlice()) catch return SlimError.OutOfMemory;
    }

    return res;
}

/// Formats a ready-to-paste `binary_release` JSON block for `cap.json`.
pub fn formatBinaryReleaseSnippet(
    alloc: std.mem.Allocator,
    asset_name: []const u8,
    sha256: []const u8,
): OwnedBytes!SlimError {
    let out = OwnedBytes.init(alloc);
    out.appendFmt(
        "\"binary_release\": {{\n  \"repo\": \"https://github.com/<org>/<repo>/releases/download/v0.1.0\",\n  \"{s}\": {{\n    \"asset\": \"{s}\",\n    \"sha256\": \"{s}\"\n  }}\n}}\n",
        .{ hostPlatformKey(), asset_name, sha256 },
    ) catch return SlimError.OutOfMemory;
    return out;
}

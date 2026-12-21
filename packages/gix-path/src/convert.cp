// packages/gix-path/src/convert.cp — Git path conversion, separator normalization, and relativization (mirrors gix_path::convert)

const std = @import("std");
const builtin = @import("builtin");
import { CpVec } from "cap:col";
import { isAbsolute, isNativeSeparator } from "./util.cp";

/// Error classification for `gix-path` conversions and validations.
pub enum PathErrorKind {
    None,
    InvalidUtf8,
    Validation,
    EmptyPath,
    SymlinkLimitExceeded,
    TooManyComponents,
    Io,
}

/// Borrowed-or-owned byte/path result for zero-allocation fast paths.
pub struct CowPath {
    pub bytes: []const u8 = "";
    pub owned: bool = false;
    pub err: PathErrorKind = PathErrorKind.None;
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub static fn borrowed(s: []const u8): CowPath {
        return CowPath { bytes: s, owned: false };
    }

    pub static fn fromOwned(alloc: std.mem.Allocator, s: []const u8): CowPath {
        return CowPath { bytes: s, owned: true, alloc: alloc };
    }

    pub static fn fail(kind: PathErrorKind): CowPath {
        return CowPath { err: kind };
    }

    pub fn isOk(): bool { return _.err == PathErrorKind.None; }
    pub fn asSlice(): []const u8 { return _.bytes; }
    pub fn eql(other: []const u8): bool { return std.mem.eql(u8, _.bytes, other); }

    pub fn deinit(*_) {
        if (_.owned and _.bytes.len > 0) {
            unsafe { _.alloc.free(_.bytes); }
            _.bytes = "";
            _.owned = false;
        }
    }
}

/// Convert OS path bytes into a Git byte-slice (`gix_path::os_str_into_bstr`).
/// On Unix, arbitrary bytes are preserved losslessly; on Windows, UTF-8 is validated.
pub fn osStrIntoBstr(path: []const u8): CowPath {
    if (builtin.os.tag == .windows) {
        if (!std.unicode.utf8ValidateSlice(path)) {
            return CowPath.fail(PathErrorKind.InvalidUtf8);
        }
    }
    return CowPath.borrowed(path);
}

/// Convert raw Git path bytes into a native path (`gix_path::from_byte_slice`).
pub fn fromByteSlice(input: []const u8): CowPath {
    if (builtin.os.tag == .windows) {
        if (!std.unicode.utf8ValidateSlice(input)) {
            return CowPath.fail(PathErrorKind.InvalidUtf8);
        }
    }
    return CowPath.borrowed(input);
}

/// Join `path` to `base` separated with a `/` (`gix_path::join_bstr_unix_pathsep`).
pub fn joinBstrUnixPathsep(alloc: std.mem.Allocator, base: []const u8, path: []const u8): CowPath {
    let out: CpVec<u8> = CpVec<u8>.new();
    defer out.deinit();
    for (i of 0..base.len) out.push(base[i]);
    if (base.len > 0 and base[base.len - 1] != '/') {
        out.push('/');
    }
    for (i of 0..path.len) out.push(path[i]);
    const dup = unsafe { alloc.dupe(u8, out.asSlice()) } catch return CowPath.fail(PathErrorKind.Io);
    return CowPath.fromOwned(alloc, dup);
}

fn replaceByte(alloc: std.mem.Allocator, path: []const u8, find_b: u8, repl_b: u8): CowPath {
    let found = false;
    for (i of 0..path.len) {
        if (path[i] == find_b) {
            found = true;
            break;
        }
    }
    if (!found) return CowPath.borrowed(path);
    let dup = unsafe { alloc.dupe(u8, path) } catch return CowPath.fail(PathErrorKind.Io);
    for (i of 0..dup.len) {
        if (dup[i] == find_b) dup[i] = repl_b;
    }
    return CowPath.fromOwned(alloc, dup);
}

/// Unconditionally replace `\` with `/` (`gix_path::to_unix_separators`).
pub fn toUnixSeparators(alloc: std.mem.Allocator, path: []const u8): CowPath {
    return replaceByte(alloc, path, '\\', '/');
}

/// Unconditionally replace `/` with `\` (`gix_path::to_windows_separators`).
pub fn toWindowsSeparators(alloc: std.mem.Allocator, path: []const u8): CowPath {
    return replaceByte(alloc, path, '/', '\\');
}

/// Replace `\` with `/` only on Windows (`gix_path::to_unix_separators_on_windows`).
pub fn toUnixSeparatorsOnWindows(alloc: std.mem.Allocator, path: []const u8): CowPath {
    if (builtin.os.tag == .windows) return toUnixSeparators(alloc, path);
    return CowPath.borrowed(path);
}

/// Ensure `path` uses native path separators (`gix_path::to_native_separators`).
pub fn toNativeSeparators(alloc: std.mem.Allocator, path: []const u8): CowPath {
    if (builtin.os.tag == .windows) return toWindowsSeparators(alloc, path);
    return toUnixSeparators(alloc, path);
}

/// Convert slashes to backslashes on Windows and leave untouched on Unix (`gix_path::to_native_path_on_windows`).
pub fn toNativePathOnWindows(alloc: std.mem.Allocator, path: []const u8): CowPath {
    if (builtin.os.tag == .windows) {
        if (!std.unicode.utf8ValidateSlice(path)) return CowPath.fail(PathErrorKind.InvalidUtf8);
        return toWindowsSeparators(alloc, path);
    }
    return fromByteSlice(path);
}

fn containsParentComponent(path: []const u8): bool {
    let start: usize = 0;
    for (i of 0..path.len + 1) {
        if (i == path.len or isNativeSeparator(path[i])) {
            if (std.mem.eql(u8, path[start..i], "..")) return true;
            start = i + 1;
        }
    }
    return false;
}

fn pushPathComponents(out: *CpVec<[]const u8>, path: []const u8, has_root: *bool) {
    if (path.len > 0 and path[0] == '/') has_root.* = true;
    let start: usize = 0;
    for (i of 0..path.len + 1) {
        if (i == path.len or isNativeSeparator(path[i])) {
            const comp = path[start..i];
            start = i + 1;
            if (comp.len == 0) continue;
            out.push(comp);
        }
    }
}

fn formatComponents(alloc: std.mem.Allocator, has_root: bool, comps: []const []const u8): CowPath {
    let out: CpVec<u8> = CpVec<u8>.new();
    defer out.deinit();
    if (has_root) out.push('/');
    for (i of 0..comps.len) {
        if (i > 0) out.push('/');
        const c = comps[i];
        for (j of 0..c.len) out.push(c[j]);
    }
    const dup = unsafe { alloc.dupe(u8, out.asSlice()) } catch return CowPath.fail(PathErrorKind.Io);
    return CowPath.fromOwned(alloc, dup);
}

fn normalizeInner(alloc: std.mem.Allocator, path: []const u8, current_dir: []const u8, saturate_at_root: bool): CowPath? {
    if (!containsParentComponent(path)) {
        return CowPath.borrowed(path);
    }

    const was_relative = !isAbsolute(path);
    let has_root = isAbsolute(path);
    let used_cwd = false;
    let stack: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer stack.deinit();

    let start: usize = 0;
    for (i of 0..path.len + 1) {
        if (i == path.len or isNativeSeparator(path[i])) {
            const comp = path[start..i];
            start = i + 1;
            if (comp.len == 0 or std.mem.eql(u8, comp, ".")) continue;
            if (std.mem.eql(u8, comp, "..")) {
                while (stack.len > 0 and std.mem.eql(u8, stack.get(stack.len - 1).?, ".")) {
                    * = stack.pop();
                }
                if (stack.len == 0 and !has_root) {
                    if (used_cwd) return null;
                    used_cwd = true;
                    pushPathComponents(&stack, current_dir, &has_root);
                }
                if (stack.len > 0) {
                    * = stack.pop();
                } else if (has_root) {
                    if (!saturate_at_root) return null;
                } else {
                    return null;
                }
            } else {
                stack.push(comp);
            }
        }
    }

    if (!has_root and stack.len == 0 and was_relative) {
        return CowPath.borrowed(".");
    }

    let formatted = formatComponents(alloc, has_root, stack.asSlice());
    if (was_relative and formatted.isOk() and std.mem.eql(u8, formatted.bytes, current_dir)) {
        formatted.deinit();
        return CowPath.borrowed(".");
    }
    return formatted;
}

/// Resolve relative `..` components virtually without touching the filesystem (`gix_path::normalize`).
/// Leading `.` components and duplicate separators are left untouched if there are no `..` components.
pub fn normalize(alloc: std.mem.Allocator, path: []const u8, current_dir: []const u8): CowPath? {
    return normalizeInner(alloc, path, current_dir, false);
}

/// Like `normalize()`, but saturates `..` at the filesystem root instead of returning `null`.
pub fn normalizeSaturating(alloc: std.mem.Allocator, path: []const u8, current_dir: []const u8): CowPath {
    return normalizeInner(alloc, path, current_dir, true) orelse CowPath.fail(PathErrorKind.Validation);
}

fn needsCleaning(path: []const u8): bool {
    if (path.len == 0) return true;
    let first = true;
    let start: usize = 0;
    for (i of 0..path.len + 1) {
        if (i == path.len or isNativeSeparator(path[i])) {
            const comp = path[start..i];
            start = i + 1;
            if (first) {
                first = false;
                if (std.mem.eql(u8, comp, ".")) return true;
            } else {
                if (comp.len == 0 or std.mem.eql(u8, comp, ".")) return true;
            }
        }
    }
    return false;
}

/// Like `normalize()`, but also removes `.` components and duplicate/trailing separators (`gix_path::normalize_and_clean`).
pub fn normalizeAndClean(alloc: std.mem.Allocator, path: []const u8, current_dir: []const u8): CowPath? {
    let norm = normalize(alloc, path, current_dir) orelse return null;
    if (!norm.isOk() or !needsCleaning(norm.bytes)) {
        return norm;
    }

    let has_root = isAbsolute(norm.bytes);
    let comps: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer comps.deinit();
    let start: usize = 0;
    for (i of 0..norm.bytes.len + 1) {
        if (i == norm.bytes.len or isNativeSeparator(norm.bytes[i])) {
            const c = norm.bytes[start..i];
            start = i + 1;
            if (c.len == 0 or std.mem.eql(u8, c, ".")) continue;
            comps.push(c);
        }
    }
    defer norm.deinit();

    if (!has_root and comps.len == 0) {
        const dup = unsafe { alloc.dupe(u8, current_dir) } catch return CowPath.fail(PathErrorKind.Io);
        return CowPath.fromOwned(alloc, dup);
    }
    return formatComponents(alloc, has_root, comps.asSlice());
}

/// Rebuild `relative_path` to be relative to `prefix` (`gix_path::relativize_with_prefix`).
/// Example: target `/repo/m1`, prefix `/repo/a/b` -> `../../m1`.
pub fn relativizeWithPrefix(alloc: std.mem.Allocator, relative_path: []const u8, prefix: []const u8): CowPath {
    if (prefix.len == 0 or isAbsolute(relative_path) != isAbsolute(prefix)) {
        return CowPath.borrowed(relative_path);
    }

    let rp_comps: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer rp_comps.deinit();
    let pf_comps: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer pf_comps.deinit();
    let dummy_root = false;
    pushPathComponents(&rp_comps, relative_path, &dummy_root);
    pushPathComponents(&pf_comps, prefix, &dummy_root);

    let common: usize = 0;
    while (common < rp_comps.len and common < pf_comps.len) {
        if (std.mem.eql(u8, rp_comps.get(common).?, pf_comps.get(common).?)) {
            common += 1;
        } else {
            break;
        }
    }

    let out_comps: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer out_comps.deinit();
    for (i of common..pf_comps.len) {
        * = i;
        out_comps.push("..");
    }
    for (i of common..rp_comps.len) {
        out_comps.push(rp_comps.get(i).?);
    }
    if (out_comps.len == 0) {
        return CowPath.borrowed(".");
    }
    return formatComponents(alloc, false, out_comps.asSlice());
}

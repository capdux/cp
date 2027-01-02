// Template loaders (`MemoryLoader`, `PathLoader`, `LoaderCallback`) and safe path
// normalization for MiniJinja.
// Ported from `minijinja@3.1.0/src/loader.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "./error.cp";
import { startsWith } from "./utils.cp";

/// Callback signature for dynamic template loaders.
/// Returns `Ok(source_bytes)` if found, `Ok(null)` if not found, or `Err(MjError)`.
pub type LoaderFn = *const fn (alloc: std.mem.Allocator, name: []const u8) Result(([]u8)?);

/// Invokes a `LoaderFn` callback.
pub fn callLoader(ldr: LoaderFn, alloc: std.mem.Allocator, tpl_name: []const u8): Result(([]u8)?) {
    return ldr(alloc, tpl_name);
}

/// Safely joins `base_dir` and a relative template `name`, rejecting path traversal
/// (`..`, absolute paths, NUL bytes, backslashes, or empty segments).
/// Mirrors `minijinja::path_loader` safety rules.
pub fn safeJoinTemplatePath(alloc: std.mem.Allocator, base_dir: []const u8, tpl_name: []const u8): Result([]u8) {
    if (tpl_name.len == 0) {
        return Result([]u8){ .Err = MjError.new(ErrorKind.TemplateNotFound, "empty template name") };
    }
    if (tpl_name[0] == '/' || tpl_name[0] == '\\') {
        return Result([]u8){ .Err = MjError.new(ErrorKind.TemplateNotFound, "absolute template paths are not allowed") };
    }
    // Validate every path segment
    let pos: usize = 0;
    while (pos < tpl_name.len) {
        let end = pos;
        while (end < tpl_name.len && tpl_name[end] != '/') : (end += 1) {
            const b = tpl_name[end];
            if (b == 0 || b == '\\') {
                return Result([]u8){ .Err = MjError.new(ErrorKind.TemplateNotFound, "invalid character in template path") };
            }
        }
        const seg = tpl_name[pos..end];
        if (seg.len == 0 || bytesEq(seg, ".") || bytesEq(seg, "..")) {
            return Result([]u8){ .Err = MjError.new(ErrorKind.TemplateNotFound, "invalid path segment in template name") };
        }
        if (end >= tpl_name.len) break;
        pos = end + 1;
    }

    let out = OwnedBytes.init(alloc);
    out.appendSlice(base_dir) catch {
        out.deinit();
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    if (base_dir.len > 0 && base_dir[base_dir.len - 1] != '/') {
        out.appendByte('/') catch {
            out.deinit();
            return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    out.appendSlice(tpl_name) catch {
        out.deinit();
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result([]u8){ .Ok = owned };
}

/// Entry in an in-memory template loader.
pub struct MemoryTemplateEntry {
    name: []u8,
    source: []u8,
}

/// In-memory template loader mapping template names to source strings.
pub struct MemoryLoader {
    entries: ManagedVec<MemoryTemplateEntry>,

    pub static fn init(): MemoryLoader {
        return MemoryLoader{ entries: ManagedVec<MemoryTemplateEntry>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): MemoryLoader {
        return MemoryLoader{ entries: ManagedVec<MemoryTemplateEntry>.init(alloc) };
    }

    pub fn add(*_, alloc: std.mem.Allocator, tpl_name: []const u8, tpl_source: []const u8)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, tpl_name)) {
                unsafe { alloc.free(_.entries.items[i].source); }
                _.entries.items[i].source = unsafe { alloc.dupe(u8, tpl_source) }?;
                return;
            }
        }
        const n_copy = unsafe { alloc.dupe(u8, tpl_name) }?;
        errdefer { unsafe { alloc.free(n_copy); } }
        const s_copy = unsafe { alloc.dupe(u8, tpl_source) }?;
        errdefer { unsafe { alloc.free(s_copy); } }
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(MemoryTemplateEntry{ name: n_copy, source: s_copy })?;
    }

    pub fn load(alloc: std.mem.Allocator, tpl_name: []const u8): Result(([]u8)?) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, tpl_name)) {
                const copy = unsafe { alloc.dupe(u8, _.entries.items[i].source) } catch {
                    return Result(([]u8)?){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(([]u8)?){ .Ok = copy };
            }
        }
        return Result(([]u8)?){ .Ok = null };
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            unsafe { alloc.free(_.entries.items[i].name); }
            unsafe { alloc.free(_.entries.items[i].source); }
        }
        _.entries.deinit();
    }
}

/// Directory-backed template loader using POSIX file I/O (`std.c.open`/`read`/`close`).
/// Mirrors `minijinja::path_loader`.
pub struct PathLoader {
    base_dir: []u8,
    max_file_bytes: usize = 16 * 1024 * 1024,

    pub static fn init(alloc: std.mem.Allocator, dir: []const u8): PathLoader! {
        return PathLoader{
            base_dir: unsafe { alloc.dupe(u8, dir) }?,
            max_file_bytes: 16 * 1024 * 1024,
        };
    }

    /// Loads template `tpl_name` from `base_dir`, returning `Ok(null)` if the file does not exist.
    pub fn load(alloc: std.mem.Allocator, tpl_name: []const u8): Result(([]u8)?) {
        const path_res = safeJoinTemplatePath(alloc, _.base_dir, tpl_name);
        if (path_res.isErr()) return Result(([]u8)?){ .Ok = null };
        const full_path = path_res.unwrap();
        defer { unsafe { alloc.free(full_path); } }

        const c_path = unsafe { alloc.dupeZ(u8, full_path) } catch {
            return Result(([]u8)?){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer { unsafe { alloc.free(c_path); } }

        const fd = std.c.open(c_path.ptr, .{}, 0);
        if (fd < 0) {
            return Result(([]u8)?){ .Ok = null };
        }
        defer {
            * = std.c.close(fd);
        }

        let buf = OwnedBytes.init(alloc);
        let chunk: [4096]u8 = undefined;
        while (true) {
            const n = std.c.read(fd, &chunk, chunk.len);
            if (n < 0) {
                buf.deinit();
                return Result(([]u8)?){ .Err = MjError.new(ErrorKind.InvalidOperation, "failed to read template file") };
            }
            if (n == 0) break;
            const un: usize = usize(n);
            if (buf.items.len + un > _.max_file_bytes) {
                buf.deinit();
                return Result(([]u8)?){ .Err = MjError.new(ErrorKind.InvalidOperation, "template file exceeds size limit") };
            }
            buf.appendSlice(chunk[0..un]) catch {
                buf.deinit();
                return Result(([]u8)?){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const owned = buf.toOwnedSlice() catch {
            buf.deinit();
            return Result(([]u8)?){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(([]u8)?){ .Ok = owned };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.base_dir); }
    }
}

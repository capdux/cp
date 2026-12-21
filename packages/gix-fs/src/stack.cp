// packages/gix-fs/src/stack.cp — Path component stack with cached leading directories (mirrors gix_fs::Stack)

const std = @import("std");
import { CpVec } from "cap:col";
import { FsErrorKind } from "./permissions.cp";

/// Validate and split a Git-style relative path into normal components (rejecting leading `/`, `.`, `..`).
pub struct NormalComponentsResult {
    pub components: CpVec<string> = CpVec<string>.new();
    pub err: FsErrorKind = FsErrorKind.None;

    pub fn isOk(): bool { return _.err == FsErrorKind.None; }
    pub fn deinit(*_) { _.components.deinit(); }
}

/// Split `path` into normal relative components (`gix_fs::stack::ToNormalPathComponents`).
/// Rejects absolute paths, `.`, and `..` components.
pub fn toNormalPathComponents(path: string): NormalComponentsResult {
    let out: CpVec<string> = CpVec<string>.new();
    if (path.len == 0) return NormalComponentsResult { components: out };
    if (path[0] == '/' or path[0] == '\\') {
        return NormalComponentsResult { components: out, err: FsErrorKind.Validation };
    }
    let start: usize = 0;
    for (i of 0..path.len + 1) {
        if (i == path.len or path[i] == '/') {
            const comp = path[start..i];
            start = i + 1;
            if (comp.len == 0) continue;
            if (std.mem.eql(u8, comp, ".") or std.mem.eql(u8, comp, "..")) {
                out.deinit();
                return NormalComponentsResult { err: FsErrorKind.Validation };
            }
            out.push(comp);
        }
    }
    return NormalComponentsResult { components: out, err: FsErrorKind.None };
}

/// Return whether `path` ends with `/` (or `\` on Windows).
pub fn endsWithSeparator(path: string): bool {
    if (path.len == 0) return false;
    return path[path.len - 1] == '/';
}

/// Callback table implementing `gix_fs::stack::Delegate`.
pub struct StackDelegate {
    pub ctx: *anyopaque;
    pub on_push_directory: fn (*anyopaque, *const Stack) FsErrorKind;
    pub on_push: fn (*anyopaque, bool, *const Stack) FsErrorKind;
    pub on_pop_directory: fn (*anyopaque) void;
}

/// A stack of path components that caches shared leading directories and delegates side effects.
/// Mirrors `gix_fs::Stack`.
pub struct Stack {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    root_path: string = "";
    current_buf: CpVec<u8> = CpVec<u8>.new();
    relative_buf: CpVec<u8> = CpVec<u8>.new();
    rel_parts: CpVec<string> = CpVec<string>.new();
    valid_components: usize = 0;
    current_is_directory: bool = true;

    pub static fn new(alloc: std.mem.Allocator, root_dir: string): Stack {
        let cur: CpVec<u8> = CpVec<u8>.new();
        for (i of 0..root_dir.len) cur.push(root_dir[i]);
        const root_dup = unsafe { alloc.dupe(u8, root_dir) } catch "";
        return Stack {
            alloc: alloc,
            root_path: root_dup,
            current_buf: cur,
            relative_buf: .{},
            rel_parts: .{},
            valid_components: 0,
            current_is_directory: true,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.rel_parts.len) {
            if (p := _.rel_parts.get(i)) unsafe { _.alloc.free(p); }
        }
        _.rel_parts.deinit();
        _.current_buf.deinit();
        _.relative_buf.deinit();
        if (_.root_path.len > 0) {
            unsafe { _.alloc.free(_.root_path); }
            _.root_path = "";
        }
    }

    pub fn root(): string { return _.root_path; }
    pub fn current(): string { return _.current_buf.asSlice(); }
    pub fn currentRelative(): string { return _.relative_buf.asSlice(); }

    fn rebuildPaths(*_) {
        _.current_buf.clear();
        for (i of 0.._.root_path.len) _.current_buf.push(_.root_path[i]);
        _.relative_buf.clear();
        for (i of 0.._.rel_parts.len) {
            const part = _.rel_parts.get(i).?;
            if (_.current_buf.len > 0 and _.current_buf.asSlice()[_.current_buf.len - 1] != '/') {
                _.current_buf.push('/');
            }
            for (j of 0..part.len) _.current_buf.push(part[j]);
            if (i > 0) _.relative_buf.push('/');
            for (j of 0..part.len) _.relative_buf.push(part[j]);
        }
    }

    fn pushPart(*_, part: string) {
        const dup = unsafe { _.alloc.dupe(u8, part) } catch return;
        _.rel_parts.push(dup);
        _.valid_components += 1;
        _.rebuildPaths();
    }

    fn popPart(*_) {
        if (p := _.rel_parts.pop()) {
            unsafe { _.alloc.free(p); }
            if (_.valid_components > 0) _.valid_components -= 1;
            _.rebuildPaths();
        }
    }

    /// Advance/rewind the stack to `relative`, invoking `delegate` for new components
    /// and for the terminal component while reusing shared leading directories.
    pub fn makeRelativePathCurrent(*_, relative: string, delegate: StackDelegate): FsErrorKind {
        let parsed = toNormalPathComponents(relative);
        defer parsed.deinit();
        if (!parsed.isOk()) return parsed.err;

        const comps = parsed.components.asSlice();
        if (_.valid_components != 0 and comps.len == 0) {
            return FsErrorKind.InvalidInput;
        }
        if (_.valid_components == 0) {
            const err = delegate.on_push_directory(delegate.ctx, _);
            if (err != FsErrorKind.None) return err;
        }

        let matching: usize = 0;
        while (matching < _.rel_parts.len and matching < comps.len) {
            if (std.mem.eql(u8, _.rel_parts.get(matching).?, comps[matching])) {
                matching += 1;
            } else {
                break;
            }
        }

        const to_pop = _.valid_components - matching;
        for (pop_idx of 0..to_pop) {
            * = pop_idx;
            _.popPart();
            if (_.current_is_directory) {
                delegate.on_pop_directory(delegate.ctx);
            }
            _.current_is_directory = true;
        }

        if (matching != 0 and matching == comps.len) {
            if (_.current_is_directory) {
                delegate.on_pop_directory(delegate.ctx);
                _.current_is_directory = false;
            }
            return delegate.on_push(delegate.ctx, true, _);
        }

        if (!_.current_is_directory and matching < comps.len) {
            const err1 = delegate.on_push(delegate.ctx, false, _);
            if (err1 != FsErrorKind.None) return err1;
            _.current_is_directory = true;
            const err2 = delegate.on_push_directory(delegate.ctx, _);
            if (err2 != FsErrorKind.None) {
                _.current_is_directory = false;
                return err2;
            }
        }

        for (idx of matching..comps.len) {
            const is_last = (idx + 1 == comps.len);
            const parent_was_dir = _.current_is_directory;
            _.current_is_directory = !is_last;
            _.pushPart(comps[idx]);

            const err_p = delegate.on_push(delegate.ctx, is_last, _);
            if (err_p != FsErrorKind.None) {
                _.popPart();
                _.current_is_directory = parent_was_dir;
                return err_p;
            }
            if (_.current_is_directory) {
                const err_d = delegate.on_push_directory(delegate.ctx, _);
                if (err_d != FsErrorKind.None) {
                    _.popPart();
                    _.current_is_directory = parent_was_dir;
                    return err_d;
                }
            }
        }
        return FsErrorKind.None;
    }
}

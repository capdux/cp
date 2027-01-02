// .dockerignore rule parser and path matcher for Docker build contexts.

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { wildcardMatch } from "./wait_strategies_ext.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub struct DockerIgnoreRule {
    pattern: []u8 = [],
    negated: bool = false,
    dir_only: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.pattern);
    }

    pub fn matches(path: []const u8, is_dir: bool): bool {
        if (_.dir_only && !is_dir) return false;
        const clean = std.mem.trimStart(u8, path, "/");
        if (wildcardMatch(_.pattern, clean)) return true;
        // Also check prefix match for directory rules (e.g. `target` ignores `target/debug/app`)
        if (startsWith(clean, _.pattern) && clean.len > _.pattern.len && clean[_.pattern.len] == '/') {
            return true;
        }
        // Check basename match if pattern contains no '/'
        if (std.mem.indexOfScalar(u8, _.pattern, '/') == null) {
            if (last_slash := std.mem.lastIndexOfScalar(u8, clean, '/')) {
                if (wildcardMatch(_.pattern, clean[last_slash + 1 ..])) return true;
            }
        }
        return false;
    }
}

/// Evaluates `.dockerignore` files in order (last matching rule wins, supporting `!` negation).
pub struct DockerIgnoreMatcher {
    rules: ManagedVec<DockerIgnoreRule> = ManagedVec<DockerIgnoreRule>.init(std.heap.page_allocator),

    pub static fn init(): DockerIgnoreMatcher { return DockerIgnoreMatcher{}; }

    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): DockerIgnoreMatcher! {
        let m = DockerIgnoreMatcher.init();
        errdefer m.deinit(alloc);

        let pos: usize = 0;
        while (pos < content.len) {
            let end = pos;
            while (end < content.len && content[end] != '\n') : (end += 1) {}
            let line = std.mem.trim(u8, content[pos..end], " \t\r");
            pos = if (end < content.len) end + 1 else content.len;
            if (line.len == 0 || line[0] == '#') continue;

            let negated = false;
            if (line[0] == '!') {
                negated = true;
                line = std.mem.trimStart(u8, line[1..], " \t");
            }
            if (line.len == 0) continue;

            let dir_only = false;
            if (line[line.len - 1] == '/') {
                dir_only = true;
                line = std.mem.trimEnd(u8, line, "/");
            }
            line = std.mem.trimStart(u8, line, "/");
            if (line.len == 0) continue;

            if (m.rules.buf.len == 0) m.rules.alloc = alloc;
            m.rules.push(DockerIgnoreRule{
                pattern: dupeBytes(alloc, line)?,
                negated: negated,
                dir_only: dir_only,
            })?;
        }
        return m;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rules.items) r.deinit(alloc);
        _.rules.deinit();
    }

    pub fn ruleCount(): usize { return _.rules.items.len; }

    /// Return `true` if `path` should be excluded from the Docker build context.
    pub fn shouldIgnore(path: []const u8, is_dir: bool): bool {
        let ignored = false;
        for (r of _.rules.items) {
            if (r.matches(path, is_dir)) {
                ignored = !r.negated;
            }
        }
        return ignored;
    }
}

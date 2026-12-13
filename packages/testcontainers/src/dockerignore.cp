// .dockerignore rule parser and path matcher for Docker build contexts.

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { wildcardMatch } from "./wait_strategies_ext.cp";

pub struct DockerIgnoreRule {
    pattern: []u8 = [],
    negated: bool = false,
    dir_only: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.pattern.len > 0) alloc.free(_.pattern);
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
    rules: std.ArrayList(DockerIgnoreRule) = std.ArrayList(DockerIgnoreRule).empty,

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

            m.rules.append(alloc, DockerIgnoreRule{
                pattern: alloc.dupe(u8, line)?,
                negated: negated,
                dir_only: dir_only,
            })?;
        }
        return m;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rules.items) r.deinit(alloc);
        _.rules.deinit(alloc);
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

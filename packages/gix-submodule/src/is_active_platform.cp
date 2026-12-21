// Submodule active-state evaluation platform using gix-config and cap:glob.
// Mirrors crates.io/gix-submodule/src/is_active_platform.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { File as ConfigFile } from "../../gix-config/src/index.cp";
import { Glob } from "cap:glob";

/// Parsed `submodule.active` pathspec entry supporting positive and `:!`/`^`/`(exclude)` negative rules.
pub struct ActiveSpec {
    pattern: []u8,
    excluded: bool,
    case_insensitive: bool,

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !ActiveSpec {
        if (raw.len == 0) return error.InvalidActiveSpec;
        let rest = raw;
        let excluded = false;
        let icase = false;

        if (std.mem.startsWith(u8, rest, ":(")) {
            const close = std.mem.indexOfScalar(u8, rest, ')') orelse return error.InvalidActiveSpec;
            const magic = rest[2..close];
            let it = std.mem.splitScalar(u8, magic, ',');
            while (tok := it.next()) {
                if (std.mem.eql(u8, tok, "exclude") || std.mem.eql(u8, tok, "!")) {
                    excluded = true;
                } else if (std.mem.eql(u8, tok, "icase")) {
                    icase = true;
                }
            }
            rest = rest[close + 1 ..];
        } else if (rest.len >= 2 && rest[0] == ':' && (rest[1] == '!' || rest[1] == '^')) {
            excluded = true;
            rest = rest[2..];
        } else if (rest[0] == ':') {
            let idx: usize = 1;
            while (idx < rest.len) {
                const c = rest[idx];
                if (c == '!' || c == '^') {
                    excluded = true;
                    idx += 1;
                } else if (c == '/') {
                    idx += 1;
                } else {
                    break;
                }
            }
            rest = rest[idx..];
        }

        return ActiveSpec {
            pattern: try unsafe { alloc.dupe(u8, rest) },
            excluded: excluded,
            case_insensitive: icase,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pattern); }
    }

    pub fn matches(name: []const u8): bool {
        if (_.pattern.len == 0 || std.mem.eql(u8, _.pattern, ".")) return true;
        if (std.mem.eql(u8, _.pattern, name)) return true;
        if (std.mem.startsWith(u8, name, _.pattern) && name.len > _.pattern.len && name[_.pattern.len] == '/') {
            return true;
        }
        return Glob.match(_.pattern, name);
    }
}

/// Platform keeping compiled `submodule.active` pathspecs for repeated active checks.
pub struct IsActivePlatform {
    alloc: std.mem.Allocator,
    specs: std.ArrayListUnmanaged(ActiveSpec),
    has_specs: bool,

    pub static fn initFromConfig(alloc: std.mem.Allocator, config: *ConfigFile): !IsActivePlatform {
        let raw_opt = config.strings("submodule.active");
        if (raw_opt == null) {
            return IsActivePlatform {
                alloc: alloc,
                specs: std.ArrayListUnmanaged(ActiveSpec).empty,
                has_specs: false,
            };
        }
        let raw = raw_opt.?;
        defer {
            for (item of raw.items) unsafe { alloc.free(item); }
            raw.deinit(alloc);
        }

        let specs = ManagedVec<ActiveSpec>.init(alloc);
        errdefer {
            for (*sp of specs.items) sp.deinit(alloc);
            specs.deinit();
        }

        for (pat_bytes of raw.items) {
            try specs.push(try ActiveSpec.parse(alloc, pat_bytes));
        }
        return IsActivePlatform { alloc: alloc, specs: specs, has_specs: true };
    }

    pub fn deinit(*_) {
        for (*sp of _.specs.items) sp.deinit(_.alloc);
        _.specs.deinit(_.alloc);
    }

    /// Determine whether submodule `name` is active according to Git's hierarchy of rules:
    /// 1. `submodule.<name>.active` boolean in `config`
    /// 2. `submodule.active` pathspec match (inclusive vs `:!<spec>` exclude)
    /// 3. presence of `submodule.<name>.url` in `config`
    pub fn isActive(*_, config: *ConfigFile, name: []const u8): !bool {
        const bres = config.booleanBy("submodule", name, "active");
        if (!bres.isOk()) return error.InvalidBoolean;
        if (val := bres.value) return val;

        if (_.has_specs) {
            let matched_pos = false;
            for (sp of _.specs.items) {
                if (sp.matches(name)) {
                    if (sp.excluded) return false;
                    matched_pos = true;
                }
            }
            return matched_pos;
        }

        if (u := config.stringBy("submodule", name, "url")) {
            unsafe { _.alloc.free(u); }
            return true;
        }
        return false;
    }
}

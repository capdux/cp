// Node.js / npm `package.json` `exports` & `imports` conditional subpath resolver.
// Supports exact subpaths, wildcard `./*` patterns, and condition priority (`types`, `import`, `require`, `node`, `default`).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    PathStr,
    trimAscii,
} from "./types.cp";

pub const MAX_EXPORT_ENTRIES: usize = 32;

pub enum ExportCondition {
    default_cond,
    import_cond,
    require_cond,
    node_cond,
    browser_cond,
    types_cond,
    development_cond,
    production_cond,
}

pub fn exportConditionName(c: ExportCondition): []const u8 {
    return switch (c) {
        .default_cond => "default",
        .import_cond => "import",
        .require_cond => "require",
        .node_cond => "node",
        .browser_cond => "browser",
        .types_cond => "types",
        .development_cond => "development",
        .production_cond => "production",
    };
}

pub fn parseExportCondition(s: []const u8): ExportCondition {
    if (std.mem.eql(u8, s, "import")) return .import_cond;
    if (std.mem.eql(u8, s, "require")) return .require_cond;
    if (std.mem.eql(u8, s, "node")) return .node_cond;
    if (std.mem.eql(u8, s, "browser")) return .browser_cond;
    if (std.mem.eql(u8, s, "types")) return .types_cond;
    if (std.mem.eql(u8, s, "development")) return .development_cond;
    if (std.mem.eql(u8, s, "production")) return .production_cond;
    return .default_cond;
}

pub struct ExportEntry {
    pub subpath: MedStr = MedStr{},
    pub condition: ExportCondition = .default_cond,
    pub target: PathStr = PathStr{},
    pub blocked: bool = false,
}

pub struct ExportsMap {
    pub entries: [MAX_EXPORT_ENTRIES]ExportEntry = std.mem.zeroes([MAX_EXPORT_ENTRIES]ExportEntry),
    pub count: usize = 0,

    pub fn add(*_, subpath: []const u8, cond: ExportCondition, target: []const u8): bool {
        if (_.count >= MAX_EXPORT_ENTRIES) return false;
        let e = ExportEntry{};
        e.subpath.set(subpath);
        e.condition = cond;
        e.target.set(target);
        e.blocked = (target.len == 0);
        _.entries[_.count] = e;
        _.count += 1;
        return true;
    }

    pub fn block(*_, subpath: []const u8): bool {
        return _.add(subpath, .default_cond, "");
    }

    /// Resolves a package subpath (e.g. `.`, `./utils`, `./features/a`) under a requested condition list.
    pub fn resolve(subpath: []const u8, conditions: []const ExportCondition, out_target: *PathStr): bool {
        out_target.clear();
        const norm = normalizeExportSubpath(subpath);

        // 1. Exact subpath match honoring condition order (and checking explicit null blocks)
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].subpath.eql(norm) and _.entries[i].blocked) {
                return false;
            }
            i += 1;
        }

        let c_idx: usize = 0;
        while (c_idx < conditions.len) {
            let e_idx: usize = 0;
            while (e_idx < _.count) {
                if (_.entries[e_idx].subpath.eql(norm) and _.entries[e_idx].condition == conditions[c_idx]) {
                    if (_.entries[e_idx].blocked) return false;
                    out_target.set(_.entries[e_idx].target.slice());
                    return true;
                }
                e_idx += 1;
            }
            c_idx += 1;
        }

        // 2. Wildcard pattern match (e.g. "./*" -> "./dist/*.js")
        let wc: usize = 0;
        while (wc < conditions.len) {
            let e_idx: usize = 0;
            while (e_idx < _.count) {
                const e = _.entries[e_idx];
                if (e.condition == conditions[wc] and !e.blocked) {
                    if (star := std.mem.indexOfScalar(u8, e.subpath.slice(), '*')) {
                        const pfx = e.subpath.slice()[0..star];
                        const sfx = e.subpath.slice()[star + 1 ..];
                        if (norm.len >= pfx.len + sfx.len and
                            std.mem.startsWith(u8, norm, pfx) and
                            std.mem.endsWith(u8, norm, sfx))
                        {
                            const matched = norm[pfx.len .. norm.len - sfx.len];
                            expandWildcardTarget(e.target.slice(), matched, out_target);
                            return true;
                        }
                    }
                }
                e_idx += 1;
            }
            wc += 1;
        }

        return false;
    }
}

fn normalizeExportSubpath(raw: []const u8): []const u8 {
    const s = trimAscii(raw);
    if (s.len == 0 or std.mem.eql(u8, s, ".")) return ".";
    return s;
}

fn expandWildcardTarget(template: []const u8, replacement: []const u8, out: *PathStr) {
    out.clear();
    let i: usize = 0;
    while (i < template.len) {
        if (template[i] == '*') {
            out.append(replacement);
        } else {
            out.appendByte(template[i]);
        }
        i += 1;
    }
}

/// Validates that an export target path is a valid relative `./` path without `..` traversal.
pub fn isValidExportTarget(target: []const u8): bool {
    if (!std.mem.startsWith(u8, target, "./")) return false;
    if (std.mem.indexOf(u8, target, "/../") != null or std.mem.endsWith(u8, target, "/..")) return false;
    if (std.mem.indexOf(u8, target, "node_modules") != null) return false;
    return true;
}

/// Checks if a specifier is a package-internal `#imports` subpath (e.g. `#internal/util`).
pub fn isSubpathImport(spec: []const u8): bool {
    return spec.len >= 2 and spec[0] == '#' and spec[1] != '/';
}

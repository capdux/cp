// Tarball & npm pack file resolution, .npmignore/.gitignore rules, integrity SRI, and unified patch diffing.
// Ported from npm@12.2.3 (lib/utils/tar.js, lib/utils/patch-diff.js, lib/commands/pack.js, npm-packlist).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    PackageManifest,
    trimAscii,
    eqlIgnoreCase,
} from "./types.cp";
import { matchWorkspaceGlob } from "./workspaces.cp";
import { computeSha512Sri, computeSha1Hex } from "./registry.cp";

pub const MAX_IGNORE_RULES: usize = 64;
pub const MAX_PACK_FILES: usize = 64;

pub struct IgnoreRule {
    pub pattern: MedStr = MedStr{},
    pub negated: bool = false,
    pub dir_only: bool = false,
}

pub struct IgnoreRuleSet {
    pub rules: [MAX_IGNORE_RULES]IgnoreRule = std.mem.zeroes([MAX_IGNORE_RULES]IgnoreRule),
    pub count: usize = 0,

    pub fn addRule(*_, raw_line: []const u8): bool {
        let line = trimAscii(raw_line);
        if (line.len == 0 or line[0] == '#') return false;
        if (_.count >= MAX_IGNORE_RULES) return false;
        let r = IgnoreRule{};
        if (line[0] == '!') {
            r.negated = true;
            line = line[1..];
        }
        if (line.len > 0 and line[line.len - 1] == '/') {
            r.dir_only = true;
            line = line[0 .. line.len - 1];
        }
        if (line.len == 0) return false;
        r.pattern.set(line);
        _.rules[_.count] = r;
        _.count += 1;
        return true;
    }

    pub fn parseContent(*_, content: []const u8): usize {
        let added: usize = 0;
        let start: usize = 0;
        while (start < content.len) {
            let end = start;
            while (end < content.len and content[end] != '\n') end += 1;
            if (_.addRule(content[start..end])) added += 1;
            start = if (end < content.len) end + 1 else content.len;
        }
        return added;
    }

    /// Evaluates whether `rel_path` is ignored by this rule set.
    pub fn isIgnored(rel_path: []const u8, is_dir: bool): bool {
        let ignored = false;
        let i: usize = 0;
        while (i < _.count) {
            const r = _.rules[i];
            if (r.dir_only and !is_dir) {
                // Also match files inside an ignored directory
                let dir_glob = MedStr.from(r.pattern.slice());
                dir_glob.append("/**");
                if (matchWorkspaceGlob(dir_glob.slice(), rel_path)) {
                    ignored = !r.negated;
                }
                i += 1;
                continue;
            }
            const pat = r.pattern.slice();
            let hit = matchWorkspaceGlob(pat, rel_path);
            if (!hit and std.mem.indexOfScalar(u8, pat, '/') == null) {
                // Basename match anywhere in tree
                const base = pathBasename(rel_path);
                hit = matchWorkspaceGlob(pat, base);
            }
            if (!hit and !r.dir_only) {
                let sub = MedStr.from(pat);
                sub.append("/**");
                hit = matchWorkspaceGlob(sub.slice(), rel_path);
            }
            if (hit) {
                ignored = !r.negated;
            }
            i += 1;
        }
        return ignored;
    }
}

fn pathBasename(p: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, p, '/')) {
        return p[idx + 1 ..];
    }
    return p;
}

/// Files always included by `npm-packlist` regardless of `.npmignore` or `files` whitelist.
pub fn isAlwaysIncludedPackFile(rel_path: []const u8): bool {
    const base = pathBasename(rel_path);
    if (std.mem.eql(u8, rel_path, "package.json")) return true;
    if (std.mem.indexOfScalar(u8, rel_path, '/') == null) {
        if (eqlIgnoreCase(base, "readme") or eqlIgnoreCase(base, "readme.md") or eqlIgnoreCase(base, "readme.txt")) return true;
        if (eqlIgnoreCase(base, "license") or eqlIgnoreCase(base, "license.md") or eqlIgnoreCase(base, "license.txt") or
            eqlIgnoreCase(base, "licence") or eqlIgnoreCase(base, "licence.md")) return true;
        if (eqlIgnoreCase(base, "changelog") or eqlIgnoreCase(base, "changelog.md") or
            eqlIgnoreCase(base, "history.md") or eqlIgnoreCase(base, "changes.md")) return true;
    }
    return false;
}

/// Files always excluded by `npm-packlist` (e.g. `.git`, `node_modules`, `.npmrc`, `npm-debug.log`, `.DS_Store`).
pub fn isAlwaysExcludedPackFile(rel_path: []const u8): bool {
    if (std.mem.eql(u8, rel_path, ".git") or std.mem.startsWith(u8, rel_path, ".git/")) return true;
    if (std.mem.eql(u8, rel_path, "node_modules") or std.mem.startsWith(u8, rel_path, "node_modules/")) return true;
    if (std.mem.eql(u8, rel_path, ".svn") or std.mem.startsWith(u8, rel_path, ".svn/")) return true;
    if (std.mem.eql(u8, rel_path, ".hg") or std.mem.startsWith(u8, rel_path, ".hg/")) return true;
    const base = pathBasename(rel_path);
    if (std.mem.eql(u8, base, ".npmrc") or std.mem.eql(u8, base, ".DS_Store") or
        std.mem.eql(u8, base, "npm-debug.log") or std.mem.eql(u8, base, ".npmignore") or
        std.mem.eql(u8, base, ".gitignore") or std.mem.eql(u8, base, "package-lock.json"))
    {
        return true;
    }
    return false;
}

pub struct PackFileEntry {
    pub path: PathStr = PathStr{},
    pub size: u64 = 0,
    pub mode: u32 = 0o644,
}

pub struct PackManifest {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub filename: MedStr = MedStr{},
    pub files: [MAX_PACK_FILES]PackFileEntry = std.mem.zeroes([MAX_PACK_FILES]PackFileEntry),
    pub file_count: usize = 0,
    pub unpacked_size: u64 = 0,
    pub packed_size: u64 = 0,
    pub shasum: SmallStr = SmallStr{},
    pub integrity: MedStr = MedStr{},

    pub fn addFile(*_, path: []const u8, size: u64, mode: u32): bool {
        if (_.file_count >= MAX_PACK_FILES) return false;
        let e = PackFileEntry{};
        e.path.set(path);
        e.size = size;
        e.mode = mode;
        _.files[_.file_count] = e;
        _.file_count += 1;
        _.unpacked_size += size;
        return true;
    }
}

/// Formats canonical npm tarball filename: `@scope/pkg` + `1.2.3` -> `scope-pkg-1.2.3.tgz`.
pub fn formatTarballName(pkg_name: []const u8, version: []const u8, out: *MedStr) {
    out.clear();
    let i: usize = 0;
    while (i < pkg_name.len) {
        const c = pkg_name[i];
        if (c == '@') {
            i += 1;
            continue;
        }
        if (c == '/') {
            out.appendByte('-');
        } else {
            out.appendByte(c);
        }
        i += 1;
    }
    out.appendByte('-');
    out.append(version);
    out.append(".tgz");
}

/// Resolves which candidate files should be included in a tarball according to `manifest.files` and `ignores`.
pub fn resolvePackFiles(
    manifest: PackageManifest,
    candidates: []const PackFileEntry,
    ignores: IgnoreRuleSet,
): PackManifest {
    let pack = PackManifest{};
    pack.name = manifest.name;
    pack.version = manifest.version;
    formatTarballName(manifest.name.slice(), manifest.version.slice(), &pack.filename);

    let i: usize = 0;
    while (i < candidates.len) {
        const c = candidates[i];
        const p = c.path.slice();
        if (isAlwaysExcludedPackFile(p)) {
            i += 1;
            continue;
        }
        let include = false;
        if (isAlwaysIncludedPackFile(p)) {
            include = true;
        } else if (!manifest.main.isEmpty() and std.mem.eql(u8, p, manifest.main.slice())) {
            include = true;
        } else if (manifest.file_count > 0) {
            let f: usize = 0;
            while (f < manifest.file_count) {
                const pat = manifest.files[f].slice();
                if (matchWorkspaceGlob(pat, p)) {
                    include = true;
                    break;
                }
                let dir_pat = MedStr.from(pat);
                dir_pat.append("/**");
                if (matchWorkspaceGlob(dir_pat.slice(), p)) {
                    include = true;
                    break;
                }
                f += 1;
            }
        } else {
            include = !ignores.isIgnored(p, false);
        }

        if (include) {
            * = pack.addFile(p, c.size, c.mode);
        }
        i += 1;
    }

    // Compute deterministic manifest digest for integrity & shasum
    let digest_input = HugeStr{};
    digest_input.append(pack.name.slice());
    digest_input.appendByte('@');
    digest_input.append(pack.version.slice());
    let k: usize = 0;
    while (k < pack.file_count) {
        digest_input.appendByte('\n');
        digest_input.append(pack.files[k].path.slice());
        digest_input.appendByte(':');
        digest_input.appendU64(pack.files[k].size);
        k += 1;
    }
    computeSha512Sri(digest_input.slice(), &pack.integrity);
    computeSha1Hex(digest_input.slice(), &pack.shasum);
    pack.packed_size = if (pack.unpacked_size > 0) (pack.unpacked_size / 2) + 256 else 256;
    return pack;
}

/// Formats `npm pack` tarball summary output (mirrors `lib/utils/tar.js` `logTar`).
pub fn formatPackSummary(pack: PackManifest, out: *HugeStr) {
    out.clear();
    out.append("npm notice\nnpm notice package: ");
    out.append(pack.name.slice());
    out.appendByte('@');
    out.append(pack.version.slice());
    out.append("\nnpm notice === Tarball Contents ===");
    let i: usize = 0;
    while (i < pack.file_count) {
        out.append("\nnpm notice ");
        out.appendU64(pack.files[i].size);
        out.append("B ");
        out.append(pack.files[i].path.slice());
        i += 1;
    }
    out.append("\nnpm notice === Tarball Details ===");
    out.append("\nnpm notice name:          ");
    out.append(pack.name.slice());
    out.append("\nnpm notice version:       ");
    out.append(pack.version.slice());
    out.append("\nnpm notice filename:      ");
    out.append(pack.filename.slice());
    out.append("\nnpm notice shasum:        ");
    out.append(pack.shasum.slice());
    out.append("\nnpm notice integrity:     ");
    out.append(pack.integrity.slice());
    out.append("\nnpm notice total files:   ");
    out.appendU64(pack.file_count);
}

// ============================================================================
// Patch Diff Helper (mirrors lib/utils/patch-diff.js & npm patch)
// ============================================================================

pub struct PatchSummary {
    pub files_changed: usize = 0,
    pub insertions: usize = 0,
    pub deletions: usize = 0,
    pub valid: bool = false,
}

/// Analyzes a unified diff text and counts files changed, insertions, and deletions.
pub fn analyzeUnifiedDiff(diff_text: []const u8): PatchSummary {
    let summary = PatchSummary{};
    let start: usize = 0;
    while (start < diff_text.len) {
        let end = start;
        while (end < diff_text.len and diff_text[end] != '\n') end += 1;
        const line = diff_text[start..end];
        if (std.mem.startsWith(u8, line, "+++ ")) {
            summary.files_changed += 1;
            summary.valid = true;
        } else if (std.mem.startsWith(u8, line, "@@ ")) {
            summary.valid = true;
        } else if (line.len > 0 and line[0] == '+' and !std.mem.startsWith(u8, line, "+++")) {
            summary.insertions += 1;
        } else if (line.len > 0 and line[0] == '-' and !std.mem.startsWith(u8, line, "---")) {
            summary.deletions += 1;
        }
        start = if (end < diff_text.len) end + 1 else diff_text.len;
    }
    return summary;
}

// Package specifier parser (npm-package-arg), package name validation, Git host parsing, and PURL generation.
// Ported from npm@12.2.3 (npm-package-arg, validate-npm-package-name, hosted-git-info, toPurl).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    SpecType,
    MAX_PACKAGE_NAME_LEN,
    DEFAULT_TAG,
    trimAscii,
    asciiLower,
    isAsciiAlpha,
    isAsciiDigit,
    startsWithIgnoreCase,
} from "./types.cp";
import { isValidSemVer, isValidRange } from "./semver_util.cp";

// ============================================================================
// Node.js Core Module Blacklist (validate-npm-package-name)
// ============================================================================

pub const NODE_BUILTINS: [38][]const u8 = .{
    "assert",     "buffer",        "child_process", "cluster",      "console",
    "constants",  "crypto",        "dgram",         "dns",          "domain",
    "events",     "fs",            "http",          "http2",        "https",
    "inspector",  "module",        "net",           "os",           "path",
    "perf_hooks", "process",       "punycode",      "querystring",  "readline",
    "repl",       "stream",        "string_decoder","sys",          "timers",
    "tls",        "trace_events",  "tty",           "url",          "util",
    "v8",         "vm",            "zlib",
};

pub fn isNodeBuiltin(name: []const u8): bool {
    let i: usize = 0;
    while (i < NODE_BUILTINS.len) {
        if (std.mem.eql(u8, NODE_BUILTINS[i], name)) return true;
        i += 1;
    }
    return false;
}

// ============================================================================
// Package Name Validation (validate-npm-package-name)
// ============================================================================

pub struct NameValidationResult {
    pub valid_for_new_packages: bool = true,
    pub valid_for_old_packages: bool = true,
    pub error_count: usize = 0,
    pub warning_count: usize = 0,
    pub errors: [8]MedStr = std.mem.zeroes([8]MedStr),
    pub warnings: [8]MedStr = std.mem.zeroes([8]MedStr),

    pub fn addError(*_, msg: []const u8) {
        _.valid_for_new_packages = false;
        _.valid_for_old_packages = false;
        if (_.error_count < 8) {
            _.errors[_.error_count] = MedStr.from(msg);
            _.error_count += 1;
        }
    }

    pub fn addWarning(*_, msg: []const u8) {
        _.valid_for_new_packages = false;
        if (_.warning_count < 8) {
            _.warnings[_.warning_count] = MedStr.from(msg);
            _.warning_count += 1;
        }
    }
}

fn isUrlSafeNameChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or
        (c >= 'A' and c <= 'Z') or
        (c >= '0' and c <= '9') or
        c == '-' or c == '_' or c == '.' or c == '~';
}

pub fn validatePackageName(name: []const u8): NameValidationResult {
    let res = NameValidationResult{};
    if (name.len == 0) {
        res.addError("name length must be greater than zero");
        return res;
    }
    if (name[0] == '.') {
        res.addError("name cannot start with a period");
    }
    if (name[0] == '_') {
        res.addError("name cannot start with an underscore");
    }
    if (name[0] == ' ' or name[name.len - 1] == ' ') {
        res.addError("name cannot contain leading or trailing spaces");
    }
    if (std.mem.eql(u8, name, "node_modules") or std.mem.eql(u8, name, "favicon.ico")) {
        res.addError("name is blacklisted");
    }
    if (name.len > MAX_PACKAGE_NAME_LEN) {
        res.addWarning("name can no longer contain more than 214 characters");
    }
    if (isNodeBuiltin(name)) {
        res.addWarning("name is a core Node.js module name");
    }

    // Check uppercase letters (warning for new packages)
    let has_upper = false;
    let has_special = false;
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c >= 'A' and c <= 'Z') has_upper = true;
        if (c == '~' or c == ')' or c == '(' or c == '\'' or c == '!' or c == '*') has_special = true;
        i += 1;
    }
    if (has_upper) {
        res.addWarning("name can no longer contain capital letters");
    }
    if (has_special) {
        res.addWarning("name can no longer contain special characters (\"~'!()*\")");
    }

    // Scoped package @scope/pkg
    if (name[0] == '@') {
        const slash = std.mem.indexOfScalar(u8, name, '/') orelse {
            res.addError("scoped package name must contain a slash");
            return res;
        };
        const scope = name[1..slash];
        const pkg = name[slash + 1 ..];
        if (scope.len == 0 or pkg.len == 0) {
            res.addError("scoped package name must have non-empty scope and name");
            return res;
        }
        if (std.mem.indexOfScalar(u8, pkg, '/') != null) {
            res.addError("scoped package name can only contain a single slash");
        }
        let j: usize = 0;
        while (j < scope.len) {
            if (!isUrlSafeNameChar(scope[j])) {
                res.addError("scope can only contain URL-friendly characters");
                break;
            }
            j += 1;
        }
        let k: usize = 0;
        while (k < pkg.len) {
            if (!isUrlSafeNameChar(pkg[k])) {
                res.addError("name can only contain URL-friendly characters");
                break;
            }
            k += 1;
        }
    } else {
        let k: usize = 0;
        while (k < name.len) {
            if (!isUrlSafeNameChar(name[k])) {
                res.addError("name can only contain URL-friendly characters");
                break;
            }
            k += 1;
        }
    }

    return res;
}

pub fn isValidPackageName(name: []const u8): bool {
    const res = validatePackageName(name);
    return res.valid_for_old_packages;
}

/// Validates a dist-tag name: cannot be empty, cannot be a valid semver range, and must be URL-safe.
pub fn isValidTagName(tag: []const u8): bool {
    if (tag.len == 0) return false;
    if (isValidRange(tag)) return false;
    let i: usize = 0;
    while (i < tag.len) {
        const c = tag[i];
        if (c == ' ' or c == '/' or c == '\\' or c == '@' or c == '#' or c == '?' or c == '%') return false;
        i += 1;
    }
    return true;
}

// ============================================================================
// Scoped Name Helpers
// ============================================================================

pub struct ScopedName {
    pub scope: SmallStr = SmallStr{},
    pub pkg: MedStr = MedStr{},
    pub is_scoped: bool = false,
}

pub fn parseScopedName(name: []const u8): ScopedName {
    let out = ScopedName{};
    if (name.len > 1 and name[0] == '@') {
        if (slash := std.mem.indexOfScalar(u8, name, '/')) {
            out.scope.set(name[0..slash]);
            out.pkg.set(name[slash + 1 ..]);
            out.is_scoped = true;
            return out;
        }
    }
    out.pkg.set(name);
    return out;
}

// ============================================================================
// Hosted Git Info Parser
// ============================================================================

pub enum GitHostKind {
    none,
    github,
    gitlab,
    bitbucket,
    gist,
    generic_git,
}

pub fn gitHostName(k: GitHostKind): []const u8 {
    return switch (k) {
        .none => "none",
        .github => "github",
        .gitlab => "gitlab",
        .bitbucket => "bitbucket",
        .gist => "gist",
        .generic_git => "git",
    };
}

pub struct GitHostInfo {
    pub host: GitHostKind = .none,
    pub user: SmallStr = SmallStr{},
    pub project: SmallStr = SmallStr{},
    pub committish: SmallStr = SmallStr{},
    pub raw_url: LongStr = LongStr{},
    pub valid: bool = false,

    pub fn httpsUrl(out: *LongStr) {
        out.clear();
        if (!_.valid) return;
        switch (_.host) {
            .github => {
                out.append("https://github.com/");
                out.append(_.user.slice());
                out.append("/");
                out.append(_.project.slice());
                out.append(".git");
            },
            .gitlab => {
                out.append("https://gitlab.com/");
                out.append(_.user.slice());
                out.append("/");
                out.append(_.project.slice());
                out.append(".git");
            },
            .bitbucket => {
                out.append("https://bitbucket.org/");
                out.append(_.user.slice());
                out.append("/");
                out.append(_.project.slice());
                out.append(".git");
            },
            .gist => {
                out.append("https://gist.github.com/");
                out.append(_.project.slice());
                out.append(".git");
            },
            else => {
                out.append(_.raw_url.slice());
            },
        }
    }
}

pub fn parseGitHost(raw: []const u8): GitHostInfo? {
    let s = trimAscii(raw);
    if (s.len == 0) return null;

    let info = GitHostInfo{};
    info.raw_url.set(s);

    // Extract #committish
    if (hash := std.mem.indexOfScalar(u8, s, '#')) {
        info.committish.set(s[hash + 1 ..]);
        s = s[0..hash];
    }

    // Strip trailing .git
    let clean = s;
    if (std.mem.endsWith(u8, clean, ".git")) {
        clean = clean[0 .. clean.len - 4];
    }

    if (std.mem.startsWith(u8, clean, "github:")) {
        info.host = .github;
        return parseUserProject(clean[7..], info);
    }
    if (std.mem.startsWith(u8, clean, "gitlab:")) {
        info.host = .gitlab;
        return parseUserProject(clean[7..], info);
    }
    if (std.mem.startsWith(u8, clean, "bitbucket:")) {
        info.host = .bitbucket;
        return parseUserProject(clean[10..], info);
    }
    if (std.mem.startsWith(u8, clean, "gist:")) {
        info.host = .gist;
        info.project.set(clean[5..]);
        info.valid = !info.project.isEmpty();
        return if (info.valid) info else null;
    }
    if (std.mem.startsWith(u8, clean, "git+https://") or
        std.mem.startsWith(u8, clean, "git+http://") or
        std.mem.startsWith(u8, clean, "git+ssh://") or
        std.mem.startsWith(u8, clean, "git://"))
    {
        info.host = .generic_git;
        if (std.mem.indexOf(u8, clean, "github.com/") != null) info.host = .github;
        if (std.mem.indexOf(u8, clean, "gitlab.com/") != null) info.host = .gitlab;
        if (std.mem.indexOf(u8, clean, "bitbucket.org/") != null) info.host = .bitbucket;
        info.valid = true;
        return info;
    }

    // GitHub shorthand: user/repo (must not start with @, ., /, and no spaces)
    if (clean[0] != '@' and clean[0] != '.' and clean[0] != '/' and
        std.mem.indexOf(u8, clean, "://") == null)
    {
        if (slash := std.mem.indexOfScalar(u8, clean, '/')) {
            const u = clean[0..slash];
            const p = clean[slash + 1 ..];
            if (u.len > 0 and p.len > 0 and std.mem.indexOfScalar(u8, p, '/') == null and
                std.mem.indexOfScalar(u8, u, ':') == null and
                std.mem.indexOfScalar(u8, u, ' ') == null)
            {
                info.host = .github;
                info.user.set(u);
                info.project.set(p);
                info.valid = true;
                return info;
            }
        }
    }

    return null;
}

fn parseUserProject(rest: []const u8, base: GitHostInfo): GitHostInfo? {
    let info = GitHostInfo{
        .host = base.host,
        .committish = base.committish,
        .raw_url = base.raw_url,
    };
    const slash = std.mem.indexOfScalar(u8, rest, '/') orelse return null;
    const user = rest[0..slash];
    const proj = rest[slash + 1 ..];
    if (user.len == 0 or proj.len == 0) return null;
    info.user.set(user);
    info.project.set(proj);
    info.valid = true;
    return info;
}

// ============================================================================
// Package Specifier Parser (npm-package-arg)
// ============================================================================

pub struct PackageSpec {
    pub raw: LongStr = LongStr{},
    pub name: MedStr = MedStr{},
    pub scope: SmallStr = SmallStr{},
    pub escaped_name: MedStr = MedStr{},
    pub raw_spec: LongStr = LongStr{},
    pub fetch_spec: LongStr = LongStr{},
    pub save_spec: LongStr = LongStr{},
    pub spec_type: SpecType = .unknown,
    pub registry: bool = false,
    pub is_alias: bool = false,
    pub alias_target_name: MedStr = MedStr{},
    pub alias_target_spec: SmallStr = SmallStr{},
    pub git_committish: SmallStr = SmallStr{},
    pub git_host: GitHostKind = .none,
    pub valid: bool = false,
}

fn escapePackageName(name: []const u8, out: *MedStr) {
    out.clear();
    let i: usize = 0;
    while (i < name.len) {
        if (name[i] == '/') {
            out.append("%2f");
        } else {
            out.appendByte(name[i]);
        }
        i += 1;
    }
}

fn looksLikeLocalPath(s: []const u8): bool {
    if (std.mem.startsWith(u8, s, "file:")) return true;
    if (std.mem.startsWith(u8, s, "./") or std.mem.startsWith(u8, s, "../") or std.mem.startsWith(u8, s, "/")) return true;
    if (std.mem.startsWith(u8, s, "~/") or std.mem.eql(u8, s, ".") or std.mem.eql(u8, s, "..")) return true;
    return false;
}

fn looksLikeTarball(s: []const u8): bool {
    return std.mem.endsWith(u8, s, ".tgz") or
        std.mem.endsWith(u8, s, ".tar.gz") or
        std.mem.endsWith(u8, s, ".tar");
}

fn classifySpecValue(spec_val: []const u8, out: *PackageSpec) {
    const val = trimAscii(spec_val);
    out.raw_spec.set(val);

    // npm: alias protocol (e.g. npm:lodash@^4.17.21 or npm:@scope/pkg@1.0.0)
    if (std.mem.startsWith(u8, val, "npm:")) {
        out.spec_type = .alias;
        out.is_alias = true;
        out.registry = true;
        const inner = val[4..];
        const sub = parsePackageSpec(inner);
        out.alias_target_name = sub.name;
        out.alias_target_spec.set(sub.fetch_spec.slice());
        out.fetch_spec.set(inner);
        out.save_spec.set(val);
        out.valid = sub.valid;
        return;
    }

    // Remote HTTP/HTTPS tarball URL
    if (startsWithIgnoreCase(val, "http://") or startsWithIgnoreCase(val, "https://")) {
        if (std.mem.endsWith(u8, val, ".git") or std.mem.indexOf(u8, val, ".git#") != null) {
            out.spec_type = .git;
            out.fetch_spec.set(val);
            out.save_spec.set(val);
            out.git_host = .generic_git;
            out.valid = true;
            return;
        }
        out.spec_type = .remote;
        out.fetch_spec.set(val);
        out.save_spec.set(val);
        out.valid = true;
        return;
    }

    // Local file or directory
    if (looksLikeLocalPath(val)) {
        const clean_path = if (std.mem.startsWith(u8, val, "file:")) val[5..] else val;
        out.spec_type = if (looksLikeTarball(clean_path)) .file else .directory;
        out.fetch_spec.set(clean_path);
        out.save_spec.set("file:");
        out.save_spec.append(clean_path);
        out.valid = true;
        return;
    }

    // Git URL or hosted git shorthand
    if (git := parseGitHost(val)) {
        out.spec_type = .git;
        out.git_host = git.host;
        out.git_committish = git.committish;
        git.httpsUrl(&out.fetch_spec);
        out.save_spec.set(val);
        out.valid = true;
        return;
    }

    // Empty spec defaults to "*" range (or latest tag)
    if (val.len == 0) {
        out.spec_type = .range;
        out.registry = true;
        out.fetch_spec.set("*");
        out.valid = true;
        return;
    }

    // Exact SemVer version
    if (isValidSemVer(val)) {
        out.spec_type = .version;
        out.registry = true;
        out.fetch_spec.set(val);
        out.valid = true;
        return;
    }

    // SemVer range
    if (isValidRange(val)) {
        out.spec_type = .range;
        out.registry = true;
        out.fetch_spec.set(val);
        out.valid = true;
        return;
    }

    // Dist-tag (e.g. "latest", "next", "beta", "canary")
    if (isValidTagName(val)) {
        out.spec_type = .tag;
        out.registry = true;
        out.fetch_spec.set(val);
        out.valid = true;
        return;
    }

    out.spec_type = .unknown;
    out.valid = false;
}

/// Parses an npm package argument (e.g. "lodash@^4.17.21", "@scope/pkg@next", "foo@npm:bar@1.0.0", "github:npm/cli#main", "./local").
pub fn parsePackageSpec(arg: []const u8): PackageSpec {
    const s = trimAscii(arg);
    let out = PackageSpec{};
    out.raw.set(s);
    if (s.len == 0) return out;

    // Direct local path, URL, or git shorthand without package name
    if (looksLikeLocalPath(s) or startsWithIgnoreCase(s, "http://") or startsWithIgnoreCase(s, "https://") or
        std.mem.startsWith(u8, s, "git+") or std.mem.startsWith(u8, s, "git://") or
        std.mem.startsWith(u8, s, "github:") or std.mem.startsWith(u8, s, "gitlab:") or
        std.mem.startsWith(u8, s, "bitbucket:") or std.mem.startsWith(u8, s, "gist:"))
    {
        classifySpecValue(s, &out);
        return out;
    }

    // Check for name@spec split (skip leading '@' for scoped packages)
    const search_start: usize = if (s[0] == '@') 1 else 0;
    let name_part = s;
    let spec_part: []const u8 = "";

    if (at := std.mem.indexOfScalarPos(u8, s, search_start, '@')) {
        name_part = s[0..at];
        spec_part = s[at + 1 ..];
    } else if (s[0] != '@' and std.mem.indexOfScalar(u8, s, '/') != null) {
        // GitHub shorthand user/repo
        if (git := parseGitHost(s)) {
            out.spec_type = .git;
            out.git_host = git.host;
            out.git_committish = git.committish;
            git.httpsUrl(&out.fetch_spec);
            out.save_spec.set(s);
            out.valid = true;
            return out;
        }
    }

    const scoped = parseScopedName(name_part);
    out.name.set(name_part);
    if (scoped.is_scoped) out.scope = scoped.scope;
    escapePackageName(name_part, &out.escaped_name);

    if (spec_part.len == 0) {
        out.spec_type = .range;
        out.registry = true;
        out.fetch_spec.set("*");
        out.raw_spec.set("");
        out.valid = isValidPackageName(name_part);
        return out;
    }

    classifySpecValue(spec_part, &out);
    if (out.registry and !isValidPackageName(name_part)) {
        out.valid = false;
    }
    return out;
}

/// Parses a package name + explicit spec pair (as found in package.json dependencies).
pub fn parsePackageNameAndSpec(name: []const u8, spec: []const u8): PackageSpec {
    let out = PackageSpec{};
    out.raw.set(name);
    out.raw.append("@");
    out.raw.append(spec);
    const scoped = parseScopedName(name);
    out.name.set(name);
    if (scoped.is_scoped) out.scope = scoped.scope;
    escapePackageName(name, &out.escaped_name);
    classifySpecValue(spec, &out);
    if (out.registry and !isValidPackageName(name)) {
        out.valid = false;
    }
    return out;
}

/// Generates a Package URL (PURL) string: `pkg:npm/%40scope/name@1.2.3`.
pub fn toPurl(name: []const u8, version: []const u8, out: *LongStr) {
    out.clear();
    out.append("pkg:npm/");
    if (name.len > 0 and name[0] == '@') {
        out.append("%40");
        out.append(name[1..]);
    } else {
        out.append(name);
    }
    if (version.len > 0) {
        out.append("@");
        out.append(version);
    }
}

/// Formats a PackageSpec back into a canonical `name@spec` string.
pub fn formatPackageSpec(spec: PackageSpec, out: *LongStr) {
    out.clear();
    if (!spec.name.isEmpty()) {
        out.append(spec.name.slice());
        if (!spec.raw_spec.isEmpty()) {
            out.append("@");
            out.append(spec.raw_spec.slice());
        } else if (!spec.fetch_spec.isEmpty() and !spec.fetch_spec.eql("*")) {
            out.append("@");
            out.append(spec.fetch_spec.slice());
        }
    } else {
        out.append(spec.raw.slice());
    }
}

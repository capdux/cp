// Source: npm/github-from-package@0.0.0 (https://github.com/substack/github-from-package, MIT) | Upstream LOC: 17 -> CP LOC: 159 (935.3%)
//
// Return the `https://github.com/<owner>/<repo>` URL from a `package.json` object or JSON string.
// Ported 1:1 from `github-from-package@0.0.0`.

const std = @import("std");

/// Return true if `ch` is a JS regex word character (`[A-Za-z0-9_]`).
fn isWordChar(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}

/// Repository field representation in `package.json` (either a URL string or an object with `url`).
export struct RepositoryField {
    pub repo_type: ([]const u8)? = null,
    pub url: ([]const u8)? = null,
}

/// Subset of `package.json` fields inspected by `githubFromPackage`.
export struct PackageInfo {
    pub name: ([]const u8)? = null,
    pub version: ([]const u8)? = null,
    pub repository_str: ([]const u8)? = null,
    pub repository: RepositoryField? = null,
    pub homepage: ([]const u8)? = null,
    pub bugs_url: ([]const u8)? = null,
    pub raw_json: ([]const u8)? = null,
}

/// Match `/\bgithub.com[:\/]([^\/"]+)\/([^\/"]+)/` against `str`, strip trailing `.git`,
/// and format as `https://github.com/<owner>/<repo>`.
/// Caller owns the returned slice when non-null and must free it with `alloc.free`.
export fn matchGithubUrl(alloc: std.mem.Allocator, str: []const u8): !([]u8)? {
    if (str.len < 13) {
        return null;
    }

    let i: usize = 0;
    while (i + 10 < str.len) {
        // Check word boundary `\b` before `github`
        const at_boundary = (i == 0) || !isWordChar(str[i - 1]);
        if (at_boundary &&
            std.mem.eql(u8, str[i..(i + 6)], "github") &&
            str[i + 6] != '\n' &&
            str[i + 6] != '\r' &&
            std.mem.eql(u8, str[(i + 7)..(i + 10)], "com") &&
            (str[i + 10] == ':' || str[i + 10] == '/'))
        {
            const owner_start = i + 11;
            let owner_end = owner_start;
            while (owner_end < str.len && str[owner_end] != '/' && str[owner_end] != '"') {
                owner_end += 1;
            }
            if (owner_end > owner_start && owner_end < str.len && str[owner_end] == '/') {
                const repo_start = owner_end + 1;
                let repo_end = repo_start;
                while (repo_end < str.len && str[repo_end] != '/' && str[repo_end] != '"') {
                    repo_end += 1;
                }
                if (repo_end > repo_start) {
                    const owner = str[owner_start..owner_end];
                    let repo = str[repo_start..repo_end];
                    if (repo.len >= 4 && std.mem.eql(u8, repo[(repo.len - 4)..repo.len], ".git")) {
                        repo = repo[0..(repo.len - 4)];
                    }
                    return try std.fmt.allocPrint(alloc, "https://github.com/{s}/{s}", .{ owner, repo });
                }
            }
        }
        i += 1;
    }

    return null;
}

/// Extract the GitHub repository URL from a structured `PackageInfo`.
/// Checks `repository` first (matching upstream `JSON.stringify(pkg.repository)`),
/// then falls back to `homepage`, `bugs_url`, and `raw_json` (matching `JSON.stringify(pkg)`).
/// Caller owns the returned slice when non-null and must free it with `alloc.free`.
export fn githubFromPackage(alloc: std.mem.Allocator, pkg: PackageInfo): !([]u8)? {
    if (repo_str := pkg.repository_str) {
        if (m := try matchGithubUrl(alloc, repo_str)) {
            return m;
        }
    }
    if (repo_obj := pkg.repository) {
        if (u := repo_obj.url) {
            if (m := try matchGithubUrl(alloc, u)) {
                return m;
            }
        }
    }
    if (hp := pkg.homepage) {
        if (m := try matchGithubUrl(alloc, hp)) {
            return m;
        }
    }
    if (bugs := pkg.bugs_url) {
        if (m := try matchGithubUrl(alloc, bugs)) {
            return m;
        }
    }
    if (raw := pkg.raw_json) {
        if (m := try matchGithubUrl(alloc, raw)) {
            return m;
        }
    }
    return null;
}

/// Extract the GitHub repository URL directly from a raw `package.json` JSON string.
/// Prioritizes the `"repository"` field if present, then falls back to scanning the full JSON.
/// Caller owns the returned slice when non-null and must free it with `alloc.free`.
export fn githubFromJson(alloc: std.mem.Allocator, package_json: []const u8): !([]u8)? {
    // First try to locate `"repository"` section in the JSON text
    if (repo_key_pos := std.mem.indexOf(u8, package_json, "\"repository\"")) {
        let scan = repo_key_pos + "\"repository\"".len;
        while (scan < package_json.len && (package_json[scan] == ' ' || package_json[scan] == '\t' || package_json[scan] == '\n' || package_json[scan] == '\r' || package_json[scan] == ':')) {
            scan += 1;
        }
        if (scan < package_json.len) {
            if (package_json[scan] == '"') {
                // String value: scan until closing quote
                let end = scan + 1;
                while (end < package_json.len && package_json[end] != '"') {
                    end += 1;
                }
                if (end < package_json.len) {
                    if (m := try matchGithubUrl(alloc, package_json[scan..(end + 1)])) {
                        return m;
                    }
                }
            } else if (package_json[scan] == '{') {
                // Object value: find matching closing brace
                let depth: usize = 0;
                let end = scan;
                while (end < package_json.len) {
                    if (package_json[end] == '{') {
                        depth += 1;
                    } else if (package_json[end] == '}') {
                        depth -= 1;
                        if (depth == 0) {
                            break;
                        }
                    }
                    end += 1;
                }
                if (end < package_json.len) {
                    if (m := try matchGithubUrl(alloc, package_json[scan..(end + 1)])) {
                        return m;
                    }
                }
            }
        }
    }

    // Fallback: match against the entire package.json text
    return try matchGithubUrl(alloc, package_json);
}

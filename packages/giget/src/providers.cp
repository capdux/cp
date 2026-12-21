const std = @import("std");
import { isAlnum } from "cap:ascii";
import { startsWithBytes, endsWithBytes } from "cap:bin";

pub const DEFAULT_REGISTRY: []const u8 = "https://raw.githubusercontent.com/unjs/giget/main/templates";
pub const DEFAULT_GITHUB_API: []const u8 = "https://api.github.com";
pub const DEFAULT_GITLAB_URL: []const u8 = "https://gitlab.com";
pub const DEFAULT_GIT_HOST: []const u8 = "https://github.com/";

pub const SPINNER_FRAMES: [10][]const u8 = [
    "⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏",
];

pub struct HeaderPair {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct ParseGitURIOptions {
    pub expand_repo: bool = false,
}

pub struct GitURI {
    pub repo: []const u8,
    pub subdir: []const u8,
    pub ref: []const u8,
    pub owned_subdir: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.owned_subdir) {
            unsafe { allocator.free(buf); }
            _.owned_subdir = null;
        }
    }
}

pub struct ParseGitCloneOptions {
    pub cwd: ([]const u8)? = null,
    pub default_host: ([]const u8)? = null,
}

pub struct GitCloneURI {
    pub uri: []u8,
    pub name: []u8,
    pub version: ([]u8)? = null,
    pub subdir: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.uri); }
        unsafe { allocator.free(_.name); }
        if (v := _.version) unsafe { allocator.free(v); }
        if (s := _.subdir) unsafe { allocator.free(s); }
    }
}

pub struct ProviderOptions {
    pub auth: ([]const u8)? = null,
    pub github_api_url: ([]const u8)? = null,
    pub gitlab_url: ([]const u8)? = null,
    pub git_host: ([]const u8)? = null,
    pub cwd: ([]const u8)? = null,
}

pub struct TemplateInfo {
    pub name: []u8,
    pub version: []u8,
    pub subdir: []u8,
    pub url: []u8,
    pub tar: []u8,
    pub default_dir: []u8,
    pub headers: std.ArrayList(HeaderPair) = .empty,
    pub owned_strings: std.ArrayList([]u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.version); }
        unsafe { allocator.free(_.subdir); }
        unsafe { allocator.free(_.url); }
        unsafe { allocator.free(_.tar); }
        unsafe { allocator.free(_.default_dir); }
        let i: usize = 0;
        while (i < _.owned_strings.items.len) : (i += 1) unsafe { allocator.free(_.owned_strings.items[i]); }
        _.owned_strings.deinit(allocator);
        _.headers.deinit(allocator);
    }

    pub fn addHeader(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (value.len == 0) return;
        const k = try lowerAsciiAlloc(allocator, key);
        try _.owned_strings.append(allocator, k);
        const v = try unsafe { allocator.dupe(u8, value) };
        try _.owned_strings.append(allocator, v);
        try _.headers.append(allocator, HeaderPair{ key: k, value: v });
    }
}

pub fn lowerAsciiAlloc(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, input.len) };
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input[i];
        out[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    return out;
}

pub fn normalizeHeaders(allocator: std.mem.Allocator, headers: []const HeaderPair): ![]HeaderPair {
    let list: std.ArrayList(HeaderPair) = .empty;
    let hi: usize = 0;
    while (hi < headers.len) : (hi += 1) {
        const h = headers[hi];
        if (h.value.len == 0) continue;
        const lk = try lowerAsciiAlloc(allocator, h.key);
        const lv = try unsafe { allocator.dupe(u8, h.value) };
        let replaced = false;
        let idx: usize = 0;
        while (idx < list.items.len) : (idx += 1) {
            if (std.mem.eql(u8, list.items[idx].key, lk)) {
                unsafe { allocator.free(list.items[idx].key); }
                unsafe { allocator.free(list.items[idx].value); }
                list.items[idx] = HeaderPair{ key: lk, value: lv };
                replaced = true;
                break;
            }
        }
        if (!replaced) try list.append(allocator, HeaderPair{ key: lk, value: lv });
    }
    return try list.toOwnedSlice(allocator);
}

pub fn freeHeaders(allocator: std.mem.Allocator, headers: []HeaderPair) {
    let i: usize = 0;
    while (i < headers.len) : (i += 1) {
        unsafe { allocator.free(headers[i].key); }
        unsafe { allocator.free(headers[i].value); }
    }
    unsafe { allocator.free(headers); }
}

pub fn sanitizeName(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const src = if (input.len == 0) "template" else input;
    let out = try unsafe { allocator.alloc(u8, src.len) };
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        out[i] = if (isAlnum(c) || c == '-') c else '-';
    }
    return out;
}

pub fn replaceCharAlloc(allocator: std.mem.Allocator, input: []const u8, src_ch: u8, dst_ch: u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, input.len) };
    let i: usize = 0;
    while (i < input.len) : (i += 1) out[i] = if (input[i] == src_ch) dst_ch else input[i];
    return out;
}

fn isRepoSegmentChar(c: u8): bool {
    return isAlnum(c) || c == '-' || c == '_' || c == '.';
}

pub fn parseGitURI(allocator: std.mem.Allocator, input: []const u8, options: ParseGitURIOptions): !GitURI {
    const use_expanded = options.expand_repo || (std.mem.indexOf(u8, input, "::") != null);
    let main_part = input;
    let ref_part: []const u8 = "main";
    if (hash_idx := std.mem.indexOfScalar(u8, input, '#')) {
        main_part = input[0..hash_idx];
        if (hash_idx + 1 < input.len) ref_part = input[hash_idx + 1 ..];
    }
    if (use_expanded) {
        if (dc_idx := std.mem.indexOf(u8, main_part, "::")) {
            const repo = main_part[0..dc_idx];
            const raw_sub = main_part[dc_idx + 2 ..];
            if (raw_sub.len > 0) {
                const sub = try std.fmt.allocPrint(allocator, "/{s}", .{raw_sub});
                return GitURI{ repo: repo, subdir: sub, ref: ref_part, owned_subdir: sub };
            }
            return GitURI{ repo: repo, subdir: "/", ref: ref_part };
        }
        return GitURI{ repo: main_part, subdir: "/", ref: ref_part };
    }
    let slash1: usize? = null;
    let slash2: usize? = null;
    let i: usize = 0;
    while (i < main_part.len) : (i += 1) {
        if (main_part[i] == '/') {
            if (slash1 == null) slash1 = i else { slash2 = i; break; }
        } else if (!isRepoSegmentChar(main_part[i])) break;
    }
    if (slash1 == null) return GitURI{ repo: "", subdir: "/", ref: ref_part };
    if (s2 := slash2) return GitURI{ repo: main_part[0..s2], subdir: main_part[s2..], ref: ref_part };
    return GitURI{ repo: main_part, subdir: "/", ref: ref_part };
}

struct SplitUri { base: []const u8, rest: ([]const u8)? }

fn splitOriginRepoRest(uri: []const u8): SplitUri {
    const scheme_end = std.mem.indexOf(u8, uri, "://") ?? return SplitUri{ base: uri, rest: null };
    const s1 = std.mem.indexOfScalarPos(u8, uri, scheme_end + 3, '/') ?? return SplitUri{ base: uri, rest: null };
    const s2 = std.mem.indexOfScalarPos(u8, uri, s1 + 1, '/') ?? return SplitUri{ base: uri, rest: null };
    const s3 = std.mem.indexOfScalarPos(u8, uri, s2 + 1, '/');
    let base = if (pos := s3) uri[0..pos] else uri;
    if (endsWithBytes(base, ".git")) base = base[0 .. base.len - 4];
    let rest: ([]const u8)? = null;
    if (pos := s3) { if (pos + 1 < uri.len) rest = uri[pos + 1 ..]; }
    return SplitUri{ base: base, rest: rest };
}

pub fn parseGitCloneURI(allocator: std.mem.Allocator, input: []const u8, opts: ParseGitCloneOptions): !GitCloneURI {
    let raw_uri = input;
    let hash_part: ([]const u8)? = null;
    if (hidx := std.mem.indexOfScalar(u8, input, '#')) {
        raw_uri = input[0..hidx];
        if (hidx + 1 < input.len) hash_part = input[hidx + 1 ..];
    }
    let path_subdir: ([]u8)? = null;
    let uri_buf: []u8 = undefined;
    if (raw_uri.len > 0 && (raw_uri[0] == '.' || raw_uri[0] == '/')) {
        if (raw_uri[0] == '/') {
            uri_buf = try unsafe { allocator.dupe(u8, raw_uri) };
        } else {
            const parts: [2][]const u8 = [ opts.cwd ?? ".", raw_uri ];
            uri_buf = try std.fs.path.resolve(allocator, &parts);
        }
    } else if (startsWithBytes(raw_uri, "http://") || startsWithBytes(raw_uri, "https://")) {
        const sp = splitOriginRepoRest(raw_uri);
        uri_buf = try unsafe { allocator.dupe(u8, sp.base) };
        if (r := sp.rest) path_subdir = try unsafe { allocator.dupe(u8, r) };
    } else if (std.mem.indexOfScalar(u8, raw_uri, '@') != null) {
        if (cidx := std.mem.indexOfScalar(u8, raw_uri, ':')) {
            if (p1 := std.mem.indexOfScalarPos(u8, raw_uri, cidx + 1, '/')) {
                const s2 = std.mem.indexOfScalarPos(u8, raw_uri, p1 + 1, '/');
                let base = if (p2 := s2) raw_uri[0..p2] else raw_uri;
                if (endsWithBytes(base, ".git")) base = base[0 .. base.len - 4];
                uri_buf = try unsafe { allocator.dupe(u8, base) };
                if (p2 := s2) { if (p2 + 1 < raw_uri.len) path_subdir = try unsafe { allocator.dupe(u8, raw_uri[p2 + 1 ..]) }; }
            } else uri_buf = try unsafe { allocator.dupe(u8, raw_uri) };
        } else uri_buf = try unsafe { allocator.dupe(u8, raw_uri) };
    } else {
        let expanded: []u8 = undefined;
        if (startsWithBytes(raw_uri, "github:")) {
            expanded = try std.fmt.allocPrint(allocator, "https://github.com/{s}", .{raw_uri[7..]});
        } else if (startsWithBytes(raw_uri, "gh:")) {
            expanded = try std.fmt.allocPrint(allocator, "https://github.com/{s}", .{raw_uri[3..]});
        } else if (startsWithBytes(raw_uri, "gitlab:")) {
            expanded = try std.fmt.allocPrint(allocator, "https://gitlab.com/{s}", .{raw_uri[7..]});
        } else if (startsWithBytes(raw_uri, "bitbucket:")) {
            expanded = try std.fmt.allocPrint(allocator, "https://bitbucket.org/{s}", .{raw_uri[10..]});
        } else if (startsWithBytes(raw_uri, "sourcehut:")) {
            expanded = try std.fmt.allocPrint(allocator, "https://git.sr.ht/~{s}", .{raw_uri[10..]});
        } else if (std.mem.indexOfScalar(u8, raw_uri, ':') != null) {
            expanded = try unsafe { allocator.dupe(u8, raw_uri) };
        } else {
            let host = opts.default_host ?? DEFAULT_GIT_HOST;
            while (host.len > 0 && host[host.len - 1] == '/') host = host[0 .. host.len - 1];
            expanded = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ host, raw_uri });
        }
        defer { unsafe { allocator.free(expanded); } }
        const sp = splitOriginRepoRest(expanded);
        uri_buf = try unsafe { allocator.dupe(u8, sp.base) };
        if (r := sp.rest) path_subdir = try unsafe { allocator.dupe(u8, r) };
    }

    let name_src: []const u8 = uri_buf;
    if (startsWithBytes(name_src, "https://")) name_src = name_src[8..]
    else if (startsWithBytes(name_src, "http://")) name_src = name_src[7..];
    if (at_idx := std.mem.indexOfScalar(u8, name_src, '@')) name_src = name_src[at_idx + 1 ..];
    if (endsWithBytes(name_src, ".git")) name_src = name_src[0 .. name_src.len - 4];
    while (name_src.len > 0 && !isAlnum(name_src[0]) && name_src[0] != '_') name_src = name_src[1..];
    let name_buf = try unsafe { allocator.alloc(u8, name_src.len) };
    let ni: usize = 0;
    while (ni < name_src.len) : (ni += 1) {
        const c = name_src[ni];
        name_buf[ni] = if (c == ':' || c == '/') '-' else c;
    }

    let version_out: ([]u8)? = null;
    let subdir_out: ([]u8)? = path_subdir;
    if (hp := hash_part) {
        if (cidx := std.mem.indexOfScalar(u8, hp, ':')) {
            if (cidx > 0) version_out = try unsafe { allocator.dupe(u8, hp[0..cidx]) };
            if (cidx + 1 < hp.len) {
                if (old := subdir_out) unsafe { allocator.free(old); }
                subdir_out = try unsafe { allocator.dupe(u8, hp[cidx + 1 ..]) };
            }
        } else if (hp.len > 0) version_out = try unsafe { allocator.dupe(u8, hp) };
    }
    return GitCloneURI{ uri: uri_buf, name: name_buf, version: version_out, subdir: subdir_out };
}

fn addAuthHeader(allocator: std.mem.Allocator, info: *TemplateInfo, auth: ([]const u8)?, key: []const u8): !void {
    if (token := auth) {
        const bearer = try std.fmt.allocPrint(allocator, "Bearer {s}", .{token});
        defer { unsafe { allocator.free(bearer); } }
        try info.addHeader(allocator, key, bearer);
    }
}

pub fn githubProvider(allocator: std.mem.Allocator, input: []const u8, options: ProviderOptions): !TemplateInfo {
    let parsed = try parseGitURI(allocator, input, ParseGitURIOptions{});
    defer parsed.deinit(allocator);
    const api_url = options.github_api_url ?? DEFAULT_GITHUB_API;
    const web_base = if (std.mem.eql(u8, api_url, "https://api.github.com")) "https://github.com" else api_url;
    const name = try replaceCharAlloc(allocator, parsed.repo, '/', '-');
    let info = TemplateInfo{
        name: name,
        version: try unsafe { allocator.dupe(u8, parsed.ref) },
        subdir: try unsafe { allocator.dupe(u8, parsed.subdir) },
        url: try std.fmt.allocPrint(allocator, "{s}/{s}/tree/{s}{s}", .{ web_base, parsed.repo, parsed.ref, parsed.subdir }),
        tar: try std.fmt.allocPrint(allocator, "{s}/repos/{s}/tarball/{s}", .{ api_url, parsed.repo, parsed.ref }),
        default_dir: try unsafe { allocator.dupe(u8, name) },
    };
    try addAuthHeader(allocator, &info, options.auth, "Authorization");
    try info.addHeader(allocator, "Accept", "application/vnd.github+json");
    try info.addHeader(allocator, "X-GitHub-Api-Version", "2022-11-28");
    return info;
}

pub fn gitlabProvider(allocator: std.mem.Allocator, input: []const u8, options: ProviderOptions): !TemplateInfo {
    let parsed = try parseGitURI(allocator, input, ParseGitURIOptions{ expand_repo: true });
    defer parsed.deinit(allocator);
    const base_url = options.gitlab_url ?? DEFAULT_GITLAB_URL;
    const name = try replaceCharAlloc(allocator, parsed.repo, '/', '-');
    let info = TemplateInfo{
        name: name,
        version: try unsafe { allocator.dupe(u8, parsed.ref) },
        subdir: try unsafe { allocator.dupe(u8, parsed.subdir) },
        url: try std.fmt.allocPrint(allocator, "{s}/{s}/tree/{s}{s}", .{ base_url, parsed.repo, parsed.ref, parsed.subdir }),
        tar: try std.fmt.allocPrint(allocator, "{s}/{s}/-/archive/{s}.tar.gz", .{ base_url, parsed.repo, parsed.ref }),
        default_dir: try unsafe { allocator.dupe(u8, name) },
    };
    try addAuthHeader(allocator, &info, options.auth, "authorization");
    try info.addHeader(allocator, "sec-fetch-mode", "same-origin");
    return info;
}

pub fn bitbucketProvider(allocator: std.mem.Allocator, input: []const u8, options: ProviderOptions): !TemplateInfo {
    let parsed = try parseGitURI(allocator, input, ParseGitURIOptions{});
    defer parsed.deinit(allocator);
    const name = try replaceCharAlloc(allocator, parsed.repo, '/', '-');
    let info = TemplateInfo{
        name: name,
        version: try unsafe { allocator.dupe(u8, parsed.ref) },
        subdir: try unsafe { allocator.dupe(u8, parsed.subdir) },
        url: try std.fmt.allocPrint(allocator, "https://bitbucket.com/{s}/src/{s}{s}", .{ parsed.repo, parsed.ref, parsed.subdir }),
        tar: try std.fmt.allocPrint(allocator, "https://bitbucket.org/{s}/get/{s}.tar.gz", .{ parsed.repo, parsed.ref }),
        default_dir: try unsafe { allocator.dupe(u8, name) },
    };
    try addAuthHeader(allocator, &info, options.auth, "authorization");
    return info;
}

pub fn sourcehutProvider(allocator: std.mem.Allocator, input: []const u8, options: ProviderOptions): !TemplateInfo {
    let parsed = try parseGitURI(allocator, input, ParseGitURIOptions{});
    defer parsed.deinit(allocator);
    const name = try replaceCharAlloc(allocator, parsed.repo, '/', '-');
    let info = TemplateInfo{
        name: name,
        version: try unsafe { allocator.dupe(u8, parsed.ref) },
        subdir: try unsafe { allocator.dupe(u8, parsed.subdir) },
        url: try std.fmt.allocPrint(allocator, "https://git.sr.ht/~{s}/tree/{s}/item{s}", .{ parsed.repo, parsed.ref, parsed.subdir }),
        tar: try std.fmt.allocPrint(allocator, "https://git.sr.ht/~{s}/archive/{s}.tar.gz", .{ parsed.repo, parsed.ref }),
        default_dir: try unsafe { allocator.dupe(u8, name) },
    };
    try addAuthHeader(allocator, &info, options.auth, "authorization");
    return info;
}

pub fn gitProvider(allocator: std.mem.Allocator, input: []const u8, options: ProviderOptions): !TemplateInfo {
    let parsed = try parseGitCloneURI(allocator, input, ParseGitCloneOptions{ cwd: options.cwd, default_host: options.git_host });
    defer parsed.deinit(allocator);
    let version: []u8 = undefined;
    if (sub := parsed.subdir) {
        const safe_sub = try replaceCharAlloc(allocator, sub, '/', '-');
        defer { unsafe { allocator.free(safe_sub); } }
        version = try std.fmt.allocPrint(allocator, "{s}-{s}", .{ parsed.version ?? "default", safe_sub });
    } else version = try unsafe { allocator.dupe(u8, parsed.version ?? "") };
    return TemplateInfo{
        name: try unsafe { allocator.dupe(u8, parsed.name) },
        version: version,
        subdir: try unsafe { allocator.dupe(u8, parsed.subdir ?? "") },
        url: try unsafe { allocator.dupe(u8, parsed.uri) },
        tar: try unsafe { allocator.dupe(u8, parsed.uri) },
        default_dir: try unsafe { allocator.dupe(u8, parsed.name) },
    };
}

pub fn httpProvider(allocator: std.mem.Allocator, input: []const u8, options: ProviderOptions): !TemplateInfo {
    const base_name = std.fs.path.basename(input);
    const prefix_len = if (input.len < 8) input.len else 8;
    let info = TemplateInfo{
        name: try std.fmt.allocPrint(allocator, "{s}-{s}", .{ base_name, input[0..prefix_len] }),
        version: try unsafe { allocator.dupe(u8, "") },
        subdir: try unsafe { allocator.dupe(u8, "") },
        url: try unsafe { allocator.dupe(u8, input) },
        tar: try unsafe { allocator.dupe(u8, input) },
        default_dir: try unsafe { allocator.dupe(u8, base_name) },
    };
    try addAuthHeader(allocator, &info, options.auth, "Authorization");
    return info;
}

pub fn registryUrlFor(allocator: std.mem.Allocator, registry_endpoint: ([]const u8)?, input: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s}/{s}.json", .{ registry_endpoint ?? DEFAULT_REGISTRY, input });
}

pub fn isSafeAuthToken(token: []const u8): bool {
    let i: usize = 0;
    while (i < token.len) : (i += 1) { if (token[i] == '\r' || token[i] == '\n') return false; }
    return true;
}

pub fn isExcludedGitPath(path: []const u8): bool {
    return std.mem.eql(u8, path, ".git") || startsWithBytes(path, ".git/") ||
        std.mem.eql(u8, path, "./.git") || startsWithBytes(path, "./.git/");
}

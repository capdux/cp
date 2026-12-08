// npm error codes, structured diagnostics, redaction, ERESOLVE explanation, and exit code mapping.
// Ported from npm@12.2.3 (lib/utils/error-message.js, lib/utils/explain-eresolve.js, lib/cli/exit-handler.js).
const std = @import("std");
import { TinyStr, SmallStr, MedStr, LongStr, PathStr, HugeStr, asciiLower, indexOfIgnoreCase } from "./types.cp";

pub enum NpmErrorCode {
    ERESOLVE,
    ENOLOCK,
    ENOAUDIT,
    ECONNREFUSED,
    EACCES,
    EPERM,
    EALLOWGIT,
    EALLOWREMOTE,
    ENOGIT,
    EJSONPARSE,
    EOTP,
    E401,
    E403,
    E404,
    E409,
    E422,
    E429,
    E500,
    EPUBLISHCONFLICT,
    EISGIT,
    EBADDEVENGINES,
    EBADPLATFORM,
    EBADENGINE,
    EFILESYSTEM,
    EINTEGRITY,
    ENOTEMPTY,
    ENOENT,
    EEXIST,
    ECYCLE,
    EMISSINGARG,
    EUSAGE,
    EINVALIDTAGNAME,
    EINVALIDPACKAGENAME,
    ENEEDAUTH,
    ENOPACKAGEJSON,
    EWORKSPACES,
    EALLOWSCRIPTS,
    EPATCH,
    ESBOM,
    EQUERY,
    ETIMEOUT,
    EUNKNOWN,
}

pub fn errorCodeStr(code: NpmErrorCode): []const u8 {
    return switch (code) {
        .ERESOLVE => "ERESOLVE",
        .ENOLOCK => "ENOLOCK",
        .ENOAUDIT => "ENOAUDIT",
        .ECONNREFUSED => "ECONNREFUSED",
        .EACCES => "EACCES",
        .EPERM => "EPERM",
        .EALLOWGIT => "EALLOWGIT",
        .EALLOWREMOTE => "EALLOWREMOTE",
        .ENOGIT => "ENOGIT",
        .EJSONPARSE => "EJSONPARSE",
        .EOTP => "EOTP",
        .E401 => "E401",
        .E403 => "E403",
        .E404 => "E404",
        .E409 => "E409",
        .E422 => "E422",
        .E429 => "E429",
        .E500 => "E500",
        .EPUBLISHCONFLICT => "EPUBLISHCONFLICT",
        .EISGIT => "EISGIT",
        .EBADDEVENGINES => "EBADDEVENGINES",
        .EBADPLATFORM => "EBADPLATFORM",
        .EBADENGINE => "EBADENGINE",
        .EFILESYSTEM => "EFILESYSTEM",
        .EINTEGRITY => "EINTEGRITY",
        .ENOTEMPTY => "ENOTEMPTY",
        .ENOENT => "ENOENT",
        .EEXIST => "EEXIST",
        .ECYCLE => "ECYCLE",
        .EMISSINGARG => "EMISSINGARG",
        .EUSAGE => "EUSAGE",
        .EINVALIDTAGNAME => "EINVALIDTAGNAME",
        .EINVALIDPACKAGENAME => "EINVALIDPACKAGENAME",
        .ENEEDAUTH => "ENEEDAUTH",
        .ENOPACKAGEJSON => "ENOPACKAGEJSON",
        .EWORKSPACES => "EWORKSPACES",
        .EALLOWSCRIPTS => "EALLOWSCRIPTS",
        .EPATCH => "EPATCH",
        .ESBOM => "ESBOM",
        .EQUERY => "EQUERY",
        .ETIMEOUT => "ETIMEOUT",
        .EUNKNOWN => "EUNKNOWN",
    };
}

pub fn parseErrorCode(s: []const u8): NpmErrorCode {
    if (std.mem.eql(u8, s, "ERESOLVE")) return .ERESOLVE;
    if (std.mem.eql(u8, s, "ENOLOCK")) return .ENOLOCK;
    if (std.mem.eql(u8, s, "ENOAUDIT")) return .ENOAUDIT;
    if (std.mem.eql(u8, s, "ECONNREFUSED")) return .ECONNREFUSED;
    if (std.mem.eql(u8, s, "EACCES")) return .EACCES;
    if (std.mem.eql(u8, s, "EPERM")) return .EPERM;
    if (std.mem.eql(u8, s, "EALLOWGIT")) return .EALLOWGIT;
    if (std.mem.eql(u8, s, "EALLOWREMOTE")) return .EALLOWREMOTE;
    if (std.mem.eql(u8, s, "ENOGIT")) return .ENOGIT;
    if (std.mem.eql(u8, s, "EJSONPARSE")) return .EJSONPARSE;
    if (std.mem.eql(u8, s, "EOTP")) return .EOTP;
    if (std.mem.eql(u8, s, "E401")) return .E401;
    if (std.mem.eql(u8, s, "E403")) return .E403;
    if (std.mem.eql(u8, s, "E404")) return .E404;
    if (std.mem.eql(u8, s, "E409")) return .E409;
    if (std.mem.eql(u8, s, "E422")) return .E422;
    if (std.mem.eql(u8, s, "E429")) return .E429;
    if (std.mem.eql(u8, s, "E500")) return .E500;
    if (std.mem.eql(u8, s, "EPUBLISHCONFLICT")) return .EPUBLISHCONFLICT;
    if (std.mem.eql(u8, s, "EISGIT")) return .EISGIT;
    if (std.mem.eql(u8, s, "EBADDEVENGINES")) return .EBADDEVENGINES;
    if (std.mem.eql(u8, s, "EBADPLATFORM")) return .EBADPLATFORM;
    if (std.mem.eql(u8, s, "EBADENGINE")) return .EBADENGINE;
    if (std.mem.eql(u8, s, "EFILESYSTEM")) return .EFILESYSTEM;
    if (std.mem.eql(u8, s, "EINTEGRITY")) return .EINTEGRITY;
    if (std.mem.eql(u8, s, "ENOTEMPTY")) return .ENOTEMPTY;
    if (std.mem.eql(u8, s, "ENOENT")) return .ENOENT;
    if (std.mem.eql(u8, s, "EEXIST")) return .EEXIST;
    if (std.mem.eql(u8, s, "ECYCLE")) return .ECYCLE;
    if (std.mem.eql(u8, s, "EMISSINGARG")) return .EMISSINGARG;
    if (std.mem.eql(u8, s, "EUSAGE")) return .EUSAGE;
    if (std.mem.eql(u8, s, "EINVALIDTAGNAME")) return .EINVALIDTAGNAME;
    if (std.mem.eql(u8, s, "EINVALIDPACKAGENAME")) return .EINVALIDPACKAGENAME;
    if (std.mem.eql(u8, s, "ENEEDAUTH")) return .ENEEDAUTH;
    if (std.mem.eql(u8, s, "ENOPACKAGEJSON")) return .ENOPACKAGEJSON;
    if (std.mem.eql(u8, s, "EWORKSPACES")) return .EWORKSPACES;
    if (std.mem.eql(u8, s, "EALLOWSCRIPTS")) return .EALLOWSCRIPTS;
    if (std.mem.eql(u8, s, "EPATCH")) return .EPATCH;
    if (std.mem.eql(u8, s, "ESBOM")) return .ESBOM;
    if (std.mem.eql(u8, s, "EQUERY")) return .EQUERY;
    if (std.mem.eql(u8, s, "ETIMEOUT")) return .ETIMEOUT;
    return .EUNKNOWN;
}

pub fn httpStatusToErrorCode(status: u16): NpmErrorCode {
    return switch (status) {
        401 => .E401,
        403 => .E403,
        404 => .E404,
        409 => .E409,
        422 => .E422,
        429 => .E429,
        500, 502, 503, 504 => .E500,
        else => .EUNKNOWN,
    };
}

pub struct NpmError {
    pub code: NpmErrorCode = .EUNKNOWN,
    pub command: SmallStr = SmallStr{},
    pub message: LongStr = LongStr{},
    pub pkgid: MedStr = MedStr{},
    pub path: PathStr = PathStr{},
    pub syscall: TinyStr = TinyStr{},
    pub errno_val: i32 = 0,
    pub http_status: u16 = 0,
    pub auth_scheme: TinyStr = TinyStr{},
    pub auth_url: LongStr = LongStr{},
    pub done_url: LongStr = LongStr{},
    pub required_os: SmallStr = SmallStr{},
    pub current_os: SmallStr = SmallStr{},
    pub required_cpu: SmallStr = SmallStr{},
    pub current_cpu: SmallStr = SmallStr{},
    pub required_node: SmallStr = SmallStr{},
    pub current_node: SmallStr = SmallStr{},
    pub required_npm: SmallStr = SmallStr{},
    pub current_npm: SmallStr = SmallStr{},
    pub exit_code: i32 = 1,

    pub static fn init(code: NpmErrorCode, message: []const u8): NpmError {
        let e = NpmError{};
        e.code = code;
        e.message.set(message);
        e.exit_code = exitCodeForError(code, 0);
        return e;
    }

    pub static fn forCommand(code: NpmErrorCode, cmd: []const u8, message: []const u8): NpmError {
        let e = NpmError.init(code, message);
        e.command.set(cmd);
        return e;
    }
}

pub struct EresolveConflict {
    pub current_pkg: MedStr = MedStr{},
    pub current_version: SmallStr = SmallStr{},
    pub peer_name: MedStr = MedStr{},
    pub peer_range: SmallStr = SmallStr{},
    pub upstream_pkg: MedStr = MedStr{},
    pub upstream_version: SmallStr = SmallStr{},
    pub edge_type: TinyStr = TinyStr.from("peer"),
    pub strict_peer_deps: bool = false,
}

pub struct ErrorReport {
    pub code: TinyStr = TinyStr{},
    pub summary: LongStr = LongStr{},
    pub detail: HugeStr = HugeStr{},
    pub suggestion: LongStr = LongStr{},
    pub report_file: SmallStr = SmallStr{},
    pub exit_code: i32 = 1,
}

/// Computes process exit code for an npm error (mirrors lib/cli/exit-handler.js).
pub fn exitCodeForError(code: NpmErrorCode, explicit_errno: i32): i32 {
    if (explicit_errno > 0 and explicit_errno < 256) return explicit_errno;
    return switch (code) {
        .EUSAGE, .EMISSINGARG => 1,
        .E401, .ENEEDAUTH, .EOTP => 1,
        .E404 => 1,
        .EACCES, .EPERM => 243,
        .ENOENT => 254,
        .EINTEGRITY => 1,
        .ERESOLVE => 1,
        .ENOLOCK => 1,
        .EBADPLATFORM, .EBADENGINE, .EBADDEVENGINES => 1,
        else => 1,
    };
}

/// Redacts credentials, tokens, and Authorization headers from log lines.
/// Mirrors `@npmcli/redact` used by `lib/utils/error-message.js`.
pub fn redactSensitive(input: []const u8, out: *HugeStr) {
    out.clear();
    let i: usize = 0;
    while (i < input.len) {
        // Redact npm tokens: npm_<alnum>
        if (i + 4 <= input.len and std.mem.eql(u8, input[i .. i + 4], "npm_")) {
            out.append("npm_***");
            i += 4;
            while (i < input.len and isTokenChar(input[i])) {
                i += 1;
            }
            continue;
        }
        // Redact Bearer tokens
        if (i + 7 <= input.len and std.mem.eql(u8, input[i .. i + 7], "Bearer ")) {
            out.append("Bearer ***");
            i += 7;
            while (i < input.len and !isWhitespaceOrDelim(input[i])) {
                i += 1;
            }
            continue;
        }
        // Redact Basic auth headers
        if (i + 6 <= input.len and std.mem.eql(u8, input[i .. i + 6], "Basic ")) {
            out.append("Basic ***");
            i += 6;
            while (i < input.len and !isWhitespaceOrDelim(input[i])) {
                i += 1;
            }
            continue;
        }
        // Redact _authToken=...
        if (i + 11 <= input.len and std.mem.eql(u8, input[i .. i + 11], "_authToken=")) {
            out.append("_authToken=***");
            i += 11;
            while (i < input.len and !isWhitespaceOrDelim(input[i])) {
                i += 1;
            }
            continue;
        }
        // Redact _password=...
        if (i + 10 <= input.len and std.mem.eql(u8, input[i .. i + 10], "_password=")) {
            out.append("_password=***");
            i += 10;
            while (i < input.len and !isWhitespaceOrDelim(input[i])) {
                i += 1;
            }
            continue;
        }
        // Redact URL userinfo https://user:pass@host
        if (i + 3 <= input.len and std.mem.eql(u8, input[i .. i + 3], "://")) {
            out.append("://");
            i += 3;
            const host_start = i;
            let at_pos: usize? = null;
            let j = i;
            while (j < input.len and input[j] != '/' and !isWhitespaceOrDelim(input[j])) {
                if (input[j] == '@') {
                    at_pos = j;
                    break;
                }
                j += 1;
            }
            if (at := at_pos) {
                // Check for user:pass
                if (colon := std.mem.indexOfScalar(u8, input[host_start..at], ':')) {
                    out.append(input[host_start .. host_start + colon]);
                    out.append(":***@");
                } else {
                    out.append("***@");
                }
                i = at + 1;
            }
            continue;
        }
        out.appendByte(input[i]);
        i += 1;
    }
}

fn isTokenChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '-';
}

fn isWhitespaceOrDelim(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == '"' or c == '\'' or c == ',' or c == ';';
}

/// Detects Git merge conflict markers in JSON files (mirrors `parse-conflict-json`).
pub fn isConflictJson(content: []const u8): bool {
    const has_head = std.mem.indexOf(u8, content, "<<<<<<< ") != null;
    const has_sep = std.mem.indexOf(u8, content, "\n=======\n") != null or
        std.mem.indexOf(u8, content, "\r\n=======\r\n") != null;
    const has_tail = std.mem.indexOf(u8, content, ">>>>>>> ") != null;
    return has_head and has_sep and has_tail;
}

/// Formats an ERESOLVE peer dependency conflict explanation (mirrors `lib/utils/explain-eresolve.js`).
pub fn explainEresolve(conflict: EresolveConflict, out: *HugeStr) {
    out.clear();
    out.append("While resolving: ");
    out.append(conflict.current_pkg.slice());
    if (!conflict.current_version.isEmpty()) {
        out.append("@");
        out.append(conflict.current_version.slice());
    }
    out.append("\nFound: ");
    out.append(conflict.peer_name.slice());
    out.append("@");
    out.append(conflict.peer_range.slice());
    out.append("\nCould not resolve dependency:\n");
    out.append(conflict.edge_type.slice());
    out.append(" ");
    out.append(conflict.peer_name.slice());
    out.append("@\"");
    out.append(conflict.peer_range.slice());
    out.append("\" from ");
    out.append(conflict.upstream_pkg.slice());
    if (!conflict.upstream_version.isEmpty()) {
        out.append("@");
        out.append(conflict.upstream_version.slice());
    }
    out.append("\n\nFix the upstream dependency conflict, or retry\n");
    if (conflict.strict_peer_deps) {
        out.append("this command with --force or --legacy-peer-deps\nto accept an incorrect (and potentially broken) dependency resolution.");
    } else {
        out.append("this command with --force or --legacy-peer-deps\nto accept an incorrect (and potentially broken) dependency resolution.");
    }
}

/// Builds a rich multi-part diagnostic report for an `NpmError` (mirrors `lib/utils/error-message.js`).
pub fn formatErrorMessage(err: NpmError, cache_dir: []const u8): ErrorReport {
    let rep = ErrorReport{};
    rep.code.set(errorCodeStr(err.code));
    rep.exit_code = if (err.exit_code != 0) err.exit_code else exitCodeForError(err.code, err.errno_val);

    let safe_msg = HugeStr{};
    redactSensitive(err.message.slice(), &safe_msg);

    switch (err.code) {
        .ERESOLVE => {
            rep.summary.set("ERESOLVE unable to resolve dependency tree");
            rep.detail.set(safe_msg.slice());
            rep.suggestion.set("Retry with --force or --legacy-peer-deps, or align peerDependencies.");
            rep.report_file.set("eresolve-report.txt");
        },
        .ENOLOCK => {
            rep.summary.set("This command requires an existing lockfile.");
            rep.detail.set("Try creating one first with: npm i --package-lock-only");
            if (!safe_msg.isEmpty()) {
                rep.detail.append("\nOriginal error: ");
                rep.detail.append(safe_msg.slice());
            }
            rep.suggestion.set("npm install --package-lock-only");
        },
        .ENOAUDIT => {
            rep.summary.set(if (safe_msg.isEmpty()) "Audit endpoint returned an error" else safe_msg.slice());
            rep.suggestion.set("Ensure your registry supports /-/npm/v1/security/advisories/bulk.");
        },
        .ECONNREFUSED => {
            rep.summary.set(if (safe_msg.isEmpty()) "Connection refused" else safe_msg.slice());
            rep.detail.set("If you are behind a proxy, please make sure that the 'proxy' config is set properly. See: 'npm help config'");
            rep.suggestion.set("Check proxy / https-proxy / registry settings.");
        },
        .EACCES, .EPERM => {
            const is_cache = cache_dir.len > 0 and std.mem.startsWith(u8, err.path.slice(), cache_dir);
            if (is_cache) {
                rep.summary.set("Your cache folder contains root-owned files.");
                rep.detail.set("To permanently fix this problem, please run:\n  sudo chown -R $(id -u):$(id -g) \"");
                rep.detail.append(cache_dir);
                rep.detail.append("\"");
                rep.suggestion.set("Fix ownership on the npm cache directory.");
            } else {
                rep.summary.set(if (safe_msg.isEmpty()) "Permission denied" else safe_msg.slice());
                rep.detail.set("The operation was rejected by your operating system.\nIt is likely you do not have the permissions to access this file as the current user.");
                rep.suggestion.set("Check file permissions or configure a user-owned npm prefix.");
            }
        },
        .EALLOWGIT, .EALLOWREMOTE => {
            rep.summary.set(if (safe_msg.isEmpty()) "Disallowed remote or git dependency" else safe_msg.slice());
            rep.detail.set("Refusing to fetch \"");
            rep.detail.append(err.pkgid.slice());
            rep.detail.append("\"");
            rep.suggestion.set("Check allow-git / allow-remote configuration.");
        },
        .ENOGIT => {
            rep.summary.set(if (safe_msg.isEmpty()) "Failed using git" else safe_msg.slice());
            rep.detail.set("Failed using git.\nPlease check if you have git installed and in your PATH.");
            rep.suggestion.set("Install git and ensure it is available in PATH.");
        },
        .EJSONPARSE => {
            rep.summary.set("Failed to parse JSON data.");
            rep.detail.set("Note: package.json must be actual JSON, not just JavaScript.");
            if (!err.path.isEmpty()) {
                rep.detail.append("\nFile: ");
                rep.detail.append(err.path.slice());
            }
            rep.suggestion.set("Validate JSON syntax and remove trailing commas or merge conflict markers.");
        },
        .EOTP => {
            if (!err.auth_url.isEmpty() and !err.done_url.isEmpty()) {
                rep.summary.set("This operation requires a one-time password.");
                rep.detail.set("Open this URL in your browser to authenticate:\n  ");
                rep.detail.append(err.auth_url.slice());
                rep.detail.append("\nAfter authenticating, your token can be retrieved from:\n  ");
                rep.detail.append(err.done_url.slice());
            } else {
                rep.summary.set("This operation requires a one-time password from your authenticator.");
                rep.detail.set("You can provide a one-time password by passing --otp=<code> to the command you ran.");
            }
            rep.suggestion.set("Pass --otp=<code> and retry.");
        },
        .E401 => {
            if (indexOfIgnoreCase(safe_msg.slice(), "one-time pass") != null) {
                rep.summary.set("This operation requires a one-time password from your authenticator.");
                rep.detail.set("You can provide a one-time password by passing --otp=<code>.");
                rep.suggestion.set("Pass --otp=<code> and retry.");
            } else if (err.auth_scheme.eql("Bearer")) {
                rep.summary.set("Unable to authenticate, your authentication token seems to be invalid.");
                rep.detail.set("To correct this please try logging in again with:\n  npm login");
                rep.suggestion.set("npm login");
            } else if (err.auth_scheme.eql("Basic")) {
                rep.summary.set("Incorrect or missing password.");
                rep.detail.set("To correct this please try logging in again with:\n  npm login");
                rep.suggestion.set("npm login");
            } else {
                rep.summary.set(if (safe_msg.isEmpty()) "Unauthorized (401)" else safe_msg.slice());
                rep.suggestion.set("Verify registry credentials with npm whoami / npm login.");
            }
        },
        .E403 => {
            rep.summary.set(if (safe_msg.isEmpty()) "403 Forbidden" else safe_msg.slice());
            rep.detail.set("In most cases, you or one of your dependencies are requesting a package version that is forbidden by your security policy, or on a server you do not have access to.");
            rep.suggestion.set("Check package permissions, scope access, or 2FA requirements.");
        },
        .E404 => {
            rep.summary.set(if (safe_msg.isEmpty()) "404 Not Found" else safe_msg.slice());
            if (!err.pkgid.isEmpty()) {
                rep.detail.set("The requested resource '");
                rep.detail.append(err.pkgid.slice());
                rep.detail.append("' could not be found or you do not have permission to access it.\nNote that you can also install from a tarball, folder, http url, or git url.");
            }
            rep.suggestion.set("Verify the package name, scope, and configured registry.");
        },
        .EPUBLISHCONFLICT => {
            rep.summary.set("Cannot publish over existing version.");
            rep.detail.set("Update the 'version' field in package.json and try again.\nTo automatically increment version numbers, see:\n  npm help version");
            rep.suggestion.set("Run npm version patch|minor|major before publishing.");
        },
        .EISGIT => {
            rep.summary.set(if (safe_msg.isEmpty()) "Appears to be a git repo or submodule." else safe_msg.slice());
            rep.detail.set("Refusing to remove it. Update manually, or move it out of the way first.");
            rep.suggestion.set("Remove or update the git directory manually.");
        },
        .EBADPLATFORM => {
            rep.summary.set("Unsupported platform for package.");
            rep.detail.set("Not compatible with your operating system or architecture:\n");
            if (!err.required_os.isEmpty()) {
                rep.detail.append("Valid OS:   ");
                rep.detail.append(err.required_os.slice());
                rep.detail.append("\nActual OS:  ");
                rep.detail.append(err.current_os.slice());
                rep.detail.append("\n");
            }
            if (!err.required_cpu.isEmpty()) {
                rep.detail.append("Valid CPU:  ");
                rep.detail.append(err.required_cpu.slice());
                rep.detail.append("\nActual CPU: ");
                rep.detail.append(err.current_cpu.slice());
            }
            rep.suggestion.set("Install on a supported OS/CPU or use --force to override.");
        },
        .EBADENGINE, .EBADDEVENGINES => {
            rep.summary.set("Unsupported engine");
            rep.detail.set("Not compatible with your version of node/npm:\n");
            if (!err.required_node.isEmpty()) {
                rep.detail.append("Required node: ");
                rep.detail.append(err.required_node.slice());
                rep.detail.append(" (current: ");
                rep.detail.append(err.current_node.slice());
                rep.detail.append(")\n");
            }
            if (!err.required_npm.isEmpty()) {
                rep.detail.append("Required npm:  ");
                rep.detail.append(err.required_npm.slice());
                rep.detail.append(" (current: ");
                rep.detail.append(err.current_npm.slice());
                rep.detail.append(")");
            }
            rep.suggestion.set("Upgrade Node.js/npm or disable engine-strict.");
        },
        .EINTEGRITY => {
            rep.summary.set("Integrity checksum failed (EINTEGRITY).");
            rep.detail.set("The tarball integrity hash did not match the expected SRI digest in package-lock.json.");
            rep.suggestion.set("Run npm cache verify and retry the installation.");
        },
        .EALLOWSCRIPTS => {
            rep.summary.set("Lifecycle script blocked by allow-scripts policy.");
            rep.detail.set(if (safe_msg.isEmpty()) "A package lifecycle script is not approved in allow-scripts." else safe_msg.slice());
            rep.suggestion.set("Run npm approve-scripts <pkg> or npm deny-scripts <pkg>.");
        },
        .ENEEDAUTH => {
            rep.summary.set("This command requires you to be logged in.");
            rep.detail.set("You need to authorize this machine using `npm adduser` or `npm login`.");
            rep.suggestion.set("npm login");
        },
        .ENOPACKAGEJSON => {
            rep.summary.set("Could not read package.json.");
            rep.detail.set("npm could not find a package.json file in the current directory or its parents.");
            rep.suggestion.set("Run npm init to create a package.json.");
        },
        .EUSAGE, .EMISSINGARG => {
            rep.summary.set(if (safe_msg.isEmpty()) "Invalid command usage" else safe_msg.slice());
            rep.detail.set("Run `npm help ");
            rep.detail.append(err.command.slice());
            rep.detail.append("` for usage instructions.");
            rep.suggestion.set("Check command arguments and flags.");
        },
        .EINVALIDTAGNAME => {
            rep.summary.set("Invalid tag name.");
            rep.detail.set("Tags may not have any characters that encodeURIComponent encodes, and must not be valid semver ranges.");
            rep.suggestion.set("Choose a non-semver dist-tag such as 'next', 'beta', or 'canary'.");
        },
        .EINVALIDPACKAGENAME => {
            rep.summary.set("Invalid package name.");
            rep.detail.set("Package names must be lowercase, URL-safe, <= 214 chars, and cannot start with '.' or '_'.");
            rep.suggestion.set("Use a valid npm package name.");
        },
        .EWORKSPACES => {
            rep.summary.set(if (safe_msg.isEmpty()) "Workspaces configuration error" else safe_msg.slice());
            rep.detail.set("Verify the `workspaces` field in root package.json and --workspace flags.");
            rep.suggestion.set("Check workspace names and glob patterns.");
        },
        else => {
            rep.summary.set(if (safe_msg.isEmpty()) "An unexpected npm error occurred." else safe_msg.slice());
            rep.detail.set(if (safe_msg.isEmpty()) errorCodeStr(err.code) else safe_msg.slice());
            rep.suggestion.set("Run with --loglevel=verbose for detailed diagnostics.");
        },
    }

    return rep;
}

/// Formats an ErrorReport into standard `npm error ...` lines.
pub fn renderErrorReport(rep: ErrorReport, out: *HugeStr) {
    out.clear();
    out.append("npm error code ");
    out.append(rep.code.slice());
    out.append("\nnpm error ");
    out.append(rep.summary.slice());
    if (!rep.detail.isEmpty()) {
        out.append("\nnpm error ");
        out.append(rep.detail.slice());
    }
    if (!rep.suggestion.isEmpty()) {
        out.append("\nnpm error hint: ");
        out.append(rep.suggestion.slice());
    }
}

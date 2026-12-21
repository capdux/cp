// packages/gix-config-value/src/path.cp — Git-config Path wrapper and %(prefix)/~/~user interpolation

const std = @import("std");
import { readFileSync } from "cap:fs";
import { startsWith, findByte, strEq } from "cap:ascii";
import { isValidUtf8 } from "cap:utf8";
import { fromByteSlice } from "gix-path";
import { ErrorKind, ConfigValueError } from "./error.cp";

pub const OPTIONAL_PREFIX: []const u8 = ":(optional)";
pub const GIT_INSTALL_PREFIX: []const u8 = "%(prefix)/";

pub type HomeForUserFn = fn ([]const u8, std.mem.Allocator) ([]u8)?;

/// Options for interpolating git-config paths with `Path.interpolate()`.
pub struct InterpolateContext {
    pub git_install_dir: ([]const u8)? = null;
    pub home_dir: ([]const u8)? = null;
    pub home_for_user: HomeForUserFn? = null;

    pub static fn defaultVal(): InterpolateContext {
        return InterpolateContext {
            git_install_dir: null,
            home_dir: null,
            home_for_user: homeForUser,
        };
    }
}

/// Look up the home directory for `username` via `/etc/passwd` on POSIX platforms.
/// Returns `null` if the user is not found or on unsupported platforms.
pub fn homeForUser(username: []const u8, alloc: std.mem.Allocator): ([]u8)? {
    if (username.len == 0) {
        return null;
    }
    const content = readFileSync("/etc/passwd");
    if (content.len == 0) return null;

    let line_start: usize = 0;
    while (line_start < content.len) {
        let line_end: usize = line_start;
        while (line_end < content.len && content[line_end] != '\n') {
            line_end += 1;
        }
        const line = content[line_start..line_end];
        line_start = line_end + 1;

        if (line.len == 0 || line[0] == '#') continue;

        // /etc/passwd format: name:passwd:uid:gid:gecos:home:shell (home is field index 5)
        let field_idx: usize = 0;
        let field_start: usize = 0;
        let matched_user: bool = false;
        let pos: usize = 0;
        while (pos <= line.len) {
            if (pos == line.len || line[pos] == ':') {
                const field = line[field_start..pos];
                if (field_idx == 0) {
                    if (!strEq(field, username)) {
                        break;
                    }
                    matched_user = true;
                } else if (field_idx == 5 && matched_user) {
                    return unsafe { alloc.dupe(u8, field) } catch return null;
                }
                field_idx += 1;
                field_start = pos + 1;
            }
            pos += 1;
        }
    }
    return null;
}

pub struct PathInterpolateResult {
    pub path: ([]u8)? = null;
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

fn joinPaths(alloc: std.mem.Allocator, base: []const u8, rel: []const u8): ([]u8)? {
    if (rel.len == 0) {
        return unsafe { alloc.dupe(u8, base) } catch return null;
    }
    if (rel[0] == '/') {
        return unsafe { alloc.dupe(u8, rel) } catch return null;
    }
    if (base.len == 0) {
        return unsafe { alloc.dupe(u8, rel) } catch return null;
    }
    if (base[base.len - 1] == '/') {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ base, rel }) catch return null;
    }
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ base, rel }) catch return null;
}

/// Any git-config value interpreted as a filesystem path, with optional `:(optional)` prefix handling.
pub struct Path {
    pub value: []const u8 = "";
    pub is_optional: bool = false;

    pub static fn fromBytes(input: []const u8): Path {
        if (startsWith(input, OPTIONAL_PREFIX)) {
            return Path {
                value: input[OPTIONAL_PREFIX.len..],
                is_optional: true,
            };
        }
        return Path {
            value: input,
            is_optional: false,
        };
    }

    pub static fn fromStr(input: []const u8): Path {
        return Path.fromBytes(input);
    }

    pub fn asBytes(): []const u8 {
        return _.value;
    }

    pub fn isEmpty(): bool {
        return _.value.len == 0;
    }

    pub fn eql(other: Path): bool {
        return _.is_optional == other.is_optional && strEq(_.value, other.value);
    }

    /// Interpolates this path into a filesystem path:
    /// - `%(prefix)/...` expands to `ctx.git_install_dir`
    /// - `~` or `~/...` expands to `ctx.home_dir`
    /// - `~user` or `~user/...` expands via `ctx.home_for_user`
    /// - Any other non-empty path is validated and returned as an owned copy.
    pub fn interpolate(alloc: std.mem.Allocator, ctx: InterpolateContext): PathInterpolateResult {
        if (_.value.len == 0) {
            return PathInterpolateResult {
                err: ConfigValueError.notFound("path is missing", _.value),
            };
        }

        if (startsWith(_.value, GIT_INSTALL_PREFIX)) {
            const install_dir = ctx.git_install_dir ?? return PathInterpolateResult {
                err: ConfigValueError.notFound("git install dir is missing", _.value),
            };
            const rest = _.value[GIT_INSTALL_PREFIX.len..];
            if (!isValidUtf8(rest)) {
                return PathInterpolateResult {
                    err: ConfigValueError.validation("Ill-formed UTF-8 in path past %(prefix)", rest),
                };
            }
            const joined = joinPaths(alloc, install_dir, rest) ?? return PathInterpolateResult {
                err: ConfigValueError.validation("out of memory joining path", rest),
            };
            return PathInterpolateResult { path: joined };
        }

        if (_.value[0] == '~') {
            const after_tilde = _.value[1..];
            let username: []const u8 = after_tilde;
            let rest_path: ([]const u8)? = null;

            if (slash_idx := findByte(after_tilde, '/', 0)) {
                username = after_tilde[0..slash_idx];
                rest_path = after_tilde[slash_idx + 1..];
            }

            let home_owned: ([]u8)? = null;
            let what_msg: []const u8 = "Ill-formed UTF-8 in path past ~/";

            if (username.len == 0) {
                if (hd := ctx.home_dir) {
                    home_owned = unsafe { alloc.dupe(u8, hd) } catch return PathInterpolateResult {
                        err: ConfigValueError.validation("out of memory", _.value),
                    };
                } else {
                    return PathInterpolateResult {
                        err: ConfigValueError.notFound("home dir is missing", _.value),
                    };
                }
            } else {
                what_msg = "Ill-formed UTF-8 in path past ~user/";
                if (lookup_fn := ctx.home_for_user) {
                    if (!isValidUtf8(username)) {
                        return PathInterpolateResult {
                            err: ConfigValueError.validation("Ill-formed UTF-8 in username", username),
                        };
                    }
                    const maybe_home = lookup_fn(username, alloc);
                    if (looked_up := maybe_home) {
                        home_owned = looked_up;
                    } else {
                        return PathInterpolateResult {
                            err: ConfigValueError.notFound("pwd user info is missing", username),
                        };
                    }
                } else {
                    return PathInterpolateResult {
                        err: ConfigValueError.notFound("home for user lookup is missing", username),
                    };
                }
            }

            const base_home = home_owned.?;
            if (rel := rest_path) {
                if (!isValidUtf8(rel)) {
                    unsafe { alloc.free(base_home); }
                    return PathInterpolateResult {
                        err: ConfigValueError.validation(what_msg, rel),
                    };
                }
                const joined = joinPaths(alloc, base_home, rel);
                unsafe { alloc.free(base_home); }
                if (j := joined) {
                    return PathInterpolateResult { path: j };
                }
                return PathInterpolateResult {
                    err: ConfigValueError.validation("out of memory joining home path", rel),
                };
            }
            return PathInterpolateResult { path: base_home };
        }

        let validated = fromByteSlice(_.value);
        defer validated.deinit();
        if (!validated.isOk()) {
            return PathInterpolateResult {
                err: ConfigValueError.validation("Ill-formed UTF-8 in path", _.value),
            };
        }
        const duped = unsafe { alloc.dupe(u8, validated.bytes) } catch {
            return PathInterpolateResult {
                err: ConfigValueError.validation("out of memory", _.value),
            };
        };
        return PathInterpolateResult { path: duped };
    }
}

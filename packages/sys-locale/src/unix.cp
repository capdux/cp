// Unix POSIX locale environment provider (`LANGUAGE`, `LC_ALL`, `LC_MESSAGES`, `LANG`).
// 1:1 port of `sys-locale/src/unix.rs`.

const std = @import("std");
import { CpVec } from "cap:col";

pub const LANGUAGE: [:0]const u8 = "LANGUAGE";
pub const LC_ALL: [:0]const u8 = "LC_ALL";
pub const LC_MESSAGES: [:0]const u8 = "LC_MESSAGES";
pub const LANG: [:0]const u8 = "LANG";

/// Owned UTF-8 locale string backed by `CpVec<u8>`.
pub struct LocaleString {
    pub bytes: CpVec<u8> = CpVec<u8>.new();

    pub static fn fromSlice(s: []const u8): LocaleString {
        let v: CpVec<u8> = CpVec<u8>.new();
        for (i of 0..s.len) v.push(s[i]);
        return LocaleString { bytes: v };
    }

    pub fn asSlice(): []const u8 {
        return _.bytes.asSlice();
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn eqlSlice(other: []const u8): bool {
        return std.mem.eql(u8, _.bytes.asSlice(), other);
    }

    pub fn eql(other: LocaleString): bool {
        return std.mem.eql(u8, _.bytes.asSlice(), other.bytes.asSlice());
    }

    pub fn clone(): LocaleString {
        return LocaleString.fromSlice(_.bytes.asSlice());
    }

    pub fn deinit(*_) {
        _.bytes.deinit();
    }
}

/// Ordered, deduplicated list of BCP 47 locale strings with iterator cursor.
pub struct LocaleList {
    pub items: CpVec<LocaleString> = CpVec<LocaleString>.new();
    pub cursor: usize = 0;

    pub static fn new(): LocaleList {
        return LocaleList { items: CpVec<LocaleString>.new(), cursor: 0 };
    }

    pub fn containsSlice(s: []const u8): bool {
        for (i of 0.._.items.len) {
            if (_.items.get(i).?.eqlSlice(s)) return true;
        }
        return false;
    }

    pub fn pushUniqueSlice(*_, s: []const u8) {
        if (s.len == 0 || _.containsSlice(s)) return;
        _.items.push(LocaleString.fromSlice(s));
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.len) return null;
        return _.items.get(idx).?.asSlice();
    }

    pub fn next(*_): ([]const u8)? {
        if (_.cursor >= _.items.len) return null;
        const val = _.items.get(_.cursor).?.asSlice();
        _.cursor += 1;
        return val;
    }

    pub fn reset(*_) {
        _.cursor = 0;
    }

    pub fn deinit(*_) {
        for (i of 0.._.items.len) {
            let item = _.items.get(i).?;
            item.deinit();
        }
        _.items.deinit();
    }
}

/// Mockable environment variable set for deterministic Unix locale resolution.
pub struct UnixEnv {
    pub language: ([]const u8)? = null;
    pub lc_all: ([]const u8)? = null;
    pub lc_messages: ([]const u8)? = null;
    pub lang: ([]const u8)? = null;

    /// Capture current process environment variables via `getenv`.
    pub static fn fromProcess(): UnixEnv {
        return UnixEnv {
            language: readEnvVar(LANGUAGE),
            lc_all: readEnvVar(LC_ALL),
            lc_messages: readEnvVar(LC_MESSAGES),
            lang: readEnvVar(LANG),
        };
    }
}

fn readEnvVar(key: [:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(key)) {
        const s = std.mem.span(ptr);
        if (s.len > 0) return s;
    }
    return null;
}

/// Converts a POSIX locale string to a BCP 47 locale string.
/// Strips encoding (`.UTF-8`) and modifiers (`@euro`), replacing `_` with `-`.
pub fn posixToBcp47(locale: []const u8): LocaleString {
    let out: CpVec<u8> = CpVec<u8>.new();
    for (i of 0..locale.len) {
        const c = locale[i];
        if (c == '.' || c == '@') break;
        if (c == '_') {
            out.push('-');
        } else {
            out.push(c);
        }
    }
    return LocaleString { bytes: out };
}

/// Retrieves unique BCP 47 locales in precedence order:
/// 1. `LANGUAGE` (colon-separated), 2. `LC_ALL`, 3. `LC_MESSAGES`, 4. `LANG`.
pub fn getFromUnixEnv(env: UnixEnv): LocaleList {
    let locales = LocaleList.new();
    if (val := env.language) {
        if (val.len > 0) {
            let start: usize = 0;
            let i: usize = 0;
            while (i <= val.len) {
                if (i == val.len || val[i] == ':') {
                    const part = val[start..i];
                    if (part.len > 0) {
                        let loc = posixToBcp47(part);
                        locales.pushUniqueSlice(loc.asSlice());
                        loc.deinit();
                    }
                    start = i + 1;
                }
                i += 1;
            }
        }
    }
    const singles: [3]([]const u8)? = [env.lc_all, env.lc_messages, env.lang];
    for (idx of 0..3) {
        if (val := singles[idx]) {
            if (val.len > 0) {
                let loc = posixToBcp47(val);
                locales.pushUniqueSlice(loc.asSlice());
                loc.deinit();
            }
        }
    }
    return locales;
}

/// Query Unix system environment for preferred locales.
pub fn getUnixLocales(): LocaleList {
    return getFromUnixEnv(UnixEnv.fromProcess());
}

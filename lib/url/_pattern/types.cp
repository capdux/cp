// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// packages/urlpattern/src/types.cp — Core data types and ASCII helpers.

pub const MAX_GROUPS: usize = 32;

/// WHATWG `URLPatternInit` dictionary for initializing or matching a `URLPattern`.
pub struct URLPatternInit {
    pub protocol: string? = null,
    pub username: string? = null,
    pub password: string? = null,
    pub hostname: string? = null,
    pub port: string? = null,
    pub pathname: string? = null,
    pub search: string? = null,
    pub hash: string? = null,
    pub baseURL: string? = null,
}

/// WHATWG `URLPatternOptions` dictionary.
pub struct URLPatternOptions {
    pub ignoreCase: bool = false,
}

/// A single captured group (`name` -> `value`, where `value` is `null` if an optional group did not participate).
pub struct URLPatternGroup {
    pub name: string,
    pub value: string?,
}

/// WHATWG `URLPatternComponentResult` containing the matched component input and its captured groups.
pub struct URLPatternComponentResult {
    pub input: string,
    pub groups: [MAX_GROUPS]URLPatternGroup,
    pub group_count: usize,

    pub static fn empty(inp: string): URLPatternComponentResult {
        return URLPatternComponentResult{
            input: inp,
            groups: [URLPatternGroup{ name: "", value: null }; MAX_GROUPS],
            group_count: 0,
        };
    }

    /// Look up a captured group value by name (e.g. `"id"`, `"0"`).
    /// Returns `null` if the group does not exist or did not match (optional).
    pub fn get(name: string): string? {
        let i: usize = 0;
        while (i < _.group_count) : (i += 1) {
            if (upEq(_.groups[i].name, name)) {
                return _.groups[i].value;
            }
        }
        return null;
    }

    /// Returns true if a group with `name` exists in this component result (even if its value is `null`).
    pub fn has(name: string): bool {
        let i: usize = 0;
        while (i < _.group_count) : (i += 1) {
            if (upEq(_.groups[i].name, name)) {
                return true;
            }
        }
        return false;
    }

    /// Returns the number of captured groups in this component.
    pub fn count(): usize {
        return _.group_count;
    }
}

/// WHATWG `URLPatternResult` containing per-component match results for all 8 URL components.
pub struct URLPatternResult {
    pub protocol: URLPatternComponentResult,
    pub username: URLPatternComponentResult,
    pub password: URLPatternComponentResult,
    pub hostname: URLPatternComponentResult,
    pub port: URLPatternComponentResult,
    pub pathname: URLPatternComponentResult,
    pub search: URLPatternComponentResult,
    pub hash: URLPatternComponentResult,
}

/// Parsed URL components normalized for WHATWG URLPattern matching.
pub struct ParsedUrlComponents {
    pub protocol: string,
    pub username: string,
    pub password: string,
    pub hostname: string,
    pub port: string,
    pub pathname: string,
    pub search: string,
    pub hash: string,
    pub ok: bool,
}

pub fn upToLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

pub fn upEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn upEqCI(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (upToLower(a[i]) != upToLower(b[i])) return false;
    }
    return true;
}

pub fn upStartsWith(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return upEq(s[0..prefix.len], prefix);
}

pub fn upStartsWithCI(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return upEqCI(s[0..prefix.len], prefix);
}

pub fn upIsAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

pub fn upIsDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn upIsWord(c: u8): bool {
    return upIsAlpha(c) || upIsDigit(c) || c == '_';
}

pub fn upIsSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

pub fn upIsIdentStart(c: u8): bool {
    return upIsAlpha(c) || c == '_' || c == '$';
}

pub fn upIsIdentPart(c: u8): bool {
    return upIsIdentStart(c) || upIsDigit(c);
}

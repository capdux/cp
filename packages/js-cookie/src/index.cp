// Source: npm/js-cookie@3.0.8 (https://github.com/js-cookie/js-cookie, MIT) | Upstream LOC: 129 -> CP LOC: 628 (486.8%)
//
// RFC 6265 cookie parser, serializer, and cookie jar with attributes & percent-encoding converter.
// Mirrors upstream `js-cookie` default converter (`read` / `write`), attribute merging,
// RFC 6265 §5.2 semicolon truncation, `expires` days -> UTC string conversion, and
// `set` / `get` / `getAll` / `remove` / `withAttributes` / `withConverter` APIs.

const std = @import("std");

/// Milliseconds per day (`864e5` in upstream `js-cookie`).
pub const MS_PER_DAY: i64 = 86_400_000;

/// Cookie attributes matching RFC 6265 & upstream `js-cookie` `CookieAttributes`.
pub struct CookieAttributes {
    pub path: ([]const u8)? = null,
    pub domain: ([]const u8)? = null,
    /// Relative expiration in days (e.g. `7` for 7 days, `-1` to remove).
    pub expires_days: f64? = null,
    /// Explicit UTC expiration string (e.g. `"Fri, 31 Dec 9999 23:59:59 GMT"`).
    pub expires_utc: ([]const u8)? = null,
    pub secure: bool = false,
    pub same_site: ([]const u8)? = null,
    pub http_only: bool = false,
    /// Optional custom attribute name/value pair.
    pub extra_name: ([]const u8)? = null,
    pub extra_value: ([]const u8)? = null,

    /// Default attributes used by upstream `js-cookie`: `{ path: '/' }`.
    pub static fn defaultAttrs() -> CookieAttributes {
        return CookieAttributes { path: "/" };
    }

    /// Empty attributes (all unset).
    pub static fn empty() -> CookieAttributes {
        return CookieAttributes {};
    }

    /// Merge `base` and `override_attrs` (mirrors upstream `assign({}, defaultAttributes, attributes)`).
    pub static fn merge(base: CookieAttributes, override_attrs: CookieAttributes) -> CookieAttributes {
        return CookieAttributes {
            path: override_attrs.path ?? base.path,
            domain: override_attrs.domain ?? base.domain,
            expires_days: override_attrs.expires_days ?? base.expires_days,
            expires_utc: if (override_attrs.expires_utc != null) override_attrs.expires_utc else (if (override_attrs.expires_days != null) null else base.expires_utc),
            secure: base.secure || override_attrs.secure,
            same_site: override_attrs.same_site ?? base.same_site,
            http_only: base.http_only || override_attrs.http_only,
            extra_name: override_attrs.extra_name ?? base.extra_name,
            extra_value: if (override_attrs.extra_name != null) override_attrs.extra_value else base.extra_value,
        };
    }
}

/// Converter function pointer types mirroring upstream `defaultConverter.read` and `defaultConverter.write`.
pub type ReadConverterFn = *const fn (std.mem.Allocator, []const u8, []const u8): anyerror![]u8;
pub type WriteConverterFn = *const fn (std.mem.Allocator, []const u8, []const u8): anyerror![]u8;

/// Cookie read/write converter pair.
pub struct CookieConverter {
    pub read: ReadConverterFn = defaultConverterRead,
    pub write: WriteConverterFn = defaultConverterWrite,

    pub static fn defaultConverter() -> CookieConverter {
        return CookieConverter {
            read: defaultConverterRead,
            write: defaultConverterWrite,
        };
    }
}

/// Owned name-value cookie entry returned by `getAll` / stored in `Cookies`.
pub struct CookieEntry {
    pub name: []u8,
    pub value: []u8,
}

fn hexVal(ch: u8) -> u8? {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    return null;
}

fn isUnreservedUriComponent(ch: u8) -> bool {
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
        return true;
    }
    return ch == '-' || ch == '_' || ch == '.' || ch == '!' || ch == '~' ||
        ch == '*' || ch == '\'' || ch == '(' || ch == ')';
}

/// Standard `encodeURIComponent` percent-encoding (uppercase hex).
pub fn encodeURIComponent(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const hex = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (isUnreservedUriComponent(ch)) {
            try out.append(allocator, ch);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(ch >> 4) & 0x0F]);
            try out.append(allocator, hex[ch & 0x0F]);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Standard `decodeURIComponent` percent-decoding.
/// Returns `error.InvalidUriEncoding` if an incomplete or non-hex `%XX` escape is encountered.
pub fn decodeURIComponent(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) {
                return error.InvalidUriEncoding;
            }
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi == null || lo == null) {
                return error.InvalidUriEncoding;
            }
            try out.append(allocator, (hi.? << 4) | lo.?);
            i += 3;
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Decode only valid `%XX` sequences in `input`, leaving invalid `%` literals intact
/// (matches upstream `value.replace(/(%[\dA-F]{2})+/gi, decodeURIComponent)`).
fn decodePercentSequences(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null && lo != null) {
                try out.append(allocator, (hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Upstream `defaultConverter.read(value, name)`:
/// Strips surrounding double quotes if `value` begins with `"`, then percent-decodes `%XX` sequences.
pub fn defaultConverterRead(allocator: std.mem.Allocator, value: []const u8, _name: []const u8) -> ![]u8 {
    let slice = value;
    if (slice.len >= 2 && slice[0] == '"') {
        slice = slice[1..(slice.len - 1)];
    } else if (slice.len == 1 && slice[0] == '"') {
        slice = "";
    }
    return try decodePercentSequences(allocator, slice);
}

/// Upstream `defaultConverter.write(value, name)`:
/// `encodeURIComponent(value).replace(/%(2[346BF]|3[AC-F]|40|5[BDE]|60|7[BCD])/g, decodeURIComponent)`
/// Preserves RFC 6265 cookie-octet characters: `# $ & + / : < = > ? @ [ ] ^ ` { | }`.
pub fn defaultConverterWrite(allocator: std.mem.Allocator, value: []const u8, _name: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const hex = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < value.len) {
        const ch = value[i];
        const allowed_extra = ch == '#' || ch == '$' || ch == '&' || ch == '+' || ch == '/' ||
            ch == ':' || ch == '<' || ch == '=' || ch == '>' || ch == '?' || ch == '@' ||
            ch == '[' || ch == ']' || ch == '^' || ch == '`' || ch == '{' || ch == '|' || ch == '}';
        if (isUnreservedUriComponent(ch) || allowed_extra) {
            try out.append(allocator, ch);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(ch >> 4) & 0x0F]);
            try out.append(allocator, hex[ch & 0x0F]);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Encode cookie name per upstream `js-cookie`:
/// `encodeURIComponent(name).replace(/%(2[346B]|5E|60|7C)/g, decodeURIComponent).replace(/[()]/g, escape)`
/// Preserves `# $ & + ^ ` |` and escapes `(` -> `%28`, `)` -> `%29`.
pub fn encodeCookieName(allocator: std.mem.Allocator, name: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const hex = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < name.len) {
        const ch = name[i];
        if (ch == '(') {
            try out.appendSlice(allocator, "%28");
        } else if (ch == ')') {
            try out.appendSlice(allocator, "%29");
        } else {
            const allowed_extra = ch == '#' || ch == '$' || ch == '&' || ch == '+' ||
                ch == '^' || ch == '`' || ch == '|';
            if (isUnreservedUriComponent(ch) || allowed_extra) {
                try out.append(allocator, ch);
            } else {
                try out.append(allocator, '%');
                try out.append(allocator, hex[(ch >> 4) & 0x0F]);
                try out.append(allocator, hex[ch & 0x0F]);
            }
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Format a Unix timestamp in milliseconds as an IMF-fixdate / `Date.prototype.toUTCString()` string,
/// e.g. `"Thu, 01 Jan 1970 00:00:00 GMT"`.
pub fn formatUtcDate(allocator: std.mem.Allocator, unix_ms: i64) -> ![]u8 {
    const secs_total = @divFloor(unix_ms, 1000);
    const days_since_epoch = @divFloor(secs_total, 86400);
    const sec_of_day = @mod(secs_total, 86400);
    const hour: u8 = @intCast(@divTrunc(sec_of_day, 3600));
    const minute: u8 = @intCast(@divTrunc(@mod(sec_of_day, 3600), 60));
    const second: u8 = @intCast(@mod(sec_of_day, 60));

    // Day of week: 1970-01-01 was Thursday (4)
    const dow_idx: usize = @intCast(@mod(days_since_epoch + 4, 7));
    const dow_names: [7][]const u8 = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
    const mon_names: [12][]const u8 = [
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    ];

    // Howard Hinnant's civil_from_days algorithm
    const z: i64 = days_since_epoch + 719468;
    const era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const y_raw: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const day: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
    const month: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    const year: i64 = y_raw + (if (month <= 2) @as(i64, 1) else @as(i64, 0));

    return try std.fmt.allocPrint(
        allocator,
        "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT",
        .{ dow_names[dow_idx], day, mon_names[@as(usize, month - 1)], year, hour, minute, second },
    );
}

/// Truncate an attribute value at the first `;` per RFC 6265 §5.2.
fn beforeSemicolon(val: []const u8) -> []const u8 {
    let i: usize = 0;
    while (i < val.len) {
        if (val[i] == ';') {
            return val[0..i];
        }
        i += 1;
    }
    return val;
}

/// Stateful cookie API & in-memory cookie jar mirroring upstream `js-cookie`.
pub struct Cookies {
    allocator: std.mem.Allocator,
    pub converter: CookieConverter,
    pub attributes: CookieAttributes,
    entries: std.ArrayList(CookieEntry),

    /// Initialize default `Cookies` instance (`defaultConverter`, `{ path: "/" }`).
    pub static fn init(allocator: std.mem.Allocator) -> Cookies {
        return Cookies {
            allocator: allocator,
            converter: CookieConverter.defaultConverter(),
            attributes: CookieAttributes.defaultAttrs(),
            entries: std.ArrayList(CookieEntry).empty,
        };
    }

    /// Initialize `Cookies` with explicit converter and default attributes.
    pub static fn initWith(
        allocator: std.mem.Allocator,
        converter: CookieConverter,
        default_attributes: CookieAttributes,
    ) -> Cookies {
        return Cookies {
            allocator: allocator,
            converter: converter,
            attributes: default_attributes,
            entries: std.ArrayList(CookieEntry).empty,
        };
    }

    /// Free all cookie entries stored in this jar.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.allocator.free(_.entries.items[i].name);
            _.allocator.free(_.entries.items[i].value);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    /// Return a new `Cookies` instance with merged default attributes (mirrors `Cookies.withAttributes`).
    pub fn withAttributes(attrs: CookieAttributes) -> Cookies {
        return Cookies.initWith(
            _.allocator,
            _.converter,
            CookieAttributes.merge(_.attributes, attrs),
        );
    }

    /// Return a new `Cookies` instance with a custom converter (mirrors `Cookies.withConverter`).
    pub fn withConverter(conv: CookieConverter) -> Cookies {
        return Cookies.initWith(_.allocator, conv, _.attributes);
    }

    /// Serialize a cookie assignment string (`name=value; path=/; ...`) without mutating the jar.
    /// `now_ms` is the current Unix timestamp in milliseconds used when `expires_days` is set.
    pub fn serialize(
        name: []const u8,
        value: []const u8,
        attrs_opt: CookieAttributes?,
        now_ms: i64,
    ) -> ![]u8 {
        const merged = if (attrs_opt != null)
            CookieAttributes.merge(_.attributes, attrs_opt.?)
        else
            _.attributes;

        const enc_name = try encodeCookieName(_.allocator, name);
        defer _.allocator.free(enc_name);
        const enc_val = try _.converter.write(_.allocator, value, name);
        defer _.allocator.free(enc_val);

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.allocator);

        try out.appendSlice(_.allocator, enc_name);
        try out.append(_.allocator, '=');
        try out.appendSlice(_.allocator, enc_val);

        if (merged.path != null && merged.path.?.len > 0) {
            try out.appendSlice(_.allocator, "; path=");
            try out.appendSlice(_.allocator, beforeSemicolon(merged.path.?));
        }
        if (merged.domain != null && merged.domain.?.len > 0) {
            try out.appendSlice(_.allocator, "; domain=");
            try out.appendSlice(_.allocator, beforeSemicolon(merged.domain.?));
        }
        if (merged.expires_utc != null && merged.expires_utc.?.len > 0) {
            try out.appendSlice(_.allocator, "; expires=");
            try out.appendSlice(_.allocator, beforeSemicolon(merged.expires_utc.?));
        } else if (merged.expires_days != null) {
            const delta_ms: i64 = @intFromFloat(merged.expires_days.? * @as(f64, @floatFromInt(MS_PER_DAY)));
            const utc = try formatUtcDate(_.allocator, now_ms + delta_ms);
            defer _.allocator.free(utc);
            try out.appendSlice(_.allocator, "; expires=");
            try out.appendSlice(_.allocator, utc);
        }
        if (merged.secure) {
            try out.appendSlice(_.allocator, "; secure");
        }
        if (merged.same_site != null && merged.same_site.?.len > 0) {
            try out.appendSlice(_.allocator, "; samesite=");
            try out.appendSlice(_.allocator, beforeSemicolon(merged.same_site.?));
        }
        if (merged.http_only) {
            try out.appendSlice(_.allocator, "; httponly");
        }
        if (merged.extra_name != null && merged.extra_name.?.len > 0) {
            try out.appendSlice(_.allocator, "; ");
            try out.appendSlice(_.allocator, merged.extra_name.?);
            if (merged.extra_value != null && merged.extra_value.?.len > 0) {
                try out.append(_.allocator, '=');
                try out.appendSlice(_.allocator, beforeSemicolon(merged.extra_value.?));
            }
        }

        return try out.toOwnedSlice(_.allocator);
    }

    /// Set a cookie in the in-memory jar and return the serialized `Set-Cookie` string.
    /// If `expires_days` is negative, removes the cookie from the jar.
    pub fn setAt(
        *_,
        name: []const u8,
        value: []const u8,
        attrs_opt: CookieAttributes?,
        now_ms: i64,
    ) -> ![]u8 {
        const serialized = try _.serialize(name, value, attrs_opt, now_ms);
        const merged = if (attrs_opt != null)
            CookieAttributes.merge(_.attributes, attrs_opt.?)
        else
            _.attributes;

        const is_expired = merged.expires_days != null && merged.expires_days.? < 0.0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                if (is_expired) {
                    _.allocator.free(_.entries.items[i].name);
                    _.allocator.free(_.entries.items[i].value);
                    * = _.entries.orderedRemove(i);
                    return serialized;
                }
                const new_val = try _.allocator.dupe(u8, value);
                _.allocator.free(_.entries.items[i].value);
                _.entries.items[i].value = new_val;
                return serialized;
            }
            i += 1;
        }
        if (!is_expired) {
            const name_dup = try _.allocator.dupe(u8, name);
            errdefer _.allocator.free(name_dup);
            const val_dup = try _.allocator.dupe(u8, value);
            errdefer _.allocator.free(val_dup);
            try _.entries.append(_.allocator, CookieEntry { name: name_dup, value: val_dup });
        }
        return serialized;
    }

    /// Set a cookie using `now_ms = 0` (or pass `setAt` for explicit timestamp).
    pub fn set(*_, name: []const u8, value: []const u8, attrs_opt: CookieAttributes?) -> ![]u8 {
        return try _.setAt(name, value, attrs_opt, 0);
    }

    /// Remove a cookie (mirrors `set(name, '', assign({}, attributes, { expires: -1 }))`).
    pub fn remove(*_, name: []const u8, attrs_opt: CookieAttributes?) -> ![]u8 {
        let rm_attrs = if (attrs_opt != null) attrs_opt.? else CookieAttributes.empty();
        rm_attrs.expires_days = -1.0;
        return try _.setAt(name, "", rm_attrs, 0);
    }

    /// Build a `document.cookie`-style header string (`"a=1; b=2"`) from the current jar.
    pub fn toCookieHeader() -> ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) {
                try out.appendSlice(_.allocator, "; ");
            }
            const enc_name = try encodeCookieName(_.allocator, _.entries.items[i].name);
            defer _.allocator.free(enc_name);
            const enc_val = try _.converter.write(_.allocator, _.entries.items[i].value, _.entries.items[i].name);
            defer _.allocator.free(enc_val);
            try out.appendSlice(_.allocator, enc_name);
            try out.append(_.allocator, '=');
            try out.appendSlice(_.allocator, enc_val);
            i += 1;
        }
        return try out.toOwnedSlice(_.allocator);
    }

    /// Parse a `document.cookie` header string and return the decoded value for `name`, or `null`.
    /// Mirrors upstream `get(name)` including first-wins semantics and skipping malformed encodings.
    pub fn get(cookie_header: []const u8, name: []const u8) -> !([]u8)? {
        if (cookie_header.len == 0 || name.len == 0) {
            return null;
        }
        let pos: usize = 0;
        while (pos <= cookie_header.len) {
            let end: usize = pos;
            while (end < cookie_header.len) {
                if (cookie_header[end] == ';' && end + 1 < cookie_header.len && cookie_header[end + 1] == ' ') {
                    break;
                }
                end += 1;
            }
            const pair = cookie_header[pos..end];
            let eq_idx: usize = 0;
            while (eq_idx < pair.len && pair[eq_idx] != '=') {
                eq_idx += 1;
            }
            const raw_name = pair[0..eq_idx];
            const raw_val = if (eq_idx < pair.len) pair[(eq_idx + 1)..] else "";

            const decoded_name = decodeURIComponent(_.allocator, raw_name) catch null;
            if (decoded_name != null) {
                const dn = decoded_name.?;
                defer _.allocator.free(dn);
                if (std.mem.eql(u8, dn, name)) {
                    const decoded_val = _.converter.read(_.allocator, raw_val, dn) catch null;
                    if (decoded_val != null) {
                        return decoded_val.?;
                    }
                }
            }
            if (end >= cookie_header.len) {
                break;
            }
            pos = end + 2;
        }
        return null;
    }

    /// Read a cookie value directly from the in-memory jar.
    pub fn getFromJar(name: []const u8) -> ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Parse all cookies from a `document.cookie` header string (first-wins deduplication).
    /// Caller owns the returned slice and each entry's `name` and `value`.
    pub fn getAll(cookie_header: []const u8) -> ![]CookieEntry {
        let list = std.ArrayList(CookieEntry).empty;
        errdefer {
            let k: usize = 0;
            while (k < list.items.len) {
                _.allocator.free(list.items[k].name);
                _.allocator.free(list.items[k].value);
                k += 1;
            }
            list.deinit(_.allocator);
        }
        if (cookie_header.len == 0) {
            return try list.toOwnedSlice(_.allocator);
        }
        let pos: usize = 0;
        while (pos <= cookie_header.len) {
            let end: usize = pos;
            while (end < cookie_header.len) {
                if (cookie_header[end] == ';' && end + 1 < cookie_header.len && cookie_header[end + 1] == ' ') {
                    break;
                }
                end += 1;
            }
            const pair = cookie_header[pos..end];
            if (pair.len > 0) {
                let eq_idx: usize = 0;
                while (eq_idx < pair.len && pair[eq_idx] != '=') {
                    eq_idx += 1;
                }
                const raw_name = pair[0..eq_idx];
                const raw_val = if (eq_idx < pair.len) pair[(eq_idx + 1)..] else "";

                const decoded_name = decodeURIComponent(_.allocator, raw_name) catch null;
                if (decoded_name != null) {
                    const dn = decoded_name.?;
                    let exists = false;
                    let j: usize = 0;
                    while (j < list.items.len) {
                        if (std.mem.eql(u8, list.items[j].name, dn)) {
                            exists = true;
                            break;
                        }
                        j += 1;
                    }
                    if (!exists) {
                        const decoded_val = _.converter.read(_.allocator, raw_val, dn) catch null;
                        if (decoded_val != null) {
                            try list.append(_.allocator, CookieEntry {
                                name: dn,
                                value: decoded_val.?,
                            });
                        } else {
                            _.allocator.free(dn);
                        }
                    } else {
                        _.allocator.free(dn);
                    }
                }
            }
            if (end >= cookie_header.len) {
                break;
            }
            pos = end + 2;
        }
        return try list.toOwnedSlice(_.allocator);
    }
}

/// Free a slice of `CookieEntry` returned by `Cookies.getAll`.
pub fn freeCookieEntries(allocator: std.mem.Allocator, entries: []CookieEntry) {
    let i: usize = 0;
    while (i < entries.len) {
        allocator.free(entries[i].name);
        allocator.free(entries[i].value);
        i += 1;
    }
    allocator.free(entries);
}

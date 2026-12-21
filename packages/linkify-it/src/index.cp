// Source: npm/linkify-it@6.1.0 (markdown-it/linkify-it, MIT) | Upstream LOC: 537 -> CP LOC: 554 (103.2%)
const std = @import("std");
import { isAny, isCc, isP, isZ } from "../../uc.micro/src/index.cp";
import { isDigit, isAlpha, isHexDigit, eqIgnoreCase } from "cap:ascii";

pub const TLDS_2CH: []const u8 =
    "a:cdefgilmnoqrstuwxz|b:abdefghijmnorstvwyz|c:acdfghiklmnoruvwxyz|d:ejkmoz|e:cegrstu|f:ijkmor|g:abdefghilmnpqrstuwy|h:kmnrtu|i:delmnoqrst|j:emop|k:eghimnprwyz|l:abcikrstuvy|m:acdeghklmnopqrstuvwxyz|n:acefgilopruz|o:m|p:aefghklmnrstwy|q:a|r:eosuw|s:abcdeghijklmnortuvxyz|t:cdfghjklmnortvwz|u:agksyz|v:aceginu|w:fs|y:et|z:amw";
pub const TLDS_DEFAULT: []const u8 =
    "biz|com|edu|gov|net|org|pro|web|xxx|aero|asia|coop|info|museum|name|shop|рф";

pub struct LinkifyOptions {
    pub fuzzy_link: bool = false,
    pub fuzzy_email: bool = true,
    pub fuzzy_ip: bool = false,
    pub triple_dash: bool = false,
    pub url_auth: bool = false,
    pub max_length: usize = 10000,
}

pub struct Match {
    pub schema: []const u8,
    pub index: usize,
    pub last_index: usize,
    pub raw: []const u8,
    pub text: []const u8,
    pub url: []const u8,
    pub owned_url: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_url && _.url.len > 0) {
            unsafe { alloc.free(_.url); }
            _.owned_url = false;
            _.url = "";
        }
    }
}

pub enum SchemaKind { web, relative_proto, mailto, custom }

pub struct SchemaEntry {
    pub name: []const u8,
    pub kind: SchemaKind,
    pub enabled: bool = true,
    pub custom_validate: (fn([]const u8, usize) -> usize)? = null,
}

struct Utf8Char { cp: u21, len: usize }

fn decodeUtf8At(s: []const u8, pos: usize): Utf8Char {
    if (pos >= s.len) return Utf8Char { cp: 0, len: 0 };
    const b0 = s[pos];
    if (b0 < 0x80) return Utf8Char { cp: b0 as u21, len: 1 };
    const n = std.unicode.utf8ByteSequenceLength(b0) catch return Utf8Char { cp: b0 as u21, len: 1 };
    if (pos + n > s.len) return Utf8Char { cp: b0 as u21, len: 1 };
    const cp = std.unicode.utf8Decode(s[pos..(pos + n)]) catch return Utf8Char { cp: b0 as u21, len: 1 };
    return Utf8Char { cp: cp, len: n };
}

fn prevUtf8Char(s: []const u8, pos: usize): Utf8Char {
    let prev = pos - 1;
    while (prev > 0 && (s[prev] & 0xC0) == 0x80) prev -= 1;
    return decodeUtf8At(s, prev);
}

fn isZCc(cp: u21): bool { return isZ(cp) || isCc(cp); }
fn isZPCc(cp: u21): bool { return isZ(cp) || isP(cp) || isCc(cp); }
fn isTextSep(cp: u21): bool { return cp == '>' || cp == '<' || cp == 0xFF5C; }
fn isPseudoLetter(cp: u21): bool { return isAny(cp) && !isTextSep(cp) && !isZPCc(cp); }
fn isMailChar(c: u8): bool { return isAlpha(c) || isDigit(c) || std.mem.indexOfScalar(u8, "-!#$%&'*+/=?^_`{|}~", c) != null; }

pub fn scanIpv4(s: []const u8, start: usize): usize {
    let pos = start;
    for (part of 0..4) {
        if (part > 0) {
            if (pos >= s.len || s[pos] != '.') return 0;
            pos += 1;
        }
        if (pos >= s.len || !isDigit(s[pos])) return 0;
        let n: usize = 1;
        if (s[pos] != '0') {
            while (n < 3 && pos + n < s.len && isDigit(s[pos + n])) n += 1;
        }
        let val: u32 = 0;
        for (i of 0..n) val = val * 10 + (s[pos + i] - '0') as u32;
        if (val > 255) return 0;
        pos += n;
    }
    return pos - start;
}

pub fn scanIpv6Bracketed(s: []const u8, start: usize, mail_prefix: bool): usize {
    let pos = start;
    if (pos >= s.len || s[pos] != '[') return 0;
    pos += 1;
    if (mail_prefix) {
        if (pos + 5 > s.len || !eqIgnoreCase(s[pos..(pos + 5)], "IPv6:")) return 0;
        pos += 5;
    }
    let colons: usize = 0;
    while (pos < s.len && s[pos] != ']') {
        const c = s[pos];
        if (c == ':') { colons += 1; pos += 1; }
        else if (isHexDigit(c) || c == '.') { pos += 1; }
        else return 0;
    }
    if (pos >= s.len || s[pos] != ']' || colons < 2) return 0;
    return (pos + 1) - start;
}

fn scanAuth(s: []const u8, start: usize): usize {
    let pos = start;
    let chars: usize = 0;
    while (pos < s.len && chars < 50) {
        const ch = decodeUtf8At(s, pos);
        if (ch.cp == '@') return if (chars > 0) (pos + 1) - start else 0;
        if (isZCc(ch.cp) || ch.cp == '/' || ch.cp == '[' || ch.cp == ']' || ch.cp == '(' || ch.cp == ')') return 0;
        pos += ch.len;
        chars += 1;
    }
    return 0;
}

fn scanPort(s: []const u8, start: usize): usize {
    if (start >= s.len || s[start] != ':') return 0;
    let pos = start + 1;
    if (pos >= s.len || !isDigit(s[pos])) return 0;
    let val: u32 = 0;
    let digits: usize = 0;
    while (pos < s.len && isDigit(s[pos]) && digits < 5) {
        val = val * 10 + (s[pos] - '0') as u32;
        pos += 1;
        digits += 1;
    }
    if ((pos < s.len && isDigit(s[pos])) || val > 65535) return 0;
    return pos - start;
}

fn scanDomainLabel(s: []const u8, start: usize): usize {
    if (start + 4 < s.len && eqIgnoreCase(s[start..(start + 4)], "xn--")) {
        let pos = start + 4;
        let cnt: usize = 0;
        while (pos < s.len && cnt < 59 && (isAlpha(s[pos]) || isDigit(s[pos]) || s[pos] == '-')) {
            pos += 1;
            cnt += 1;
        }
        if (cnt > 0) return pos - start;
    }
    let pos = start;
    let count: usize = 0;
    while (pos < s.len && count < 63) {
        const ch = decodeUtf8At(s, pos);
        if (ch.cp == '-') {
            if (count == 0) break;
            pos += ch.len;
            count += 1;
        } else if (isPseudoLetter(ch.cp)) {
            pos += ch.len;
            count += 1;
        } else break;
    }
    while (pos > start && s[pos - 1] == '-') pos -= 1;
    return pos - start;
}

fn checkHostTerminator(s: []const u8, pos: usize, triple_dash: bool): bool {
    if (pos >= s.len) return true;
    const ch = decodeUtf8At(s, pos);
    if (!isTextSep(ch.cp) && !isZPCc(ch.cp)) return false;
    if (ch.cp == '_') return false;
    if (ch.cp == '-') {
        if (!triple_dash || pos + 2 >= s.len || s[pos + 1] != '-' || s[pos + 2] != '-') return false;
    }
    if (ch.cp == ':' && pos + 1 < s.len && isDigit(s[pos + 1])) return false;
    if (ch.cp == '.' && pos + 1 < s.len) {
        if (s[pos + 1] == '-' || !isZPCc(decodeUtf8At(s, pos + 1).cp)) return false;
    }
    return true;
}

fn scanDomainHost(s: []const u8, start: usize, min_dots: usize, max_dots: usize): struct { len: usize, last_label: []const u8 } {
    const first = scanDomainLabel(s, start);
    if (first == 0) return .{ len: 0, last_label: "" };
    let pos = start + first;
    let dots: usize = 0;
    let last_start = start;
    let last_end = pos;
    while (dots < max_dots && pos < s.len && s[pos] == '.') {
        const next_len = scanDomainLabel(s, pos + 1);
        if (next_len == 0) break;
        dots += 1;
        last_start = pos + 1;
        pos = last_start + next_len;
        last_end = pos;
    }
    if (dots < min_dots) return .{ len: 0, last_label: "" };
    return .{ len: pos - start, last_label: s[last_start..last_end] };
}

fn scanNestedPair(s: []const u8, start: usize, open: u8, close: u8, depth: usize): usize {
    if (depth == 0 || start >= s.len || s[start] != open) return 0;
    let pos = start + 1;
    let count: usize = 0;
    while (pos < s.len && count < 1000) {
        const ch = decodeUtf8At(s, pos);
        if (isZCc(ch.cp)) return 0;
        if (ch.cp == close) return (pos + 1) - start;
        if (ch.cp == open) {
            const inner = scanNestedPair(s, pos, open, close, depth - 1);
            if (inner == 0) return 0;
            pos += inner;
        } else {
            pos += ch.len;
        }
        count += 1;
    }
    return 0;
}

fn scanPath(s: []const u8, start: usize, max_len: usize, triple_dash: bool): usize {
    if (start >= s.len || (s[start] != '/' && s[start] != '?' && s[start] != '#')) return 0;
    let pos = start + 1;
    const limit = @min(s.len, start + max_len);
    while (pos < limit) {
        const c = s[pos];
        if (c == '[' || c == '(' || c == '{') {
            const close: u8 = if (c == '[') ']' else if (c == '(') ')' else '}';
            const pair_len = scanNestedPair(s, pos, c, close, 4);
            if (pair_len > 0) { pos += pair_len; continue; }
            break;
        }
        if (c == '.' || c == ',' || c == ';' || c == '!' || c == '?') {
            if (pos + 1 >= limit || isZCc(decodeUtf8At(s, pos + 1).cp)) break;
            if ((c == '.' || c == '!' || c == '?') && s[pos + 1] == c) {
                let run = pos;
                while (run < limit && s[run] == c) run += 1;
                if (run >= limit || isZCc(decodeUtf8At(s, run).cp)) break;
            }
            pos += 1;
            continue;
        }
        if (c == '-') {
            if (triple_dash && pos + 2 < limit && s[pos + 1] == '-' && s[pos + 2] == '-' && (pos + 3 >= limit || s[pos + 3] != '-')) break;
            pos += 1;
            continue;
        }
        if (std.mem.indexOfScalar(u8, "\\/:%@#&=_~*", c) != null) { pos += 1; continue; }
        const ch = decodeUtf8At(s, pos);
        if (isZPCc(ch.cp) || isTextSep(ch.cp)) break;
        pos += ch.len;
    }
    return if (pos == start + 1 && s[start] != '/') 0 else pos - start;
}

fn scanMailName(s: []const u8, start: usize): usize {
    if (start >= s.len || !isMailChar(s[start])) return 0;
    let pos = start + 1;
    let len: usize = 1;
    while (pos < s.len && len < 64) {
        if (isMailChar(s[pos]) || (s[pos] == '.' && pos + 1 < s.len && isMailChar(s[pos + 1]))) {
            pos += 1;
            len += 1;
        } else break;
    }
    return pos - start;
}

pub fn unpackDefaultTlds(alloc: std.mem.Allocator): [][]u8! {
    let list: std.ArrayList([]u8) = .empty;
    errdefer {
        for (i of 0..list.items.len) unsafe { alloc.free(list.items[i]); }
        list.deinit(alloc);
    }
    let it = std.mem.splitScalar(u8, TLDS_DEFAULT, '|');
    while (tok := it.next()) {
        if (tok.len > 0) try list.append(alloc, try unsafe { alloc.dupe(u8, tok) });
    }
    let it2 = std.mem.splitScalar(u8, TLDS_2CH, '|');
    while (item := it2.next()) {
        if (sep := std.mem.indexOfScalar(u8, item, ':')) {
            const prefix = item[0..sep];
            const suffixes = item[(sep + 1)..];
            for (i of 0..suffixes.len) {
                try list.append(alloc, try std.fmt.allocPrint(alloc, "{s}{c}", .{ prefix, suffixes[i] }));
            }
        }
    }
    return list.toOwnedSlice(alloc);
}

pub struct LinkifyIt {
    pub alloc: std.mem.Allocator,
    pub opts: LinkifyOptions,
    pub tld_list: std.ArrayList([]u8),
    pub schemas: std.ArrayList(SchemaEntry),

    pub static fn init(alloc: std.mem.Allocator, opts: LinkifyOptions): LinkifyIt! {
        let self = LinkifyIt { alloc: alloc, opts: opts, tld_list: .empty, schemas: .empty };
        errdefer self.deinit();
        const defaults = try unpackDefaultTlds(alloc);
        defer { unsafe { alloc.free(defaults); } }
        for (i of 0..defaults.len) try self.tld_list.append(alloc, defaults[i]);
        try self.schemas.append(alloc, SchemaEntry { name: "http:", kind: .web });
        try self.schemas.append(alloc, SchemaEntry { name: "https:", kind: .web });
        try self.schemas.append(alloc, SchemaEntry { name: "ftp:", kind: .web });
        try self.schemas.append(alloc, SchemaEntry { name: "//", kind: .relative_proto });
        try self.schemas.append(alloc, SchemaEntry { name: "mailto:", kind: .mailto });
        return self;
    }

    pub fn deinit(*_) {
        for (i of 0.._.tld_list.items.len) unsafe { _.alloc.free(_.tld_list.items[i]); }
        _.tld_list.deinit(_.alloc);
        _.schemas.deinit(_.alloc);
    }

    pub fn set(*_, opts: LinkifyOptions) { _.opts = opts; }

    pub fn tlds(*_, list: []const []const u8, keep_old: bool): void! {
        if (!keep_old) {
            for (i of 0.._.tld_list.items.len) unsafe { _.alloc.free(_.tld_list.items[i]); }
            _.tld_list.clearRetainingCapacity();
        }
        for (i of 0..list.len) try _.tld_list.append(_.alloc, try unsafe { _.alloc.dupe(u8, list[i]) });
    }

    pub fn add(*_, schema: []const u8, validator: (fn([]const u8, usize) -> usize)?): void! {
        for (i of 0.._.schemas.items.len) {
            if (eqIgnoreCase(_.schemas.items[i].name, schema)) {
                _.schemas.items[i].enabled = validator != null;
                if (validator != null) {
                    _.schemas.items[i].kind = .custom;
                    _.schemas.items[i].custom_validate = validator;
                }
                return;
            }
        }
        if (v := validator) {
            try _.schemas.append(_.alloc, SchemaEntry { name: schema, kind: .custom, enabled: true, custom_validate: v });
        }
    }

    pub fn disable(*_, schema: []const u8) {
        for (i of 0.._.schemas.items.len) {
            if (eqIgnoreCase(_.schemas.items[i].name, schema)) { _.schemas.items[i].enabled = false; return; }
        }
    }

    fn isKnownTld(label: []const u8): bool {
        if (label.len >= 5 && eqIgnoreCase(label[0..4], "xn--")) return true;
        for (i of 0.._.tld_list.items.len) {
            if (eqIgnoreCase(label, _.tld_list.items[i])) return true;
        }
        return false;
    }

    fn isSchemaEnabled(name: []const u8): bool {
        for (i of 0.._.schemas.items.len) {
            if (eqIgnoreCase(_.schemas.items[i].name, name)) return _.schemas.items[i].enabled;
        }
        return false;
    }

    fn validateWeb(text: []const u8, pos: usize): usize {
        if (pos + 2 > text.len || text[pos] != '/' || text[pos + 1] != '/') return 0;
        let cur = pos + 2;
        if (_.opts.url_auth) cur += scanAuth(text, cur);
        const ip6 = scanIpv6Bracketed(text, cur, false);
        if (ip6 > 0) cur += ip6 else {
            const dom = scanDomainHost(text, cur, 0, 10);
            if (dom.len == 0) return 0;
            cur += dom.len;
        }
        cur += scanPort(text, cur);
        if (!checkHostTerminator(text, cur, _.opts.triple_dash)) return 0;
        cur += scanPath(text, cur, _.opts.max_length, _.opts.triple_dash);
        return cur - pos;
    }

    fn validateRelativeProto(text: []const u8, pos: usize): usize {
        if (pos >= 3 && (text[pos - 3] == ':' || text[pos - 3] == '/')) return 0;
        let cur = pos;
        if (_.opts.url_auth) cur += scanAuth(text, cur);
        if (cur + 9 <= text.len && eqIgnoreCase(text[cur..(cur + 9)], "localhost")) {
            cur += 9;
        } else {
            const ip6 = scanIpv6Bracketed(text, cur, false);
            if (ip6 > 0) cur += ip6 else {
                const dom = scanDomainHost(text, cur, 1, 10);
                if (dom.len == 0) return 0;
                cur += dom.len;
            }
        }
        cur += scanPort(text, cur);
        if (!checkHostTerminator(text, cur, _.opts.triple_dash)) return 0;
        cur += scanPath(text, cur, _.opts.max_length, _.opts.triple_dash);
        return cur - pos;
    }

    fn validateMailto(text: []const u8, pos: usize): usize {
        const name_len = scanMailName(text, pos);
        if (name_len == 0) return 0;
        let cur = pos + name_len;
        if (cur >= text.len || text[cur] != '@') return 0;
        cur += 1;
        const ip6 = scanIpv6Bracketed(text, cur, true);
        if (ip6 > 0) cur += ip6 else {
            const dom = scanDomainHost(text, cur, 0, 4);
            if (dom.len == 0) return 0;
            cur += dom.len;
        }
        return if (checkHostTerminator(text, cur, _.opts.triple_dash)) cur - pos else 0;
    }

    pub fn testSchemaAt(text: []const u8, schema: []const u8, pos: usize): usize {
        const slice = text[0..@min(text.len, pos + _.opts.max_length)];
        for (i of 0.._.schemas.items.len) {
            const entry = _.schemas.items[i];
            if (!entry.enabled || !eqIgnoreCase(entry.name, schema)) continue;
            if (entry.kind == .web) return _.validateWeb(slice, pos);
            if (entry.kind == .relative_proto) return _.validateRelativeProto(slice, pos);
            if (entry.kind == .mailto) return _.validateMailto(slice, pos);
            if (cb := entry.custom_validate) return cb(slice, pos);
        }
        return 0;
    }

    fn matchSchemaAt(text: []const u8, pos: usize): struct { found: bool, schema: []const u8, end: usize } {
        if (pos > 0) {
            const ch = prevUtf8Char(text, pos);
            if (ch.cp == '_' || (!isTextSep(ch.cp) && !isZPCc(ch.cp))) return .{ found: false, schema: "", end: 0 };
        }
        for (i of 0.._.schemas.items.len) {
            const entry = _.schemas.items[i];
            if (!entry.enabled) continue;
            if (pos + entry.name.len <= text.len && eqIgnoreCase(text[pos..(pos + entry.name.len)], entry.name)) {
                const tail = _.testSchemaAt(text, entry.name, pos + entry.name.len);
                if (tail > 0) return .{ found: true, schema: entry.name, end: pos + entry.name.len + tail };
            }
        }
        return .{ found: false, schema: "", end: 0 };
    }

    fn matchFuzzyEmailAt(text: []const u8, pos: usize): usize {
        if (!_.opts.fuzzy_email || !_.isSchemaEnabled("mailto:")) return 0;
        if (pos > 0) {
            const ch = prevUtf8Char(text, pos);
            if (!isZCc(ch.cp) && !isTextSep(ch.cp) && ch.cp != '"' && ch.cp != '(') return 0;
        }
        const name_len = scanMailName(text, pos);
        if (name_len == 0) return 0;
        let cur = pos + name_len;
        if (cur >= text.len || text[cur] != '@') return 0;
        cur += 1;
        const ip6 = scanIpv6Bracketed(text, cur, true);
        if (ip6 > 0) cur += ip6 else {
            const dom = scanDomainHost(text, cur, 1, 4);
            if (dom.len == 0) return 0;
            cur += dom.len;
        }
        return if (checkHostTerminator(text, cur, _.opts.triple_dash)) cur - pos else 0;
    }

    fn matchFuzzyLinkAt(text: []const u8, pos: usize): usize {
        if (!_.opts.fuzzy_link || !_.isSchemaEnabled("http:")) return 0;
        if (pos > 0) {
            const ch = prevUtf8Char(text, pos);
            if (ch.cp == '.' || ch.cp == ':' || ch.cp == '/' || ch.cp == '\\' || ch.cp == '-' || ch.cp == '_' || ch.cp == '@') return 0;
            const seps: [9]u21 = ['$', '+', '<', '=', '>', '^', '`', '|', 0xFF5C];
            if (!isZPCc(ch.cp) && std.mem.indexOfScalar(u21, seps[0..], ch.cp) == null) return 0;
        }
        let cur = pos;
        let matched = false;
        if (_.opts.fuzzy_ip) {
            const ip4 = scanIpv4(text, cur);
            if (ip4 > 0 && checkHostTerminator(text, cur + ip4, _.opts.triple_dash)) { cur += ip4; matched = true; }
        }
        if (!matched) {
            const dom = scanDomainHost(text, cur, 1, 10);
            if (dom.len == 0 || !_.isKnownTld(dom.last_label)) return 0;
            cur += dom.len;
            if (!checkHostTerminator(text, cur, _.opts.triple_dash)) return 0;
        }
        cur += scanPath(text, cur, _.opts.max_length, _.opts.triple_dash);
        return cur - pos;
    }

    pub static fn normalize(alloc: std.mem.Allocator, m: *Match): void! {
        if (m.schema.len == 0) {
            m.url = try std.fmt.allocPrint(alloc, "http://{s}", .{m.raw});
            m.owned_url = true;
        } else if (eqIgnoreCase(m.schema, "mailto:") && (m.raw.len < 7 || !eqIgnoreCase(m.raw[0..7], "mailto:"))) {
            m.url = try std.fmt.allocPrint(alloc, "mailto:{s}", .{m.raw});
            m.owned_url = true;
        }
    }

    pub fn testText(text: []const u8): bool {
        let pos: usize = 0;
        while (pos < text.len) {
            if (_.matchSchemaAt(text, pos).found || _.matchFuzzyEmailAt(text, pos) > 0 || _.matchFuzzyLinkAt(text, pos) > 0) return true;
            const ch = decodeUtf8At(text, pos);
            pos += if (ch.len > 0) ch.len else 1;
        }
        return false;
    }

    pub fn matchAtStart(alloc: std.mem.Allocator, text: []const u8): (Match?)! {
        if (text.len == 0) return null;
        const sm = _.matchSchemaAt(text, 0);
        if (!sm.found) return null;
        let m = Match { schema: sm.schema, index: 0, last_index: sm.end, raw: text[0..sm.end], text: text[0..sm.end], url: text[0..sm.end] };
        try LinkifyIt.normalize(alloc, &m);
        return m;
    }

    pub fn matchText(alloc: std.mem.Allocator, text: []const u8): (([]Match)?)! {
        if (text.len == 0) return null;
        let results: std.ArrayList(Match) = .empty;
        errdefer {
            for (i of 0..results.items.len) results.items[i].deinit(alloc);
            results.deinit(alloc);
        }
        let pos: usize = 0;
        while (pos < text.len) {
            const sm = _.matchSchemaAt(text, pos);
            if (sm.found) {
                let m = Match { schema: sm.schema, index: pos, last_index: sm.end, raw: text[pos..sm.end], text: text[pos..sm.end], url: text[pos..sm.end] };
                try LinkifyIt.normalize(alloc, &m);
                try results.append(alloc, m);
                pos = sm.end;
                continue;
            }
            const em_len = _.matchFuzzyEmailAt(text, pos);
            const fl_len = _.matchFuzzyLinkAt(text, pos);
            if (em_len > 0 || fl_len > 0) {
                const use_email = em_len >= fl_len && em_len > 0;
                const end = pos + (if (use_email) em_len else fl_len);
                let m = Match { schema: if (use_email) "mailto:" else "", index: pos, last_index: end, raw: text[pos..end], text: text[pos..end], url: text[pos..end] };
                try LinkifyIt.normalize(alloc, &m);
                try results.append(alloc, m);
                pos = end;
                continue;
            }
            const ch = decodeUtf8At(text, pos);
            pos += if (ch.len > 0) ch.len else 1;
        }
        if (results.items.len == 0) { results.deinit(alloc); return null; }
        return try results.toOwnedSlice(alloc);
    }
}

pub fn linkifyit(alloc: std.mem.Allocator, opts: LinkifyOptions): LinkifyIt! {
    return LinkifyIt.init(alloc, opts);
}

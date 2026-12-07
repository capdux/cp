// Source: crates.io/psl-types@2.0.11 (https://github.com/addr-rs/psl-types, MIT/Apache-2.0) | Upstream LOC: 287 -> CP LOC: 271 (94.4%)
/// Lexicographical ordering result, mirroring `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}
/// Type of public suffix (`ICANN` vs `Private`).
pub enum Type {
    Icann,
    Private,
}
/// Returns true if two optional `Type` values are equal.
pub fn typeOptEq(a: Type?, b: Type?): bool {
    if (va := a) {
        if (vb := b) {
            return va == vb;
        }
        return false;
    }
    if (_vb := b) {
        return false;
    }
    return true;
}
/// Strips a single trailing `.` byte from `bytes`, if present.
pub fn stripDot(bytes: []const u8): []const u8 {
    if (bytes.len > 0 && bytes[bytes.len - 1] == '.') {
        return bytes[0..bytes.len - 1];
    }
    return bytes;
}
/// Returns true if `bytes` ends with `.`.
pub fn endsWithDot(bytes: []const u8): bool {
    return bytes.len > 0 && bytes[bytes.len - 1] == '.';
}
/// Byte-slice equality helper.
pub fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}
/// Lexicographical comparison of two byte slices.
pub fn bytesCmp(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) return Ordering.Less;
        if (a[i] > b[i]) return Ordering.Greater;
        i += 1;
    }
    if (a.len < b.len) return Ordering.Less;
    if (a.len > b.len) return Ordering.Greater;
    return Ordering.Equal;
}
/// FNV-1a 64-bit hash over a byte slice (used by `Suffix.hash` and `Domain.hash`).
pub fn fnv1aHash(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < bytes.len) {
        h = h ^ (bytes[i] as u64);
        h = h *% 1099511628211;
        i += 1;
    }
    return h;
}
/// Iterates over the `.`-separated labels of a domain name in reverse order,
/// matching Rust `name.rsplit(|x| *x == b'.')`.
pub struct ReverseLabelIter {
    pub data: []const u8;
    pub end: usize;
    pub done: bool = false;
    pub static fn init(name: []const u8): ReverseLabelIter {
        return ReverseLabelIter {
            data: name,
            end: name.len,
            done: false,
        };
    }
    pub fn next(*_): ([]const u8)? {
        if (_.done) return null;
        let idx: usize = _.end;
        while (idx > 0) {
            if (_.data[idx - 1] == '.') {
                const label = _.data[idx.._.end];
                _.end = idx - 1;
                return label;
            }
            idx -= 1;
        }
        const label = _.data[0.._.end];
        _.end = 0;
        _.done = true;
        return label;
    }
}
/// Information about a matched public suffix returned by `List.find`.
pub struct Info {
    pub len: usize = 0;
    pub typ: Type? = null;
    pub static fn init(len: usize, typ: Type?): Info {
        return Info { len: len, typ: typ };
    }
    pub fn eq(other: Info): bool {
        return _.len == other.len && typeOptEq(_.typ, other.typ);
    }
}
/// The suffix of a domain name.
///
/// Mirrors Rust `psl_types::Suffix<'a>`. Equality, ordering, and hashing ignore
/// any trailing `.` (FQDN marker), matching upstream semantics.
pub struct Suffix {
    pub bytes: []const u8;
    pub fqdn: bool = false;
    pub kind: Type? = null;
    pub static fn new(bytes: []const u8, typ_val: Type?): Suffix {
        return Suffix {
            bytes: bytes,
            fqdn: endsWithDot(bytes),
            kind: typ_val,
        };
    }
    pub fn asBytes(): []const u8 {
        return _.bytes;
    }
    pub fn isFqdn(): bool {
        return _.fqdn;
    }
    pub fn typ(): Type? {
        return _.kind;
    }
    pub fn trim(): Suffix {
        if (_.fqdn && _.bytes.len > 0) {
            return Suffix {
                bytes: _.bytes[0.._.bytes.len - 1],
                fqdn: false,
                kind: _.kind,
            };
        }
        return _;
    }
    pub fn isKnown(): bool {
        if (_k := _.kind) {
            return true;
        }
        return false;
    }
    pub fn eq(other: Suffix): bool {
        return bytesEq(_.trim().bytes, stripDot(other.bytes));
    }
    pub fn eqBytes(other: []const u8): bool {
        return bytesEq(_.trim().bytes, stripDot(other));
    }
    pub fn eqStr(other: string): bool {
        return bytesEq(_.trim().bytes, stripDot(other));
    }
    pub fn cmp(other: Suffix): Ordering {
        return bytesCmp(_.trim().bytes, stripDot(other.bytes));
    }
    pub fn hash(): u64 {
        return fnv1aHash(_.trim().bytes);
    }
}
/// A registrable domain name (e.g., `example.com` for `www.example.com`).
///
/// Mirrors Rust `psl_types::Domain<'a>`. Equality, ordering, and hashing ignore
/// any trailing `.` (FQDN marker), matching upstream semantics.
pub struct Domain {
    pub bytes: []const u8;
    pub pub_suffix: Suffix;
    pub static fn new(bytes: []const u8, suf: Suffix): Domain {
        return Domain {
            bytes: bytes,
            pub_suffix: suf,
        };
    }
    pub fn asBytes(): []const u8 {
        return _.bytes;
    }
    pub fn suffix(): Suffix {
        return _.pub_suffix;
    }
    pub fn trim(): Domain {
        if (_.pub_suffix.fqdn && _.bytes.len > 0) {
            return Domain {
                bytes: _.bytes[0.._.bytes.len - 1],
                pub_suffix: _.pub_suffix.trim(),
            };
        }
        return _;
    }
    pub fn eq(other: Domain): bool {
        return bytesEq(_.trim().bytes, stripDot(other.bytes));
    }
    pub fn eqBytes(other: []const u8): bool {
        return bytesEq(_.trim().bytes, stripDot(other));
    }
    pub fn eqStr(other: string): bool {
        return bytesEq(_.trim().bytes, stripDot(other));
    }
    pub fn cmp(other: Domain): Ordering {
        return bytesCmp(_.trim().bytes, stripDot(other.bytes));
    }
    pub fn hash(): u64 {
        return fnv1aHash(_.trim().bytes);
    }
}
/// A list of all public suffixes.
///
/// Implementors only need to provide `find(_, labels: *ReverseLabelIter): Info`;
/// `suffix` and `domain` are derived automatically with exact RFC/PSL semantics.
pub trait List {
    fn find(labels: *ReverseLabelIter): Info;
    fn suffix(name: []const u8): Suffix? {
        let labels = ReverseLabelIter.init(name);
        let fqdn = false;
        if (name.len > 0 && name[name.len - 1] == '.') {
            * = labels.next();
            fqdn = true;
        }
        const info = _.find(&labels);
        let len = info.len;
        if (fqdn) {
            len += 1;
        }
        if (len == 0 || len > name.len) {
            return null;
        }
        const offset = name.len - len;
        const bytes = name[offset..name.len];
        return Suffix {
            bytes: bytes,
            fqdn: fqdn,
            kind: info.typ,
        };
    }
    fn domain(name: []const u8): Domain? {
        const suf = _.suffix(name) ?? return null;
        const name_len = name.len;
        const suffix_len = suf.bytes.len;
        if (name_len < suffix_len + 2) {
            return null;
        }
        const offset = name_len - (1 + suffix_len);
        const subdomain = name[0..offset];
        let root_start: usize = 0;
        let idx: usize = subdomain.len;
        while (idx > 0) {
            if (subdomain[idx - 1] == '.') {
                root_start = idx;
                break;
            }
            idx -= 1;
        }
        const root_label_len = subdomain.len - root_start;
        const registrable_len = root_label_len + 1 + suffix_len;
        if (registrable_len > name_len) {
            return null;
        }
        const dom_offset = name_len - registrable_len;
        const bytes = name[dom_offset..name_len];
        return Domain {
            bytes: bytes,
            pub_suffix: suf,
        };
    }
}

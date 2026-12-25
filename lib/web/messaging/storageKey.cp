// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-storage-key | Synced: 2026-12-25
// Pure-CP Strict-RAII StorageKey primitives for browser storage and WebMessaging isolation.

import std from "std";
import { OwnedBytes } from "cap:col";
import { defaultPortForScheme, schemefulSite } from "cap:url";

pub const STORAGE_KEY_SERIALIZATION_PREFIX: []const u8 = "storage-key:v1;origin=";

pub err StorageKeyError {
    OutOfMemory,
    InvalidStorageKey,
}

/// Internal identity for one opaque-origin execution context.
/// Opaque origins serialize as `"null"`, so this hidden nonce prevents distinct
/// opaque realms from sharing storage or BroadcastChannel routing state.
pub struct OpaqueOriginNonce {
    pub value: u64 = 0,

    pub static fn new(value: u64): OpaqueOriginNonce {
        return OpaqueOriginNonce{ value: value };
    }

    pub fn get(): u64 {
        return _.value;
    }

    pub fn eql(other: OpaqueOriginNonce): bool {
        return _.value == other.value;
    }
}

/// Relationship between the current site and the top-level-site partition.
pub enum StoragePartitionRelation {
    FirstParty,
    ThirdParty,
    Unknown,

    pub static fn fromSites(current_site: []const u8, top_level_site: []const u8): StoragePartitionRelation {
        if (std.mem.eql(u8, current_site, top_level_site)) {
            return StoragePartitionRelation.FirstParty;
        }
        return StoragePartitionRelation.ThirdParty;
    }

    pub fn isThirdParty(): bool {
        return _ == StoragePartitionRelation.ThirdParty;
    }
}

/// Ancestor-chain bit indicating whether any ancestor frame is cross-site
/// with respect to the top-level site.
pub enum AncestorChainBit {
    SameSite,
    CrossSite,

    pub fn isCrossSite(): bool {
        return _ == AncestorChainBit.CrossSite;
    }
}

pub enum OriginKind {
    Tuple,
    Opaque,
}

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

fn eqIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn isTupleScheme(scheme: []const u8): bool {
    return eqIgnoreCaseAscii(scheme, "http")
        || eqIgnoreCaseAscii(scheme, "https")
        || eqIgnoreCaseAscii(scheme, "ws")
        || eqIgnoreCaseAscii(scheme, "wss")
        || eqIgnoreCaseAscii(scheme, "ftp");
}

fn isBlobInnerOriginScheme(scheme: []const u8): bool {
    return eqIgnoreCaseAscii(scheme, "http")
        || eqIgnoreCaseAscii(scheme, "https")
        || eqIgnoreCaseAscii(scheme, "file");
}

fn findColon(s: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == ':') return i;
    }
    return null;
}

fn parsePortNumber(s: []const u8): u16? {
    if (s.len == 0) return null;
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch < '0' || ch > '9') return null;
        acc = acc * 10 + u32(ch - '0');
        if (acc > 65535) return null;
    }
    return acc as u16;
}

fn parseU64Decimal(s: []const u8): u64? {
    if (s.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch < '0' || ch > '9') return null;
        const digit = u64(ch - '0');
        const mul = std.math.mul(u64, acc, 10) catch return null;
        acc = std.math.add(u64, mul, digit) catch return null;
    }
    return acc;
}

fn appendLowerAscii(dst: *OwnedBytes, src: []const u8): StorageKeyError!void {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst.appendByte(toLowerAscii(src[i])) catch return StorageKeyError.OutOfMemory;
    }
}

fn appendU64Decimal(dst: *OwnedBytes, value: u64): StorageKeyError!void {
    if (value == 0) {
        dst.appendByte('0') catch return StorageKeyError.OutOfMemory;
        return;
    }
    let digits: [24]u8 = undefined;
    let n: usize = 0;
    let v = value;
    while (v > 0) {
        digits[n] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        dst.appendByte(digits[n]) catch return StorageKeyError.OutOfMemory;
    }
}

fn findSubstring(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

fn extractOriginInto(dst: *OwnedBytes, url_str: []const u8): StorageKeyError!bool {
    const colon = findColon(url_str) ?? return false;
    if (colon == 0) return false;
    const scheme = url_str[0..colon];

    if (eqIgnoreCaseAscii(scheme, "blob")) {
        const inner = url_str[colon + 1 ..];
        const inner_colon = findColon(inner) ?? return false;
        const inner_scheme = inner[0..inner_colon];
        if (!isBlobInnerOriginScheme(inner_scheme)) {
            return false;
        }
        return extractOriginInto(dst, inner);
    }

    if (!isTupleScheme(scheme)) {
        return false;
    }

    if (colon + 2 >= url_str.len || url_str[colon + 1] != '/' || url_str[colon + 2] != '/') {
        return false;
    }
    const rest = url_str[colon + 3 ..];

    let auth_end: usize = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        const c = rest[i];
        if (c == '/' || c == '?' || c == '#') {
            auth_end = i;
            break;
        }
    }
    const authority = rest[0..auth_end];
    if (authority.len == 0) return false;

    // Strip userinfo (`user:pass@`)
    let host_port = authority;
    let last_at: usize? = null;
    i = 0;
    while (i < authority.len) : (i += 1) {
        if (authority[i] == '@') last_at = i;
    }
    if (at_idx := last_at) {
        host_port = authority[at_idx + 1 ..];
    }
    if (host_port.len == 0) return false;

    let host: []const u8 = host_port;
    let port_str: []const u8 = "";
    if (host_port[0] == '[') {
        let close_bracket: usize? = null;
        i = 1;
        while (i < host_port.len) : (i += 1) {
            if (host_port[i] == ']') {
                close_bracket = i;
                break;
            }
        }
        const cb = close_bracket ?? return false;
        host = host_port[0 .. cb + 1];
        if (cb + 1 < host_port.len) {
            if (host_port[cb + 1] != ':') return false;
            port_str = host_port[cb + 2 ..];
        }
    } else {
        let port_colon: usize? = null;
        i = 0;
        while (i < host_port.len) : (i += 1) {
            if (host_port[i] == ':') {
                port_colon = i;
                break;
            }
        }
        if (pc := port_colon) {
            host = host_port[0..pc];
            port_str = host_port[pc + 1 ..];
        }
    }
    if (host.len == 0) return false;

    let emit_port: u16? = null;
    if (port_str.len > 0) {
        const parsed_port = parsePortNumber(port_str) ?? return false;
        const def_port = defaultPortForScheme(scheme);
        if (def_port == null || def_port.? != parsed_port) {
            emit_port = parsed_port;
        }
    }

    appendLowerAscii(dst, scheme)?;
    dst.appendSlice("://") catch return StorageKeyError.OutOfMemory;
    appendLowerAscii(dst, host)?;
    if (p := emit_port) {
        dst.appendByte(':') catch return StorageKeyError.OutOfMemory;
        appendU64Decimal(dst, u64(p))?;
    }
    return true;
}

/// Compute the ASCII serialization of a URL's origin (`"scheme://host[:port]"` or `"null"`).
pub fn originAsciiSerialization(alloc: std.mem.Allocator, url_str: []const u8): StorageKeyError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const is_tuple = extractOriginInto(*out, url_str)?;
    if (!is_tuple) {
        out.clear();
        out.appendSlice("null") catch return StorageKeyError.OutOfMemory;
    }
    return out;
}

/// Return whether a URL has an opaque origin and therefore needs an internal nonce.
pub fn urlNeedsOpaqueNonce(url_str: []const u8): bool {
    const colon = findColon(url_str) ?? return true;
    if (colon == 0) return true;
    const scheme = url_str[0..colon];
    if (eqIgnoreCaseAscii(scheme, "blob")) {
        const inner = url_str[colon + 1 ..];
        const inner_colon = findColon(inner) ?? return true;
        const inner_scheme = inner[0..inner_colon];
        if (!isBlobInnerOriginScheme(inner_scheme)) return true;
        return urlNeedsOpaqueNonce(inner);
    }
    if (!isTupleScheme(scheme)) return true;
    if (colon + 2 >= url_str.len || url_str[colon + 1] != '/' || url_str[colon + 2] != '/') {
        return true;
    }
    const rest = url_str[colon + 3 ..];
    if (rest.len == 0 || rest[0] == '/' || rest[0] == '?' || rest[0] == '#') {
        return true;
    }
    return false;
}

/// Compute Moli's schemeful registrable site for storage partitioning.
/// Returns `"null"` for opaque / unparseable URLs.
pub fn siteForUrl(alloc: std.mem.Allocator, url_str: []const u8): StorageKeyError!OwnedBytes {
    let stack_buf: [512]u8 = undefined;
    if (site := schemefulSite(url_str, stack_buf[0..])) {
        return OwnedBytes.fromSlice(alloc, site) catch return StorageKeyError.OutOfMemory;
    }
    return OwnedBytes.fromSlice(alloc, "null") catch return StorageKeyError.OutOfMemory;
}

fn siteForSerializedOrigin(alloc: std.mem.Allocator, origin: []const u8): StorageKeyError!OwnedBytes {
    let stack_buf: [512]u8 = undefined;
    if (site := schemefulSite(origin, stack_buf[0..])) {
        return OwnedBytes.fromSlice(alloc, site) catch return StorageKeyError.OutOfMemory;
    }
    return OwnedBytes.fromSlice(alloc, origin) catch return StorageKeyError.OutOfMemory;
}

/// Web Origin representation supporting tuple origins and opaque origins.
pub struct WebOrigin {
    pub alloc: std.mem.Allocator,
    pub kind: OriginKind = OriginKind.Opaque,
    serialized: OwnedBytes,

    pub static fn opaqueOrigin(alloc: std.mem.Allocator): StorageKeyError!WebOrigin {
        let s = OwnedBytes.fromSlice(alloc, "null") catch return StorageKeyError.OutOfMemory;
        return WebOrigin{
            alloc: alloc,
            kind: OriginKind.Opaque,
            serialized: move s,
        };
    }

    pub static fn fromUrl(alloc: std.mem.Allocator, url_str: []const u8): StorageKeyError!WebOrigin {
        let out = OwnedBytes.init(alloc);
        const is_tuple = extractOriginInto(*out, url_str)?;
        if (is_tuple) {
            return WebOrigin{
                alloc: alloc,
                kind: OriginKind.Tuple,
                serialized: move out,
            };
        } else {
            out.clear();
            out.appendSlice("null") catch return StorageKeyError.OutOfMemory;
            return WebOrigin{
                alloc: alloc,
                kind: OriginKind.Opaque,
                serialized: move out,
            };
        }
    }

    pub static fn fromSerialized(alloc: std.mem.Allocator, origin_str: []const u8): StorageKeyError!WebOrigin {
        return WebOrigin.fromUrl(alloc, origin_str);
    }

    pub fn isOpaque(): bool {
        return _.kind == OriginKind.Opaque;
    }

    pub fn asciiSerialization(): []const u8 {
        return _.serialized.asSlice();
    }

    pub fn sameOrigin(other: WebOrigin): bool {
        if (_.kind != OriginKind.Tuple || other.kind != OriginKind.Tuple) {
            return false;
        }
        return std.mem.eql(u8, _.serialized.asSlice(), other.serialized.asSlice());
    }

    pub fn clone(alloc: std.mem.Allocator): StorageKeyError!WebOrigin {
        let copy = OwnedBytes.fromSlice(alloc, _.serialized.asSlice()) catch return StorageKeyError.OutOfMemory;
        return WebOrigin{
            alloc: alloc,
            kind: _.kind,
            serialized: move copy,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.serialized.deinit();
    }
}

/// Serialized schemeful site used for top-level-site storage partitioning.
pub struct SchemefulSite {
    serialized: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, serialized: []const u8): StorageKeyError!SchemefulSite {
        let s = OwnedBytes.fromSlice(alloc, serialized) catch return StorageKeyError.OutOfMemory;
        return SchemefulSite{ serialized: move s };
    }

    pub static fn fromUrl(alloc: std.mem.Allocator, url_str: []const u8): StorageKeyError!SchemefulSite {
        let s = siteForUrl(alloc, url_str)?;
        return SchemefulSite{ serialized: move s };
    }

    pub fn asStr(): []const u8 {
        return _.serialized.asSlice();
    }

    pub fn eql(other: SchemefulSite): bool {
        return std.mem.eql(u8, _.serialized.asSlice(), other.serialized.asSlice());
    }

    pub fn clone(alloc: std.mem.Allocator): StorageKeyError!SchemefulSite {
        return SchemefulSite.init(alloc, _.serialized.asSlice());
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.serialized.deinit();
    }
}

pub type TopLevelSite = SchemefulSite;
pub type MoliSite = SchemefulSite;

/// Storage and messaging isolation key used by browser APIs.
pub struct StorageKey {
    pub alloc: std.mem.Allocator,
    origin_buf: OwnedBytes,
    top_level_site_buf: OwnedBytes,
    opaque_nonce_val: OpaqueOriginNonce? = null,
    partition_relation_val: StoragePartitionRelation = StoragePartitionRelation.FirstParty,
    cross_site_ancestor: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        origin_str: []const u8,
        top_level_site: []const u8,
        opaque_nonce: OpaqueOriginNonce?,
        partition_relation: StoragePartitionRelation,
    ): StorageKeyError!StorageKey {
        let orig = OwnedBytes.fromSlice(alloc, origin_str) catch return StorageKeyError.OutOfMemory;
        let site = OwnedBytes.fromSlice(alloc, top_level_site) catch return StorageKeyError.OutOfMemory;
        const cross_site = partition_relation.isThirdParty();
        return StorageKey{
            alloc: alloc,
            origin_buf: move orig,
            top_level_site_buf: move site,
            opaque_nonce_val: opaque_nonce,
            partition_relation_val: partition_relation,
            cross_site_ancestor: cross_site,
        };
    }

    pub static fn firstPartyFromUrl(
        alloc: std.mem.Allocator,
        url_str: []const u8,
        opaque_nonce: OpaqueOriginNonce?,
    ): StorageKeyError!StorageKey {
        let top_site = siteForUrl(alloc, url_str)?;
        return StorageKey.fromUrlAndTopLevelSite(alloc, url_str, top_site.asSlice(), opaque_nonce);
    }

    pub static fn fromUrlAndTopLevelSite(
        alloc: std.mem.Allocator,
        url_str: []const u8,
        top_level_site: []const u8,
        opaque_nonce: OpaqueOriginNonce?,
    ): StorageKeyError!StorageKey {
        let origin_val = originAsciiSerialization(alloc, url_str)?;
        let current_site = siteForUrl(alloc, url_str)?;
        const relation = StoragePartitionRelation.fromSites(current_site.asSlice(), top_level_site);
        return StorageKey.init(alloc, origin_val.asSlice(), top_level_site, opaque_nonce, relation);
    }

    pub static fn opaqueWithNonce(
        alloc: std.mem.Allocator,
        nonce: OpaqueOriginNonce,
    ): StorageKeyError!StorageKey {
        return StorageKey.init(alloc, "null", "null", nonce, StoragePartitionRelation.Unknown);
    }

    pub fn origin(): []const u8 {
        return _.origin_buf.asSlice();
    }

    pub fn topLevelSite(): []const u8 {
        return _.top_level_site_buf.asSlice();
    }

    pub fn opaqueNonce(): OpaqueOriginNonce? {
        return _.opaque_nonce_val;
    }

    pub fn partitionRelation(): StoragePartitionRelation {
        return _.partition_relation_val;
    }

    pub fn ancestorChainBit(): AncestorChainBit {
        if (_.cross_site_ancestor) return AncestorChainBit.CrossSite;
        return AncestorChainBit.SameSite;
    }

    pub fn isThirdPartyPartitioned(): bool {
        return _.partition_relation_val.isThirdParty();
    }

    pub fn hasCrossSiteAncestor(): bool {
        return _.cross_site_ancestor;
    }

    pub fn isOpaque(): bool {
        return _.opaque_nonce_val != null || std.mem.eql(u8, _.origin_buf.asSlice(), "null");
    }

    pub fn setCrossSiteAncestor(*_) {
        _.cross_site_ancestor = true;
    }

    pub fn withCrossSiteAncestor(alloc: std.mem.Allocator): StorageKeyError!StorageKey {
        let copy = _.clone(alloc)?;
        copy.cross_site_ancestor = true;
        return copy;
    }

    pub fn clone(alloc: std.mem.Allocator): StorageKeyError!StorageKey {
        let copy = StorageKey.init(
            alloc,
            _.origin_buf.asSlice(),
            _.top_level_site_buf.asSlice(),
            _.opaque_nonce_val,
            _.partition_relation_val,
        )?;
        copy.cross_site_ancestor = _.cross_site_ancestor;
        return copy;
    }

    pub fn eql(other: StorageKey): bool {
        if (!std.mem.eql(u8, _.origin_buf.asSlice(), other.origin_buf.asSlice())) return false;
        if (!std.mem.eql(u8, _.top_level_site_buf.asSlice(), other.top_level_site_buf.asSlice())) return false;
        if (_.partition_relation_val != other.partition_relation_val) return false;
        if (_.cross_site_ancestor != other.cross_site_ancestor) return false;
        if (a := _.opaque_nonce_val) {
            if (b := other.opaque_nonce_val) {
                return a.value == b.value;
            }
            return false;
        }
        return other.opaque_nonce_val == null;
    }

    pub fn isSameOrigin(other: StorageKey): bool {
        if (_.isOpaque() || other.isOpaque()) return false;
        return std.mem.eql(u8, _.origin_buf.asSlice(), other.origin_buf.asSlice());
    }

    pub fn serializedStorageKey(alloc: std.mem.Allocator): StorageKeyError!OwnedBytes {
        let out = storageKeyForOriginAndTopLevelSite(alloc, _.origin(), _.topLevelSite())?;
        if (_.cross_site_ancestor && !_.partition_relation_val.isThirdParty()) {
            out.appendSlice(";cross-site-ancestor=1") catch return StorageKeyError.OutOfMemory;
        }
        if (nonce := _.opaque_nonce_val) {
            out.appendSlice(";opaque-nonce=") catch return StorageKeyError.OutOfMemory;
            appendU64Decimal(*out, nonce.get())?;
        }
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.origin_buf.deinit();
        _.top_level_site_buf.deinit();
    }
}

pub type MoliStorageKey = StorageKey;

/// Return the internal storage key for a non-opaque origin/top-level-site pair.
pub fn storageKeyForOriginAndTopLevelSite(
    alloc: std.mem.Allocator,
    origin: []const u8,
    top_level_site: []const u8,
): StorageKeyError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(STORAGE_KEY_SERIALIZATION_PREFIX) catch return StorageKeyError.OutOfMemory;
    out.appendSlice(origin) catch return StorageKeyError.OutOfMemory;
    out.appendSlice(";top-level-site=") catch return StorageKeyError.OutOfMemory;
    out.appendSlice(top_level_site) catch return StorageKeyError.OutOfMemory;
    return out;
}

/// Return the prefix shared by all serialized storage keys for an origin.
pub fn storageKeyPrefixForOrigin(alloc: std.mem.Allocator, origin: []const u8): StorageKeyError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(STORAGE_KEY_SERIALIZATION_PREFIX) catch return StorageKeyError.OutOfMemory;
    out.appendSlice(origin) catch return StorageKeyError.OutOfMemory;
    out.appendSlice(";top-level-site=") catch return StorageKeyError.OutOfMemory;
    return out;
}

/// Return the internal storage key for a non-opaque third-party partition.
pub fn partitionedStorageKey(
    alloc: std.mem.Allocator,
    origin: []const u8,
    top_level_site: []const u8,
): StorageKeyError!OwnedBytes {
    return storageKeyForOriginAndTopLevelSite(alloc, origin, top_level_site);
}

/// Return whether a serialized storage key publicly represents an opaque origin.
pub fn serializedStorageKeyHasOpaqueOrigin(storage_key: []const u8): bool {
    if (std.mem.eql(u8, storage_key, "null")) return true;
    if (!std.mem.startsWith(u8, storage_key, STORAGE_KEY_SERIALIZATION_PREFIX)) return false;
    const rest = storage_key[STORAGE_KEY_SERIALIZATION_PREFIX.len..];
    return std.mem.eql(u8, rest, "null") || std.mem.startsWith(u8, rest, "null;");
}

/// Parse Moli's canonical serialized storage-key shape.
pub fn deserializeSerializedStorageKey(
    alloc: std.mem.Allocator,
    value: []const u8,
): StorageKeyError!(StorageKey?) {
    if (!std.mem.startsWith(u8, value, STORAGE_KEY_SERIALIZATION_PREFIX)) {
        return null;
    }
    const rest = value[STORAGE_KEY_SERIALIZATION_PREFIX.len..];
    const sep = ";top-level-site=";
    const sep_idx = findSubstring(rest, sep) ?? return null;
    const origin = rest[0..sep_idx];
    const after_site_key = rest[sep_idx + sep.len ..];

    // Split `;`-delimited components after `;top-level-site=`
    let pos: usize = 0;
    let first_semi: usize = after_site_key.len;
    while (pos < after_site_key.len) : (pos += 1) {
        if (after_site_key[pos] == ';') {
            first_semi = pos;
            break;
        }
    }
    const top_level_site = after_site_key[0..first_semi];
    let tail = if (first_semi < after_site_key.len) after_site_key[first_semi + 1 ..] else "";

    let cross_site_ancestor = false;
    let opaque_nonce: OpaqueOriginNonce? = null;

    if (tail.len > 0) {
        let next_semi: usize = tail.len;
        let k: usize = 0;
        while (k < tail.len) : (k += 1) {
            if (tail[k] == ';') {
                next_semi = k;
                break;
            }
        }
        const comp1 = tail[0..next_semi];
        if (std.mem.eql(u8, comp1, "cross-site-ancestor=1")) {
            cross_site_ancestor = true;
            tail = if (next_semi < tail.len) tail[next_semi + 1 ..] else "";
        }
    }

    if (tail.len > 0) {
        // Must be the final `opaque-nonce=<u64>` component with no trailing `;`
        let k: usize = 0;
        while (k < tail.len) : (k += 1) {
            if (tail[k] == ';') return null;
        }
        const nonce_prefix = "opaque-nonce=";
        if (!std.mem.startsWith(u8, tail, nonce_prefix)) return null;
        const nonce_str = tail[nonce_prefix.len..];
        const parsed_nonce = parseU64Decimal(nonce_str) ?? return null;
        opaque_nonce = OpaqueOriginNonce.new(parsed_nonce);
    }

    let orig_site = siteForSerializedOrigin(alloc, origin)?;
    const relation = StoragePartitionRelation.fromSites(orig_site.asSlice(), top_level_site);
    let key = StorageKey.init(alloc, origin, top_level_site, opaque_nonce, relation)?;
    if (cross_site_ancestor) {
        key.setCrossSiteAncestor();
    }
    return key;
}

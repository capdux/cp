// Core types, errors, options, headers, locations, metrics, and collection helpers for gix-odb (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { exists as fsExists, isDirectory as fsIsDirectory, mkdir as fsMkdir, remove as fsRemove, rmdir as fsRmdir } from "cap:fs";

/// Ordering result for byte and OID comparisons (mirrors `gix_hash::Ordering`).
pub enum Ordering { Less, Equal, Greater }

/// Hash algorithm kind supported by Git object databases (mirrors `gix_hash::Kind`).
pub enum HashKind {
    Sha1,
    Sha256,

    pub fn lenInBytes(): usize { return if (_ == HashKind.Sha1) 20 else 32; }
    pub fn lenInHex(): usize { return if (_ == HashKind.Sha1) 40 else 64; }
}

/// Minimum hex prefix length for abbreviated object IDs.
pub const PREFIX_MIN_HEX_LEN: usize = 4;

fn nibbleFromHex(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

const HEX_DIGITS: []const u8 = "0123456789abcdef";

/// Result of decoding an `ObjectId` from hex text.
pub struct DecodeObjectIdResult {
    pub ok: bool,
    pub value: ObjectId,

    pub static fn success(v: ObjectId): DecodeObjectIdResult { return DecodeObjectIdResult{ ok: true, value: v }; }
    pub static fn failure(): DecodeObjectIdResult { return DecodeObjectIdResult{ ok: false, value: ObjectId.nullSha1() }; }
}

/// Owned Git object hash digest (SHA-1 20 bytes or SHA-256 32 bytes; mirrors `gix_hash::ObjectId`).
pub struct ObjectId {
    pub kind_val: HashKind,
    pub buf: [32]u8,

    pub static fn nullSha1(): ObjectId { return ObjectId{ kind_val: HashKind.Sha1, buf: @splat(0) }; }
    pub static fn nullSha256(): ObjectId { return ObjectId{ kind_val: HashKind.Sha256, buf: @splat(0) }; }
    pub static fn nullId(hash_kind: HashKind): ObjectId { return ObjectId{ kind_val: hash_kind, buf: @splat(0) }; }

    pub static fn tryFromBytes(raw: []const u8): ObjectId? {
        if (raw.len != 20 && raw.len != 32) return null;
        let out = ObjectId{ kind_val: if (raw.len == 20) HashKind.Sha1 else HashKind.Sha256, buf: @splat(0) };
        let i: usize = 0;
        while (i < raw.len) { out.buf[i] = raw[i]; i += 1; }
        return out;
    }

    pub static fn fromHex(hex: []const u8): DecodeObjectIdResult {
        if (hex.len != 40 && hex.len != 64) return DecodeObjectIdResult.failure();
        let out = ObjectId{ kind_val: if (hex.len == 40) HashKind.Sha1 else HashKind.Sha256, buf: @splat(0) };
        let i: usize = 0;
        while (i < hex.len / 2) {
            const hi = nibbleFromHex(hex[i * 2]) ?? return DecodeObjectIdResult.failure();
            const lo = nibbleFromHex(hex[i * 2 + 1]) ?? return DecodeObjectIdResult.failure();
            out.buf[i] = (hi << 4) | lo;
            i += 1;
        }
        return DecodeObjectIdResult.success(out);
    }

    pub fn kind(): HashKind { return _.kind_val; }
    pub fn asSlice(): []const u8 { return _.buf[0.._.kind_val.lenInBytes()]; }
    pub fn firstByte(): u8 { return _.buf[0]; }

    pub fn hexToBuf(dst: []u8): []u8 {
        const n = _.kind_val.lenInBytes();
        const out_len = n * 2;
        if (dst.len < out_len) return dst[0..0];
        let i: usize = 0;
        while (i < n) {
            const b = _.buf[i];
            dst[i * 2] = HEX_DIGITS[@as(usize, b >> 4)];
            dst[i * 2 + 1] = HEX_DIGITS[@as(usize, b & 0x0f)];
            i += 1;
        }
        return dst[0..out_len];
    }

    pub fn eql(other: ObjectId): bool {
        if (_.kind_val != other.kind_val) return false;
        return std.mem.eql(u8, _.asSlice(), other.asSlice());
    }

    pub fn cmp(other: ObjectId): Ordering {
        const a = _.asSlice();
        const b = other.asSlice();
        const n = if (a.len < b.len) a.len else b.len;
        let i: usize = 0;
        while (i < n) {
            if (a[i] < b[i]) return Ordering.Less;
            if (a[i] > b[i]) return Ordering.Greater;
            i += 1;
        }
        if (a.len < b.len) return Ordering.Less;
        if (a.len > b.len) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// Result of constructing a `Prefix`.
pub struct PrefixResult {
    pub ok: bool,
    pub value: Prefix,

    pub static fn success(v: Prefix): PrefixResult { return PrefixResult{ ok: true, value: v }; }
    pub static fn failure(): PrefixResult { return PrefixResult{ ok: false, value: Prefix.fromObjectId(ObjectId.nullSha1()) }; }
}

/// Abbreviated object ID prefix for disambiguation (mirrors `gix_hash::Prefix`).
pub struct Prefix {
    pub id_bytes: ObjectId,
    pub hex_len: usize,

    pub static fn new(id: ObjectId, hex_len: usize): PrefixResult {
        const max_len = id.kind().lenInHex();
        if (hex_len < PREFIX_MIN_HEX_LEN || hex_len > max_len) return PrefixResult.failure();
        let masked = ObjectId.nullId(id.kind());
        const full_bytes = hex_len / 2;
        let i: usize = 0;
        while (i < full_bytes) { masked.buf[i] = id.buf[i]; i += 1; }
        if ((hex_len & 1) == 1) { masked.buf[full_bytes] = id.buf[full_bytes] & 0xf0; }
        return PrefixResult.success(Prefix{ id_bytes: masked, hex_len: hex_len });
    }

    pub static fn fromObjectId(id: ObjectId): Prefix {
        return Prefix{ id_bytes: id, hex_len: id.kind().lenInHex() };
    }

    pub static fn fromHex(hex: []const u8): PrefixResult {
        if (hex.len < PREFIX_MIN_HEX_LEN || hex.len > 64) return PrefixResult.failure();
        const hk = if (hex.len <= 40) HashKind.Sha1 else HashKind.Sha256;
        let masked = ObjectId.nullId(hk);
        let i: usize = 0;
        while (i < hex.len) {
            const nib = nibbleFromHex(hex[i]) ?? return PrefixResult.failure();
            if ((i & 1) == 0) { masked.buf[i / 2] = nib << 4; }
            else { masked.buf[i / 2] |= nib; }
            i += 1;
        }
        return PrefixResult.success(Prefix{ id_bytes: masked, hex_len: hex.len });
    }

    pub fn asObjectId(): ObjectId { return _.id_bytes; }
    pub fn hexLen(): usize { return _.hex_len; }

    pub fn hexToBuf(dst: []u8): []u8 {
        if (dst.len < _.hex_len) return dst[0..0];
        let full_buf: [64]u8 = @splat(0);
        const full = _.id_bytes.hexToBuf(full_buf[0..64]);
        let i: usize = 0;
        while (i < _.hex_len) { dst[i] = full[i]; i += 1; }
        return dst[0.._.hex_len];
    }

    pub fn cmpObjectId(candidate: ObjectId): Ordering {
        const full_bytes = _.hex_len / 2;
        let i: usize = 0;
        while (i < full_bytes) {
            if (_.id_bytes.buf[i] < candidate.buf[i]) return Ordering.Less;
            if (_.id_bytes.buf[i] > candidate.buf[i]) return Ordering.Greater;
            i += 1;
        }
        if ((_.hex_len & 1) == 1) {
            const p_nib = _.id_bytes.buf[full_bytes] & 0xf0;
            const c_nib = candidate.buf[full_bytes] & 0xf0;
            if (p_nib < c_nib) return Ordering.Less;
            if (p_nib > c_nib) return Ordering.Greater;
        }
        return Ordering.Equal;
    }
}

/// Incremental SHA-1 / SHA-256 Git object hasher (mirrors `gix_hash::Hasher`).
pub struct Hasher {
    pub kind_val: HashKind,
    pub sha1: std.crypto.hash.Sha1,
    pub sha256: std.crypto.hash.sha2.Sha256,

    pub static fn init(kind_val: HashKind): Hasher {
        return Hasher{
            kind_val: kind_val,
            sha1: std.crypto.hash.Sha1.init(.{}),
            sha256: std.crypto.hash.sha2.Sha256.init(.{}),
        };
    }

    pub fn update(*_, data: []const u8) {
        if (_.kind_val == HashKind.Sha1) { _.sha1.update(data); }
        else { _.sha256.update(data); }
    }

    pub fn tryFinalize(*_): ObjectId {
        let out = ObjectId.nullId(_.kind_val);
        if (_.kind_val == HashKind.Sha1) {
            let digest: [20]u8 = @splat(0);
            _.sha1.final(&digest);
            let i: usize = 0;
            while (i < 20) { out.buf[i] = digest[i]; i += 1; }
        } else {
            let digest: [32]u8 = @splat(0);
            _.sha256.final(&digest);
            let i: usize = 0;
            while (i < 32) { out.buf[i] = digest[i]; i += 1; }
        }
        return out;
    }
}

/// Create a new incremental `Hasher` for `kind_val`.
pub fn hasher(kind_val: HashKind): Hasher {
    return Hasher.init(kind_val);
}

/// The four fundamental Git object types (mirrors `gix_object::Kind`).
pub enum ObjectKind {
    Tree,
    Blob,
    Commit,
    Tag,

    pub fn asBytes(): []const u8 {
        if (_ == ObjectKind.Tree) return "tree";
        if (_ == ObjectKind.Blob) return "blob";
        if (_ == ObjectKind.Commit) return "commit";
        return "tag";
    }

    pub static fn fromBytes(s: []const u8): ObjectKind? {
        if (std.mem.eql(u8, s, "tree")) return ObjectKind.Tree;
        if (std.mem.eql(u8, s, "blob")) return ObjectKind.Blob;
        if (std.mem.eql(u8, s, "commit")) return ObjectKind.Commit;
        if (std.mem.eql(u8, s, "tag")) return ObjectKind.Tag;
        return null;
    }

    pub fn isTree(): bool { return _ == ObjectKind.Tree; }
    pub fn isBlob(): bool { return _ == ObjectKind.Blob; }
    pub fn isCommit(): bool { return _ == ObjectKind.Commit; }
    pub fn isTag(): bool { return _ == ObjectKind.Tag; }
}

/// Stack buffer for a formatted Git loose object header (`"<kind> <size>\0"`).
pub struct LooseHeaderBuf {
    pub buf: [32]u8,
    pub len: usize,

    pub static fn empty(): LooseHeaderBuf {
        return LooseHeaderBuf{ buf: @splat(0), len: 0 };
    }

    pub fn asSlice(): []const u8 {
        return _.buf[0.._.len];
    }
}

/// Decoded loose object header (`kind`, `size`, and total header byte length including NUL).
pub struct DecodedLooseHeader {
    pub ok: bool,
    pub kind: ObjectKind,
    pub size: u64,
    pub header_len: usize,

    pub static fn success(kind: ObjectKind, size: u64, header_len: usize): DecodedLooseHeader {
        return DecodedLooseHeader{ ok: true, kind: kind, size: size, header_len: header_len };
    }

    pub static fn failure(): DecodedLooseHeader {
        return DecodedLooseHeader{ ok: false, kind: ObjectKind.Blob, size: 0, header_len: 0 };
    }
}

/// Encode a Git loose object header `"<kind> <size>\0"`.
pub fn encodeLooseHeader(kind: ObjectKind, size: u64): LooseHeaderBuf {
    let out = LooseHeaderBuf.empty();
    const k = kind.asBytes();
    let pos: usize = 0;
    while (pos < k.len) {
        out.buf[pos] = k[pos];
        pos += 1;
    }
    out.buf[pos] = ' ';
    pos += 1;
    let digits: [24]u8 = @splat(0);
    let dlen: usize = 0;
    if (size == 0) {
        digits[0] = '0';
        dlen = 1;
    } else {
        let v = size;
        while (v > 0) {
            digits[dlen] = @as(u8, @truncate('0' + (v % 10)));
            v /= 10;
            dlen += 1;
        }
    }
    let j: usize = dlen;
    while (j > 0) {
        j -= 1;
        out.buf[pos] = digits[j];
        pos += 1;
    }
    out.buf[pos] = 0;
    pos += 1;
    out.len = pos;
    return out;
}

/// Decode a Git loose object header `"<kind> <size>\0"` from `raw`.
pub fn decodeLooseHeader(raw: []const u8): DecodedLooseHeader {
    const sp = std.mem.indexOfScalar(u8, raw, ' ') ?? return DecodedLooseHeader.failure();
    const nul = std.mem.indexOfScalar(u8, raw, 0) ?? return DecodedLooseHeader.failure();
    if (nul <= sp + 1) return DecodedLooseHeader.failure();
    const kind_opt = ObjectKind.fromBytes(raw[0..sp]);
    const kind = kind_opt ?? return DecodedLooseHeader.failure();
    let size: u64 = 0;
    let i: usize = sp + 1;
    while (i < nul) {
        const ch = raw[i];
        if (ch < '0' || ch > '9') return DecodedLooseHeader.failure();
        size = size * 10 + @as(u64, ch - '0');
        i += 1;
    }
    return DecodedLooseHeader.success(kind, size, nul + 1);
}

/// Compute the content-addressed Git `ObjectId` for `(hash_kind, kind, payload)`.
pub fn computeObjectId(hash_kind: HashKind, kind: ObjectKind, payload: []const u8): ObjectId {
    const hdr = encodeLooseHeader(kind, @as(u64, payload.len));
    let h = hasher(hash_kind);
    h.update(hdr.asSlice());
    h.update(payload);
    return h.tryFinalize();
}

/// Maximum size of a Git loose object header (`"<kind> <size>\0"`).
pub const LOOSE_HEADER_MAX_SIZE: usize = 64;
/// Maximum number of pack index slots representable in `PackId` (2^15 - 1).
pub const MAX_PACK_INDICES: usize = (1 << 15) - 1;
/// Maximum number of packs representable inside a single multi-pack index (2^16 - 1).
pub const MAX_PACKS_IN_MULTI_INDEX: u32 = (1 << 16) - 1;
/// Default maximum recursion depth when resolving ref-delta / ofs-delta chains.
pub const DEFAULT_MAX_RECURSION_DEPTH: usize = 64;
/// Default minimum slot count for `Slots::AsNeededByDiskState`.
pub const DEFAULT_MIN_SLOTS: usize = 32;
/// Default safety multiplier for `Slots::AsNeededByDiskState`.
pub const DEFAULT_SLOT_MULTIPLIER: f32 = 1.1;

/// Generic growable heap-backed list used throughout `gix-odb`.
pub struct OdbList<T> {
    pub ptr: []T,
    pub len: usize,
    pub cap: usize,

    pub static fn new(): OdbList<T> {
        let empty: [0]T = [];
        return OdbList<T>{ ptr: empty[0..0], len: 0, cap: 0 };
    }

    pub static fn withCapacity(initial_cap: usize): OdbList<T> {
        if (initial_cap == 0) return OdbList<T>.new();
        let buf = unsafe { std.heap.page_allocator.alloc(T, initial_cap) } catch return OdbList<T>.new();
        return OdbList<T>{ ptr: buf, len: 0, cap: initial_cap };
    }

    pub fn deinit(*_) {
        if (_.cap > 0) unsafe { std.heap.page_allocator.free(_.ptr); }
        let empty: [0]T = [];
        _.ptr = empty[0..0];
        _.len = 0;
        _.cap = 0;
    }

    pub fn clear(*_) { _.len = 0; }
    pub fn isEmpty(): bool { return _.len == 0; }
    pub fn asSlice(): []const T { return _.ptr[0.._.len]; }
    pub fn asMutSlice(*_): []T { return _.ptr[0.._.len]; }

    pub fn reserve(*_, additional: usize): bool {
        const needed = _.len + additional;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        let new_buf = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return false;
        let i: usize = 0;
        while (i < _.len) {
            new_buf[i] = _.ptr[i];
            i += 1;
        }
        if (_.cap > 0) unsafe { std.heap.page_allocator.free(_.ptr); }
        _.ptr = new_buf;
        _.cap = new_cap;
        return true;
    }

    pub fn push(*_, item: T) {
        if (_.len >= _.cap && !_.reserve(1)) return;
        _.ptr[_.len] = item;
        _.len += 1;
    }

    pub fn pushSlice(*_, items: []const T) {
        if (items.len == 0 || !_.reserve(items.len)) return;
        let i: usize = 0;
        while (i < items.len) {
            _.ptr[_.len + i] = items[i];
            i += 1;
        }
        _.len += items.len;
    }

    pub fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.ptr[_.len];
    }

    pub fn swapRemove(*_, index: usize): T? {
        if (index >= _.len) return null;
        const removed = _.ptr[index];
        _.len -= 1;
        if (index < _.len) _.ptr[index] = _.ptr[_.len];
        return removed;
    }

    pub fn orderedRemove(*_, index: usize): T? {
        if (index >= _.len) return null;
        const removed = _.ptr[index];
        let i = index;
        while (i + 1 < _.len) {
            _.ptr[i] = _.ptr[i + 1];
            i += 1;
        }
        _.len -= 1;
        return removed;
    }

    pub fn reverse(*_) {
        if (_.len <= 1) return;
        let lo: usize = 0;
        let hi: usize = _.len - 1;
        while (lo < hi) {
            const tmp = _.ptr[lo];
            _.ptr[lo] = _.ptr[hi];
            _.ptr[hi] = tmp;
            lo += 1;
            hi -= 1;
        }
    }
}

/// Allocate an owned copy of `src` bytes on `page_allocator`.
pub fn dupBytes(src: []const u8): []u8 {
    if (src.len == 0) {
        let empty: [0]u8 = [];
        return empty[0..0];
    }
    let out = unsafe { std.heap.page_allocator.alloc(u8, src.len) } catch {
        let empty: [0]u8 = [];
        return empty[0..0];
    };
    let i: usize = 0;
    while (i < src.len) {
        out[i] = src[i];
        i += 1;
    }
    return out;
}

/// Free a slice previously allocated with `dupBytes`.
pub fn freeBytes(buf: []const u8) {
    if (buf.len > 0) unsafe { std.heap.page_allocator.free(buf); }
}

/// Free a list of heap-allocated byte slices (`OdbList<[]u8>`).
pub fn freeStringList(list: *OdbList<[]u8>) {
    let i: usize = 0;
    while (i < list.len) {
        freeBytes(list.ptr[i]);
        i += 1;
    }
    list.deinit();
}

/// Recursively create directory `dir_path` and any missing parent directories via `cap:fs`.
pub fn mkdirRecursive(dir_path: []const u8) {
    if (dir_path.len == 0 || (fsExists(dir_path) && fsIsDirectory(dir_path))) return;
    let i: usize = 1;
    while (i < dir_path.len) {
        if (dir_path[i] == '/') {
            const prefix = dir_path[0..i];
            if (prefix.len > 0 && (!fsExists(prefix) || !fsIsDirectory(prefix))) {
                fsMkdir(prefix);
            }
        }
        i += 1;
    }
    if (!fsExists(dir_path) || !fsIsDirectory(dir_path)) {
        fsMkdir(dir_path);
    }
}

/// List immediate entry names inside `dir_path` (excluding `.` and `..`) using POSIX `opendir`/`readdir`.
/// Returns `null` if `dir_path` does not exist or cannot be opened.
pub fn listDirEntries(dir_path: []const u8): OdbList<[]u8>? {
    if (!fsExists(dir_path) || !fsIsDirectory(dir_path)) return null;
    let zbuf = unsafe { std.heap.page_allocator.allocSentinel(u8, dir_path.len, 0) } catch return null;
    defer { unsafe { std.heap.page_allocator.free(zbuf); } }
    let i: usize = 0;
    while (i < dir_path.len) {
        zbuf[i] = dir_path[i];
        i += 1;
    }
    const dir_ptr = std.c.opendir(zbuf.ptr);
    if (dir_ptr == null) return null;
    const d = dir_ptr.?;

    let entries = OdbList<[]u8>.new();
    while (true) {
        const ent = std.c.readdir(d) orelse break;
        const name = unsafe {
            const name_z: [*:0]const u8 = @ptrCast(&ent.name);
            std.mem.span(name_z)
        };
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        entries.push(dupBytes(name));
    }
    * = std.c.closedir(d);
    return entries;
}

/// Obtain the process's current working directory via `std.os.linux.getcwd`.
pub fn currentWorkingDir(): []u8 {
    let buf: [4096]u8 = @splat(0);
    const rc = std.os.linux.getcwd(&buf, buf.len);
    if (rc == 0 || rc >= std.math.maxInt(usize) - 4095) {
        return dupBytes(".");
    }
    const len = if (rc > 0 && buf[rc - 1] == 0) rc - 1 else rc;
    return dupBytes(buf[0..len]);
}

/// Recursively remove a file or directory tree via `cap:fs` and `listDirEntries`.
pub fn removeTree(root_path: []const u8) {
    if (!fsExists(root_path)) return;
    if (!fsIsDirectory(root_path)) {
        fsRemove(root_path);
        return;
    }
    if (entries_val := listDirEntries(root_path)) {
        let entries = entries_val;
        let i: usize = 0;
        while (i < entries.len) {
            const name = entries.ptr[i];
            let child = OdbList<u8>.withCapacity(root_path.len + name.len + 2);
            child.pushSlice(root_path);
            if (root_path.len > 0 && root_path[root_path.len - 1] != '/') child.push('/');
            child.pushSlice(name);
            removeTree(child.asSlice());
            child.deinit();
            i += 1;
        }
        freeStringList(&entries);
    }
    fsRmdir(root_path);
}

/// Error categories for `gix-odb` operations.
pub enum OdbErrorKind {
    None,
    NotFound,
    Io,
    InvalidPath,
    NotADirectory,
    AlternateParse,
    AlternateCycle,
    CorruptObject,
    CorruptHeader,
    CorruptZlib,
    SizeMismatch,
    HashMismatch,
    AllocationLimit,
    OutOfMemory,
    TooManySlots,
    CorruptPackIndex,
    CorruptPackData,
    DeltaDepthExceeded,
    AmbiguousPrefix,
    InvalidPrefix,
    Retryable,
    Cancelled,
}

/// Structured diagnostic error returned by `gix-odb` operations.
pub struct OdbError {
    pub kind: OdbErrorKind,
    pub message: []const u8,
    pub path: []const u8,
    pub expected: u64,
    pub actual: u64,
    pub retryable: bool,
    pub corrupted: bool,

    pub static fn ok(): OdbError {
        return OdbError{ kind: OdbErrorKind.None, message: "", path: "", expected: 0, actual: 0, retryable: false, corrupted: false };
    }

    pub static fn fail(kind: OdbErrorKind, message: []const u8): OdbError {
        const is_corrupt = kind == OdbErrorKind.CorruptObject || kind == OdbErrorKind.CorruptHeader ||
            kind == OdbErrorKind.CorruptZlib || kind == OdbErrorKind.SizeMismatch ||
            kind == OdbErrorKind.HashMismatch || kind == OdbErrorKind.AlternateCycle ||
            kind == OdbErrorKind.CorruptPackIndex || kind == OdbErrorKind.CorruptPackData;
        return OdbError{ kind: kind, message: message, path: "", expected: 0, actual: 0, retryable: kind == OdbErrorKind.Retryable, corrupted: is_corrupt };
    }

    pub static fn failWithPath(kind: OdbErrorKind, message: []const u8, path: []const u8): OdbError {
        let e = OdbError.fail(kind, message);
        e.path = path;
        return e;
    }

    pub static fn sizeMismatch(actual: u64, expected: u64): OdbError {
        return OdbError{ kind: OdbErrorKind.SizeMismatch, message: "Loose object size mismatch: invalid size of inflated loose object", path: "", expected: expected, actual: actual, retryable: false, corrupted: true };
    }

    pub static fn allocationLimit(requested: u64, limit: usize): OdbError {
        return OdbError{ kind: OdbErrorKind.AllocationLimit, message: "Object exceeds configured allocation limit", path: "", expected: @as(u64, limit), actual: requested, retryable: false, corrupted: false };
    }

    pub static fn retryableErr(message: []const u8): OdbError {
        return OdbError{ kind: OdbErrorKind.Retryable, message: message, path: "", expected: 0, actual: 0, retryable: true, corrupted: false };
    }

    pub fn isOk(): bool { return _.kind == OdbErrorKind.None; }
    pub fn isErr(): bool { return _.kind != OdbErrorKind.None; }
    pub fn isNotFound(): bool { return _.kind == OdbErrorKind.NotFound; }
    pub fn isCorrupted(): bool { return _.corrupted; }
    pub fn isRetryable(): bool { return _.retryable; }
}

/// Zlib compression level preset for loose objects and hashing sinks.
pub enum CompressionLevel {
    None,
    Fast,
    Default,
    Best,

    pub fn levelValue(): u8 {
        if (_ == CompressionLevel.None) return 0;
        if (_ == CompressionLevel.Fast) return 1;
        if (_ == CompressionLevel.Best) return 9;
        return 6;
    }
}

/// Shared repository permission mode (mirrors `gix_fs::SharedPermissions`).
pub enum SharedPermissions {
    Umask,
    Group,
    World,
    All,

    pub fn dirMode(): u32 {
        if (_ == SharedPermissions.Group) return 0o2775;
        if (_ == SharedPermissions.World || _ == SharedPermissions.All) return 0o2777;
        return 0o755;
    }

    pub fn fileMode(): u32 {
        if (_ == SharedPermissions.Group) return 0o440;
        return 0o444;
    }
}

/// Storage source of a decoded object header.
pub enum HeaderSource {
    Loose,
    Packed,
}

/// Outcome of decoding a packed object header (mirrors `gix_pack::data::decode::header::Outcome`).
pub struct PackedHeaderOutcome {
    pub kind: ObjectKind,
    pub object_size: u64,
    pub num_deltas: u32,
    pub pack_offset: u64,
    pub compressed_size: u64,

    pub static fn new(kind: ObjectKind, object_size: u64, num_deltas: u32, pack_offset: u64, compressed_size: u64): PackedHeaderOutcome {
        return PackedHeaderOutcome{ kind: kind, object_size: object_size, num_deltas: num_deltas, pack_offset: pack_offset, compressed_size: compressed_size };
    }

    pub fn eql(other: PackedHeaderOutcome): bool {
        return _.kind == other.kind && _.object_size == other.object_size && _.num_deltas == other.num_deltas && _.pack_offset == other.pack_offset;
    }
}

/// An object header informing about object properties without fully decoding its body
/// (mirrors `gix_odb::find::Header`).
pub struct Header {
    pub source: HeaderSource,
    pub object_kind: ObjectKind,
    pub object_size: u64,
    pub packed_deltas: u32,
    pub has_deltas: bool,
    pub pack_offset: u64,
    pub compressed_size: u64,

    pub static fn fromLoose(obj_kind: ObjectKind, obj_size: u64): Header {
        return Header{ source: HeaderSource.Loose, object_kind: obj_kind, object_size: obj_size, packed_deltas: 0, has_deltas: false, pack_offset: 0, compressed_size: 0 };
    }

    pub static fn fromPacked(outcome: PackedHeaderOutcome): Header {
        return Header{ source: HeaderSource.Packed, object_kind: outcome.kind, object_size: outcome.object_size, packed_deltas: outcome.num_deltas, has_deltas: true, pack_offset: outcome.pack_offset, compressed_size: outcome.compressed_size };
    }

    pub fn kind(): ObjectKind { return _.object_kind; }
    pub fn size(): u64 { return _.object_size; }
    pub fn numDeltas(): u32? { return if (_.has_deltas) _.packed_deltas else null; }
    pub fn isLoose(): bool { return _.source == HeaderSource.Loose; }
    pub fn isPacked(): bool { return _.source == HeaderSource.Packed; }

    pub fn eql(other: Header): bool {
        return _.source == other.source && _.object_kind == other.object_kind && _.object_size == other.object_size && _.packed_deltas == other.packed_deltas && _.has_deltas == other.has_deltas;
    }
}

/// Borrowed raw Git object payload returned from ODB lookups (mirrors `gix_object::Data`).
pub struct Data {
    pub kind: ObjectKind,
    pub object_hash: HashKind,
    pub data: []const u8,

    pub static fn new(kind: ObjectKind, object_hash: HashKind, data: []const u8): Data {
        return Data{ kind: kind, object_hash: object_hash, data: data };
    }

    pub fn len(): usize { return _.data.len; }
    pub fn isEmpty(): bool { return _.data.len == 0; }
    pub fn computeId(): ObjectId { return computeObjectId(_.object_hash, _.kind, _.data); }
    pub fn eqlBytes(expected: []const u8): bool { return std.mem.eql(u8, _.data, expected); }
}

/// Exact location of an object entry inside a pack data file (mirrors `gix_pack::data::entry::Location`).
pub struct Location {
    pub pack_id: u32,
    pub pack_offset: u64,
    pub entry_size: usize,

    pub static fn new(pack_id: u32, pack_offset: u64, entry_size: usize): Location {
        return Location{ pack_id: pack_id, pack_offset: pack_offset, entry_size: entry_size };
    }

    pub static fn empty(): Location { return Location{ pack_id: 0, pack_offset: 0, entry_size: 0 }; }
    pub fn endOffset(): u64 { return _.pack_offset + @as(u64, _.entry_size); }
    pub fn eql(other: Location): bool { return _.pack_id == other.pack_id && _.pack_offset == other.pack_offset && _.entry_size == other.entry_size; }
}

/// Decides what happens when all known pack indices have been loaded (mirrors `gix_odb::store::RefreshMode`).
pub enum RefreshMode {
    AfterAllIndicesLoaded,
    Never,

    pub static fn defaultMode(): RefreshMode { return RefreshMode.AfterAllIndicesLoaded; }
    pub fn never(*_) { _.* = RefreshMode.Never; }
    pub fn shouldRefresh(): bool { return _ == RefreshMode.AfterAllIndicesLoaded; }
}

/// Slot sizing strategy mode.
pub enum SlotsKind {
    Given,
    AsNeededByDiskState,
}

/// Configures how many pack indices the dynamic store can hold (mirrors `gix_odb::store::init::Slots`).
pub struct Slots {
    pub kind: SlotsKind,
    pub given_count: u16,
    pub multiplier: f32,
    pub minimum: usize,

    pub static fn given(count: u16): Slots {
        return Slots{ kind: SlotsKind.Given, given_count: count, multiplier: 1.0, minimum: 0 };
    }

    pub static fn asNeeded(multiplier: f32, minimum: usize): Slots {
        return Slots{ kind: SlotsKind.AsNeededByDiskState, given_count: 0, multiplier: multiplier, minimum: minimum };
    }

    pub static fn defaultSlots(): Slots {
        return Slots.asNeeded(DEFAULT_SLOT_MULTIPLIER, DEFAULT_MIN_SLOTS);
    }

    pub fn computeSlotCount(disk_indices: usize): usize {
        if (_.kind == SlotsKind.Given) return @as(usize, _.given_count);
        const scaled_f: f32 = @as(f32, @floatFromInt(disk_indices)) * _.multiplier;
        const scaled: usize = if (scaled_f < 0.0) 0 else @as(usize, @intFromFloat(scaled_f));
        const candidate: usize = if (scaled > _.minimum) scaled else _.minimum;
        return if (candidate > MAX_PACK_INDICES) disk_indices else candidate;
    }
}

/// Options for initializing a dynamic `Store` (mirrors `gix_odb::store::init::Options`).
pub struct InitOptions {
    pub slots: Slots,
    pub use_multi_pack_index: bool,
    pub alloc_limit_bytes: usize?,
    pub current_dir: ([]const u8)?,
    pub loose_compression: CompressionLevel,
    pub shared_repository_permissions: SharedPermissions,

    pub static fn defaultOptions(): InitOptions {
        return InitOptions{
            slots: Slots.defaultSlots(),
            use_multi_pack_index: true,
            alloc_limit_bytes: null,
            current_dir: null,
            loose_compression: CompressionLevel.Fast,
            shared_repository_permissions: SharedPermissions.Umask,
        };
    }

    pub fn withSlots(slots: Slots): InitOptions { return InitOptions{ slots: slots, use_multi_pack_index: _.use_multi_pack_index, alloc_limit_bytes: _.alloc_limit_bytes, current_dir: _.current_dir, loose_compression: _.loose_compression, shared_repository_permissions: _.shared_repository_permissions }; }
    pub fn withMultiPackIndex(enabled: bool): InitOptions { return InitOptions{ slots: _.slots, use_multi_pack_index: enabled, alloc_limit_bytes: _.alloc_limit_bytes, current_dir: _.current_dir, loose_compression: _.loose_compression, shared_repository_permissions: _.shared_repository_permissions }; }
    pub fn withAllocLimit(limit: usize?): InitOptions { return InitOptions{ slots: _.slots, use_multi_pack_index: _.use_multi_pack_index, alloc_limit_bytes: limit, current_dir: _.current_dir, loose_compression: _.loose_compression, shared_repository_permissions: _.shared_repository_permissions }; }
    pub fn withCurrentDir(dir: []const u8): InitOptions { return InitOptions{ slots: _.slots, use_multi_pack_index: _.use_multi_pack_index, alloc_limit_bytes: _.alloc_limit_bytes, current_dir: dir, loose_compression: _.loose_compression, shared_repository_permissions: _.shared_repository_permissions }; }
    pub fn withCompression(level: CompressionLevel): InitOptions { return InitOptions{ slots: _.slots, use_multi_pack_index: _.use_multi_pack_index, alloc_limit_bytes: _.alloc_limit_bytes, current_dir: _.current_dir, loose_compression: level, shared_repository_permissions: _.shared_repository_permissions }; }
}

/// Options for initializing a `LooseStore` (mirrors `gix_odb::loose::Options`).
pub struct LooseOptions {
    pub alloc_limit_bytes: usize?,
    pub compression: CompressionLevel,
    pub shared_repository_permissions: SharedPermissions,

    pub static fn defaultOptions(): LooseOptions {
        return LooseOptions{ alloc_limit_bytes: null, compression: CompressionLevel.Fast, shared_repository_permissions: SharedPermissions.Umask };
    }
}

/// Uniquely identifies a pack inside a `SlotMapIndex` (mirrors `gix_odb::store::types::PackId`).
pub struct PackId {
    pub index: usize,
    pub multipack_index: u32?,

    pub static fn single(index: usize): PackId { return PackId{ index: index, multipack_index: null }; }
    pub static fn multi(index: usize, midx_pack_index: u32): PackId { return PackId{ index: index, multipack_index: midx_pack_index }; }
    pub static fn maxIndices(): usize { return MAX_PACK_INDICES; }
    pub static fn maxPacksInMultiIndex(): u32 { return MAX_PACKS_IN_MULTI_INDEX; }

    /// Bit 15 marks multi-pack indices; bits 0..14 hold `index`; bits 16..31 hold `multipack_index`.
    pub fn toIntrinsicPackId(): u32 {
        const idx_u32: u32 = @as(u32, @truncate(_.index & 0x7fff));
        if (midx := _.multipack_index) {
            return (idx_u32 | (@as(u32, 1) << 15)) | ((midx & 0xffff) << 16);
        }
        return idx_u32;
    }

    pub static fn fromIntrinsicPackId(pack_id: u32): PackId {
        if ((pack_id & (@as(u32, 1) << 15)) == 0) {
            return PackId{ index: @as(usize, pack_id & 0x7fff), multipack_index: null };
        }
        return PackId{ index: @as(usize, pack_id & 0x7fff), multipack_index: (pack_id >> 16) & 0xffff };
    }

    pub fn eql(other: PackId): bool {
        if (_.index != other.index) return false;
        if (a := _.multipack_index) {
            if (b := other.multipack_index) return a == b;
            return false;
        }
        return other.multipack_index == null;
    }
}

/// Indicates which pack indices have been observed and whether cached `PackId`s remain valid.
pub struct SlotIndexMarker {
    pub generation: u32,
    pub state_id: u32,

    pub static fn initial(): SlotIndexMarker { return SlotIndexMarker{ generation: 0, state_id: 0 }; }
    pub fn eql(other: SlotIndexMarker): bool { return _.generation == other.generation && _.state_id == other.state_id; }
}

/// Lifecycle state of an on-disk index or pack file inside a slot.
pub enum OnDiskFileState {
    Unloaded,
    Loaded,
    Garbage,
    Missing,

    pub fn isLoaded(): bool { return _ == OnDiskFileState.Loaded || _ == OnDiskFileState.Garbage; }
    pub fn isDisposable(): bool { return _ == OnDiskFileState.Garbage || _ == OnDiskFileState.Missing; }
}

/// Publicly reported loading state of a pack index in `Store::structure()`.
pub enum IndexState { Loaded, Disposable, Unloaded }

/// Variant tag for `StructureRecord`.
pub enum StructureRecordKind { LooseObjectDatabase, Index, MultiIndex, Empty }

/// A structural element of an object database returned by `Store::structure()`.
pub struct StructureRecord {
    pub kind: StructureRecordKind,
    pub path: []const u8,
    pub num_objects: usize,
    pub state: IndexState,

    pub static fn looseDb(objects_directory: []const u8, num_objects: usize): StructureRecord {
        return StructureRecord{ kind: StructureRecordKind.LooseObjectDatabase, path: objects_directory, num_objects: num_objects, state: IndexState.Loaded };
    }
    pub static fn packIndex(path: []const u8, state: IndexState): StructureRecord {
        return StructureRecord{ kind: StructureRecordKind.Index, path: path, num_objects: 0, state: state };
    }
    pub static fn multiIndex(path: []const u8, state: IndexState): StructureRecord {
        return StructureRecord{ kind: StructureRecordKind.MultiIndex, path: path, num_objects: 0, state: state };
    }
    pub static fn emptySlot(): StructureRecord {
        return StructureRecord{ kind: StructureRecordKind.Empty, path: "", num_objects: 0, state: IndexState.Unloaded };
    }
}

/// Runtime metrics collected from a dynamic `Store` (mirrors `gix_odb::store::Metrics`).
pub struct Metrics {
    pub num_handles: usize,
    pub num_refreshes: usize,
    pub open_reachable_packs: usize,
    pub open_reachable_indices: usize,
    pub known_reachable_indices: usize,
    pub known_packs: usize,
    pub unused_slots: usize,
    pub loose_dbs: usize,
    pub unreachable_indices: usize,
    pub unreachable_packs: usize,

    pub static fn zero(): Metrics {
        return Metrics{
            num_handles: 0, num_refreshes: 0, open_reachable_packs: 0, open_reachable_indices: 0,
            known_reachable_indices: 0, known_packs: 0, unused_slots: 0, loose_dbs: 0,
            unreachable_indices: 0, unreachable_packs: 0,
        };
    }

    pub fn totalSlots(): usize { return _.known_reachable_indices + _.unused_slots + _.unreachable_indices; }
    pub fn hasUnreachable(): bool { return _.unreachable_indices > 0 || _.unreachable_packs > 0; }
}

/// Alias matching callers referring to `StoreMetrics`.
pub type StoreMetrics = Metrics;

/// An object replacement mapping (`old_id` -> `new_id`) used by `git replace` support.
pub struct Replacement {
    pub old_id: ObjectId,
    pub new_id: ObjectId,

    pub static fn new(old_id: ObjectId, new_id: ObjectId): Replacement {
        return Replacement{ old_id: old_id, new_id: new_id };
    }
}

/// Sort a mutable slice of `Replacement` pairs by `old_id` ascending.
pub fn sortReplacements(items: []Replacement) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].old_id.cmp(key.old_id) == Ordering.Greater) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Binary-search a sorted slice of `Replacement` pairs to resolve an object ID.
pub fn resolveReplacement(replacements: []const Replacement, id: ObjectId): ObjectId {
    let lo: usize = 0;
    let hi: usize = replacements.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = replacements[mid].old_id.cmp(id);
        if (ord == Ordering.Equal) return replacements[mid].new_id;
        if (ord == Ordering.Less) { lo = mid + 1; } else { hi = mid; }
    }
    return id;
}

/// Statistics from verifying a single loose object database.
pub struct LooseIntegrityStats {
    pub path: []const u8,
    pub num_objects: usize,

    pub static fn new(path: []const u8, num_objects: usize): LooseIntegrityStats {
        return LooseIntegrityStats{ path: path, num_objects: num_objects };
    }
}

/// Traversal statistics from verifying a single pack index and its pack file.
pub struct PackTraverseStats {
    pub num_objects: usize,
    pub num_blobs: usize,
    pub num_trees: usize,
    pub num_commits: usize,
    pub num_tags: usize,
    pub total_decompressed_bytes: u64,
    pub total_compressed_bytes: u64,

    pub static fn zero(): PackTraverseStats {
        return PackTraverseStats{ num_objects: 0, num_blobs: 0, num_trees: 0, num_commits: 0, num_tags: 0, total_decompressed_bytes: 0, total_compressed_bytes: 0 };
    }

    pub fn recordObject(*_, kind: ObjectKind, decompressed: u64, compressed: u64) {
        _.num_objects += 1;
        if (kind == ObjectKind.Blob) { _.num_blobs += 1; }
        else if (kind == ObjectKind.Tree) { _.num_trees += 1; }
        else if (kind == ObjectKind.Commit) { _.num_commits += 1; }
        else { _.num_tags += 1; }
        _.total_decompressed_bytes += decompressed;
        _.total_compressed_bytes += compressed;
    }
}

/// Statistics for a verified pack index or multi-pack index.
pub struct IndexIntegrityStats {
    pub path: []const u8,
    pub is_multi: bool,
    pub stats: PackTraverseStats,

    pub static fn new(path: []const u8, is_multi: bool, stats: PackTraverseStats): IndexIntegrityStats {
        return IndexIntegrityStats{ path: path, is_multi: is_multi, stats: stats };
    }
}

/// Aggregate outcome returned by `Store::verifyIntegrity()`.
pub struct IntegrityOutcome {
    pub ok: bool,
    pub loose_stores: OdbList<LooseIntegrityStats>,
    pub index_stats: OdbList<IndexIntegrityStats>,
    pub err: OdbError,

    pub static fn success(loose_stores: OdbList<LooseIntegrityStats>, index_stats: OdbList<IndexIntegrityStats>): IntegrityOutcome {
        return IntegrityOutcome{ ok: true, loose_stores: loose_stores, index_stats: index_stats, err: OdbError.ok() };
    }

    pub static fn failure(err: OdbError): IntegrityOutcome {
        return IntegrityOutcome{ ok: false, loose_stores: OdbList<LooseIntegrityStats>.new(), index_stats: OdbList<IndexIntegrityStats>.new(), err: err };
    }

    pub fn deinit(*_) {
        _.loose_stores.deinit();
        _.index_stats.deinit();
    }

    pub fn totalLooseObjects(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.loose_stores.len) { total += _.loose_stores.ptr[i].num_objects; i += 1; }
        return total;
    }

    pub fn totalPackedObjects(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.index_stats.len) { total += _.index_stats.ptr[i].stats.num_objects; i += 1; }
        return total;
    }
}

/// Result of looking up an object payload in an ODB.
pub struct FindResult {
    pub ok: bool,
    pub found: bool,
    pub data: Data,
    pub location: Location?,
    pub err: OdbError,

    pub static fn hit(data: Data, location: Location?): FindResult {
        return FindResult{ ok: true, found: true, data: data, location: location, err: OdbError.ok() };
    }
    pub static fn miss(): FindResult {
        return FindResult{ ok: true, found: false, data: Data.new(ObjectKind.Blob, HashKind.Sha1, ""), location: null, err: OdbError.ok() };
    }
    pub static fn failure(err: OdbError): FindResult {
        return FindResult{ ok: false, found: false, data: Data.new(ObjectKind.Blob, HashKind.Sha1, ""), location: null, err: err };
    }
}

/// Result of looking up an object header in an ODB.
pub struct HeaderResult {
    pub ok: bool,
    pub found: bool,
    pub header: Header,
    pub err: OdbError,

    pub static fn hit(header: Header): HeaderResult {
        return HeaderResult{ ok: true, found: true, header: header, err: OdbError.ok() };
    }
    pub static fn miss(): HeaderResult {
        return HeaderResult{ ok: true, found: false, header: Header.fromLoose(ObjectKind.Blob, 0), err: OdbError.ok() };
    }
    pub static fn failure(err: OdbError): HeaderResult {
        return HeaderResult{ ok: false, found: false, header: Header.fromLoose(ObjectKind.Blob, 0), err: err };
    }
}

/// Result of writing an object to an ODB.
pub struct WriteResult {
    pub ok: bool,
    pub id: ObjectId,
    pub err: OdbError,

    pub static fn success(id: ObjectId): WriteResult {
        return WriteResult{ ok: true, id: id, err: OdbError.ok() };
    }
    pub static fn failure(err: OdbError): WriteResult {
        return WriteResult{ ok: false, id: ObjectId.nullSha1(), err: err };
    }
}

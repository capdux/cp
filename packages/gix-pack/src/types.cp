// Core types, errors, enums, statistics, binary helpers, and checksum verification for gix-pack (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { exists as fsExists, readFileSync as fsReadFileSync } from "cap:fs";
import { Kind as HashKind, ObjectId, Prefix, Ordering, Hasher, hasher, compareBytes } from "gix-hash";
import { ObjectKind, encodeLooseHeader, computeObjectId } from "gix-object";

/// The offset to an entry in a pack data file, relative to its beginning.
pub type Offset = u64;

/// An identifier to uniquely identify all packs loaded within a known context or namespace.
pub type PackId = u32;

/// The type for referring to indices of an entry within a pack index or multi-pack-index file.
pub type EntryIndex = u32;

/// An index into a multi-pack-index's `indexNames()` array yielding the name of the index and its pack file.
pub type PackIndex = u32;

/// Number of entries in a Git pack index / MIDX fanout table.
pub const FAN_LEN: usize = 256;

/// Default maximum recursion depth when resolving nested delta chains.
pub const DEFAULT_MAX_DELTA_DEPTH: usize = 512;

/// Default allocation cap (64 MiB) when checking untrusted on-disk pack sizes if caller enables default limits.
pub const DEFAULT_ALLOC_LIMIT_BYTES: usize = 64 * 1024 * 1024;

/// A thin generic growable list backed by `std.ArrayListUnmanaged(T)` using `std.heap.page_allocator`.
pub struct PackList<T> {
    pub items: std.ArrayListUnmanaged(T),

    pub static fn init(): PackList<T> {
        return PackList<T>{ items: std.ArrayListUnmanaged(T).empty };
    }

    pub static fn initCapacity(cap: usize): PackList<T> {
        let list = std.ArrayListUnmanaged(T).empty;
        if (cap > 0) {
            list.ensureTotalCapacity(std.heap.page_allocator, cap) catch {};
        }
        return PackList<T>{ items: list };
    }

    pub fn deinit(*_) {
        _.items.deinit(std.heap.page_allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn capacity(): usize {
        return _.items.capacity;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    pub fn reserve(*_, additional: usize) {
        _.items.ensureUnusedCapacity(std.heap.page_allocator, additional) catch {};
    }

    pub fn push(*_, item: T) {
        _.items.append(std.heap.page_allocator, item) catch {};
    }

    pub fn pushSlice(*_, slice: []const T) {
        _.items.appendSlice(std.heap.page_allocator, slice) catch {};
    }

    pub fn pop(*_): T? {
        return _.items.pop();
    }

    pub fn resize(*_, new_len: usize, fill: T) {
        const cur = _.items.items.len;
        if (new_len <= cur) {
            _.items.shrinkRetainingCapacity(new_len);
            return;
        }
        _.items.ensureTotalCapacity(std.heap.page_allocator, new_len) catch return;
        let i = cur;
        while (i < new_len) {
            _.items.appendAssumeCapacity(fill);
            i += 1;
        }
    }

    pub fn asSlice(): []const T {
        return _.items.items;
    }

    pub fn asMutSlice(*_): []T {
        return _.items.items;
    }

    pub fn get(idx: usize): T? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    pub fn getPtr(*_, idx: usize): (*T)? {
        if (idx >= _.items.items.len) return null;
        return &_.items.items[idx];
    }

    pub fn last(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[_.items.items.len - 1];
    }

    pub fn lastPtr(*_): (*T)? {
        if (_.items.items.len == 0) return null;
        return &_.items.items[_.items.items.len - 1];
    }

    pub fn set(*_, idx: usize, item: T) {
        if (idx < _.items.items.len) {
            _.items.items[idx] = item;
        }
    }

    pub fn swapRemove(*_, idx: usize): T? {
        if (idx >= _.items.items.len) return null;
        return _.items.swapRemove(idx);
    }

    pub fn orderedRemove(*_, idx: usize): T? {
        if (idx >= _.items.items.len) return null;
        return _.items.orderedRemove(idx);
    }

    pub fn toOwnedSlice(*_): []T {
        return _.items.toOwnedSlice(std.heap.page_allocator) catch {
            return _.items.items[0..0];
        };
    }
}

/// Duplicate a byte slice onto the page allocator heap.
pub fn dupBytes(src: []const u8): []u8 {
    if (src.len == 0) {
        return std.heap.page_allocator.alloc(u8, 0) catch unreachable;
    }
    const out = std.heap.page_allocator.alloc(u8, src.len) catch {
        return std.heap.page_allocator.alloc(u8, 0) catch unreachable;
    };
    @memcpy(out, src);
    return out;
}

/// Allocate a zero-initialized byte slice of length `n` on the page allocator heap.
pub fn allocZeroBytes(n: usize): []u8 {
    if (n == 0) {
        return std.heap.page_allocator.alloc(u8, 0) catch unreachable;
    }
    const out = std.heap.page_allocator.alloc(u8, n) catch {
        return std.heap.page_allocator.alloc(u8, 0) catch unreachable;
    };
    @memset(out, 0);
    return out;
}

/// Free a byte slice previously allocated with `dupBytes`, `allocZeroBytes`, or `PackList<u8>.toOwnedSlice()`.
pub fn freeBytes(buf: []const u8) {
    if (buf.len == 0) return;
    std.heap.page_allocator.free(buf);
}

/// Free a list of heap-allocated byte slices / strings.
pub fn freeByteSlices(list: *PackList<[]u8>) {
    let i: usize = 0;
    while (i < list.len()) {
        if (s := list.get(i)) {
            freeBytes(s);
        }
        i += 1;
    }
    list.deinit();
}

/// Read a big-endian `u16` from `buf[off..off+2]`.
pub fn readBeU16(buf: []const u8, off: usize): u16 {
    return (@as(u16, buf[off]) << 8) | @as(u16, buf[off + 1]);
}

/// Read a big-endian `u32` from `buf[off..off+4]`.
pub fn readBeU32(buf: []const u8, off: usize): u32 {
    return (@as(u32, buf[off]) << 24) |
        (@as(u32, buf[off + 1]) << 16) |
        (@as(u32, buf[off + 2]) << 8) |
        @as(u32, buf[off + 3]);
}

/// Read a big-endian `u64` from `buf[off..off+8]`.
pub fn readBeU64(buf: []const u8, off: usize): u64 {
    return (@as(u64, readBeU32(buf, off)) << 32) | @as(u64, readBeU32(buf, off + 4));
}

/// Write a big-endian `u32` into `dst[off..off+4]`.
pub fn writeBeU32(dst: []u8, off: usize, v: u32) {
    dst[off] = @as(u8, @truncate((v >> 24) & 0xff));
    dst[off + 1] = @as(u8, @truncate((v >> 16) & 0xff));
    dst[off + 2] = @as(u8, @truncate((v >> 8) & 0xff));
    dst[off + 3] = @as(u8, @truncate(v & 0xff));
}

/// Write a big-endian `u64` into `dst[off..off+8]`.
pub fn writeBeU64(dst: []u8, off: usize, v: u64) {
    writeBeU32(dst, off, @as(u32, @truncate((v >> 32) & 0xffffffff)));
    writeBeU32(dst, off + 4, @as(u32, @truncate(v & 0xffffffff)));
}

/// Append a big-endian `u32` to `out`.
pub fn pushBeU32(out: *PackList<u8>, v: u32) {
    out.push(@as(u8, @truncate((v >> 24) & 0xff)));
    out.push(@as(u8, @truncate((v >> 16) & 0xff)));
    out.push(@as(u8, @truncate((v >> 8) & 0xff)));
    out.push(@as(u8, @truncate(v & 0xff)));
}

/// Append a big-endian `u64` to `out`.
pub fn pushBeU64(out: *PackList<u8>, v: u64) {
    pushBeU32(out, @as(u32, @truncate((v >> 32) & 0xffffffff)));
    pushBeU32(out, @as(u32, @truncate(v & 0xffffffff)));
}

/// Return a display-friendly name for pack- or index-related progress messages.
/// Prefers the terminal path component, falling back to `<memory>` for empty paths.
pub fn sourceName(path: []const u8): []const u8 {
    if (path.len == 0) return "<memory>";
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            if (i + 1 < path.len) {
                return path[i + 1..path.len];
            }
            return path;
        }
    }
    return path;
}

/// Compute metadata allocation budget from an object allocation limit (`limit * 64`, saturating).
pub fn metadataAllocLimit(alloc_limit_bytes: usize?): usize? {
    if (lim := alloc_limit_bytes) {
        if (lim > std.math.maxInt(usize) / 64) {
            return std.math.maxInt(usize);
        }
        return lim * 64;
    }
    return null;
}

/// Returns `true` if every element of the fanout table is monotonically non-decreasing.
pub fn fanIsMonotonicallyIncreasing(fan: []const u32): bool {
    if (fan.len < 2) return true;
    let i: usize = 0;
    while (i + 1 < fan.len) {
        if (fan[i] > fan[i + 1]) return false;
        i += 1;
    }
    return true;
}

/// Returns the first index `i` where `fan[i] > fan[i + 1]`, or `null` if monotonic.
pub fn verifyFan(fan: []const u32): usize? {
    if (fan.len < 2) return null;
    let i: usize = 0;
    while (i + 1 < fan.len) {
        if (fan[i] > fan[i + 1]) return i;
        i += 1;
    }
    return null;
}

/// A half-open byte range `[start, end)` into a pack file denoting a pack entry.
pub struct EntryRange {
    pub start: Offset,
    pub end: Offset,

    pub static fn new(start: Offset, end: Offset): EntryRange {
        return EntryRange{ start: start, end: end };
    }

    pub fn len(): u64 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn contains(off: Offset): bool {
        return off >= _.start && off < _.end;
    }

    pub fn eql(other: EntryRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Supported versions of a pack data file (`.pack`).
pub enum PackVersion {
    /// Default pack data version generated by Git and `gix-pack` writers.
    V2,
    /// Pack data version 3 accepted by Git and recognized by readers.
    V3,

    pub fn asU32(): u32 {
        return if (_ == PackVersion.V2) 2 else 3;
    }

    pub static fn fromU32(v: u32): PackVersion? {
        if (v == 2) return PackVersion.V2;
        if (v == 3) return PackVersion.V3;
        return null;
    }
}

/// Supported versions of a pack index file (`.idx`).
pub enum IndexVersion {
    V1,
    V2,

    pub fn asU32(): u32 {
        return if (_ == IndexVersion.V1) 1 else 2;
    }

    pub static fn fromU32(v: u32): IndexVersion? {
        if (v == 1) return IndexVersion.V1;
        if (v == 2) return IndexVersion.V2;
        return null;
    }
}

/// Supported versions of a multi-pack-index file (`multi-pack-index`).
pub enum MultiIndexVersion {
    V1,

    pub fn asU8(): u8 {
        return 1;
    }

    pub static fn fromU8(v: u8): MultiIndexVersion? {
        if (v == 1) return MultiIndexVersion.V1;
        return null;
    }
}

/// Classification of errors produced by `gix-pack` operations.
pub enum PackErrorKind {
    None,
    Io,
    NotFound,
    CorruptHeader,
    UnsupportedVersion,
    CorruptEntry,
    CorruptDelta,
    CorruptZlib,
    CorruptIndex,
    CorruptMultiIndex,
    CorruptFanout,
    ChecksumMismatch,
    Crc32Mismatch,
    OidMismatch,
    SizeMismatch,
    OutOfBounds,
    DeltaBaseNotFound,
    DeltaDepthExceeded,
    AllocationLimit,
    AmbiguousPrefix,
    InvalidPath,
    Interrupted,
    Unsupported,
    WrongObjectKind,
    DuplicateEntry,
    UnsortedInput,
}

/// Rich structured error value returned by `gix-pack` operations.
pub struct PackError {
    pub kind: PackErrorKind,
    pub message: []const u8,
    pub offset: Offset,
    pub expected_u64: u64,
    pub actual_u64: u64,

    pub static fn ok(): PackError {
        return PackError{
            kind: PackErrorKind.None,
            message: "",
            offset: 0,
            expected_u64: 0,
            actual_u64: 0,
        };
    }

    pub static fn fail(kind: PackErrorKind, msg: []const u8): PackError {
        return PackError{
            kind: kind,
            message: msg,
            offset: 0,
            expected_u64: 0,
            actual_u64: 0,
        };
    }

    pub static fn atOffset(kind: PackErrorKind, msg: []const u8, off: Offset): PackError {
        return PackError{
            kind: kind,
            message: msg,
            offset: off,
            expected_u64: 0,
            actual_u64: 0,
        };
    }

    pub static fn mismatch(kind: PackErrorKind, msg: []const u8, expected: u64, actual: u64): PackError {
        return PackError{
            kind: kind,
            message: msg,
            offset: 0,
            expected_u64: expected,
            actual_u64: actual,
        };
    }

    pub fn isOk(): bool {
        return _.kind == PackErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != PackErrorKind.None;
    }

    pub fn isCorruption(): bool {
        return _.kind == PackErrorKind.CorruptHeader ||
            _.kind == PackErrorKind.CorruptEntry ||
            _.kind == PackErrorKind.CorruptDelta ||
            _.kind == PackErrorKind.CorruptZlib ||
            _.kind == PackErrorKind.CorruptIndex ||
            _.kind == PackErrorKind.CorruptMultiIndex ||
            _.kind == PackErrorKind.CorruptFanout ||
            _.kind == PackErrorKind.ChecksumMismatch ||
            _.kind == PackErrorKind.Crc32Mismatch ||
            _.kind == PackErrorKind.OidMismatch ||
            _.kind == PackErrorKind.SizeMismatch;
    }
}

/// Cooperative cancellation flag mirroring `std::sync::atomic::AtomicBool` used across `gix-pack`.
pub struct InterruptFlag {
    pub cancelled: bool,

    pub static fn new(): InterruptFlag {
        return InterruptFlag{ cancelled: false };
    }

    pub fn cancel(*_) {
        _.cancelled = true;
    }

    pub fn reset(*_) {
        _.cancelled = false;
    }

    pub fn isCancelled(): bool {
        return _.cancelled;
    }
}

/// Lightweight progress counter tracking completed steps and total expected work.
pub struct ProgressCounter {
    pub name: []const u8,
    pub done: u64,
    pub total: u64?,

    pub static fn init(name: []const u8, total: u64?): ProgressCounter {
        return ProgressCounter{
            name: name,
            done: 0,
            total: total,
        };
    }

    pub static fn discard(): ProgressCounter {
        return ProgressCounter{
            name: "",
            done: 0,
            total: null,
        };
    }

    pub fn inc(*_) {
        _.done += 1;
    }

    pub fn incBy(*_, n: u64) {
        _.done += n;
    }

    pub fn set(*_, n: u64) {
        _.done = n;
    }

    pub fn setTotal(*_, total: u64?) {
        _.total = total;
    }

    pub fn fraction(): f64 {
        if (t := _.total) {
            if (t == 0) return 1.0;
            return @as(f64, @floatFromInt(_.done)) / @as(f64, @floatFromInt(t));
        }
        return 0.0;
    }
}

/// Describes where an object is stored within a pack file (`gix_pack::data::entry::Location`).
pub struct Location {
    /// The pack identifier within the owning store.
    pub pack_id: PackId,
    /// The byte range `[start, end)` of the pack entry (header + compressed data) within the pack file.
    pub entry_range: EntryRange,

    pub static fn new(pack_id: PackId, start: Offset, end: Offset): Location {
        return Location{
            pack_id: pack_id,
            entry_range: EntryRange.new(start, end),
        };
    }

    pub fn entrySize(): usize {
        return @as(usize, @intCast(_.entry_range.len()));
    }

    pub fn byteOffset(): Offset {
        return _.entry_range.start;
    }

    pub fn endOffset(): Offset {
        return _.entry_range.end;
    }

    pub fn eql(other: Location): bool {
        return _.pack_id == other.pack_id && _.entry_range.eql(other.entry_range);
    }
}

/// Raw pack entry slice returned by `Find::entry_by_location` (`gix_pack::find::Entry`).
pub struct FindEntry {
    /// Raw bytes of the pack entry (header + compressed data) copied from the pack file.
    pub data: []u8,
    /// Pack version from which `data` was extracted.
    pub version: PackVersion,

    pub static fn fromSlice(raw: []const u8, version: PackVersion): FindEntry {
        return FindEntry{
            data: dupBytes(raw),
            version: version,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Decoded Git object payload paired with its `ObjectKind` (mirrors `gix_object::Data`).
pub struct PackedObjectData {
    pub kind: ObjectKind,
    pub hash_kind: HashKind,
    pub data: []u8,

    pub static fn fromSlice(kind: ObjectKind, hash_kind: HashKind, payload: []const u8): PackedObjectData {
        return PackedObjectData{
            kind: kind,
            hash_kind: hash_kind,
            data: dupBytes(payload),
        };
    }

    pub static fn empty(kind: ObjectKind, hash_kind: HashKind): PackedObjectData {
        return PackedObjectData{
            kind: kind,
            hash_kind: hash_kind,
            data: dupBytes(""),
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }

    pub fn computeId(): ObjectId {
        return computeObjectId(_.hash_kind, _.kind, _.data);
    }
}

/// Result of looking up an object in a `Bundle` or `BundleStore`.
pub struct BundleFindResult {
    pub found: bool,
    pub kind: ObjectKind,
    pub location: Location?,
    pub num_deltas: u32,
    pub decompressed_size: u64,
    pub compressed_size: usize,
    pub err: PackError,

    pub static fn notFound(): BundleFindResult {
        return BundleFindResult{
            found: false,
            kind: ObjectKind.Blob,
            location: null,
            num_deltas: 0,
            decompressed_size: 0,
            compressed_size: 0,
            err: PackError.ok(),
        };
    }

    pub static fn hit(
        kind: ObjectKind,
        loc: Location?,
        num_deltas: u32,
        decompressed_size: u64,
        compressed_size: usize,
    ): BundleFindResult {
        return BundleFindResult{
            found: true,
            kind: kind,
            location: loc,
            num_deltas: num_deltas,
            decompressed_size: decompressed_size,
            compressed_size: compressed_size,
            err: PackError.ok(),
        };
    }

    pub static fn failure(e: PackError): BundleFindResult {
        return BundleFindResult{
            found: false,
            kind: ObjectKind.Blob,
            location: null,
            num_deltas: 0,
            decompressed_size: 0,
            compressed_size: 0,
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Status of an abbreviated hex prefix lookup inside an index or multi-index.
pub enum PrefixLookupStatus {
    NotFound,
    Unique,
    Ambiguous,
}

/// Outcome of a prefix lookup returning the matching `EntryIndex` when unique.
pub struct PrefixLookupOutcome {
    pub status: PrefixLookupStatus,
    pub entry_index: EntryIndex,

    pub static fn notFound(): PrefixLookupOutcome {
        return PrefixLookupOutcome{ status: PrefixLookupStatus.NotFound, entry_index: 0 };
    }

    pub static fn unique(idx: EntryIndex): PrefixLookupOutcome {
        return PrefixLookupOutcome{ status: PrefixLookupStatus.Unique, entry_index: idx };
    }

    pub static fn ambiguous(): PrefixLookupOutcome {
        return PrefixLookupOutcome{ status: PrefixLookupStatus.Ambiguous, entry_index: 0 };
    }

    pub fn isUnique(): bool {
        return _.status == PrefixLookupStatus.Unique;
    }

    pub fn isAmbiguous(): bool {
        return _.status == PrefixLookupStatus.Ambiguous;
    }
}

/// Controls how thoroughly `verify_integrity` checks objects inside a packfile.
pub enum VerificationMode {
    /// Only check hash of each object by decoding it, without verifying CRC32.
    HashCrc32Decode,
    /// Compute both object hash and pack entry CRC32 and verify both match index.
    HashCrc32DecodeEncode,
    /// Skip decoding objects; only check index checksum, fanout, and ordering.
    Less,
}

/// Selects the traversal algorithm used by `IndexFile.traverse`.
pub enum TraversalAlgorithm {
    /// Build a delta tree from sorted pack offsets and resolve each base once (fastest).
    DeltaTreeLookup,
    /// Walk index entries in order and decode each via lookup + optional LRU cache.
    Lookup,
}

/// Controls how streaming pack input (`BytesToEntriesIter`) handles decompression and verification.
pub enum InputMode {
    /// Stream entries as-is without decompressing unless needed to find entry boundaries.
    AsIs,
    /// Verify the pack checksum and every entry's decompression stream.
    Verify,
    /// Attempt to restore incomplete packs by computing missing trailers.
    Restore,
}

/// Controls how `data::input` represents compressed bytes on yielded entries.
pub enum InputCompressionMode {
    /// Keep compressed bytes attached to each yielded `InputEntry`.
    KeepCompressed,
    /// Discard compressed bytes after computing CRC32 and verifying inflate.
    DiscardCompressed,
}

/// Controls whether pack output entries reuse verbatim pack bytes or re-encode objects.
pub enum OutputEntryMode {
    /// Reuse existing pack entry slices verbatim when available.
    Raw,
    /// Re-compress objects as full non-delta entries.
    Recompress,
}

/// Controls how `ObjectCounter` expands tree/commit references when counting objects for a pack.
pub enum ObjectExpansion {
    /// Only include the exact input object IDs.
    None,
    /// Expand commit trees and nested subtrees recursively.
    TreeContents,
    /// Expand only tree entries added relative to ancestor commits.
    TreeAdditionsComparedToAncestor,
}

/// Result of verifying a trailing SHA-1/SHA-256 file checksum.
pub struct ChecksumVerifyResult {
    pub ok: bool,
    pub actual: ObjectId,
    pub expected: ObjectId,
    pub err: PackError,

    pub static fn matched(id: ObjectId): ChecksumVerifyResult {
        return ChecksumVerifyResult{
            ok: true,
            actual: id,
            expected: id,
            err: PackError.ok(),
        };
    }

    pub static fn mismatch(actual: ObjectId, expected: ObjectId, msg: []const u8): ChecksumVerifyResult {
        return ChecksumVerifyResult{
            ok: false,
            actual: actual,
            expected: expected,
            err: PackError.fail(PackErrorKind.ChecksumMismatch, msg),
        };
    }

    pub static fn failure(hash_kind: HashKind, err: PackError): ChecksumVerifyResult {
        const z = ObjectId.nullId(hash_kind);
        return ChecksumVerifyResult{
            ok: false,
            actual: z,
            expected: z,
            err: err,
        };
    }
}

/// Compute the hash of `data[0..data.len - hash_len]` and verify it matches `expected`.
/// Mirrors `gix_pack::verify::checksum_on_disk_or_mmap`.
pub fn verifyChecksumOnDiskOrMem(
    data_path: []const u8,
    data: []const u8,
    expected: ObjectId,
    object_hash: HashKind,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): ChecksumVerifyResult {
    const hash_len = object_hash.lenInBytes();
    if (data.len < hash_len) {
        return ChecksumVerifyResult.failure(
            object_hash,
            PackError.fail(PackErrorKind.CorruptHeader, "File is shorter than its trailing checksum"),
        );
    }
    if (interrupt.isCancelled()) {
        return ChecksumVerifyResult.failure(
            object_hash,
            PackError.fail(PackErrorKind.Interrupted, "Checksum verification was cancelled"),
        );
    }

    const payload_len = data.len - hash_len;
    let payload: []const u8 = data[0..payload_len];
    let owned_disk: ([]u8)? = null;

    if (data_path.len > 0 && fsExists(data_path)) {
        const disk_opt: ([]u8)? = fsReadFileSync(data_path) catch null;
        if (disk_bytes := disk_opt) {
            if (disk_bytes.len >= hash_len && disk_bytes.len - hash_len == payload_len) {
                owned_disk = disk_bytes;
                payload = disk_bytes[0..payload_len];
            } else {
                freeBytes(disk_bytes);
            }
        }
    }

    let h = hasher(object_hash);
    const chunk_size: usize = 64 * 1024;
    let pos: usize = 0;
    while (pos < payload.len) {
        if (interrupt.isCancelled()) {
            if (ob := owned_disk) {
                freeBytes(ob);
            }
            return ChecksumVerifyResult.failure(
                object_hash,
                PackError.fail(PackErrorKind.Interrupted, "Checksum verification was cancelled"),
            );
        }
        const end = if (pos + chunk_size < payload.len) pos + chunk_size else payload.len;
        h.update(payload[pos..end]);
        progress.incBy(@as(u64, end - pos));
        pos = end;
    }

    if (ob := owned_disk) {
        freeBytes(ob);
    }

    const actual = h.finalize();
    if (!actual.eql(expected)) {
        return ChecksumVerifyResult.mismatch(actual, expected, "Pack or index file checksum mismatch");
    }
    return ChecksumVerifyResult.matched(actual);
}

/// Read an entire file from disk into an owned byte slice using `cap:fs`.
pub fn readAllFileBytes(path: []const u8): ([]u8)? {
    if (path.len == 0 || !fsExists(path)) return null;
    const raw = fsReadFileSync(path) catch return null;
    return dupBytes(raw);
}

/// Compute hash of an arbitrary byte slice using `gix-hash`.
pub fn hashBytes(kind: HashKind, bytes: []const u8): ObjectId {
    let h = hasher(kind);
    h.update(bytes);
    return h.finalize();
}

/// Compare two `ObjectId`s lexicographically.
pub fn compareObjectIds(a: ObjectId, b: ObjectId): Ordering {
    return compareBytes(a.asSlice(), b.asSlice());
}

/// Check if an `ObjectId` matches a `Prefix`.
pub fn oidMatchesPrefix(oid: ObjectId, prefix: Prefix): bool {
    const cmp = prefix.cmpOid(oid.asSlice());
    return cmp == Ordering.Equal;
}

/// Statistics collected during pack traversal or integrity verification (`gix_pack::index::traverse::Statistics`).
pub struct TraverseStatistics {
    /// Average delta chain length across all objects in the pack.
    pub average_chain_length: f32,
    /// Distribution of object counts indexed by delta chain depth (bucket `i` = chain length `i`).
    pub objects_per_chain_length: [64]u32,
    /// Count of objects whose delta chain depth was `>= 64`.
    pub overflow_chain_count: u32,
    /// Total compressed bytes of all pack entries.
    pub total_compressed_entries_size: u64,
    /// Total decompressed bytes of all pack entries (including delta payloads).
    pub total_decompressed_entries_size: u64,
    /// Total size of all reconstructed final objects.
    pub total_object_size: u64,
    /// Total byte size of the pack file.
    pub pack_size: u64,
    /// Number of commit objects.
    pub num_commits: u32,
    /// Number of tree objects.
    pub num_trees: u32,
    /// Number of tag objects.
    pub num_tags: u32,
    /// Number of blob objects.
    pub num_blobs: u32,
    /// Sum of chain lengths for computing `average_chain_length`.
    pub total_chain_length: u64,

    pub static fn zero(pack_size: u64): TraverseStatistics {
        return TraverseStatistics{
            average_chain_length: 0.0,
            objects_per_chain_length: @splat(0),
            overflow_chain_count: 0,
            total_compressed_entries_size: 0,
            total_decompressed_entries_size: 0,
            total_object_size: 0,
            pack_size: pack_size,
            num_commits: 0,
            num_trees: 0,
            num_tags: 0,
            num_blobs: 0,
            total_chain_length: 0,
        };
    }

    pub fn totalObjects(): u32 {
        return _.num_commits + _.num_trees + _.num_tags + _.num_blobs;
    }

    pub fn record(
        *_,
        kind: ObjectKind,
        chain_len: u32,
        compressed_size: u64,
        decompressed_size: u64,
        object_size: u64,
    ) {
        if (kind == ObjectKind.Commit) {
            _.num_commits += 1;
        } else if (kind == ObjectKind.Tree) {
            _.num_trees += 1;
        } else if (kind == ObjectKind.Tag) {
            _.num_tags += 1;
        } else {
            _.num_blobs += 1;
        }

        if (chain_len < 64) {
            _.objects_per_chain_length[@as(usize, chain_len)] += 1;
        } else {
            _.overflow_chain_count += 1;
        }

        _.total_chain_length += @as(u64, chain_len);
        _.total_compressed_entries_size += compressed_size;
        _.total_decompressed_entries_size += decompressed_size;
        _.total_object_size += object_size;

        const total = _.totalObjects();
        if (total > 0) {
            _.average_chain_length = @as(f32, @floatFromInt(_.total_chain_length)) / @as(f32, @floatFromInt(total));
        }
    }

    pub fn merge(*_, other: TraverseStatistics) {
        let i: usize = 0;
        while (i < 64) {
            _.objects_per_chain_length[i] += other.objects_per_chain_length[i];
            i += 1;
        }
        _.overflow_chain_count += other.overflow_chain_count;
        _.total_compressed_entries_size += other.total_compressed_entries_size;
        _.total_decompressed_entries_size += other.total_decompressed_entries_size;
        _.total_object_size += other.total_object_size;
        _.num_commits += other.num_commits;
        _.num_trees += other.num_trees;
        _.num_tags += other.num_tags;
        _.num_blobs += other.num_blobs;
        _.total_chain_length += other.total_chain_length;

        const total = _.totalObjects();
        if (total > 0) {
            _.average_chain_length = @as(f32, @floatFromInt(_.total_chain_length)) / @as(f32, @floatFromInt(total));
        }
    }
}

/// Extract the parent directory of a file path (empty slice if none).
pub fn pathParent(path: []const u8): []const u8 {
    if (path.len == 0) return "";
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            if (i == 0) return path[0..1];
            return path[0..i];
        }
    }
    return "";
}

/// Join a directory path and a file name into an owned heap string.
pub fn joinPath(dir: []const u8, name: []const u8): []u8 {
    if (dir.len == 0) return dupBytes(name);
    if (name.len == 0) return dupBytes(dir);
    const has_sep = dir[dir.len - 1] == '/' || dir[dir.len - 1] == '\\';
    const extra: usize = if (has_sep) 0 else 1;
    let out = PackList<u8>.initCapacity(dir.len + extra + name.len);
    out.pushSlice(dir);
    if (!has_sep) {
        out.push('/');
    }
    out.pushSlice(name);
    return out.toOwnedSlice();
}

/// Replace the file extension of `path` (e.g. `.pack` -> `.idx` or `.idx` -> `.pack`).
/// Returns a newly allocated path string.
pub fn withExtension(path: []const u8, new_ext: []const u8): []u8 {
    let dot_pos: usize? = null;
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') break;
        if (path[i] == '.') {
            dot_pos = i;
            break;
        }
    }
    const base = if (dp := dot_pos) path[0..dp] else path;
    let out = PackList<u8>.initCapacity(base.len + 1 + new_ext.len);
    out.pushSlice(base);
    if (new_ext.len > 0) {
        if (new_ext[0] != '.') {
            out.push('.');
        }
        out.pushSlice(new_ext);
    }
    return out.toOwnedSlice();
}

/// Check whether `s` ends with `suffix`.
pub fn endsWith(s: []const u8, suffix: []const u8): bool {
    if (suffix.len > s.len) return false;
    return std.mem.eql(u8, s[s.len - suffix.len..s.len], suffix);
}

/// Check whether `s` starts with `prefix`.
pub fn startsWith(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

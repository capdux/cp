// Streaming pack input (BytesToEntries / EntriesToBytes / RefDelta lookup) and pack output generation (count / entry / bytes) (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Hasher, hasher, Ordering } from "gix-hash";
import { ObjectKind, computeObjectId } from "gix-object";
import {
    Offset,
    PackId,
    EntryRange,
    PackVersion,
    PackList,
    PackError,
    PackErrorKind,
    Location,
    InputMode,
    InputCompressionMode,
    OutputEntryMode,
    ObjectExpansion,
    InterruptFlag,
    ProgressCounter,
    compareObjectIds,
    dupBytes,
    freeBytes,
} from "./types.cp";
import {
    PACK_HEADER_SIZE,
    EntryHeader,
    EntryHeaderKind,
    PackEntry,
    decodePackHeader,
    encodePackHeader,
    decodePackEntryFromBytes,
    inflateZlibPrefix,
    deflateZlibAlloc,
    createDelta,
    computeCrc32,
} from "./data_entry.cp";
import {
    DataFile,
    RefBaseMap,
    ResolvedBaseKind,
} from "./data_file.cp";

// =============================================================================
// Streaming Pack Input (`gix_pack::data::input`)
// =============================================================================

/// A single entry yielded while streaming through a pack file (`gix_pack::data::input::Entry`).
pub struct InputEntry {
    pub header: EntryHeader,
    pub header_size: u16,
    pub decompressed_size: u64,
    /// Optional compressed zlib bytes (populated when `InputCompressionMode.KeepCompressed`).
    pub compressed: ([]u8)?,
    /// Total compressed byte count in the pack stream.
    pub compressed_size: usize,
    /// CRC32 over the raw entry header + compressed bytes.
    pub crc32: u32,
    /// Absolute offset of this entry's header in the pack stream.
    pub pack_offset: Offset,
    /// Populated with the pack's trailing checksum on the final entry yielded.
    pub trailer: ObjectId?,

    pub fn deinit(*_) {
        if (c := _.compressed) {
            freeBytes(c);
            _.compressed = null;
        }
    }

    /// Total encoded size of this entry (header + compressed data) in bytes.
    pub fn totalEncodedSize(): usize {
        return @as(usize, _.header_size) + _.compressed_size;
    }

    pub fn clone(): InputEntry {
        let comp: ([]u8)? = null;
        if (c := _.compressed) {
            comp = dupBytes(c);
        }
        return InputEntry{
            header: _.header,
            header_size: _.header_size,
            decompressed_size: _.decompressed_size,
            compressed: comp,
            compressed_size: _.compressed_size,
            crc32: _.crc32,
            pack_offset: _.pack_offset,
            trailer: _.trailer,
        };
    }
}

/// Result of advancing `BytesToEntriesIter`.
pub struct NextInputEntryResult {
    pub has_entry: bool,
    pub entry: InputEntry,
    pub err: PackError,

    pub static fn done(): NextInputEntryResult {
        return NextInputEntryResult{
            has_entry: false,
            entry: InputEntry{
                header: EntryHeader.blob(),
                header_size: 0,
                decompressed_size: 0,
                compressed: null,
                compressed_size: 0,
                crc32: 0,
                pack_offset: 0,
                trailer: null,
            },
            err: PackError.ok(),
        };
    }

    pub static fn item(e: InputEntry): NextInputEntryResult {
        return NextInputEntryResult{
            has_entry: true,
            entry: e,
            err: PackError.ok(),
        };
    }

    pub static fn failure(err: PackError): NextInputEntryResult {
        return NextInputEntryResult{
            has_entry: false,
            entry: InputEntry{
                header: EntryHeader.blob(),
                header_size: 0,
                decompressed_size: 0,
                compressed: null,
                compressed_size: 0,
                crc32: 0,
                pack_offset: 0,
                trailer: null,
            },
            err: err,
        };
    }
}

/// Result of initializing a `BytesToEntriesIter`.
pub struct InitBytesToEntriesResult {
    pub ok: bool,
    pub iter: BytesToEntriesIter,
    pub err: PackError,
}

/// Result of encoding `InputEntry` items back into `.pack` bytes.
pub struct EncodePackResult {
    pub ok: bool,
    pub pack_bytes: []u8,
    pub checksum: ObjectId,
    pub err: PackError,

    pub fn deinit(*_) {
        freeBytes(_.pack_bytes);
        _.pack_bytes = dupBytes("");
    }
}

/// Result of resolving thin-pack REF_DELTA entries.
pub struct ThinPackResolveResult {
    pub ok: bool,
    pub appended_bases: u32,
    pub err: PackError,
}

/// Streaming iterator converting raw pack bytes into a sequence of `InputEntry` items
/// (`gix_pack::data::input::BytesToEntriesIter`).
pub struct BytesToEntriesIter {
    src: []const u8,
    pos: usize,
    pub version: PackVersion,
    pub num_objects: u32,
    objects_read: u32,
    pub object_hash: HashKind,
    pub mode: InputMode,
    pub compression_mode: InputCompressionMode,
    pub alloc_limit_bytes: usize?,
    hasher_state: Hasher,
    trailer_verified: bool,
    pub pack_checksum: ObjectId?,

    /// Initialize a streaming pack parser over `pack_bytes`.
    pub static fn init(
        pack_bytes: []const u8,
        mode: InputMode,
        compression_mode: InputCompressionMode,
        object_hash: HashKind,
    ): InitBytesToEntriesResult {
        const hdr = decodePackHeader(pack_bytes);
        if (!hdr.ok) {
            return InitBytesToEntriesResult{
                ok: false,
                iter: BytesToEntriesIter{
                    src: pack_bytes,
                    pos: 0,
                    version: PackVersion.V2,
                    num_objects: 0,
                    objects_read: 0,
                    object_hash: object_hash,
                    mode: mode,
                    compression_mode: compression_mode,
                    alloc_limit_bytes: null,
                    hasher_state: hasher(object_hash),
                    trailer_verified: false,
                    pack_checksum: null,
                },
                err: hdr.err,
            };
        }
        let h = hasher(object_hash);
        h.update(pack_bytes[0..PACK_HEADER_SIZE]);
        return InitBytesToEntriesResult{
            ok: true,
            iter: BytesToEntriesIter{
                src: pack_bytes,
                pos: PACK_HEADER_SIZE,
                version: hdr.version,
                num_objects: hdr.num_objects,
                objects_read: 0,
                object_hash: object_hash,
                mode: mode,
                compression_mode: compression_mode,
                alloc_limit_bytes: null,
                hasher_state: h,
                trailer_verified: false,
                pack_checksum: null,
            },
            err: PackError.ok(),
        };
    }

    pub fn remainingObjects(): u32 {
        if (_.objects_read >= _.num_objects) return 0;
        return _.num_objects - _.objects_read;
    }

    pub fn currentOffset(): Offset {
        return @as(Offset, _.pos);
    }

    /// Advance the iterator and decode the next `InputEntry`.
    pub fn next(*_): NextInputEntryResult {
        if (_.objects_read >= _.num_objects) {
            if (!_.trailer_verified) {
                const terr = _.verifyTrailer();
                if (terr.isErr()) return NextInputEntryResult.failure(terr);
            }
            return NextInputEntryResult.done();
        }

        const hash_len = _.object_hash.lenInBytes();
        const limit = if (_.mode == InputMode.Restore)
            _.src.len
        else if (_.src.len >= hash_len)
            _.src.len - hash_len
        else
            0;

        if (_.pos >= limit) {
            return NextInputEntryResult.failure(
                PackError.atOffset(PackErrorKind.CorruptEntry, "Unexpected EOF before all pack objects were read", @as(Offset, _.pos)),
            );
        }

        const entry_start = _.pos;
        const decoded = decodePackEntryFromBytes(_.src[entry_start..limit], @as(Offset, entry_start), _.object_hash);
        if (!decoded.ok) {
            return NextInputEntryResult.failure(decoded.err);
        }
        const entry = decoded.entry;
        const data_start: usize = @as(usize, @intCast(entry.data_offset));
        if (data_start >= limit) {
            return NextInputEntryResult.failure(
                PackError.atOffset(PackErrorKind.CorruptEntry, "Pack entry compressed data starts past pack end", entry.data_offset),
            );
        }

        let inf = inflateZlibPrefix(_.src[data_start..limit], _.alloc_limit_bytes);
        if (!inf.ok) {
            return NextInputEntryResult.failure(inf.err);
        }
        const decomp_len = inf.data.len;
        const comp_len = inf.bytes_consumed;
        inf.deinit();

        if (@as(u64, decomp_len) != entry.decompressed_size) {
            return NextInputEntryResult.failure(
                PackError.mismatch(
                    PackErrorKind.SizeMismatch,
                    "Pack stream entry decompressed size mismatch",
                    entry.decompressed_size,
                    @as(u64, decomp_len),
                ),
            );
        }

        const entry_end = data_start + comp_len;
        const raw_entry_bytes = _.src[entry_start..entry_end];
        const entry_crc = computeCrc32(raw_entry_bytes);
        _.hasher_state.update(raw_entry_bytes);
        _.pos = entry_end;
        _.objects_read += 1;

        let comp_opt: ([]u8)? = null;
        if (_.compression_mode == InputCompressionMode.KeepCompressed) {
            comp_opt = dupBytes(_.src[data_start..entry_end]);
        }

        let trailer_opt: ObjectId? = null;
        if (_.objects_read == _.num_objects) {
            const terr = _.verifyTrailer();
            if (terr.isErr()) {
                if (c := comp_opt) freeBytes(c);
                return NextInputEntryResult.failure(terr);
            }
            trailer_opt = _.pack_checksum;
        }

        return NextInputEntryResult.item(InputEntry{
            header: entry.header,
            header_size: entry.encoded_header_size,
            decompressed_size: entry.decompressed_size,
            compressed: comp_opt,
            compressed_size: comp_len,
            crc32: entry_crc,
            pack_offset: @as(Offset, entry_start),
            trailer: trailer_opt,
        });
    }

    fn verifyTrailer(*_): PackError {
        const computed = _.hasher_state.finalize();
        _.trailer_verified = true;
        if (_.mode == InputMode.Restore) {
            _.pack_checksum = computed;
            return PackError.ok();
        }
        const hash_len = _.object_hash.lenInBytes();
        if (_.pos + hash_len > _.src.len) {
            return PackError.fail(PackErrorKind.CorruptHeader, "Pack file is missing its trailing checksum");
        }
        const stored = ObjectId.tryFromBytes(_.src[_.pos.._.pos + hash_len]) ?? return PackError.fail(
            PackErrorKind.CorruptHeader,
            "Invalid pack trailing checksum bytes",
        );
        if (_.mode == InputMode.Verify && !computed.eql(stored)) {
            return PackError.fail(PackErrorKind.ChecksumMismatch, "Pack stream trailing checksum mismatch");
        }
        _.pack_checksum = stored;
        return PackError.ok();
    }
}

/// Serialize a list of `InputEntry` items (with `KeepCompressed` payloads) back into a valid `.pack` buffer
/// (`gix_pack::data::input::EntriesToBytesIter`).
pub fn encodeInputEntriesToPack(
    entries: []const InputEntry,
    version: PackVersion,
    object_hash: HashKind,
): EncodePackResult {
    let out = PackList<u8>.initCapacity(PACK_HEADER_SIZE + entries.len * 64 + object_hash.lenInBytes());
    const hdr = encodePackHeader(version, @as(u32, @intCast(entries.len)));
    out.pushSlice(hdr[0..PACK_HEADER_SIZE]);

    let i: usize = 0;
    while (i < entries.len) {
        const e = entries[i];
        if (comp := e.compressed) {
            * = e.header.writeTo(e.decompressed_size, &out);
            out.pushSlice(comp);
        } else {
            out.deinit();
            return EncodePackResult{
                ok: false,
                pack_bytes: dupBytes(""),
                checksum: ObjectId.nullId(object_hash),
                err: PackError.fail(PackErrorKind.CorruptEntry, "InputEntry missing compressed bytes for encoding"),
            };
        }
        i += 1;
    }

    let h = hasher(object_hash);
    h.update(out.asSlice());
    const digest = h.finalize();
    out.pushSlice(digest.asSlice());

    return EncodePackResult{
        ok: true,
        pack_bytes: out.toOwnedSlice(),
        checksum: digest,
        err: PackError.ok(),
    };
}

/// Complete a thin pack's `InputEntry` list by appending any missing `REF_DELTA` base objects
/// found in `ref_map` (`gix_pack::data::input::LookupRefDeltaObjectsIter`).
pub fn resolveThinPackRefDeltas(
    entries: *PackList<InputEntry>,
    ref_map: *const RefBaseMap,
): ThinPackResolveResult {
    let appended: u32 = 0;
    let known_ids = PackList<ObjectId>.init();
    defer known_ids.deinit();

    let i: usize = 0;
    while (i < entries.len()) {
        const e = entries.items.items[i];
        if (e.header.kind == EntryHeaderKind.RefDelta) {
            const base_id = e.header.base_id;
            let already_added = false;
            let k: usize = 0;
            while (k < known_ids.len()) {
                if (known_ids.items.items[k].eql(base_id)) {
                    already_added = true;
                    break;
                }
                k += 1;
            }
            if (!already_added) {
                let resolved = ref_map.resolve(base_id);
                if (resolved.kind == ResolvedBaseKind.OutOfPackData) {
                    const comp_opt = deflateZlibAlloc(resolved.data);
                    if (comp := comp_opt) {
                        const hdr = EntryHeader.fromObjectKind(resolved.obj_kind);
                        let hdr_buf = PackList<u8>.initCapacity(16);
                        const hlen = hdr.writeTo(@as(u64, resolved.data.len), &hdr_buf);
                        hdr_buf.pushSlice(comp);
                        const entry_crc = computeCrc32(hdr_buf.asSlice());
                        hdr_buf.deinit();

                        entries.push(InputEntry{
                            header: hdr,
                            header_size: @as(u16, @intCast(hlen)),
                            decompressed_size: @as(u64, resolved.data.len),
                            compressed: comp,
                            compressed_size: comp.len,
                            crc32: entry_crc,
                            pack_offset: 0,
                            trailer: null,
                        });
                        known_ids.push(base_id);
                        appended += 1;
                    } else {
                        resolved.deinit();
                        return ThinPackResolveResult{
                            ok: false,
                            appended_bases: appended,
                            err: PackError.fail(PackErrorKind.CorruptZlib, "Failed to compress thin-pack base object"),
                        };
                    }
                }
                resolved.deinit();
            }
        }
        i += 1;
    }

    return ThinPackResolveResult{ ok: true, appended_bases: appended, err: PackError.ok() };
}

// =============================================================================
// Pack Output Generation (`gix_pack::data::output`)
// =============================================================================

/// Describes an object's location for pack generation (`gix_pack::data::output::count::Object`).
pub struct CountObject {
    pub id: ObjectId,
    pub location: Location?,

    pub static fn loose(id: ObjectId): CountObject {
        return CountObject{ id: id, location: null };
    }

    pub static fn fromPacked(id: ObjectId, loc: Location): CountObject {
        return CountObject{ id: id, location: loc };
    }
}

/// Statistics collected while counting objects for pack generation (`gix_pack::data::output::count::objects::Outcome`).
pub struct CountStatistics {
    pub input_objects: usize,
    pub expanded_objects: usize,
    pub decoded_objects: usize,
    pub total_objects: usize,

    pub static fn zero(): CountStatistics {
        return CountStatistics{
            input_objects: 0,
            expanded_objects: 0,
            decoded_objects: 0,
            total_objects: 0,
        };
    }
}

/// Options controlling object counting (`gix_pack::data::output::count::objects::Options`).
pub struct CountOptions {
    pub expansion: ObjectExpansion,
    pub deduplicate: bool,

    pub static fn defaultOptions(): CountOptions {
        return CountOptions{
            expansion: ObjectExpansion.None,
            deduplicate: true,
        };
    }
}

/// Collects and deduplicates `CountObject` items to be written into a new packfile.
pub struct ObjectCounter {
    pub objects: PackList<CountObject>,
    pub stats: CountStatistics,
    pub options: CountOptions,

    pub static fn init(options: CountOptions): ObjectCounter {
        return ObjectCounter{
            objects: PackList<CountObject>.init(),
            stats: CountStatistics.zero(),
            options: options,
        };
    }

    pub fn deinit(*_) {
        _.objects.deinit();
    }

    pub fn contains(id: ObjectId): bool {
        let i: usize = 0;
        while (i < _.objects.len()) {
            if (_.objects.items.items[i].id.eql(id)) return true;
            i += 1;
        }
        return false;
    }

    pub fn add(*_, obj: CountObject): bool {
        _.stats.input_objects += 1;
        if (_.options.deduplicate && _.contains(obj.id)) {
            return false;
        }
        _.objects.push(obj);
        _.stats.total_objects = _.objects.len();
        return true;
    }

    /// Sort counted objects by `(pack_id, entry_range.start)` for optimal locality when reusing pack slices,
    /// placing loose objects last ordered by OID.
    pub fn sortForPackLocality(*_) {
        const n = _.objects.len();
        if (n < 2) return;
        let i: usize = 1;
        while (i < n) {
            const key = _.objects.items.items[i];
            let j = i;
            while (j > 0 && countObjectComesBefore(key, _.objects.items.items[j - 1])) {
                _.objects.items.items[j] = _.objects.items.items[j - 1];
                j -= 1;
            }
            _.objects.items.items[j] = key;
            i += 1;
        }
    }
}

fn countObjectComesBefore(a: CountObject, b: CountObject): bool {
    if (la := a.location) {
        if (lb := b.location) {
            if (la.pack_id != lb.pack_id) return la.pack_id < lb.pack_id;
            return la.entry_range.start < lb.entry_range.start;
        }
        return true;
    }
    if (b.location != null) return false;
    return compareObjectIds(a.id, b.id) == Ordering.Less;
}

/// Kind of a pack output entry (`gix_pack::data::output::entry::Kind`).
pub enum OutputEntryKind {
    Base,
    DeltaRef,
    DeltaOfs,
}

/// An encoded entry ready to be written into a `.pack` stream (`gix_pack::data::output::Entry`).
pub struct OutputEntry {
    pub id: ObjectId,
    pub kind: OutputEntryKind,
    pub obj_kind: ObjectKind,
    pub base_id: ObjectId,
    pub base_index: usize,
    pub decompressed_size: u64,
    pub compressed_data: []u8,

    pub static fn baseObject(id: ObjectId, obj_kind: ObjectKind, raw_payload: []const u8): OutputEntry? {
        const comp = deflateZlibAlloc(raw_payload) ?? return null;
        return OutputEntry{
            id: id,
            kind: OutputEntryKind.Base,
            obj_kind: obj_kind,
            base_id: ObjectId.nullSha1(),
            base_index: 0,
            decompressed_size: @as(u64, raw_payload.len),
            compressed_data: comp,
        };
    }

    pub static fn ofsDeltaObject(
        id: ObjectId,
        base_index: usize,
        base_payload: []const u8,
        target_payload: []const u8,
    ): OutputEntry? {
        const delta = createDelta(base_payload, target_payload);
        defer freeBytes(delta);
        const comp = deflateZlibAlloc(delta) ?? return null;
        return OutputEntry{
            id: id,
            kind: OutputEntryKind.DeltaOfs,
            obj_kind: ObjectKind.Blob,
            base_id: ObjectId.nullSha1(),
            base_index: base_index,
            decompressed_size: @as(u64, delta.len),
            compressed_data: comp,
        };
    }

    pub static fn refDeltaObject(
        id: ObjectId,
        base_id: ObjectId,
        base_payload: []const u8,
        target_payload: []const u8,
    ): OutputEntry? {
        const delta = createDelta(base_payload, target_payload);
        defer freeBytes(delta);
        const comp = deflateZlibAlloc(delta) ?? return null;
        return OutputEntry{
            id: id,
            kind: OutputEntryKind.DeltaRef,
            obj_kind: ObjectKind.Blob,
            base_id: base_id,
            base_index: 0,
            decompressed_size: @as(u64, delta.len),
            compressed_data: comp,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.compressed_data);
        _.compressed_data = dupBytes("");
    }
}

/// Statistics collected while writing pack output entries (`gix_pack::data::output::entry::iter_from_counts::Outcome`).
pub struct OutputStatistics {
    pub objects_copied_from_pack: usize,
    pub objects_compressed: usize,
    pub objects_delta_encoded: usize,
    pub total_written_bytes: usize,

    pub static fn zero(): OutputStatistics {
        return OutputStatistics{
            objects_copied_from_pack: 0,
            objects_compressed: 0,
            objects_delta_encoded: 0,
            total_written_bytes: 0,
        };
    }
}

/// Metadata recorded for each written entry by `PackBytesBuilder`.
pub struct WrittenEntryMeta {
    pub id: ObjectId,
    pub pack_offset: Offset,
    pub crc32: u32,
    pub encoded_size: usize,
}

/// Result of finalizing a `PackBytesBuilder`.
pub struct BuiltPackResult {
    pub ok: bool,
    pub pack_bytes: []u8,
    pub checksum: ObjectId,
    pub entries: PackList<WrittenEntryMeta>,
    pub stats: OutputStatistics,
    pub err: PackError,

    pub fn deinit(*_) {
        freeBytes(_.pack_bytes);
        _.pack_bytes = dupBytes("");
        _.entries.deinit();
    }
}

/// High-level packfile generator writing a PACK header, base/OFS_DELTA/REF_DELTA entries,
/// and the trailing SHA-1/SHA-256 checksum (`gix_pack::data::output::bytes::FromEntriesIter`).
pub struct PackBytesBuilder {
    version: PackVersion,
    object_hash: HashKind,
    entries: PackList<OutputEntry>,
    pub stats: OutputStatistics,

    pub static fn init(version: PackVersion, object_hash: HashKind): PackBytesBuilder {
        return PackBytesBuilder{
            version: version,
            object_hash: object_hash,
            entries: PackList<OutputEntry>.init(),
            stats: OutputStatistics.zero(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            if (p := _.entries.getPtr(i)) p.deinit();
            i += 1;
        }
        _.entries.deinit();
    }

    /// Add a full base object (`Blob`, `Tree`, `Commit`, or `Tag`), returning its entry index.
    pub fn addObject(*_, kind: ObjectKind, payload: []const u8): usize? {
        const oid = computeObjectId(_.object_hash, kind, payload);
        const entry = OutputEntry.baseObject(oid, kind, payload) ?? return null;
        const idx = _.entries.len();
        _.entries.push(entry);
        _.stats.objects_compressed += 1;
        return idx;
    }

    /// Add an `OFS_DELTA` entry referencing an earlier entry at `base_index` in this builder.
    pub fn addOfsDelta(
        *_,
        kind: ObjectKind,
        base_index: usize,
        base_payload: []const u8,
        target_payload: []const u8,
    ): usize? {
        if (base_index >= _.entries.len()) return null;
        const oid = computeObjectId(_.object_hash, kind, target_payload);
        const entry = OutputEntry.ofsDeltaObject(oid, base_index, base_payload, target_payload) ?? return null;
        const idx = _.entries.len();
        _.entries.push(entry);
        _.stats.objects_delta_encoded += 1;
        return idx;
    }

    /// Add a `REF_DELTA` entry referencing `base_id` (either earlier in this pack or external in a thin pack).
    pub fn addRefDelta(
        *_,
        kind: ObjectKind,
        base_id: ObjectId,
        base_payload: []const u8,
        target_payload: []const u8,
    ): usize? {
        const oid = computeObjectId(_.object_hash, kind, target_payload);
        const entry = OutputEntry.refDeltaObject(oid, base_id, base_payload, target_payload) ?? return null;
        const idx = _.entries.len();
        _.entries.push(entry);
        _.stats.objects_delta_encoded += 1;
        return idx;
    }

    /// Add a pre-constructed `OutputEntry`.
    pub fn addOutputEntry(*_, entry: OutputEntry): usize {
        const idx = _.entries.len();
        _.entries.push(entry);
        return idx;
    }

    /// Finalize and encode all queued entries into a complete `.pack` byte buffer with trailing checksum.
    pub fn build(*_): BuiltPackResult {
        let out = PackList<u8>.initCapacity(PACK_HEADER_SIZE + _.entries.len() * 64 + _.object_hash.lenInBytes());
        let meta = PackList<WrittenEntryMeta>.initCapacity(_.entries.len());

        const hdr = encodePackHeader(_.version, @as(u32, @intCast(_.entries.len())));
        out.pushSlice(hdr[0..PACK_HEADER_SIZE]);

        let i: usize = 0;
        while (i < _.entries.len()) {
            const e = _.entries.items.items[i];
            const entry_start: usize = out.len();

            let entry_hdr = EntryHeader.fromObjectKind(e.obj_kind);
            if (e.kind == OutputEntryKind.DeltaOfs) {
                if (e.base_index >= meta.len()) {
                    out.deinit();
                    meta.deinit();
                    return BuiltPackResult{
                        ok: false,
                        pack_bytes: dupBytes(""),
                        checksum: ObjectId.nullId(_.object_hash),
                        entries: PackList<WrittenEntryMeta>.init(),
                        stats: _.stats,
                        err: PackError.fail(PackErrorKind.CorruptEntry, "OFS_DELTA base_index must refer to an earlier entry"),
                    };
                }
                const base_off = meta.items.items[e.base_index].pack_offset;
                const dist: u64 = @as(u64, entry_start) - @as(u64, base_off);
                entry_hdr = EntryHeader.ofsDelta(dist);
            } else if (e.kind == OutputEntryKind.DeltaRef) {
                entry_hdr = EntryHeader.refDelta(e.base_id);
            }

            * = entry_hdr.writeTo(e.decompressed_size, &out);
            out.pushSlice(e.compressed_data);

            const entry_end = out.len();
            const entry_crc = computeCrc32(out.asSlice()[entry_start..entry_end]);
            meta.push(WrittenEntryMeta{
                id: e.id,
                pack_offset: @as(Offset, entry_start),
                crc32: entry_crc,
                encoded_size: entry_end - entry_start,
            });
            i += 1;
        }

        let h = hasher(_.object_hash);
        h.update(out.asSlice());
        const digest = h.finalize();
        out.pushSlice(digest.asSlice());

        _.stats.total_written_bytes = out.len();
        return BuiltPackResult{
            ok: true,
            pack_bytes: out.toOwnedSlice(),
            checksum: digest,
            entries: meta,
            stats: _.stats,
            err: PackError.ok(),
        };
    }
}

// Null/hashing Git object writer (`Sink`) that computes SHA-1/SHA-256 object IDs without persisting (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { compressZlib } from "cap:deflate";
import {
    HashKind,
    ObjectId,
    Hasher,
    hasher,
    ObjectKind,
    encodeLooseHeader,
    OdbList,
    OdbError,
    OdbErrorKind,
    CompressionLevel,
    WriteResult,
    freeBytes,
} from "./types.cp";
import { DEFAULT_LOOSE_DECOMPRESS_LIMIT } from "./loose.cp";

/// Cumulative telemetry recorded by a `Sink` instance.
pub struct SinkStats {
    pub objects_written: u64,
    pub raw_bytes_hashed: u64,
    pub compressed_bytes_discarded: u64,

    pub static fn zero(): SinkStats {
        return SinkStats{
            objects_written: 0,
            raw_bytes_hashed: 0,
            compressed_bytes_discarded: 0,
        };
    }
}

/// An object database equivalent to `/dev/null`, computing content-addressed Git object IDs
/// and dropping all written object bytes without persisting them (mirrors `gix_odb::Sink`).
///
/// Optionally compresses each object through zlib (`cap:zlib`) to match the CPU workload
/// and compression ratio measurement of writing to a `LooseStore`.
pub struct Sink {
    pub object_hash: HashKind,
    pub compression: CompressionLevel?,
    pub stats: SinkStats,

    /// Create a new `Sink` with compression disabled.
    pub static fn new(object_hash: HashKind): Sink {
        return Sink{
            object_hash: object_hash,
            compression: null,
            stats: SinkStats.zero(),
        };
    }

    /// Return a copy of this `Sink` with compression configured to `level` (or `null` to disable).
    pub fn compress(level: CompressionLevel?): Sink {
        return Sink{
            object_hash: _.object_hash,
            compression: level,
            stats: _.stats,
        };
    }

    /// Mutably configure compression level on this `Sink`.
    pub fn setCompression(*_, level: CompressionLevel?) {
        _.compression = level;
    }

    pub fn isCompressing(): bool {
        return _.compression != null;
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    pub fn getStats(): SinkStats {
        return _.stats;
    }

    pub fn resetStats(*_) {
        _.stats = SinkStats.zero();
    }

    /// Optionally run zlib compression over `<header><payload>` and discard the output.
    fn possiblyCompress(*_, hdr: []const u8, payload: []const u8): OdbError {
        if (level := _.compression) {
            * = level;
            let raw = OdbList<u8>.withCapacity(hdr.len + payload.len);
            raw.pushSlice(hdr);
            raw.pushSlice(payload);
            const compressed = compressZlib(std.heap.page_allocator, raw.asSlice()) catch {
                raw.deinit();
                return OdbError.fail(OdbErrorKind.CorruptZlib, "Sink failed to compress object");
            };
            _.stats.compressed_bytes_discarded += @as(u64, compressed.len);
            freeBytes(compressed);
            raw.deinit();
        }
        return OdbError.ok();
    }

    /// Hash `kind` + `payload` (and optionally compress it) and return the computed `ObjectId`.
    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        const hdr = encodeLooseHeader(kind, @as(u64, payload.len));
        const hdr_slice = hdr.asSlice();

        let h = hasher(_.object_hash);
        h.update(hdr_slice);
        h.update(payload);
        const id = h.tryFinalize();

        const comp_err = _.possiblyCompress(hdr_slice, payload);
        if (comp_err.isErr()) {
            return WriteResult.failure(comp_err);
        }

        _.stats.objects_written += 1;
        _.stats.raw_bytes_hashed += @as(u64, hdr_slice.len + payload.len);
        return WriteResult.success(id);
    }

    /// Alias for `writeBuf`.
    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.writeBuf(kind, payload);
    }

    /// Discard `kind` + `payload` with a known `id` (skips hashing, still runs optional compression).
    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        const hdr = encodeLooseHeader(kind, @as(u64, payload.len));
        const hdr_slice = hdr.asSlice();

        const comp_err = _.possiblyCompress(hdr_slice, payload);
        if (comp_err.isErr()) {
            return WriteResult.failure(comp_err);
        }

        _.stats.objects_written += 1;
        return WriteResult.success(id);
    }

    /// Stream-checked variant verifying `payload.len == size` before hashing and discarding.
    pub fn writeStream(*_, kind: ObjectKind, size: u64, payload: []const u8): WriteResult {
        if (@as(u64, payload.len) != size) {
            return WriteResult.failure(OdbError.sizeMismatch(@as(u64, payload.len), size));
        }
        return _.writeBuf(kind, payload);
    }

    /// Stream-checked variant with a known `ObjectId`.
    pub fn writeStreamWithKnownId(*_, kind: ObjectKind, size: u64, payload: []const u8, id: ObjectId): WriteResult {
        if (@as(u64, payload.len) != size) {
            return WriteResult.failure(OdbError.sizeMismatch(@as(u64, payload.len), size));
        }
        return _.writeBufWithKnownId(kind, payload, id);
    }

    /// Incrementally hash a multi-chunk object payload without materializing a contiguous buffer
    /// (unless compression is enabled).
    pub fn writeChunks(*_, kind: ObjectKind, chunks: []const []const u8): WriteResult {
        let total_len: usize = 0;
        let i: usize = 0;
        while (i < chunks.len) {
            total_len += chunks[i].len;
            i += 1;
        }
        const hdr = encodeLooseHeader(kind, @as(u64, total_len));
        const hdr_slice = hdr.asSlice();

        let h = hasher(_.object_hash);
        h.update(hdr_slice);
        i = 0;
        while (i < chunks.len) {
            h.update(chunks[i]);
            i += 1;
        }
        const id = h.tryFinalize();

        if (_.compression != null) {
            let body = OdbList<u8>.withCapacity(total_len);
            i = 0;
            while (i < chunks.len) {
                body.pushSlice(chunks[i]);
                i += 1;
            }
            const comp_err = _.possiblyCompress(hdr_slice, body.asSlice());
            body.deinit();
            if (comp_err.isErr()) {
                return WriteResult.failure(comp_err);
            }
        }

        _.stats.objects_written += 1;
        _.stats.raw_bytes_hashed += @as(u64, hdr_slice.len + total_len);
        return WriteResult.success(id);
    }
}

/// Create a new `Sink` with compression disabled (mirrors `gix_odb::sink`).
pub fn sink(object_hash: HashKind): Sink {
    return Sink.new(object_hash);
}

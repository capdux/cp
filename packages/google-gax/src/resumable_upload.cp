// packages/google-gax/src/resumable_upload.cp
// Pure-CP port of `google-gax@6.18.0` `src/resumableUpload.js` and `src/resumableSourceFromFile.js`:
// Google Cloud Resumable Upload protocol, 256 KiB chunking, Content-Range, 308 Resume Incomplete, CRC32C.

const std = @import("std");
import { trim } from "cap:ascii";

/// Minimum chunk size required by Google Cloud Resumable Upload API (256 KiB).
pub const MIN_CHUNK_SIZE: usize = 256 * 1024;
pub const DEFAULT_CHUNK_SIZE: usize = 8 * 1024 * 1024;

/// State of a Google Cloud Resumable Upload session.
pub enum UploadState {
    Init = 0,
    SessionStarted = 1,
    Uploading = 2,
    Completed = 3,
    Failed = 4,
    Cancelled = 5,
}

/// Configuration for initiating a resumable upload (`ResumableUploadConfig`).
pub struct ResumableUploadConfig {
    pub bucket: string = "";
    pub objectName: string = "";
    pub contentType: string = "application/octet-stream";
    pub totalSize: u64? = null;
    pub chunkSize: usize = DEFAULT_CHUNK_SIZE;
    pub origin: string = "";
    pub predefinedAcl: string = "";
    pub kmsKeyName: string = "";
    pub ifGenerationMatch: i64? = null;
    pub ifMetagenerationMatch: i64? = null;
    pub maxRetries: u32 = 5;
}

/// Align requested chunk size down to a valid multiple of 256 KiB (minimum 256 KiB).
pub fn alignChunkSize(requested: usize): usize {
    if (requested < MIN_CHUNK_SIZE) return MIN_CHUNK_SIZE;
    return (requested / MIN_CHUNK_SIZE) * MIN_CHUNK_SIZE;
}

/// Format HTTP `Content-Range` header for a chunk upload (`bytes <start>-<end>/<total|*>`)
/// or status query (`bytes */<total|*>`).
pub fn formatContentRange(alloc: std.mem.Allocator, start: u64, endInclusive: u64, totalSize: u64?): []u8! {
    if (tot := totalSize) {
        return std.fmt.allocPrint(alloc, "bytes {d}-{d}/{d}", .{ start, endInclusive, tot });
    }
    return std.fmt.allocPrint(alloc, "bytes {d}-{d}/*", .{ start, endInclusive });
}

/// Format HTTP `Content-Range` header for querying committed offset (`bytes */*` or `bytes */<total>`).
pub fn formatStatusQueryRange(alloc: std.mem.Allocator, totalSize: u64?): []u8! {
    if (tot := totalSize) {
        return std.fmt.allocPrint(alloc, "bytes */{d}", .{ tot });
    }
    return alloc.dupe(u8, "bytes */*");
}

/// Parse server `Range: bytes=0-<lastByte>` header from HTTP `308 Resume Incomplete` response.
/// Returns the next byte offset to upload (`lastByte + 1`).
pub fn parseResumeRangeHeader(header: string): u64? {
    const s = trim(header);
    const dash = std.mem.lastIndexOfScalar(u8, s, '-') orelse return null;
    const endStr = trim(s[dash + 1 ..]);
    const lastByte = std.fmt.parseInt(u64, endStr, 10) catch return null;
    return lastByte + 1;
}

/// Build the initial resumable upload session URI (`https://storage.googleapis.com/upload/storage/v1/b/<bucket>/o?uploadType=resumable&name=<object>`).
pub fn buildUploadInitUrl(alloc: std.mem.Allocator, cfg: ResumableUploadConfig, host: string): []u8! {
    const baseHost = if (host.len > 0) host else "storage.googleapis.com";
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    const head = try std.fmt.allocPrint(
        alloc,
        "https://{s}/upload/storage/v1/b/{s}/o?uploadType=resumable&name={s}",
        .{ baseHost, cfg.bucket, cfg.objectName },
    );
    defer alloc.free(head);
    try out.appendSlice(alloc, head);

    if (cfg.predefinedAcl.len > 0) {
        try out.appendSlice(alloc, "&predefinedAcl=");
        try out.appendSlice(alloc, cfg.predefinedAcl);
    }
    if (cfg.kmsKeyName.len > 0) {
        try out.appendSlice(alloc, "&kmsKeyName=");
        try out.appendSlice(alloc, cfg.kmsKeyName);
    }
    if (gen := cfg.ifGenerationMatch) {
        const s = try std.fmt.allocPrint(alloc, "&ifGenerationMatch={d}", .{ gen });
        defer alloc.free(s);
        try out.appendSlice(alloc, s);
    }
    if (mgen := cfg.ifMetagenerationMatch) {
        const s = try std.fmt.allocPrint(alloc, "&ifMetagenerationMatch={d}", .{ mgen });
        defer alloc.free(s);
        try out.appendSlice(alloc, s);
    }
    return out.toOwnedSlice(alloc);
}

/// Compute Castagnoli CRC32C checksum (used by GCS resumable uploads for integrity verification).
pub fn crc32c(data: []const u8): u32 {
    let crc: u32 = 0xffffffff;
    let i: usize = 0;
    while (i < data.len) {
        crc ^= u32(data[i]);
        let b: u8 = 0;
        while (b < 8) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0x82f63b78;
            } else {
                crc >>= 1;
            }
            b += 1;
        }
        i += 1;
    }
    return ~crc;
}

/// Next chunk slice bounds computed by `ResumableUploadSession`.
pub struct ChunkPlan {
    pub startOffset: u64 = 0;
    pub endOffsetInclusive: u64 = 0;
    pub length: usize = 0;
    pub isFinal: bool = false;
}

/// Stateful Google Cloud Resumable Upload controller (`ResumableUpload` in `src/resumableUpload.js`).
pub struct ResumableUploadSession {
    pub config: ResumableUploadConfig;
    pub state: UploadState;
    pub uploadUri: string;
    pub committedOffset: u64;
    pub chunkSize: usize;
    pub retriesUsed: u32;
    pub runningCrc32c: u32;

    pub static fn init(cfg: ResumableUploadConfig): ResumableUploadSession {
        return ResumableUploadSession{
            config: cfg,
            state: UploadState.Init,
            uploadUri: "",
            committedOffset: 0,
            chunkSize: alignChunkSize(cfg.chunkSize),
            retriesUsed: 0,
            runningCrc32c: 0,
        };
    }

    /// Record the `Location` upload URI returned by HTTP 200 session initiation.
    pub fn onSessionCreated(*_, locationUri: string) {
        _.uploadUri = locationUri;
        _.state = UploadState.SessionStarted;
    }

    /// Compute the next chunk bounds to transmit given available total bytes.
    pub fn nextChunkPlan(totalBytes: u64): ChunkPlan? {
        if (_.state == UploadState.Completed || _.state == UploadState.Failed || _.state == UploadState.Cancelled) {
            return null;
        }
        if (_.committedOffset >= totalBytes) return null;
        const remaining = totalBytes - _.committedOffset;
        const len: usize = if (remaining > u64(_.chunkSize)) _.chunkSize else usize(remaining);
        const endInc = _.committedOffset + u64(len) - 1;
        return ChunkPlan{
            startOffset: _.committedOffset,
            endOffsetInclusive: endInc,
            length: len,
            isFinal: (_.committedOffset + u64(len)) >= totalBytes,
        };
    }

    /// Process HTTP response status & optional `Range` header from a chunk PUT.
    /// Returns `true` if upload should continue (or retry), `false` if terminal (completed or failed).
    pub fn handleChunkResponse(*_, httpStatus: u16, rangeHeader: string, chunkLen: usize): bool {
        if (httpStatus == 200 || httpStatus == 201) {
            _.committedOffset += u64(chunkLen);
            _.state = UploadState.Completed;
            _.retriesUsed = 0;
            return false;
        }
        if (httpStatus == 308) {
            _.state = UploadState.Uploading;
            if (nextOff := parseResumeRangeHeader(rangeHeader)) {
                _.committedOffset = nextOff;
            } else {
                _.committedOffset += u64(chunkLen);
            }
            _.retriesUsed = 0;
            return true;
        }
        if (httpStatus == 408 || httpStatus == 429 || (httpStatus >= 500 && httpStatus < 600)) {
            _.retriesUsed += 1;
            if (_.retriesUsed <= _.config.maxRetries) {
                return true;
            }
        }
        _.state = UploadState.Failed;
        return false;
    }

    pub fn cancel(*_) {
        _.state = UploadState.Cancelled;
    }
}

// packages/google-gax/src/resumable_engine.cp
// Complete Google Cloud Resumable Upload protocol engine (`src/resumableUpload.js` + `resumableSourceFromFile.js`):
// X-Goog-Upload-* headers, X-Goog-Hash CRC32C/MD5 verification, checkpoint persistence, multipart upload,
// and chunked source abstraction.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { writeU32BE, readU32BE } from "cap:bin";
import { Base64 } from "cap:encoding";
import { crc32c, ResumableUploadConfig, UploadState, alignChunkSize, formatContentRange, formatStatusQueryRange, parseResumeRangeHeader, MIN_CHUNK_SIZE } from "./resumable_upload.cp";
import { KeyValueParam } from "./routing_header.cp";

/// Google Resumable Upload protocol header constants (`X-Goog-Upload-*`).
pub const HDR_UPLOAD_PROTOCOL: string = "x-goog-upload-protocol";
pub const HDR_UPLOAD_COMMAND: string = "x-goog-upload-command";
pub const HDR_UPLOAD_OFFSET: string = "x-goog-upload-offset";
pub const HDR_UPLOAD_STATUS: string = "x-goog-upload-status";
pub const HDR_UPLOAD_URL: string = "x-goog-upload-url";
pub const HDR_UPLOAD_CHUNK_GRANULARITY: string = "x-goog-upload-chunk-granularity";
pub const HDR_UPLOAD_CONTENT_TYPE: string = "x-upload-content-type";
pub const HDR_UPLOAD_CONTENT_LENGTH: string = "x-upload-content-length";
pub const HDR_GOOG_HASH: string = "x-goog-hash";

/// Server-reported `X-Goog-Upload-Status` states.
pub enum GoogUploadStatus {
    Active = 0,
    Final = 1,
    Cancelled = 2,
    Unknown = 3,
}

pub fn parseGoogUploadStatus(raw: string): GoogUploadStatus {
    const s = trim(raw);
    if (eqIgnoreCase(s, "active")) return GoogUploadStatus.Active;
    if (eqIgnoreCase(s, "final")) return GoogUploadStatus.Final;
    if (eqIgnoreCase(s, "cancelled")) return GoogUploadStatus.Cancelled;
    return GoogUploadStatus.Unknown;
}

/// Encode a 32-bit CRC32C checksum as base64 big-endian 4 bytes (GCS `crc32c=<b64>` format).
pub fn encodeCrc32cBase64(alloc: std.mem.Allocator, crcVal: u32): []u8! {
    let raw: [4]u8 = undefined;
    writeU32BE(&raw, 0, crcVal);
    return Base64.encodeAlloc(alloc, &raw);
}

/// Decode a base64 big-endian 4-byte GCS CRC32C checksum back to `u32`.
pub fn decodeCrc32cBase64(alloc: std.mem.Allocator, b64: string): u32?! {
    const raw = Base64.decodeAlloc(alloc, trim(b64)) catch return null;
    defer alloc.free(raw);
    if (raw.len != 4) return null;
    return readU32BE(raw, 0) ?? 0;
}

/// Parsed `x-goog-hash` header (`crc32c=..., md5=...`).
pub struct GoogHashHeader {
    pub crc32cB64: string = "";
    pub md5B64: string = "";
}

/// Parse a comma-separated `x-goog-hash` HTTP response header.
pub fn parseGoogHashHeader(header: string): GoogHashHeader {
    let out = GoogHashHeader{};
    let it = std.mem.splitScalar(u8, header, ',');
    while (partRaw := it.next()) {
        const part = trim(partRaw);
        if (std.mem.startsWith(u8, part, "crc32c=")) {
            out.crc32cB64 = part["crc32c=".len..];
        } else if (std.mem.startsWith(u8, part, "md5=")) {
            out.md5B64 = part["md5=".len..];
        }
    }
    return out;
}

/// Format an `x-goog-hash` header from optional CRC32C and MD5 base64 digests.
pub fn formatGoogHashHeader(alloc: std.mem.Allocator, crc32cB64: string, md5B64: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    if (crc32cB64.len > 0) {
        try out.appendSlice(alloc, "crc32c=");
        try out.appendSlice(alloc, crc32cB64);
    }
    if (md5B64.len > 0) {
        if (out.items.len > 0) try out.appendSlice(alloc, ", ");
        try out.appendSlice(alloc, "md5=");
        try out.appendSlice(alloc, md5B64);
    }
    return out.toOwnedSlice(alloc);
}

/// Verify payload bytes against a server `x-goog-hash` `crc32c=<b64>` header value.
pub fn verifyPayloadCrc32c(alloc: std.mem.Allocator, payload: []const u8, serverHashHeader: string): bool! {
    const parsed = parseGoogHashHeader(serverHashHeader);
    if (parsed.crc32cB64.len == 0) return true;
    const expected = (try decodeCrc32cBase64(alloc, parsed.crc32cB64)) orelse return false;
    return crc32c(payload) == expected;
}

/// Serializable resumable upload checkpoint for crash recovery / resuming across restarts.
pub struct UploadCheckpoint {
    pub uploadUri: string = "";
    pub bucket: string = "";
    pub objectName: string = "";
    pub committedOffset: u64 = 0;
    pub totalSize: u64 = 0;
    pub chunkSize: usize = MIN_CHUNK_SIZE;
    pub crc32cAccum: u32 = 0;

    /// Serialize checkpoint as a compact key=value text block.
    pub fn serialize(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(
            alloc,
            "uri={s}\nbucket={s}\nobject={s}\noffset={d}\ntotal={d}\nchunk={d}\ncrc32c={d}\n",
            .{ _.uploadUri, _.bucket, _.objectName, _.committedOffset, _.totalSize, _.chunkSize, _.crc32cAccum },
        );
    }

    /// Deserialize a checkpoint previously written by `serialize()`.
    pub static fn parse(raw: string): UploadCheckpoint {
        let cp = UploadCheckpoint{};
        let lines = std.mem.splitScalar(u8, raw, '\n');
        while (lineRaw := lines.next()) {
            const line = trim(lineRaw);
            const eq = std.mem.indexOfScalar(u8, line, '=') orelse continue;
            const k = line[0..eq];
            const v = line[eq + 1 ..];
            if (std.mem.eql(u8, k, "uri")) {
                cp.uploadUri = v;
            } else if (std.mem.eql(u8, k, "bucket")) {
                cp.bucket = v;
            } else if (std.mem.eql(u8, k, "object")) {
                cp.objectName = v;
            } else if (std.mem.eql(u8, k, "offset")) {
                cp.committedOffset = std.fmt.parseInt(u64, v, 10) catch 0;
            } else if (std.mem.eql(u8, k, "total")) {
                cp.totalSize = std.fmt.parseInt(u64, v, 10) catch 0;
            } else if (std.mem.eql(u8, k, "chunk")) {
                cp.chunkSize = std.fmt.parseInt(usize, v, 10) catch MIN_CHUNK_SIZE;
            } else if (std.mem.eql(u8, k, "crc32c")) {
                cp.crc32cAccum = std.fmt.parseInt(u32, v, 10) catch 0;
            }
        }
        return cp;
    }
}

/// In-memory byte source mimicking `resumableSourceFromFile.js` chunked slice reader.
pub struct ResumableByteSource {
    pub data: []const u8;
    pub contentType: string;

    pub static fn init(data: []const u8, contentType: string): ResumableByteSource {
        return ResumableByteSource{
            data: data,
            contentType: if (contentType.len > 0) contentType else "application/octet-stream",
        };
    }

    pub fn totalSize(): u64 {
        return u64(_.data.len);
    }

    /// Read a slice starting at `offset` with up to `maxLen` bytes.
    pub fn readSlice(offset: u64, maxLen: usize): []const u8 {
        if (offset >= u64(_.data.len)) return "";
        const start = usize(offset);
        const rem = _.data.len - start;
        const n = if (rem < maxLen) rem else maxLen;
        return _.data[start .. start + n];
    }

    pub fn fullCrc32c(): u32 {
        return crc32c(_.data);
    }
}

/// Build HTTP headers for starting a resumable upload session (`POST uploadType=resumable`).
pub fn buildStartSessionHeaders(alloc: std.mem.Allocator, cfg: ResumableUploadConfig): std.ArrayListUnmanaged(KeyValueParam)! {
    let hdrs: std.ArrayListUnmanaged(KeyValueParam) = .empty;
    errdefer hdrs.deinit(alloc);
    try hdrs.append(alloc, KeyValueParam{ key: HDR_UPLOAD_PROTOCOL, value: "resumable" });
    try hdrs.append(alloc, KeyValueParam{ key: HDR_UPLOAD_COMMAND, value: "start" });
    try hdrs.append(alloc, KeyValueParam{ key: HDR_UPLOAD_CONTENT_TYPE, value: cfg.contentType });
    if (cfg.origin.len > 0) {
        try hdrs.append(alloc, KeyValueParam{ key: "origin", value: cfg.origin });
    }
    return hdrs;
}

/// Build a `multipart/related` upload body combining JSON object metadata + raw media bytes
/// (used for fast single-request uploads < 5 MiB).
pub fn buildMultipartRelatedBody(
    alloc: std.mem.Allocator,
    boundary: string,
    metadataJson: string,
    contentType: string,
    mediaBytes: []const u8,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "--");
    try out.appendSlice(alloc, boundary);
    try out.appendSlice(alloc, "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n");
    try out.appendSlice(alloc, metadataJson);
    try out.appendSlice(alloc, "\r\n--");
    try out.appendSlice(alloc, boundary);
    try out.appendSlice(alloc, "\r\nContent-Type: ");
    try out.appendSlice(alloc, contentType);
    try out.appendSlice(alloc, "\r\n\r\n");
    try out.appendSlice(alloc, mediaBytes);
    try out.appendSlice(alloc, "\r\n--");
    try out.appendSlice(alloc, boundary);
    try out.appendSlice(alloc, "--\r\n");
    return out.toOwnedSlice(alloc);
}

/// High-level chunked upload driver coordinating `ResumableByteSource`, retries, and checkpoints.
pub struct ResumableUploadDriver {
    pub config: ResumableUploadConfig;
    pub state: UploadState;
    pub uploadUri: string;
    pub offset: u64;
    pub chunkSize: usize;
    pub chunksSent: u64;
    pub bytesUploaded: u64;
    pub retryCount: u32;
    pub lastStatusCode: u16;

    pub static fn init(cfg: ResumableUploadConfig): ResumableUploadDriver {
        return ResumableUploadDriver{
            config: cfg,
            state: UploadState.Init,
            uploadUri: "",
            offset: 0,
            chunkSize: alignChunkSize(cfg.chunkSize),
            chunksSent: 0,
            bytesUploaded: 0,
            retryCount: 0,
            lastStatusCode: 0,
        };
    }

    pub fn restoreFromCheckpoint(*_, cp: UploadCheckpoint) {
        _.uploadUri = cp.uploadUri;
        _.offset = cp.committedOffset;
        _.chunkSize = alignChunkSize(cp.chunkSize);
        _.state = UploadState.Uploading;
    }

    pub fn snapshotCheckpoint(totalSize: u64, crcVal: u32): UploadCheckpoint {
        return UploadCheckpoint{
            uploadUri: _.uploadUri,
            bucket: _.config.bucket,
            objectName: _.config.objectName,
            committedOffset: _.offset,
            totalSize: totalSize,
            chunkSize: _.chunkSize,
            crc32cAccum: crcVal,
        };
    }

    /// Prepare the next chunk slice and its `Content-Range` header.
    pub fn prepareNextChunk(alloc: std.mem.Allocator, src: ResumableByteSource): ([]u8)?! {
        const total = src.totalSize();
        if (_.offset >= total) return null;
        const slice = src.readSlice(_.offset, _.chunkSize);
        if (slice.len == 0) return null;
        const endInc = _.offset + u64(slice.len) - 1;
        return try formatContentRange(alloc, _.offset, endInc, total);
    }

    /// Record chunk HTTP response and advance state machine.
    pub fn applyChunkResponse(*_, httpStatus: u16, rangeHeader: string, chunkLen: usize): bool {
        _.lastStatusCode = httpStatus;
        _.chunksSent += 1;
        if (httpStatus == 200 || httpStatus == 201) {
            _.offset += u64(chunkLen);
            _.bytesUploaded += u64(chunkLen);
            _.state = UploadState.Completed;
            return false;
        }
        if (httpStatus == 308) {
            _.state = UploadState.Uploading;
            if (nextOff := parseResumeRangeHeader(rangeHeader)) {
                if (nextOff > _.offset) _.bytesUploaded += (nextOff - _.offset);
                _.offset = nextOff;
            } else {
                _.offset += u64(chunkLen);
                _.bytesUploaded += u64(chunkLen);
            }
            _.retryCount = 0;
            return true;
        }
        if (httpStatus == 408 || httpStatus == 429 || httpStatus >= 500) {
            _.retryCount += 1;
            if (_.retryCount <= _.config.maxRetries) return true;
        }
        _.state = UploadState.Failed;
        return false;
    }

    /// Compute exponential backoff delay in milliseconds for retry attempt `_.retryCount`.
    pub fn retryBackoffMs(): u64 {
        const shift: u6 = if (_.retryCount > 6) 6 else u6(_.retryCount);
        return @as(u64, 1000) << shift;
    }

    /// Build status-probe `Content-Range` header (`bytes */<total>`) after a network interruption.
    pub fn buildProbeRangeHeader(alloc: std.mem.Allocator, totalSize: u64?): []u8! {
        return formatStatusQueryRange(alloc, totalSize);
    }
}

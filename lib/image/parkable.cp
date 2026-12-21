// Source: cp/lib/image/parkable.cp
// Parkable image storage with LZ4 block compression, disk spill/reload backend,
// reference-counted reader locks, LRU memory budget eviction, and deadline scheduling.
// Modeled after moli-parkable-image (policy, registry, image, manager).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { mkdirAll, writeFile, readFile, unlink } from "cap:sys";

// ============================================================================
// Constants & Error Types
// ============================================================================

pub const DEFAULT_MIN_SIZE_TO_PARK: usize = 1024;
pub const DEFAULT_PARKING_DELAY_MS: u64 = 30000;
pub const DEFAULT_READER_RELEASE_DELAY_MS: u64 = 2000;

pub const LZ4_MIN_MATCH: usize = 4;
pub const LZ4_LAST_LITERALS: usize = 5;
pub const LZ4_MFLIMIT: usize = 12;
pub const LZ4_MAX_OFFSET: usize = 65535;
const LZ4_HASH_LOG: u6 = 12;
const LZ4_HASH_SHIFT: u5 = 20;
const LZ4_HASH_SIZE: usize = 4096;

fn emptyMutU8(): []u8 {
    unsafe {
        return @constCast(@as([]const u8, ""));
    }
}

pub const CODEC_RAW: u8 = 0;
pub const CODEC_LZ4: u8 = 1;

pub err ParkableImageError {
    OutOfMemory,
    ImageNotFound,
    ImageLocked,
    CorruptedData,
    DecompressionFailed,
    DiskUnavailable,
    DiskCapacityExceeded,
    DiskIoError,
    InvalidRange,
    UnlockUnderflow,
}

/// Lifecycle state of a parkable image.
pub enum ParkableImageState: u8 {
    Unparked = 0,
    Parked = 1,
    OnDisk = 2,
}

/// Detailed storage state matching moli-parkable-image diagnostics.
pub enum ParkableImageStorageState: u8 {
    Resident = 0,
    Parking = 1,
    ResidentWithDiskBackup = 2,
    Parked = 3,
    OnDisk = 4,
}

/// Outcome of a park attempt on an image.
pub enum ParkOutcome: u8 {
    Parked = 0,
    AlreadyParked = 1,
    BelowMinimum = 2,
    Delayed = 3,
    InUse = 4,
    Unavailable = 5,
}

/// Target storage tier when parking an image.
pub enum ParkMode: u8 {
    Lz4Memory = 0,
    DiskPool = 1,
    Auto = 2,
}

/// Storage backend kind for `ParkableDiskPool`.
pub enum DiskBackendKind: u8 {
    Memory = 0,
    Filesystem = 1,
}

// ============================================================================
// Pure-CP LZ4 Block Compressor & Decompressor (Lossless)
// ============================================================================

fn readU32LE(buf: []const u8, off: usize): u32 {
    const b0: u32 = @as(u32, buf[off]);
    const b1: u32 = @as(u32, buf[off + 1]);
    const b2: u32 = @as(u32, buf[off + 2]);
    const b3: u32 = @as(u32, buf[off + 3]);
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

fn lz4Hash4(seq: u32): usize {
    const prod: u32 = seq *% 2654435761;
    return @as(usize, prod >> LZ4_HASH_SHIFT);
}

fn appendByte(out: *OwnedBytes, b: u8): void ! ParkableImageError {
    out.appendByte(b) catch return ParkableImageError.OutOfMemory;
}

fn appendSlice(out: *OwnedBytes, s: []const u8): void ! ParkableImageError {
    out.appendSlice(s) catch return ParkableImageError.OutOfMemory;
}

fn appendExtLen(out: *OwnedBytes, extra: usize): void ! ParkableImageError {
    let rem: usize = extra;
    while (rem >= 255) {
        appendByte(out, 255)?;
        rem -= 255;
    }
    appendByte(out, @as(u8, @intCast(rem)))?;
}

/// Compresses `src` using the standard LZ4 block format.
pub fn lz4CompressBlock(alloc: std.mem.Allocator, src: []const u8): []u8 ! ParkableImageError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const srcLen = src.len;
    if (srcLen == 0) {
        return out.toOwnedSlice() catch return ParkableImageError.OutOfMemory;
    }

    if (srcLen < LZ4_MFLIMIT) {
        // Emit everything as a single literal sequence
        if (srcLen >= 15) {
            appendByte(*out, 0xF0)?;
            appendExtLen(*out, srcLen - 15)?;
        } else {
            appendByte(*out, @as(u8, @intCast(srcLen << 4)))?;
        }
        appendSlice(*out, src)?;
        return out.toOwnedSlice() catch return ParkableImageError.OutOfMemory;
    }

    let hashTable: [LZ4_HASH_SIZE]u32 = undefined;
    let hi: usize = 0;
    while (hi < LZ4_HASH_SIZE) {
        hashTable[hi] = 0xFFFFFFFF;
        hi += 1;
    }

    const matchLimit = srcLen - LZ4_LAST_LITERALS;
    const mflimitPos = srcLen - LZ4_MFLIMIT;

    let anchor: usize = 0;
    let ip: usize = 0;

    // Seed position 0
    hashTable[lz4Hash4(readU32LE(src, 0))] = 0;
    ip = 1;

    while (ip <= mflimitPos) {
        const seq = readU32LE(src, ip);
        const h = lz4Hash4(seq);
        const refRaw = hashTable[h];
        hashTable[h] = @as(u32, @intCast(ip));

        let matched = false;
        let refPos: usize = 0;
        if (refRaw != 0xFFFFFFFF) {
            refPos = @as(usize, refRaw);
            if (ip > refPos && (ip - refPos) <= LZ4_MAX_OFFSET) {
                if (readU32LE(src, refPos) == seq) {
                    matched = true;
                }
            }
        }

        if (!matched) {
            ip += 1;
            continue;
        }

        // Extend match forward up to matchLimit
        let matchLen: usize = LZ4_MIN_MATCH;
        while (ip + matchLen < matchLimit && src[refPos + matchLen] == src[ip + matchLen]) {
            matchLen += 1;
        }

        const litLen = ip - anchor;
        const offset = ip - refPos;
        const mlCode = matchLen - LZ4_MIN_MATCH;

        const litNib: u8 = if (litLen >= 15) 15 else @as(u8, @intCast(litLen));
        const mlNib: u8 = if (mlCode >= 15) 15 else @as(u8, @intCast(mlCode));
        appendByte(*out, (litNib << 4) | mlNib)?;

        if (litLen >= 15) {
            appendExtLen(*out, litLen - 15)?;
        }
        if (litLen > 0) {
            appendSlice(*out, src[anchor..ip])?;
        }

        // 16-bit little-endian offset
        appendByte(*out, @as(u8, @intCast(offset & 0xFF)))?;
        appendByte(*out, @as(u8, @intCast((offset >> 8) & 0xFF)))?;

        if (mlCode >= 15) {
            appendExtLen(*out, mlCode - 15)?;
        }

        ip += matchLen;
        anchor = ip;

        // Refresh hash near end of match for better compression
        if (ip >= 2 && ip <= mflimitPos) {
            hashTable[lz4Hash4(readU32LE(src, ip - 2))] = @as(u32, @intCast(ip - 2));
        }
    }

    // Emit trailing literals
    const lastLitLen = srcLen - anchor;
    if (lastLitLen >= 15) {
        appendByte(*out, 0xF0)?;
        appendExtLen(*out, lastLitLen - 15)?;
    } else {
        appendByte(*out, @as(u8, @intCast(lastLitLen << 4)))?;
    }
    if (lastLitLen > 0) {
        appendSlice(*out, src[anchor..srcLen])?;
    }

    return out.toOwnedSlice() catch return ParkableImageError.OutOfMemory;
}

/// Decompresses an LZ4 block into a freshly allocated buffer of `expectedLen` bytes.
pub fn lz4DecompressBlock(alloc: std.mem.Allocator, src: []const u8, expectedLen: usize): []u8 ! ParkableImageError {
    if (expectedLen == 0) {
        if (src.len != 0) return ParkableImageError.DecompressionFailed;
        return unsafe { alloc.alloc(u8, 0) catch return ParkableImageError.OutOfMemory };
    }

    let dst = unsafe { alloc.alloc(u8, expectedLen) catch return ParkableImageError.OutOfMemory };
    errdefer unsafe { alloc.free(dst); }

    let ip: usize = 0;
    let op: usize = 0;
    const srcLen = src.len;

    while (ip < srcLen) {
        const token = src[ip];
        ip += 1;

        let litLen: usize = @as(usize, token >> 4);
        if (litLen == 15) {
            while (true) {
                if (ip >= srcLen) return ParkableImageError.DecompressionFailed;
                const extra = src[ip];
                ip += 1;
                litLen += @as(usize, extra);
                if (extra != 255) break;
            }
        }

        if (ip + litLen > srcLen || op + litLen > expectedLen) {
            return ParkableImageError.DecompressionFailed;
        }
        if (litLen > 0) {
            std.mem.copyForwards(u8, dst[op..(op + litLen)], src[ip..(ip + litLen)]);
            ip += litLen;
            op += litLen;
        }

        // End of block check (LZ4 blocks end after final literals)
        if (ip >= srcLen) {
            break;
        }

        if (ip + 2 > srcLen) {
            return ParkableImageError.DecompressionFailed;
        }
        const offset: usize = @as(usize, src[ip]) | (@as(usize, src[ip + 1]) << 8);
        ip += 2;
        if (offset == 0 || offset > op) {
            return ParkableImageError.DecompressionFailed;
        }

        let matchLen: usize = @as(usize, token & 0x0F) + LZ4_MIN_MATCH;
        if ((token & 0x0F) == 15) {
            while (true) {
                if (ip >= srcLen) return ParkableImageError.DecompressionFailed;
                const extra = src[ip];
                ip += 1;
                matchLen += @as(usize, extra);
                if (extra != 255) break;
            }
        }

        if (op + matchLen > expectedLen) {
            return ParkableImageError.DecompressionFailed;
        }

        // Byte-by-byte copy handles overlapping RLE matches correctly
        let matchPos = op - offset;
        let k: usize = 0;
        while (k < matchLen) {
            dst[op] = dst[matchPos];
            op += 1;
            matchPos += 1;
            k += 1;
        }
    }

    if (op != expectedLen) {
        return ParkableImageError.DecompressionFailed;
    }
    return dst;
}

// ============================================================================
// Disk Pool Backend (In-Memory Simulation & Real Filesystem Spill)
// ============================================================================

struct DiskExtentEntry {
    id: u64 = 0;
    size: usize = 0;
    memData: []u8 = emptyMutU8();
    filePath: []u8 = emptyMutU8();
}

/// Abstract disk storage pool for spilling parked images off RAM.
/// Supports both deterministic in-memory extents (for tests / sandboxed runtimes)
/// and real filesystem spill files under `baseDir`.
pub struct ParkableDiskPool {
    alloc: std.mem.Allocator;
    backend: DiskBackendKind = DiskBackendKind.Memory;
    baseDir: []u8 = emptyMutU8();
    capacityBytes: usize = 0;
    usedBytes: usize = 0;
    nextExtentId: u64 = 1;
    disabled: bool = false;
    writeCount: u64 = 0;
    readCount: u64 = 0;
    extents: ManagedVec<DiskExtentEntry>;

    /// Creates an in-memory disk pool with optional byte capacity (`0` = unlimited).
    pub static fn initMemory(alloc: std.mem.Allocator, capacityBytes: usize): ParkableDiskPool {
        return ParkableDiskPool{
            alloc: alloc,
            backend: DiskBackendKind.Memory,
            baseDir: emptyMutU8(),
            capacityBytes: capacityBytes,
            usedBytes: 0,
            nextExtentId: 1,
            disabled: false,
            writeCount: 0,
            readCount: 0,
            extents: ManagedVec<DiskExtentEntry>.init(alloc),
        };
    }

    /// Creates a filesystem-backed disk pool storing extents under `baseDir`.
    pub static fn initFilesystem(alloc: std.mem.Allocator, baseDir: []const u8, capacityBytes: usize): ParkableDiskPool ! ParkableImageError {
        const dirCopy = unsafe { alloc.dupe(u8, baseDir) catch return ParkableImageError.OutOfMemory };
        errdefer unsafe { alloc.free(dirCopy); }
        mkdirAll(dirCopy, 0o755) catch return ParkableImageError.DiskIoError;
        return ParkableDiskPool{
            alloc: alloc,
            backend: DiskBackendKind.Filesystem,
            baseDir: dirCopy,
            capacityBytes: capacityBytes,
            usedBytes: 0,
            nextExtentId: 1,
            disabled: false,
            writeCount: 0,
            readCount: 0,
            extents: ManagedVec<DiskExtentEntry>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        const exts = _.extents.asSlice();
        let i: usize = 0;
        while (i < exts.len) {
            const e = exts[i];
            if (e.memData.len > 0) {
                unsafe { _.alloc.free(e.memData); }
            }
            if (e.filePath.len > 0) {
                unlink(e.filePath) catch {};
                unsafe { _.alloc.free(e.filePath); }
            }
            i += 1;
        }
        _.extents.deinit();
        if (_.baseDir.len > 0) {
            unsafe { _.alloc.free(_.baseDir); }
            _.baseDir = emptyMutU8();
        }
        _.usedBytes = 0;
    }

    pub fn mayWrite(): bool {
        if (_.disabled) return false;
        if (_.capacityBytes > 0 && _.usedBytes >= _.capacityBytes) return false;
        return true;
    }

    pub fn canFit(byteLen: usize): bool {
        if (_.disabled) return false;
        if (_.capacityBytes == 0) return true;
        return _.usedBytes + byteLen <= _.capacityBytes;
    }

    pub fn used(): usize {
        return _.usedBytes;
    }

    pub fn capacity(): usize {
        return _.capacityBytes;
    }

    pub fn disable(*_) {
        _.disabled = true;
    }

    pub fn enable(*_) {
        _.disabled = false;
    }

    /// Writes `data` as a new extent and returns its non-zero extent ID.
    pub fn write(*_, data: []const u8): u64 ! ParkableImageError {
        if (_.disabled) return ParkableImageError.DiskUnavailable;
        if (_.capacityBytes > 0 && _.usedBytes + data.len > _.capacityBytes) {
            return ParkableImageError.DiskCapacityExceeded;
        }

        const eid = _.nextExtentId;
        _.nextExtentId += 1;

        if (_.backend == DiskBackendKind.Memory) {
            const copy = unsafe { _.alloc.dupe(u8, data) catch return ParkableImageError.OutOfMemory };
            errdefer unsafe { _.alloc.free(copy); }
            _.extents.push(DiskExtentEntry{
                id: eid,
                size: data.len,
                memData: copy,
                filePath: emptyMutU8(),
            }) catch return ParkableImageError.OutOfMemory;
            _.usedBytes += data.len;
            _.writeCount += 1;
            return eid;
        } else {
            const path = unsafe { std.fmt.allocPrint(_.alloc, "{s}/parkable_{d}.bin", .{ _.baseDir, eid }) catch return ParkableImageError.OutOfMemory };
            errdefer unsafe { _.alloc.free(path); }
            writeFile(path, data, 0o644) catch {
                _.disabled = true;
                return ParkableImageError.DiskIoError;
            };
            _.extents.push(DiskExtentEntry{
                id: eid,
                size: data.len,
                memData: emptyMutU8(),
                filePath: path,
            }) catch return ParkableImageError.OutOfMemory;
            _.usedBytes += data.len;
            _.writeCount += 1;
            return eid;
        }
    }

    /// Reads the entire extent payload into a newly allocated slice.
    pub fn read(*_, extentId: u64): []u8 ! ParkableImageError {
        const exts = _.extents.asSlice();
        let i: usize = 0;
        while (i < exts.len) {
            const e = exts[i];
            if (e.id == extentId) {
                _.readCount += 1;
                if (_.backend == DiskBackendKind.Memory) {
                    return unsafe { _.alloc.dupe(u8, e.memData) catch return ParkableImageError.OutOfMemory };
                } else {
                    const buf = readFile(_.alloc, e.filePath) catch return ParkableImageError.DiskIoError;
                    if (buf.len != e.size) {
                        unsafe { _.alloc.free(buf); }
                        return ParkableImageError.CorruptedData;
                    }
                    return buf;
                }
            }
            i += 1;
        }
        return ParkableImageError.DiskUnavailable;
    }

    /// Releases an extent and reclaims its capacity.
    pub fn release(*_, extentId: u64): bool {
        let i: usize = 0;
        while (i < _.extents.length()) {
            if (_.extents.asSlice()[i].id == extentId) {
                const e = _.extents.orderedRemove(i);
                if (_.usedBytes >= e.size) {
                    _.usedBytes -= e.size;
                } else {
                    _.usedBytes = 0;
                }
                if (e.memData.len > 0) {
                    unsafe { _.alloc.free(e.memData); }
                }
                if (e.filePath.len > 0) {
                    unlink(e.filePath) catch {};
                    unsafe { _.alloc.free(e.filePath); }
                }
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn extentSize(extentId: u64): usize {
        const exts = _.extents.asSlice();
        let i: usize = 0;
        while (i < exts.len) {
            if (exts[i].id == extentId) {
                return exts[i].size;
            }
            i += 1;
        }
        return 0;
    }
}

// ============================================================================
// Policy, Diagnostics & Statistics
// ============================================================================

/// Policy governing parking eligibility, delays, and memory budget.
pub struct ParkableImagePolicy {
    pub minSizeToPark: usize = DEFAULT_MIN_SIZE_TO_PARK;
    pub parkingDelayMs: u64 = DEFAULT_PARKING_DELAY_MS;
    pub readerReleaseDelayMs: u64 = DEFAULT_READER_RELEASE_DELAY_MS;
    pub memoryBudgetBytes: usize = 0;
    pub defaultParkMode: ParkMode = ParkMode.Lz4Memory;
    pub autoSpillToDisk: bool = false;

    pub static fn default(): ParkableImagePolicy {
        return ParkableImagePolicy{
            minSizeToPark: DEFAULT_MIN_SIZE_TO_PARK,
            parkingDelayMs: DEFAULT_PARKING_DELAY_MS,
            readerReleaseDelayMs: DEFAULT_READER_RELEASE_DELAY_MS,
            memoryBudgetBytes: 0,
            defaultParkMode: ParkMode.Lz4Memory,
            autoSpillToDisk: false,
        };
    }

    pub static fn immediate(): ParkableImagePolicy {
        return ParkableImagePolicy{
            minSizeToPark: DEFAULT_MIN_SIZE_TO_PARK,
            parkingDelayMs: 0,
            readerReleaseDelayMs: 0,
            memoryBudgetBytes: 0,
            defaultParkMode: ParkMode.Lz4Memory,
            autoSpillToDisk: false,
        };
    }
}

/// Per-image diagnostic snapshot (mirrors `moli-parkable-image`).
pub struct ParkableImageDiagnostics {
    pub len: usize = 0;
    pub storage: ParkableImageStorageState = ParkableImageStorageState.Resident;
    pub snapshotCount: usize = 0;
    pub retainedMemoryBytes: usize = 0;
    pub retainedDiskBytes: usize = 0;
}

/// Manager-level diagnostic summary (mirrors `moli-parkable-image`).
pub struct ParkableImageManagerDiagnostics {
    pub imageCount: usize = 0;
    pub residentCount: usize = 0;
    pub parkingCount: usize = 0;
    pub residentWithDiskBackupCount: usize = 0;
    pub parkedCount: usize = 0;
    pub onDiskCount: usize = 0;
    pub retainedMemoryBytes: usize = 0;
    pub retainedDiskBytes: usize = 0;
}

/// Result report of a scheduled or forced parking sweep.
pub struct ParkableImageSweepReport {
    pub considered: usize = 0;
    pub parked: usize = 0;
    pub alreadyParked: usize = 0;
    pub delayed: usize = 0;
    pub inUse: usize = 0;
    pub ineligible: usize = 0;
    pub unavailable: usize = 0;
    pub writeFailures: usize = 0;
}

/// Fine-grained memory and compression telemetry across all managed images.
pub struct ParkableImageStats {
    pub totalImages: usize = 0;
    pub unparkedCount: usize = 0;
    pub parkedCount: usize = 0;
    pub onDiskCount: usize = 0;
    pub lockedCount: usize = 0;
    pub totalRawBytes: usize = 0;
    pub unparkedBytes: usize = 0;
    pub parkedCompressedBytes: usize = 0;
    pub onDiskBytes: usize = 0;
    pub savedBytes: usize = 0;
    pub parkCount: u64 = 0;
    pub unparkCount: u64 = 0;
    pub diskSpillCount: u64 = 0;
    pub diskReloadCount: u64 = 0;
    pub compressionRatio: f64 = 1.0;
}

// ============================================================================
// ParkableImage (Lifecycle State Machine & Compression/Spill Storage)
// ============================================================================

/// Encoded or raw image payload that can transition between:
/// - `Unparked` (resident in RAM, directly readable)
/// - `Parked` (LZ4-compressed in RAM)
/// - `OnDisk` (spilled to `ParkableDiskPool`, zero RAM payload)
/// Reference-counted locks protect resident bytes from being evicted or parked.
pub struct ParkableImage {
    alloc: std.mem.Allocator;
    pub id: u64 = 0;
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub rawLen: usize = 0;
    pub state: ParkableImageState = ParkableImageState.Unparked;
    pub lockCount: usize = 0;
    pub lastAccessTick: u64 = 0;
    pub parkAfterMs: u64 = 0;
    pub parkCount: u64 = 0;
    pub unparkCount: u64 = 0;
    pub diskSpillCount: u64 = 0;
    pub diskReloadCount: u64 = 0;

    rawBytes: []u8 = emptyMutU8();
    compressedBytes: []u8 = emptyMutU8();
    compressedCodec: u8 = CODEC_RAW;
    diskExtentId: u64 = 0;
    diskExtentSize: usize = 0;
    isParking: bool = false;

    /// Creates a new resident `ParkableImage` taking a copy of `bytes`.
    pub static fn init(
        alloc: std.mem.Allocator,
        id: u64,
        bytes: []const u8,
        width: u32,
        height: u32,
        nowMs: u64,
        parkingDelayMs: u64,
    ): ParkableImage ! ParkableImageError {
        const copy = if (bytes.len > 0)
            (unsafe { alloc.dupe(u8, bytes) catch return ParkableImageError.OutOfMemory })
        else
            emptyMutU8();
        return ParkableImage{
            alloc: alloc,
            id: id,
            width: width,
            height: height,
            rawLen: bytes.len,
            state: ParkableImageState.Unparked,
            lockCount: 0,
            lastAccessTick: 0,
            parkAfterMs: nowMs + parkingDelayMs,
            parkCount: 0,
            unparkCount: 0,
            diskSpillCount: 0,
            diskReloadCount: 0,
            rawBytes: copy,
            compressedBytes: emptyMutU8(),
            compressedCodec: CODEC_RAW,
            diskExtentId: 0,
            diskExtentSize: 0,
            isParking: false,
        };
    }

    pub fn deinit(*_) {
        unsafe {
            if (_.rawBytes.len > 0) {
                _.alloc.free(_.rawBytes);
                _.rawBytes = emptyMutU8();
            }
            if (_.compressedBytes.len > 0) {
                _.alloc.free(_.compressedBytes);
                _.compressedBytes = emptyMutU8();
            }
        }
        _.diskExtentId = 0;
        _.diskExtentSize = 0;
    }

    pub fn len(): usize {
        return _.rawLen;
    }

    pub fn isEmpty(): bool {
        return _.rawLen == 0;
    }

    pub fn isLocked(): bool {
        return _.lockCount > 0;
    }

    pub fn isUnparked(): bool {
        return _.state == ParkableImageState.Unparked;
    }

    pub fn isParked(): bool {
        return _.state == ParkableImageState.Parked;
    }

    pub fn isOnDisk(): bool {
        return _.state == ParkableImageState.OnDisk;
    }

    pub fn hasDiskBackup(): bool {
        return _.diskExtentId != 0;
    }

    pub fn data(): []const u8 {
        return _.rawBytes;
    }

    pub fn compressedSize(): usize {
        return _.compressedBytes.len;
    }

    pub fn retainedMemoryBytes(): usize {
        if (_.state == ParkableImageState.Unparked) {
            return _.rawBytes.len;
        }
        if (_.state == ParkableImageState.Parked) {
            return _.compressedBytes.len;
        }
        return 0;
    }

    pub fn retainedDiskBytes(): usize {
        return _.diskExtentSize;
    }

    pub fn storageState(): ParkableImageStorageState {
        if (_.isParking) return ParkableImageStorageState.Parking;
        if (_.state == ParkableImageState.Unparked) {
            if (_.diskExtentId != 0) {
                return ParkableImageStorageState.ResidentWithDiskBackup;
            }
            return ParkableImageStorageState.Resident;
        }
        if (_.state == ParkableImageState.Parked) {
            return ParkableImageStorageState.Parked;
        }
        return ParkableImageStorageState.OnDisk;
    }

    pub fn diagnostics(): ParkableImageDiagnostics {
        return ParkableImageDiagnostics{
            len: _.rawLen,
            storage: _.storageState(),
            snapshotCount: _.lockCount,
            retainedMemoryBytes: _.retainedMemoryBytes(),
            retainedDiskBytes: _.retainedDiskBytes(),
        };
    }

    /// Acquires a reader lock; if currently LZ4-parked, automatically unparks first.
    pub fn lock(*_): []const u8 ! ParkableImageError {
        if (_.state == ParkableImageState.OnDisk) {
            return ParkableImageError.DiskUnavailable;
        }
        if (_.state == ParkableImageState.Parked) {
            _.unparkLz4()?;
        }
        _.lockCount += 1;
        return _.rawBytes;
    }

    /// Releases a reader lock; when count reaches zero, arms the reader release grace delay.
    pub fn unlock(*_, nowMs: u64, readerReleaseDelayMs: u64): bool ! ParkableImageError {
        if (_.lockCount == 0) return ParkableImageError.UnlockUnderflow;
        _.lockCount -= 1;
        if (_.lockCount == 0) {
            _.parkAfterMs = nowMs + readerReleaseDelayMs;
            return true;
        }
        return false;
    }

    /// Parks resident bytes into an LZ4-compressed in-memory representation.
    pub fn parkLz4(*_, minSizeToPark: usize, nowMs: u64, ignoreDeadline: bool): ParkOutcome ! ParkableImageError {
        if (_.rawLen < minSizeToPark) return ParkOutcome.BelowMinimum;
        if (_.state == ParkableImageState.Parked || _.state == ParkableImageState.OnDisk) {
            return ParkOutcome.AlreadyParked;
        }
        if (_.lockCount > 0 || _.isParking) return ParkOutcome.InUse;
        if (!ignoreDeadline && nowMs < _.parkAfterMs) return ParkOutcome.Delayed;

        _.isParking = true;
        defer _.isParking = false;

        // Compress with LZ4 block; fall back to raw copy if incompressible
        const lz4Buf = lz4CompressBlock(_.alloc, _.rawBytes)?;
        if (lz4Buf.len < _.rawBytes.len) {
            if (_.compressedBytes.len > 0) {
                unsafe { _.alloc.free(_.compressedBytes); }
            }
            _.compressedBytes = lz4Buf;
            _.compressedCodec = CODEC_LZ4;
        } else {
            unsafe { _.alloc.free(lz4Buf); }
            const rawCopy = unsafe { _.alloc.dupe(u8, _.rawBytes) catch return ParkableImageError.OutOfMemory };
            if (_.compressedBytes.len > 0) {
                unsafe { _.alloc.free(_.compressedBytes); }
            }
            _.compressedBytes = rawCopy;
            _.compressedCodec = CODEC_RAW;
        }

        unsafe { _.alloc.free(_.rawBytes); }
        _.rawBytes = emptyMutU8();
        _.state = ParkableImageState.Parked;
        _.parkCount += 1;
        return ParkOutcome.Parked;
    }

    /// Unparks an LZ4-compressed image back to resident raw bytes.
    pub fn unparkLz4(*_): void ! ParkableImageError {
        if (_.state == ParkableImageState.Unparked) return;
        if (_.state != ParkableImageState.Parked) return ParkableImageError.DiskUnavailable;

        let restored: []u8 = undefined;
        if (_.compressedCodec == CODEC_LZ4) {
            restored = lz4DecompressBlock(_.alloc, _.compressedBytes, _.rawLen)?;
        } else {
            if (_.compressedBytes.len != _.rawLen) return ParkableImageError.CorruptedData;
            restored = unsafe { _.alloc.dupe(u8, _.compressedBytes) catch return ParkableImageError.OutOfMemory };
        }

        unsafe { _.alloc.free(_.compressedBytes); }
        _.compressedBytes = emptyMutU8();
        _.compressedCodec = CODEC_RAW;
        _.rawBytes = restored;
        _.state = ParkableImageState.Unparked;
        _.unparkCount += 1;
    }

    /// Parks an image into a `ParkableDiskPool`. If a retained disk backup already exists,
    /// discards RAM immediately without writing to disk again.
    pub fn parkToDisk(
        *_,
        pool: *ParkableDiskPool,
        minSizeToPark: usize,
        nowMs: u64,
        ignoreDeadline: bool,
    ): ParkOutcome ! ParkableImageError {
        if (_.rawLen < minSizeToPark) return ParkOutcome.BelowMinimum;
        if (_.state == ParkableImageState.OnDisk) return ParkOutcome.AlreadyParked;
        if (_.lockCount > 0 || _.isParking) return ParkOutcome.InUse;
        if (!ignoreDeadline && nowMs < _.parkAfterMs) return ParkOutcome.Delayed;

        // Fast path: reuse existing disk backup without another disk write
        if (_.diskExtentId != 0) {
            unsafe {
                if (_.rawBytes.len > 0) {
                    _.alloc.free(_.rawBytes);
                    _.rawBytes = emptyMutU8();
                }
                if (_.compressedBytes.len > 0) {
                    _.alloc.free(_.compressedBytes);
                    _.compressedBytes = emptyMutU8();
                }
            }
            _.state = ParkableImageState.OnDisk;
            _.parkCount += 1;
            return ParkOutcome.Parked;
        }

        // Ensure we have raw bytes to write (unpark from LZ4 if needed)
        if (_.state == ParkableImageState.Parked) {
            _.unparkLz4()?;
        }

        if (!pool.canFit(_.rawBytes.len)) {
            return ParkOutcome.Unavailable;
        }

        _.isParking = true;
        defer _.isParking = false;

        const extentId = pool.write(_.rawBytes) catch |writeErr| {
            if (writeErr == ParkableImageError.DiskCapacityExceeded || writeErr == ParkableImageError.DiskUnavailable) {
                return ParkOutcome.Unavailable;
            }
            return writeErr;
        };

        _.diskExtentId = extentId;
        _.diskExtentSize = _.rawBytes.len;
        unsafe { _.alloc.free(_.rawBytes); }
        _.rawBytes = emptyMutU8();
        _.state = ParkableImageState.OnDisk;
        _.parkCount += 1;
        _.diskSpillCount += 1;
        return ParkOutcome.Parked;
    }

    /// Restores an `OnDisk` image back into RAM, retaining the disk extent as a backup
    /// so a subsequent park can discard memory without rewriting.
    pub fn unparkFromDisk(*_, pool: *ParkableDiskPool): void ! ParkableImageError {
        if (_.state == ParkableImageState.Unparked) return;
        if (_.state != ParkableImageState.OnDisk || _.diskExtentId == 0) {
            return ParkableImageError.DiskUnavailable;
        }
        const restored = pool.read(_.diskExtentId)?;
        if (restored.len != _.rawLen) {
            unsafe { _.alloc.free(restored); }
            return ParkableImageError.CorruptedData;
        }
        _.rawBytes = restored;
        _.state = ParkableImageState.Unparked;
        _.unparkCount += 1;
        _.diskReloadCount += 1;
    }
}

// ============================================================================
// ParkableImageSnapshot (Read-Only Reader Lease)
// ============================================================================

/// Read-only snapshot handle holding a reader lock on a managed `ParkableImage`.
/// Call `release(*manager)` (e.g. via `defer snap.release(*mgr)`) when done.
pub struct ParkableImageSnapshot {
    pub imageId: u64 = 0;
    pub data: []const u8 = &.{};
    pub active: bool = false;

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn bytes(): []const u8 {
        return _.data;
    }

    pub fn readRange(offset: usize, maxLen: usize): []const u8 {
        if (offset >= _.data.len) return &.{};
        const rem = _.data.len - offset;
        const take = if (rem < maxLen) rem else maxLen;
        return _.data[offset..(offset + take)];
    }

    pub fn release(*_, manager: *ParkableImageManager) {
        if (!_.active) return;
        _.active = false;
        _.data = &.{};
        manager.unlock(_.imageId) catch {};
    }
}

// ============================================================================
// ParkableImageManager (Registry, LRU Budget Eviction & Deadline Scheduler)
// ============================================================================

/// Unified manager for parkable images.
/// Combines moli-parkable-image's split resident/parked registry & deadline sweeper
/// with global memory budget enforcement and LRU eviction.
pub struct ParkableImageManager {
    alloc: std.mem.Allocator;
    pub policy: ParkableImagePolicy;
    hasDiskPool: bool = false;
    diskPool: ParkableDiskPool;

    images: ManagedVec<ParkableImage>;
    residentIds: ManagedVec<u64>;
    parkedIds: ManagedVec<u64>;

    nextImageId: u64 = 1;
    accessClock: u64 = 0;
    currentTimeMs: u64 = 0;
    waitingForChange: bool = false;
    pub wakeupCount: u64 = 0;

    totalParkCount: u64 = 0;
    totalUnparkCount: u64 = 0;
    totalDiskSpillCount: u64 = 0;
    totalDiskReloadCount: u64 = 0;

    /// Creates a manager without a disk pool (LZ4 in-memory parking).
    pub static fn init(alloc: std.mem.Allocator, policy: ParkableImagePolicy): ParkableImageManager {
        return ParkableImageManager{
            alloc: alloc,
            policy: policy,
            hasDiskPool: false,
            diskPool: ParkableDiskPool.initMemory(alloc, 0),
            images: ManagedVec<ParkableImage>.init(alloc),
            residentIds: ManagedVec<u64>.init(alloc),
            parkedIds: ManagedVec<u64>.init(alloc),
            nextImageId: 1,
            accessClock: 0,
            currentTimeMs: 0,
            waitingForChange: false,
            wakeupCount: 0,
            totalParkCount: 0,
            totalUnparkCount: 0,
            totalDiskSpillCount: 0,
            totalDiskReloadCount: 0,
        };
    }

    /// Creates a manager backed by an explicit `ParkableDiskPool`.
    pub static fn initWithDiskPool(
        alloc: std.mem.Allocator,
        policy: ParkableImagePolicy,
        pool: ParkableDiskPool,
    ): ParkableImageManager {
        return ParkableImageManager{
            alloc: alloc,
            policy: policy,
            hasDiskPool: true,
            diskPool: pool,
            images: ManagedVec<ParkableImage>.init(alloc),
            residentIds: ManagedVec<u64>.init(alloc),
            parkedIds: ManagedVec<u64>.init(alloc),
            nextImageId: 1,
            accessClock: 0,
            currentTimeMs: 0,
            waitingForChange: false,
            wakeupCount: 0,
            totalParkCount: 0,
            totalUnparkCount: 0,
            totalDiskSpillCount: 0,
            totalDiskReloadCount: 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.images.length()) {
            const imgPtr = _.images.atMut(i).?;
            if (_.hasDiskPool && imgPtr.diskExtentId != 0) {
                * = _.diskPool.release(imgPtr.diskExtentId);
            }
            imgPtr.deinit();
            i += 1;
        }
        _.images.deinit();
        _.residentIds.deinit();
        _.parkedIds.deinit();
        _.diskPool.deinit();
    }

    pub fn setTimeMs(*_, ms: u64) {
        _.currentTimeMs = ms;
    }

    pub fn advanceTimeMs(*_, deltaMs: u64) {
        _.currentTimeMs += deltaMs;
    }

    pub fn nowMs(): u64 {
        return _.currentTimeMs;
    }

    pub fn diskPoolRef(*_): *ParkableDiskPool? {
        if (!_.hasDiskPool) return null;
        return *_.diskPool;
    }

    fn findIndex(id: u64): usize? {
        const imgs = _.images.asSlice();
        let i: usize = 0;
        while (i < imgs.len) {
            if (imgs[i].id == id) return i;
            i += 1;
        }
        return null;
    }

    fn removeIdFromList(list: *ManagedVec<u64>, id: u64): bool {
        let i: usize = 0;
        while (i < list.length()) {
            if (list.get(i) == id) {
                * = list.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn containsId(list: ManagedVec<u64>, id: u64): bool {
        const items = list.asSlice();
        let i: usize = 0;
        while (i < items.len) {
            if (items[i] == id) return true;
            i += 1;
        }
        return false;
    }

    fn moveRegistryToParked(*_, id: u64) {
        * = _.removeIdFromList(*_.residentIds, id);
        if (!_.containsId(_.parkedIds, id)) {
            _.parkedIds.push(id) catch {};
        }
    }

    fn moveRegistryToResident(*_, id: u64) {
        * = _.removeIdFromList(*_.parkedIds, id);
        if (!_.containsId(_.residentIds, id)) {
            _.residentIds.push(id) catch {};
        }
    }

    fn notifyScheduleChanged(*_) {
        _.waitingForChange = false;
        _.wakeupCount += 1;
    }

    fn nextTick(*_): u64 {
        _.accessClock += 1;
        return _.accessClock;
    }

    fn currentUnparkedBytes(): usize {
        const imgs = _.images.asSlice();
        let total: usize = 0;
        let i: usize = 0;
        while (i < imgs.len) {
            if (imgs[i].state == ParkableImageState.Unparked) {
                total += imgs[i].rawBytes.len;
            }
            i += 1;
        }
        return total;
    }

    /// Registers a new image with pixel dimensions. Triggers LRU eviction if over budget.
    pub fn addImage(*_, bytes: []const u8, width: u32, height: u32): u64 ! ParkableImageError {
        const id = _.nextImageId;
        _.nextImageId += 1;

        let img = ParkableImage.init(
            _.alloc,
            id,
            bytes,
            width,
            height,
            _.currentTimeMs,
            _.policy.parkingDelayMs,
        )?;
        img.lastAccessTick = _.nextTick();
        errdefer img.deinit();

        _.images.push(img) catch return ParkableImageError.OutOfMemory;
        if (bytes.len >= _.policy.minSizeToPark) {
            _.residentIds.push(id) catch {};
            _.notifyScheduleChanged();
        }

        if (_.policy.memoryBudgetBytes > 0) {
            * = _.evictToBudget(id)?;
        }
        return id;
    }

    /// Alias matching `moli-parkable-image`'s `from_frozen_bytes`.
    pub fn fromFrozenBytes(*_, bytes: []const u8): u64 ! ParkableImageError {
        return _.addImage(bytes, 0, 0);
    }

    /// Unregisters and frees an image, reclaiming any associated disk extent.
    pub fn removeImage(*_, id: u64): bool {
        const idx = _.findIndex(id) orelse return false;
        let img = _.images.orderedRemove(idx).?;
        if (_.hasDiskPool && img.diskExtentId != 0) {
            * = _.diskPool.release(img.diskExtentId);
        }
        img.deinit();
        const r1 = _.removeIdFromList(*_.residentIds, id);
        const r2 = _.removeIdFromList(*_.parkedIds, id);
        if (r1 || r2) {
            _.notifyScheduleChanged();
        }
        return true;
    }

    pub fn imageCount(): usize {
        return _.images.length();
    }

    pub fn residentRegistryCount(): usize {
        return _.residentIds.length();
    }

    pub fn parkedRegistryCount(): usize {
        return _.parkedIds.length();
    }

    /// Returns per-image diagnostics for `id`.
    pub fn imageDiagnostics(id: u64): ParkableImageDiagnostics ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.images.asSlice()[idx].diagnostics();
    }

    /// Returns the lifecycle state of `id`.
    pub fn imageState(id: u64): ParkableImageState ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.images.asSlice()[idx].state;
    }

    /// Returns the active lock count of `id`.
    pub fn imageLockCount(id: u64): usize ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.images.asSlice()[idx].lockCount;
    }

    /// Acquires a reader lock on `id`, automatically unparking if necessary,
    /// updating LRU recency, and enforcing memory budget against other unlocked images.
    pub fn lock(*_, id: u64): []const u8 ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        const wasLocked = _.images.asSlice()[idx].lockCount > 0;
        const wasNonResident = _.images.asSlice()[idx].state != ParkableImageState.Unparked;

        if (_.images.asSlice()[idx].state == ParkableImageState.Parked) {
            _.images.atMut(idx).unparkLz4()?;
            _.totalUnparkCount += 1;
            _.moveRegistryToResident(id);
        } else if (_.images.asSlice()[idx].state == ParkableImageState.OnDisk) {
            if (!_.hasDiskPool) return ParkableImageError.DiskUnavailable;
            _.images.atMut(idx).unparkFromDisk(*_.diskPool)?;
            _.totalUnparkCount += 1;
            _.totalDiskReloadCount += 1;
            _.moveRegistryToResident(id);
        }

        _.images.atMut(idx).lockCount += 1;
        _.images.atMut(idx).lastAccessTick = _.nextTick();

        if (!wasLocked) {
            _.notifyScheduleChanged();
        }

        if (wasNonResident && _.policy.memoryBudgetBytes > 0) {
            * = _.evictToBudget(id)?;
        }

        // Re-locate index in case future refactors mutate layout (stable here)
        const finalIdx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.images.asSlice()[finalIdx].rawBytes;
    }

    /// Releases one reader lock on `id`. When count reaches 0, applies `readerReleaseDelayMs`.
    pub fn unlock(*_, id: u64): void ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        const becameParkable = _.images.atMut(idx).unlock(_.currentTimeMs, _.policy.readerReleaseDelayMs)?;
        if (becameParkable) {
            _.notifyScheduleChanged();
        }
    }

    /// Acquires a read-only snapshot handle (increments lock count).
    pub fn snapshot(*_, id: u64): ParkableImageSnapshot ! ParkableImageError {
        const slice = _.lock(id)?;
        return ParkableImageSnapshot{
            imageId: id,
            data: slice,
            active: true,
        };
    }

    /// Copies a byte range `[offset, offset + maxLen)` from `id`, temporarily locking it.
    pub fn readRange(*_, id: u64, offset: usize, maxLen: usize, outAlloc: std.mem.Allocator): []u8 ! ParkableImageError {
        let snap = _.snapshot(id)?;
        defer snap.release(_);
        const sub = snap.readRange(offset, maxLen);
        return unsafe { outAlloc.dupe(u8, sub) catch return ParkableImageError.OutOfMemory };
    }

    fn parkIndexInternal(*_, idx: usize, mode: ParkMode, ignoreDeadline: bool): ParkOutcome ! ParkableImageError {
        const id = _.images.asSlice()[idx].id;
        let useDisk = false;
        if (mode == ParkMode.DiskPool) {
            useDisk = true;
        } else if (mode == ParkMode.Auto) {
            useDisk = _.hasDiskPool && _.policy.autoSpillToDisk;
        }

        if (useDisk) {
            if (!_.hasDiskPool) return ParkOutcome.Unavailable;
            const prevSpills = _.images.asSlice()[idx].diskSpillCount;
            const outcome = _.images.atMut(idx).parkToDisk(
                *_.diskPool,
                _.policy.minSizeToPark,
                _.currentTimeMs,
                ignoreDeadline,
            )?;
            if (outcome == ParkOutcome.Parked) {
                _.totalParkCount += 1;
                if (_.images.asSlice()[idx].diskSpillCount > prevSpills) {
                    _.totalDiskSpillCount += 1;
                }
                _.moveRegistryToParked(id);
            }
            return outcome;
        } else {
            const outcome = _.images.atMut(idx).parkLz4(
                _.policy.minSizeToPark,
                _.currentTimeMs,
                ignoreDeadline,
            )?;
            if (outcome == ParkOutcome.Parked) {
                _.totalParkCount += 1;
                _.moveRegistryToParked(id);
            }
            return outcome;
        }
    }

    /// Attempts to park a single image according to policy (respects deadline & locks).
    pub fn parkImage(*_, id: u64): ParkOutcome ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.parkIndexInternal(idx, _.policy.defaultParkMode, false);
    }

    /// Forces parking a single image, bypassing time deadline (still respects locks & min size).
    pub fn forceParkImage(*_, id: u64): ParkOutcome ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.parkIndexInternal(idx, _.policy.defaultParkMode, true);
    }

    /// Explicitly spills a single image to the configured disk pool.
    pub fn parkImageToDisk(*_, id: u64, ignoreDeadline: bool): ParkOutcome ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        return _.parkIndexInternal(idx, ParkMode.DiskPool, ignoreDeadline);
    }

    /// Explicitly unparks a single image back to resident RAM.
    pub fn unparkImage(*_, id: u64): void ! ParkableImageError {
        const idx = _.findIndex(id) orelse return ParkableImageError.ImageNotFound;
        if (_.images.asSlice()[idx].state == ParkableImageState.Unparked) {
            _.images.atMut(idx).lastAccessTick = _.nextTick();
            return;
        }
        if (_.images.asSlice()[idx].state == ParkableImageState.Parked) {
            _.images.atMut(idx).unparkLz4()?;
            _.totalUnparkCount += 1;
            _.moveRegistryToResident(id);
        } else if (_.images.asSlice()[idx].state == ParkableImageState.OnDisk) {
            if (!_.hasDiskPool) return ParkableImageError.DiskUnavailable;
            _.images.atMut(idx).unparkFromDisk(*_.diskPool)?;
            _.totalUnparkCount += 1;
            _.totalDiskReloadCount += 1;
            _.moveRegistryToResident(id);
        }
        _.images.atMut(idx).lastAccessTick = _.nextTick();
        _.notifyScheduleChanged();

        if (_.policy.memoryBudgetBytes > 0) {
            * = _.evictToBudget(id)?;
        }
    }

    /// Evicts least-recently-used unlocked resident images until resident bytes <= `memoryBudgetBytes`.
    /// Returns the number of images parked during this eviction pass.
    pub fn evictToBudget(*_, excludeId: u64): usize ! ParkableImageError {
        if (_.policy.memoryBudgetBytes == 0) return 0;
        let evicted: usize = 0;

        while (_.currentUnparkedBytes() > _.policy.memoryBudgetBytes) {
            let bestIdx: usize = 0;
            let found = false;
            let oldestTick: u64 = 0xFFFFFFFFFFFFFFFF;

            const imgs = _.images.asSlice();
            let i: usize = 0;
            while (i < imgs.len) {
                const img = imgs[i];
                if (img.state == ParkableImageState.Unparked &&
                    img.lockCount == 0 &&
                    img.id != excludeId &&
                    img.rawLen >= _.policy.minSizeToPark)
                {
                    if (!found || img.lastAccessTick < oldestTick) {
                        found = true;
                        bestIdx = i;
                        oldestTick = img.lastAccessTick;
                    }
                }
                i += 1;
            }

            if (!found) break;

            const outcome = _.parkIndexInternal(bestIdx, _.policy.defaultParkMode, true)?;
            if (outcome == ParkOutcome.Parked) {
                evicted += 1;
            } else {
                break;
            }
        }
        return evicted;
    }

    /// Returns the earliest parking deadline among schedulable resident images.
    /// Returns `null` if suppressed by `waitingForChange` or no image is eligible.
    pub fn nextParkingDeadlineMs(): u64? {
        if (_.waitingForChange) return null;

        let found = false;
        let earliest: u64 = 0;
        const resIds = _.residentIds.asSlice();
        const imgs = _.images.asSlice();
        let i: usize = 0;
        while (i < resIds.len) {
            const id = resIds[i];
            if (idx := _.findIndex(id)) {
                const img = imgs[idx];
                if (img.state == ParkableImageState.Unparked &&
                    img.lockCount == 0 &&
                    img.rawLen >= _.policy.minSizeToPark)
                {
                    let eligible = true;
                    if (_.policy.defaultParkMode == ParkMode.DiskPool && img.diskExtentId == 0) {
                        if (!_.hasDiskPool || !_.diskPool.mayWrite()) {
                            eligible = false;
                        }
                    }
                    if (eligible) {
                        if (!found || img.parkAfterMs < earliest) {
                            found = true;
                            earliest = img.parkAfterMs;
                        }
                    }
                }
            }
            i += 1;
        }
        if (!found) return null;
        return earliest;
    }

    /// Sweeps due resident images whose parking deadline has elapsed (`<= currentTimeMs`).
    pub fn parkImages(*_): ParkableImageSweepReport ! ParkableImageError {
        let report = ParkableImageSweepReport{};
        if (_.waitingForChange) return report;
        _.waitingForChange = true;

        // Snapshot resident IDs so registry moves during sweep don't skip entries
        const dueIds = unsafe { _.alloc.dupe(u64, _.residentIds.asSlice()) catch return ParkableImageError.OutOfMemory };
        defer unsafe { _.alloc.free(dueIds); }

        let i: usize = 0;
        while (i < dueIds.len) {
            if (idx := _.findIndex(dueIds[i])) {
                const img = _.images.asSlice()[idx];
                if (img.state == ParkableImageState.Unparked && img.parkAfterMs <= _.currentTimeMs) {
                    report.considered += 1;
                    const res = _.parkIndexInternal(idx, _.policy.defaultParkMode, false) catch {
                        report.writeFailures += 1;
                        i += 1;
                        continue;
                    };
                    switch (res) {
                        ParkOutcome.Parked => report.parked += 1,
                        ParkOutcome.AlreadyParked => report.alreadyParked += 1,
                        ParkOutcome.Delayed => report.delayed += 1,
                        ParkOutcome.InUse => report.inUse += 1,
                        ParkOutcome.Unavailable => report.unavailable += 1,
                        ParkOutcome.BelowMinimum => report.ineligible += 1,
                    }
                }
            }
            i += 1;
        }

        if (report.unavailable == 0) {
            _.waitingForChange = false;
        }
        _.wakeupCount += 1;
        return report;
    }

    /// Forces parking all eligible resident images immediately, bypassing deadlines.
    pub fn forceParkImages(*_): ParkableImageSweepReport ! ParkableImageError {
        let report = ParkableImageSweepReport{};
        _.waitingForChange = true;

        const ids = unsafe { _.alloc.dupe(u64, _.residentIds.asSlice()) catch return ParkableImageError.OutOfMemory };
        defer unsafe { _.alloc.free(ids); }

        let i: usize = 0;
        while (i < ids.len) {
            if (idx := _.findIndex(ids[i])) {
                report.considered += 1;
                const res = _.parkIndexInternal(idx, _.policy.defaultParkMode, true) catch {
                    report.writeFailures += 1;
                    i += 1;
                    continue;
                };
                switch (res) {
                    ParkOutcome.Parked => report.parked += 1,
                    ParkOutcome.AlreadyParked => report.alreadyParked += 1,
                    ParkOutcome.Delayed => report.delayed += 1,
                    ParkOutcome.InUse => report.inUse += 1,
                    ParkOutcome.Unavailable => report.unavailable += 1,
                    ParkOutcome.BelowMinimum => report.ineligible += 1,
                }
            }
            i += 1;
        }

        if (report.unavailable == 0) {
            _.waitingForChange = false;
        }
        _.wakeupCount += 1;
        return report;
    }

    /// Computes fine-grained memory, lock, and compression statistics across all managed images.
    pub fn stats(): ParkableImageStats {
        const imgs = _.images.asSlice();
        let s = ParkableImageStats{};
        s.totalImages = imgs.len;
        s.parkCount = _.totalParkCount;
        s.unparkCount = _.totalUnparkCount;
        s.diskSpillCount = _.totalDiskSpillCount;
        s.diskReloadCount = _.totalDiskReloadCount;

        let parkedRawBytes: usize = 0;
        let i: usize = 0;
        while (i < imgs.len) {
            const img = imgs[i];
            s.totalRawBytes += img.rawLen;
            if (img.lockCount > 0) {
                s.lockedCount += 1;
            }
            if (img.state == ParkableImageState.Unparked) {
                s.unparkedCount += 1;
                s.unparkedBytes += img.rawBytes.len;
            } else if (img.state == ParkableImageState.Parked) {
                s.parkedCount += 1;
                s.parkedCompressedBytes += img.compressedBytes.len;
                parkedRawBytes += img.rawLen;
            } else {
                s.onDiskCount += 1;
                s.onDiskBytes += img.diskExtentSize;
            }
            i += 1;
        }

        const currentMemBytes = s.unparkedBytes + s.parkedCompressedBytes;
        if (s.totalRawBytes > currentMemBytes) {
            s.savedBytes = s.totalRawBytes - currentMemBytes;
        } else {
            s.savedBytes = 0;
        }

        if (parkedRawBytes > 0) {
            s.compressionRatio = @as(f64, @floatFromInt(s.parkedCompressedBytes)) / @as(f64, @floatFromInt(parkedRawBytes));
        } else {
            s.compressionRatio = 1.0;
        }
        return s;
    }

    /// Computes moli-compatible manager diagnostics.
    pub fn diagnostics(): ParkableImageManagerDiagnostics {
        const imgs = _.images.asSlice();
        let d = ParkableImageManagerDiagnostics{};
        let i: usize = 0;
        while (i < imgs.len) {
            const imgDiag = imgs[i].diagnostics();
            d.imageCount += 1;
            switch (imgDiag.storage) {
                ParkableImageStorageState.Resident => d.residentCount += 1,
                ParkableImageStorageState.Parking => d.parkingCount += 1,
                ParkableImageStorageState.ResidentWithDiskBackup => d.residentWithDiskBackupCount += 1,
                ParkableImageStorageState.Parked => d.parkedCount += 1,
                ParkableImageStorageState.OnDisk => d.onDiskCount += 1,
            }
            d.retainedMemoryBytes += imgDiag.retainedMemoryBytes;
            d.retainedDiskBytes += imgDiag.retainedDiskBytes;
            i += 1;
        }
        return d;
    }
}

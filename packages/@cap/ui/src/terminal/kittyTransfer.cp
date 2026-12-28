// Origin: Ported from _ref/blood/pkg/ui/terminal/kitty_transfer.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Safe local Kitty graphics transfer loader (`t=f`, `t=t`, `t=s`), APC `G` key-value control
// parser, chunked transfer accumulator (`m=1`/`m=0`), and base64/zlib payload decoder reusing
// CP standard library `cap:base64`, `cap:zlib`, and `cap:fs`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Base64Variant, decodeIgnoreWhitespaceToSlice, maxDecodedLen } from "cap:base64";
import { ZlibOptions, decompressZlib } from "cap:zlib";
import { exists, isDirectory, readFileSync, remove, statSize } from "cap:fs";

// --- Constants & Transfer Policy Types ---

pub const KT_MAX_PATH: usize = 4096;
pub const KT_TEMP_MARKER: string = "tty-graphics-protocol";
pub const KT_DEFAULT_MAX_PAYLOAD_BYTES: usize = 64 * 1024 * 1024;
pub const KT_MAX_SHM_NAME: usize = 255;

/// Kitty graphics transmission medium (`t=` key).
pub enum KittyTransferMedium: u8 {
    Direct = 0,
    File = 1,
    TempFile = 2,
    SharedMem = 3,

    static fn fromByte(b: u8): KittyTransferMedium? {
        if (b == 'd') return KittyTransferMedium.Direct;
        if (b == 'f') return KittyTransferMedium.File;
        if (b == 't') return KittyTransferMedium.TempFile;
        if (b == 's') return KittyTransferMedium.SharedMem;
        return null;
    }

    fn toByte(): u8 {
        switch (_) {
            .Direct => return 'd',
            .File => return 'f',
            .TempFile => return 't',
            .SharedMem => return 's',
        }
    }
}

/// Errors produced by local Kitty transfer resolution.
pub err KittyTransferError {
    Unsupported,
    NotFound,
    AccessDenied,
    TooLarge,
    InvalidPath,
    InvalidOffset,
    IoFailed,
    OutOfMemory,
}

/// Errors produced by Kitty APC `G` control parsing, chunk accumulation, or payload decoding.
pub err KittyProtocolError {
    EmptyControl,
    MalformedKeyValue,
    UnknownAction,
    InvalidFormat,
    InvalidMedium,
    InvalidCompression,
    InvalidNumber,
    InvalidBase64,
    ZlibDecompressFailed,
    PayloadTooLarge,
    ChunkConflict,
    OutOfMemory,
}

/// Request descriptor for one non-direct Kitty graphics transfer (`t=f`, `t=t`, `t=s`).
pub struct KittyTransferRequest {
    medium: KittyTransferMedium = KittyTransferMedium.Direct,
    path: []const u8 = &.{},
    offset: u64 = 0,
    size: u64 = 0,
    max_bytes: u64 = 64 * 1024 * 1024,
}

/// Owned string entry inside `KittyTransferLimits`.
struct OwnedTempDir {
    buf: OwnedBytes,

    fn asSlice(): []const u8 { return _.buf.asSlice(); }

    fn deinit(*_) { _.buf.deinit(); }
}

/// Policy controlling which non-direct Kitty graphics transmission media (`t=f`, `t=t`, `t=s`)
/// `loadKittyTransfer` will read from the local host.
pub struct KittyTransferLimits {
    allow_file: bool = false,
    allow_temp_file: bool = false,
    allow_shared_mem: bool = false,
    alloc: std.mem.Allocator,
    temp_dirs: ManagedVec<OwnedTempDir>,

    /// Disables all non-direct Kitty graphics transfers (`t=f`, `t=t`, `t=s`).
    static fn none(alloc: std.mem.Allocator): KittyTransferLimits {
        return KittyTransferLimits{
            allow_file: false,
            allow_temp_file: false,
            allow_shared_mem: false,
            alloc: alloc,
            temp_dirs: ManagedVec<OwnedTempDir>.init(alloc),
        };
    }

    /// Enables local `t=f`, `t=t`, and `t=s` transfers with `t=t` restricted to `tmpdir`
    /// (when absolute, non-empty, non-root, NUL-free, and free of `.` / `..`), `"/tmp"`,
    /// and `"/private/tmp"`.
    static fn localWithTmpdir(alloc: std.mem.Allocator, tmpdir: string?): KittyTransferLimits ! RaiiColError {
        let lim = KittyTransferLimits{
            allow_file: true,
            allow_temp_file: true,
            allow_shared_mem: true,
            alloc: alloc,
            temp_dirs: ManagedVec<OwnedTempDir>.init(alloc),
        };
        if (d := tmpdir) lim.pushTempDir(d)?;
        lim.pushTempDir("/tmp")?;
        lim.pushTempDir("/private/tmp")?;
        return lim;
    }

    fn tempDirCount(): usize { return _.temp_dirs.len; }

    fn tempDirAt(idx: usize): []const u8 {
        if (idx >= _.temp_dirs.len) return &.{};
        return _.temp_dirs.asSlice()[idx].asSlice();
    }

    fn pushTempDir(*_, raw: []const u8): void ! RaiiColError {
        const end = ktValidTempDirLen(raw) ?? return;
        const norm = raw[0..end];
        const existing = _.temp_dirs.asSlice();
        let i: usize = 0;
        while (i < existing.len) : (i += 1) { if (std.mem.eql(u8, existing[i].asSlice(), norm)) return; }
        const copy = OwnedBytes.fromSlice(_.alloc, norm)?;
        _.temp_dirs.push(OwnedTempDir{ buf: move copy })?;
    }

    fn deinit(*_) {
        let s = _.temp_dirs.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { s[i].deinit(); }
        _.temp_dirs.deinit();
    }

    ~init() { _.deinit(); }
}

// --- Path & Shared-Memory Validation (1:1 Port of kitty_transfer.blood) ---

fn ktTrimmedDirLen(bytes: []const u8): usize {
    let end = bytes.len;
    while (end > 0 && bytes[end - 1] == '/') { end -= 1; }
    return end;
}

fn ktFindByte(bytes: []const u8, start: usize, needle: u8): usize {
    let i = start;
    while (i < bytes.len) : (i += 1) { if (bytes[i] == needle) return i; }
    return bytes.len;
}

fn ktContainsByte(bytes: []const u8, needle: u8): bool { return ktFindByte(bytes, 0, needle) < bytes.len; }

fn ktContainsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) { if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return true; }
    return false;
}

/// True when `path` contains a `.` or `..` path segment.
pub fn ktHasDotSegment(path: []const u8): bool {
    let at: usize = 0;
    while (at < path.len) {
        const sep = ktFindByte(path, at, '/');
        const slen = sep - at;
        if ((slen == 1 && path[at] == '.')
            || (slen == 2 && path[at] == '.' && path[at + 1] == '.')) {
            return true;
        }
        if (sep == path.len) return false;
        at = sep + 1;
    }
    return false;
}

/// Returns trimmed byte length of `raw` when it is an absolute, non-root, NUL-free path
/// with no `.` or `..` segments.
pub fn ktValidTempDirLen(raw: []const u8): usize? {
    const end = ktTrimmedDirLen(raw);
    if (end == 0 || raw[0] != '/') return null;
    const trimmed = raw[0..end];
    if (ktContainsByte(trimmed, 0) || ktHasDotSegment(trimmed)) return null;
    return end;
}

fn ktHasSegmentPrefix(rest: []const u8, name: []const u8): bool {
    if (rest.len < name.len) return false;
    if (!std.mem.eql(u8, rest[0..name.len], name)) return false;
    return rest.len == name.len || rest[name.len] == '/';
}

/// Blocks device/kernel virtual filesystems (`/dev`, `/proc`, `/sys`).
pub fn ktIsBlockedFilePath(path: []const u8): bool {
    let start: usize = 0;
    while (start < path.len && path[start] == '/') { start += 1; }
    const rest = path[start..path.len];
    return ktHasSegmentPrefix(rest, "dev")
        || ktHasSegmentPrefix(rest, "proc")
        || ktHasSegmentPrefix(rest, "sys");
}

/// Validates a POSIX shared-memory object name (`t=s`).
pub fn ktValidShmName(nb: []const u8): bool {
    if (nb.len == 0 || nb.len > KT_MAX_SHM_NAME) return false;
    const start: usize = if (nb[0] == '/') 1 else 0;
    const rem_len = nb.len - start;
    if (rem_len == 0) return false;
    if ((rem_len == 1 && nb[start] == '.')
        || (rem_len == 2 && nb[start] == '.' && nb[start + 1] == '.')) {
        return false;
    }
    let i = start;
    while (i < nb.len) : (i += 1) { if (nb[i] == '/' || nb[i] == 0) return false; }
    return true;
}

struct TempDirMatch {
    idx: usize = 0,
    dir_len: usize = 0,
}

fn ktMatchTempDir(path: []const u8, limits: &KittyTransferLimits): TempDirMatch? {
    let found = false;
    let best_idx: usize = 0;
    let best_len: usize = 0;
    const n = limits.tempDirCount();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const db = limits.tempDirAt(i);
        const dlen = ktValidTempDirLen(db) ?? continue;
        if (path.len <= dlen || path[dlen] != '/') continue;
        if (std.mem.eql(u8, path[0..dlen], db[0..dlen]) && (!found || dlen > best_len)) {
            found = true;
            best_idx = i;
            best_len = dlen;
        }
    }
    if (found) return TempDirMatch{ idx: best_idx, dir_len: best_len };
    return null;
}

/// Validates the relative suffix under an allowlisted temp directory (no empty, `.`, `..`, or trailing `/`).
pub fn ktValidTempSuffix(suffix: []const u8): bool {
    if (suffix.len == 0) return false;
    let at: usize = 0;
    while (at < suffix.len) {
        const sep = ktFindByte(suffix, at, '/');
        const slen = sep - at;
        if (slen == 0) return false;
        if (slen == 1 && suffix[at] == '.') return false;
        if (slen == 2 && suffix[at] == '.' && suffix[at + 1] == '.') return false;
        if (sep == suffix.len) return true;
        if (sep + 1 == suffix.len) return false;
        at = sep + 1;
    }
    return false;
}

fn ktReadFileSlice(
    alloc: std.mem.Allocator, path: []const u8, offset: u64, req_size: u64, max_bytes: u64
): OwnedBytes ! KittyTransferError {
    if (!exists(path)) return KittyTransferError.NotFound;
    if (isDirectory(path)) return KittyTransferError.AccessDenied;
    const raw_sz = statSize(path);
    if (raw_sz < 0) return KittyTransferError.IoFailed;
    const file_len: u64 = raw_sz as u64;
    if (offset > file_len) return KittyTransferError.InvalidOffset;
    const avail: u64 = file_len - offset;
    const want: u64 = if (req_size > 0 && req_size < avail) req_size else avail;
    if (want > max_bytes) return KittyTransferError.TooLarge;
    if (want == 0) return OwnedBytes.init(alloc);
    const content = readFileSync(path);
    if ((content.len as u64) < offset + want) return KittyTransferError.IoFailed;
    const start_u: usize = offset as usize;
    const end_u: usize = (offset + want) as usize;
    const out = OwnedBytes.fromSlice(alloc, content[start_u..end_u]) catch return KittyTransferError.OutOfMemory;
    return out;
}

/// Validates and loads a local `t=f` file transfer under `limits`.
pub fn ktLoadFile(
    alloc: std.mem.Allocator, req: KittyTransferRequest, limits: &KittyTransferLimits
): OwnedBytes ! KittyTransferError {
    if (!limits.allow_file) return KittyTransferError.Unsupported;
    const pb = req.path;
    if (pb.len == 0 || pb.len > KT_MAX_PATH || pb[0] != '/') return KittyTransferError.InvalidPath;
    if (ktContainsByte(pb, 0) || ktHasDotSegment(pb)) return KittyTransferError.InvalidPath;
    if (ktIsBlockedFilePath(pb)) return KittyTransferError.AccessDenied;
    return ktReadFileSlice(alloc, pb, req.offset, req.size, req.max_bytes);
}

/// Validates, reads, and unlinks a local `t=t` temporary file under allowlisted `limits.temp_dirs`.
pub fn ktLoadTempFile(
    alloc: std.mem.Allocator, req: KittyTransferRequest, limits: &KittyTransferLimits
): OwnedBytes ! KittyTransferError {
    if (!limits.allow_temp_file) return KittyTransferError.Unsupported;
    const pb = req.path;
    if (pb.len == 0 || pb.len > KT_MAX_PATH || pb[0] != '/') return KittyTransferError.InvalidPath;
    if (ktContainsByte(pb, 0)) return KittyTransferError.InvalidPath;
    if (!ktContainsSubstr(pb, KT_TEMP_MARKER)) return KittyTransferError.InvalidPath;
    const m = ktMatchTempDir(pb, limits) ?? return KittyTransferError.AccessDenied;
    const suffix = pb[(m.dir_len + 1)..pb.len];
    if (!ktValidTempSuffix(suffix)) return KittyTransferError.InvalidPath;
    const out = ktReadFileSlice(alloc, pb, req.offset, req.size, req.max_bytes)?;
    remove(pb);
    return out;
}

/// Validates a `t=s` shared memory transfer request; returns `Unsupported` in pure-CP mode
/// when no native POSIX `shm_open` bridge is wired.
pub fn ktValidateShmRequest(req: KittyTransferRequest, limits: &KittyTransferLimits): void ! KittyTransferError {
    if (!limits.allow_shared_mem) return KittyTransferError.Unsupported;
    if (!ktValidShmName(req.path)) return KittyTransferError.InvalidPath;
    return KittyTransferError.Unsupported;
}

/// Resolves one non-direct Kitty graphics transfer (`t=f`, `t=t`, `t=s`) under `limits`.
pub fn loadKittyTransfer(
    alloc: std.mem.Allocator, req: KittyTransferRequest, limits: &KittyTransferLimits
): OwnedBytes ! KittyTransferError {
    switch (req.medium) {
        .Direct => return KittyTransferError.Unsupported,
        .File => return ktLoadFile(alloc, req, limits),
        .TempFile => return ktLoadTempFile(alloc, req, limits),
        .SharedMem => {
            ktValidateShmRequest(req, limits)?;
            return OwnedBytes.init(alloc);
        },
    }
}

// --- Kitty Graphics Protocol APC `G` Control Parser ---

/// Action selector (`a=` key in Kitty graphics protocol).
pub enum KittyAction: u8 {
    Transmit = 0,
    TransmitAndDisplay = 1,
    Query = 2,
    Put = 3,
    Delete = 4,
    Frame = 5,
    Animate = 6,
    Compose = 7,

    static fn fromByte(b: u8): KittyAction? {
        if (b == 't') return KittyAction.Transmit;
        if (b == 'T') return KittyAction.TransmitAndDisplay;
        if (b == 'q') return KittyAction.Query;
        if (b == 'p') return KittyAction.Put;
        if (b == 'd') return KittyAction.Delete;
        if (b == 'f') return KittyAction.Frame;
        if (b == 'a') return KittyAction.Animate;
        if (b == 'c') return KittyAction.Compose;
        return null;
    }
}

/// Image pixel format (`f=` key: 24 = RGB, 32 = RGBA, 100 = PNG).
pub enum KittyFormat: u8 {
    Rgb24 = 24,
    Rgba32 = 32,
    Png = 100,

    static fn fromU32(v: u32): KittyFormat? {
        if (v == 24) return KittyFormat.Rgb24;
        if (v == 32) return KittyFormat.Rgba32;
        if (v == 100) return KittyFormat.Png;
        return null;
    }
}

/// Compression flag (`o=` key: absent = none, `'z'` = RFC 1950 zlib).
pub enum KittyCompression: u8 {
    None = 0,
    Zlib = 1,
}

/// Delete selector (`d=` key); uppercase also frees unused image data.
pub enum KittyDeleteSelector: u8 {
    AllVisible = 0,
    ById = 1,
    ByNumber = 2,
    AtCursor = 3,
    Frames = 4,
    AtCell = 5,
    AtCellZ = 6,
    ByIdRange = 7,
    ByColumn = 8,
    ByRow = 9,
    ByZIndex = 10,
}

/// Parsed Kitty Graphics Protocol APC `G` control header.
pub struct KittyControl {
    action: KittyAction = KittyAction.Transmit,
    format: KittyFormat = KittyFormat.Rgba32,
    medium: KittyTransferMedium = KittyTransferMedium.Direct,
    compression: KittyCompression = KittyCompression.None,
    quiet: u8 = 0,
    more_chunks: bool = false,
    virtual_placement: bool = false,
    cursor_no_move: bool = false,
    delete_selector: KittyDeleteSelector = KittyDeleteSelector.AllVisible,
    delete_free_data: bool = false,
    src_width: u32 = 0,
    src_height: u32 = 0,
    data_size: u64 = 0,
    data_offset: u64 = 0,
    image_id: u32 = 0,
    image_number: u32 = 0,
    placement_id: u32 = 0,
    parent_image_id: u32 = 0,
    parent_placement_id: u32 = 0,
    rel_col_offset: i32 = 0,
    rel_row_offset: i32 = 0,
    src_x: u32 = 0,
    src_y: u32 = 0,
    src_crop_w: u32 = 0,
    src_crop_h: u32 = 0,
    cell_x_off: u32 = 0,
    cell_y_off: u32 = 0,
    cols: u32 = 0,
    rows: u32 = 0,
    z_index: i32 = 0,
    anim_state: u8 = 0,
    anim_loops: u32 = 0,
    frame_gap_ms: i32 = 0,
    target_frame: u32 = 0,
    base_frame: u32 = 0,
    payload_offset: usize = 0,
    has_payload: bool = false,
}

fn parseU64Ascii(s: []const u8): u64? {
    if (s.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        const digit: u64 = (c - '0') as u64;
        if (acc > (0xFFFF_FFFF_FFFF_FFFF - digit) / 10) return null;
        acc = acc * 10 + digit;
    }
    return acc;
}

fn parseU32Ascii(s: []const u8): u32? {
    const v = parseU64Ascii(s) ?? return null;
    if (v > 0xFFFF_FFFF) return null;
    return v as u32;
}

fn parseI32Ascii(s: []const u8): i32? {
    if (s.len == 0) return null;
    let neg = false;
    let start: usize = 0;
    if (s[0] == '-') {
        neg = true;
        start = 1;
    } else if (s[0] == '+') {
        start = 1;
    }
    const mag = parseU64Ascii(s[start..s.len]) ?? return null;
    if (!neg) {
        if (mag > 2147483647) return null;
        return mag as i32;
    }
    if (mag > 2147483648) return null;
    if (mag == 2147483648) return -2147483648;
    return -(mag as i32);
}

fn applyDeleteFlag(ctrl: *KittyControl, ch: u8): bool {
    const is_upper = ch >= 'A' && ch <= 'Z';
    const lower: u8 = if (is_upper) (ch + 32) else ch;
    ctrl.delete_free_data = is_upper;
    if (lower == 'a') { ctrl.delete_selector = KittyDeleteSelector.AllVisible; return true; }
    if (lower == 'i') { ctrl.delete_selector = KittyDeleteSelector.ById; return true; }
    if (lower == 'n') { ctrl.delete_selector = KittyDeleteSelector.ByNumber; return true; }
    if (lower == 'c') { ctrl.delete_selector = KittyDeleteSelector.AtCursor; return true; }
    if (lower == 'f') { ctrl.delete_selector = KittyDeleteSelector.Frames; return true; }
    if (lower == 'p') { ctrl.delete_selector = KittyDeleteSelector.AtCell; return true; }
    if (lower == 'q') { ctrl.delete_selector = KittyDeleteSelector.AtCellZ; return true; }
    if (lower == 'r') { ctrl.delete_selector = KittyDeleteSelector.ByIdRange; return true; }
    if (lower == 'x') { ctrl.delete_selector = KittyDeleteSelector.ByColumn; return true; }
    if (lower == 'y') { ctrl.delete_selector = KittyDeleteSelector.ByRow; return true; }
    if (lower == 'z') { ctrl.delete_selector = KittyDeleteSelector.ByZIndex; return true; }
    return false;
}

/// Parses a Kitty Graphics Protocol APC `G` body (`key=val,key=val;payload` with optional leading `G`).
/// Returns the parsed `KittyControl` including `payload_offset` pointing into `raw`.
pub fn parseKittyControl(raw: []const u8): KittyControl ! KittyProtocolError {
    if (raw.len == 0) return KittyProtocolError.EmptyControl;
    let start: usize = 0;
    if (raw[0] == 'G') start = 1;
    const semi = ktFindByte(raw, start, ';');
    const header = raw[start..semi];
    let ctrl = KittyControl{};
    if (semi < raw.len) {
        ctrl.has_payload = true;
        ctrl.payload_offset = semi + 1;
    } else {
        ctrl.has_payload = false;
        ctrl.payload_offset = raw.len;
    }
    if (header.len == 0) return ctrl;
    let pos: usize = 0;
    while (pos < header.len) {
        const comma = ktFindByte(header, pos, ',');
        const pair = header[pos..comma];
        if (pair.len < 3 || pair[1] != '=') return KittyProtocolError.MalformedKeyValue;
        const k = pair[0];
        const val = pair[2..pair.len];
        if (k == 'a') {
            if (val.len != 1) return KittyProtocolError.UnknownAction;
            ctrl.action = KittyAction.fromByte(val[0]) ?? return KittyProtocolError.UnknownAction;
        } else if (k == 'f') {
            const fv = parseU32Ascii(val) ?? return KittyProtocolError.InvalidFormat;
            ctrl.format = KittyFormat.fromU32(fv) ?? return KittyProtocolError.InvalidFormat;
        } else if (k == 't') {
            if (val.len != 1) return KittyProtocolError.InvalidMedium;
            ctrl.medium = KittyTransferMedium.fromByte(val[0]) ?? return KittyProtocolError.InvalidMedium;
        } else if (k == 'o') {
            if (val.len == 1 && val[0] == 'z') {
                ctrl.compression = KittyCompression.Zlib;
            } else { return KittyProtocolError.InvalidCompression; }
        } else if (k == 'd') {
            if (val.len != 1 || !applyDeleteFlag(*ctrl, val[0])) return KittyProtocolError.MalformedKeyValue;
        } else if (k == 'm') {
            const mv = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
            ctrl.more_chunks = mv != 0;
        } else if (k == 'q') {
            const qv = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
            ctrl.quiet = if (qv > 2) 2 else (qv as u8);
        } else if (k == 's') {
            ctrl.src_width = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'v') {
            ctrl.src_height = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'S') {
            ctrl.data_size = parseU64Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'O') {
            ctrl.data_offset = parseU64Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'i') {
            ctrl.image_id = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'I') {
            ctrl.image_number = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'p') {
            ctrl.placement_id = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'P') {
            ctrl.parent_image_id = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'Q') {
            ctrl.parent_placement_id = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'H') {
            ctrl.rel_col_offset = parseI32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'V') {
            ctrl.rel_row_offset = parseI32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'x') {
            ctrl.src_x = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'y') {
            ctrl.src_y = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'w') {
            ctrl.src_crop_w = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'h') {
            ctrl.src_crop_h = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'X') {
            ctrl.cell_x_off = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'Y') {
            ctrl.cell_y_off = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'c') {
            ctrl.cols = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'r') {
            ctrl.rows = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'z') {
            ctrl.z_index = parseI32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
        } else if (k == 'C') {
            const cv = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
            ctrl.cursor_no_move = cv != 0;
        } else if (k == 'U') {
            const uv = parseU32Ascii(val) ?? return KittyProtocolError.InvalidNumber;
            ctrl.virtual_placement = uv != 0;
        }
        // Animation/frame keys reuse `s`/`v`/`c`/`r`/`z` depending on `a=a`/`a=f`; preserve
        // explicit fields when `action` is Animate or Frame.
        if (comma == header.len) break;
        pos = comma + 1;
    }
    if (ctrl.action == KittyAction.Animate) {
        ctrl.anim_state = if (ctrl.src_width > 3) 3 else (ctrl.src_width as u8);
        ctrl.anim_loops = ctrl.src_height;
        ctrl.target_frame = ctrl.rows;
        ctrl.frame_gap_ms = ctrl.z_index;
    } else if (ctrl.action == KittyAction.Frame) {
        ctrl.base_frame = ctrl.cols;
        ctrl.target_frame = ctrl.rows;
        ctrl.frame_gap_ms = ctrl.z_index;
    }
    return ctrl;
}

// --- Base64 & Zlib Payload Decoding (Reusing `cap:base64` & `cap:zlib`) ---

/// Decodes a Base64-encoded Kitty graphics payload into `OwnedBytes` using `cap:base64`,
/// optionally inflating RFC 1950 zlib (`o=z`) using `cap:zlib`. Enforces `max_bytes`.
pub fn decodeKittyPayload(
    alloc: std.mem.Allocator, compression: KittyCompression, b64_payload: []const u8, max_bytes: usize
): OwnedBytes ! KittyProtocolError {
    if (b64_payload.len == 0) return OwnedBytes.init(alloc);
    const est = maxDecodedLen(b64_payload.len);
    if (compression == KittyCompression.None && est > max_bytes + 4) return KittyProtocolError.PayloadTooLarge;
    let decoded = OwnedBytes.init(alloc);
    decoded.reserve(est) catch return KittyProtocolError.OutOfMemory;
    decoded.len = est;
    decoded.items = decoded.buf[0..est];
    const written = decodeIgnoreWhitespaceToSlice(decoded.asMutSlice(), b64_payload, Base64Variant.Standard)
        catch return KittyProtocolError.InvalidBase64;
    decoded.truncate(written.len);
    if (compression == KittyCompression.None) {
        if (decoded.len > max_bytes) return KittyProtocolError.PayloadTooLarge;
        return decoded;
    }

    // Zlib decompression via `cap:zlib` inside a scoped `ArenaAllocator` (zero raw `alloc.free`).
    let scratch_pool = std.heap.ArenaAllocator.init(alloc);
    defer scratch_pool.deinit();
    let opts = ZlibOptions{};
    opts.max_output_bytes = max_bytes;
    const inflated = decompressZlib(scratch_pool.allocator(), decoded.asSlice(), opts)
        catch return KittyProtocolError.ZlibDecompressFailed;
    if (inflated.len > max_bytes) return KittyProtocolError.PayloadTooLarge;
    const out = OwnedBytes.fromSlice(alloc, inflated) catch return KittyProtocolError.OutOfMemory;
    return out;
}

// --- Chunked Transfer Accumulator (`m=1` / `m=0`) ---

/// Completed Kitty command emitted when a single-chunk (`m=0`) or final chunk completes.
pub struct KittyCompletedCommand {
    control: KittyControl = KittyControl{},
    payload: OwnedBytes,

    static fn empty(alloc: std.mem.Allocator): KittyCompletedCommand {
        return KittyCompletedCommand{
            control: KittyControl{},
            payload: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) { _.payload.deinit(); }

    ~init() { _.deinit(); }
}

/// Stateful streaming accumulator for Kitty Graphics Protocol chunked uploads (`m=1` -> `m=0`).
/// Buffers raw base64 chunks up to `max_bytes` and decodes (base64 + optional zlib) once `m=0`.
pub struct KittyChunkAccumulator {
    alloc: std.mem.Allocator,
    active: bool = false,
    first_control: KittyControl = KittyControl{},
    b64_buf: OwnedBytes,
    chunk_count: u32 = 0,
    max_decoded_bytes: usize = KT_DEFAULT_MAX_PAYLOAD_BYTES,

    static fn init(alloc: std.mem.Allocator, max_decoded_bytes: usize): KittyChunkAccumulator {
        return KittyChunkAccumulator{
            alloc: alloc,
            active: false,
            first_control: KittyControl{},
            b64_buf: OwnedBytes.init(alloc),
            chunk_count: 0,
            max_decoded_bytes: if (max_decoded_bytes > 0) max_decoded_bytes else KT_DEFAULT_MAX_PAYLOAD_BYTES,
        };
    }

    fn isActive(): bool { return _.active; }

    fn bufferedBytes(): usize { return _.b64_buf.len; }

    fn reset(*_) {
        _.active = false;
        _.first_control = KittyControl{};
        _.b64_buf.clearRetainingCapacity();
        _.chunk_count = 0;
    }

    /// Feeds one APC `G` packet (`raw`). Returns `null` while `m=1` chunks are still arriving,
    /// or `KittyCompletedCommand` with decoded payload when the command finishes (`m=0`).
    fn feed(*_, raw: []const u8): (KittyCompletedCommand?) ! KittyProtocolError {
        const ctrl = parseKittyControl(raw)?;
        const chunk_b64 = if (ctrl.has_payload && ctrl.payload_offset <= raw.len)
            raw[ctrl.payload_offset..raw.len]
        else
            &.{};

        // Single-packet command when no chunked sequence is in progress.
        if (!_.active && !ctrl.more_chunks) {
            const data = decodeKittyPayload(_.alloc, ctrl.compression, chunk_b64, _.max_decoded_bytes)?;
            return KittyCompletedCommand{ control: ctrl, payload: move data };
        }

        // First chunk of a multi-chunk sequence.
        if (!_.active) {
            _.active = true;
            _.first_control = ctrl;
            _.b64_buf.clearRetainingCapacity();
            _.chunk_count = 0;
        }

        // Enforce an upper bound on accumulated base64 bytes (~4/3x max decoded bytes + slack).
        const max_b64 = (_.max_decoded_bytes / 3 + 2) * 4 + 4096;
        if (_.b64_buf.len + chunk_b64.len > max_b64) {
            _.reset();
            return KittyProtocolError.PayloadTooLarge;
        }
        if (chunk_b64.len > 0) {
            _.b64_buf.appendSlice(chunk_b64) catch {
                _.reset();
                return KittyProtocolError.OutOfMemory;
            };
        }
        _.chunk_count += 1;
        if (ctrl.more_chunks) return null;

        // Final chunk (`m=0`): decode accumulated base64 (+ optional zlib) and reset state.
        const final_ctrl = _.first_control;
        let data = decodeKittyPayload(_.alloc, final_ctrl.compression, _.b64_buf.asSlice(), _.max_decoded_bytes) catch |e| {
            _.reset();
            return e;
        };
        _.reset();
        return KittyCompletedCommand{ control: final_ctrl, payload: move data };
    }

    fn deinit(*_) { _.b64_buf.deinit(); }

    ~init() { _.deinit(); }
}

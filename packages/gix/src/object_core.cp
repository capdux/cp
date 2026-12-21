// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Core Git objects (`Object`, `Blob`, `Tag`), peeling, signature parsing, and loose/in-memory ODB I/O (`FindExt`).
// Ported from `src/object/{mod,blob,tag,peel,impls}.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsIsDirectory } from "./types.cp";
import { fsMkdir, fsReadFileSync, fsWriteFileSync } from "./types.cp";
import { compressZlib, decompressZlib } from "cap:deflate";
import {
    Kind as HashKind,
    ObjectId,
    Prefix,
    Hasher,
    hasher,
} from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    ObjectHeader,
    ObjectDetached,
    MemObjectEntry,
    Repository,
    Id,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";

// ---------------------------------------------------------------------------
// Actor Signature Parsing & Formatting (`Name <email> timestamp +tz`)
// ---------------------------------------------------------------------------

pub struct ActorSignature {
    pub name: []const u8,
    pub email: []const u8,
    pub time_seconds: i64,
    pub offset_seconds: i32,

    pub static fn init(name: []const u8, email: []const u8, time_seconds: i64, offset_seconds: i32) -> ActorSignature {
        return ActorSignature{
            name: name,
            email: email,
            time_seconds: time_seconds,
            offset_seconds: offset_seconds,
        };
    }

    pub static fn parse(raw: []const u8) -> ActorSignature? {
        const s = trimAsciiWhitespace(raw);
        const lt = std.mem.indexOfScalar(u8, s, '<') orelse return null;
        const gt = std.mem.indexOfScalarPos(u8, s, lt + 1, '>') orelse return null;
        const name = trimAsciiWhitespace(s[0..lt]);
        const email = s[lt + 1 .. gt];
        const rest = trimAsciiWhitespace(s[gt + 1 ..]);
        let ts: i64 = 0;
        let tz: i32 = 0;
        if (rest.len > 0) {
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                ts = std.fmt.parseInt(i64, rest[0..sp], 10) catch 0;
                const tz_str = trimAsciiWhitespace(rest[sp + 1 ..]);
                tz = parseTzOffset(tz_str);
            } else {
                ts = std.fmt.parseInt(i64, rest, 10) catch 0;
            }
        }
        return ActorSignature{
            name: name,
            email: email,
            time_seconds: ts,
            offset_seconds: tz,
        };
    }

    pub fn format(allocator: std.mem.Allocator) -> ([]u8)? {
        let buf = ByteBuf.empty();
        if (!buf.appendSlice(allocator, _.name)) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, " <")) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, _.email)) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, "> ")) { buf.deinit(allocator); return null; }
        let ts_buf: [32]u8 = undefined;
        const ts_str = std.fmt.bufPrint(&ts_buf, "{d} ", .{_.time_seconds}) catch {
            buf.deinit(allocator);
            return null;
        };
        if (!buf.appendSlice(allocator, ts_str)) { buf.deinit(allocator); return null; }
        const sign: u8 = if (_.offset_seconds < 0) '-' else '+';
        const abs_off: u32 = if (_.offset_seconds < 0) @intCast(-_.offset_seconds) else @intCast(_.offset_seconds);
        const hours: u32 = abs_off / 3600;
        const mins: u32 = (abs_off % 3600) / 60;
        let tz_buf: [8]u8 = undefined;
        const tz_str = std.fmt.bufPrint(&tz_buf, "{c}{d:0>2}{d:0>2}", .{ sign, hours, mins }) catch {
            buf.deinit(allocator);
            return null;
        };
        if (!buf.appendSlice(allocator, tz_str)) { buf.deinit(allocator); return null; }
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }
}

pub fn parseTzOffset(tz_str: []const u8) -> i32 {
    if (tz_str.len < 5) return 0;
    const sign: i32 = if (tz_str[0] == '-') -1 else 1;
    const hh = std.fmt.parseInt(i32, tz_str[1..3], 10) catch return 0;
    const mm = std.fmt.parseInt(i32, tz_str[3..5], 10) catch return 0;
    return sign * (hh * 3600 + mm * 60);
}

// ---------------------------------------------------------------------------
// Loose Object Encoding / Decoding & Hashing
// ---------------------------------------------------------------------------

pub fn encodeLooseObjectBytes(
    allocator: std.mem.Allocator,
    kind: ObjectKind,
    payload: []const u8,
) -> ([]u8)? {
    let hdr_buf: [64]u8 = undefined;
    const hdr = std.fmt.bufPrint(&hdr_buf, "{s} {d}\x00", .{ kind.asStr(), payload.len }) catch return null;
    const out = unsafe { allocator.alloc(u8, hdr.len + payload.len) } catch return null;
    @memcpy(out[0..hdr.len], hdr);
    if (payload.len > 0) {
        @memcpy(out[hdr.len..], payload);
    }
    return out;
}

pub fn computeObjectIdForBytes(hash_kind: HashKind, kind: ObjectKind, payload: []const u8) -> ObjectId {
    let h = hasher(hash_kind);
    let hdr_buf: [64]u8 = undefined;
    const hdr = std.fmt.bufPrint(&hdr_buf, "{s} {d}\x00", .{ kind.asStr(), payload.len }) catch "";
    h.update(hdr);
    if (payload.len > 0) {
        h.update(payload);
    }
    return h.finalize();
}

pub struct DecodedLooseObject {
    pub kind: ObjectKind,
    pub size: u64,
    pub payload_offset: usize,
}

pub fn decodeLooseObjectHeader(raw: []const u8) -> DecodedLooseObject? {
    const nul_idx = std.mem.indexOfScalar(u8, raw, 0) orelse return null;
    const hdr = raw[0..nul_idx];
    const sp_idx = std.mem.indexOfScalar(u8, hdr, ' ') orelse return null;
    const kind = ObjectKind.fromBytes(hdr[0..sp_idx]) orelse return null;
    const size = std.fmt.parseInt(u64, hdr[sp_idx + 1 ..], 10) catch return null;
    return DecodedLooseObject{
        kind: kind,
        size: size,
        payload_offset: nul_idx + 1,
    };
}

pub fn looseObjectPath(allocator: std.mem.Allocator, common_dir: []const u8, id: ObjectId) -> ([]u8)? {
    let hex_buf: [64]u8 = undefined;
    const hex = id.toHexInto(&hex_buf);
    if (hex.len < 4) return null;
    let rel_buf: [80]u8 = undefined;
    const rel = std.fmt.bufPrint(&rel_buf, "objects/{s}/{s}", .{ hex[0..2], hex[2..] }) catch return null;
    return gixJoinPath(allocator, common_dir, rel);
}

// ---------------------------------------------------------------------------
// Low-Level ODB Lookup & Write Helpers (Memory + Loose Disk Objects)
// ---------------------------------------------------------------------------

pub struct RawObjectResult {
    pub obj: ObjectDetached?,
    pub err: GixError,

    pub static fn ok(obj: ObjectDetached) -> RawObjectResult {
        return RawObjectResult{ obj: obj, err: GixError.ok() };
    }

    pub static fn notFound() -> RawObjectResult {
        return RawObjectResult{ obj: null, err: GixError.make(GixErrorKind.NotFound, "object not found") };
    }

    pub static fn fail(err: GixError) -> RawObjectResult {
        return RawObjectResult{ obj: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.obj != null;
    }
}

pub struct HeaderResult {
    pub header: ObjectHeader?,
    pub err: GixError,

    pub static fn ok(hdr: ObjectHeader) -> HeaderResult {
        return HeaderResult{ header: hdr, err: GixError.ok() };
    }

    pub static fn notFound() -> HeaderResult {
        return HeaderResult{ header: null, err: GixError.make(GixErrorKind.NotFound, "object header not found") };
    }

    pub static fn fail(err: GixError) -> HeaderResult {
        return HeaderResult{ header: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.header != null;
    }
}

/// Find raw object bytes by `ObjectId` checking in-memory store first, then loose `.git/objects/xx/yyyy...`.
pub fn findObjectDetached(repo: *const Repository, id: ObjectId) -> RawObjectResult {
    const alloc = repo.allocator;

    // 1. Check in-memory object store
    for (entry of repo.mem_objects.slice()) {
        if (entry.id.eql(id)) {
            const copy = dupBytes(alloc, entry.data) orelse {
                return RawObjectResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom cloning object data"));
            };
            return RawObjectResult.ok(ObjectDetached.init(entry.id, entry.kind, copy));
        }
    }

    // 2. Check loose object on disk
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const obj_path = looseObjectPath(alloc, common, id) orelse {
        return RawObjectResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom building loose object path"));
    };
    defer { unsafe { alloc.free(obj_path); } }

    if (!fsExists(obj_path)) {
        return RawObjectResult.notFound();
    }

    const compressed = fsReadFileSync(alloc, obj_path) catch {
        return RawObjectResult.fail(GixError.withDetail(GixErrorKind.IoError, "failed to read loose object", obj_path));
    };
    defer { unsafe { alloc.free(compressed); } }

    const raw = decompressZlib(alloc, compressed) catch {
        return RawObjectResult.fail(GixError.withDetail(GixErrorKind.InvalidObject, "failed to inflate loose object", obj_path));
    };
    defer { unsafe { alloc.free(raw); } }

    const decoded = decodeLooseObjectHeader(raw) orelse {
        return RawObjectResult.fail(GixError.make(GixErrorKind.InvalidObject, "malformed loose object header"));
    };
    if (decoded.payload_offset > raw.len) {
        return RawObjectResult.fail(GixError.make(GixErrorKind.InvalidObject, "truncated loose object payload"));
    }
    const payload = dupBytes(alloc, raw[decoded.payload_offset..]) orelse {
        return RawObjectResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom copying loose object payload"));
    };
    return RawObjectResult.ok(ObjectDetached.init(id, decoded.kind, payload));
}

pub fn findObjectHeader(repo: *const Repository, id: ObjectId) -> HeaderResult {
    for (entry of repo.mem_objects.slice()) {
        if (entry.id.eql(id)) {
            return HeaderResult.ok(ObjectHeader.init(entry.kind, @as(u64, entry.data.len)));
        }
    }
    const res = findObjectDetached(repo, id);
    if (res.err.isErr()) return HeaderResult.fail(res.err);
    let obj = res.obj orelse return HeaderResult.notFound();
    const hdr = obj.header();
    obj.deinit(repo.allocator);
    return HeaderResult.ok(hdr);
}

pub fn hasObjectInRepo(repo: *const Repository, id: ObjectId) -> bool {
    for (entry of repo.mem_objects.slice()) {
        if (entry.id.eql(id)) return true;
    }
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const obj_path = looseObjectPath(repo.allocator, common, id) orelse return false;
    defer { unsafe { repo.allocator.free(obj_path); } }
    return fsExists(obj_path);
}

/// Write a Git object into the repository (both in-memory cache and loose `.git/objects/` on disk if git_dir exists).
pub fn writeObjectToRepo(
    repo: *Repository,
    kind: ObjectKind,
    payload: []const u8,
) -> ObjectCoreIdRes1 {
    const alloc = repo.allocator;
    const oid = computeObjectIdForBytes(repo.config.object_hash, kind, payload);

    // Store in mem_objects if not already present
    let already_in_mem = false;
    for (entry of repo.mem_objects.slice()) {
        if (entry.id.eql(oid)) {
            already_in_mem = true;
            break;
        }
    }
    if (!already_in_mem) {
        const copy = dupBytes(alloc, payload) orelse {
            return .{ id: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom copying object payload") };
        };
        if (!repo.mem_objects.append(alloc, MemObjectEntry{ id: oid, kind: kind, data: copy })) {
            freeBytes(alloc, copy);
            return .{ id: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom appending object") };
        }
    }

    // Also persist to loose object store on disk if `<common_dir>/objects` exists
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    if (objs_dir := gixJoinPath(alloc, common, "objects")) {
        defer { unsafe { alloc.free(objs_dir); } }
        if (fsIsDirectory(objs_dir)) {
            let hex_buf: [64]u8 = undefined;
            const hex = oid.toHexInto(&hex_buf);
            if (fanout_dir := gixJoinPath(alloc, objs_dir, hex[0..2])) {
                defer { unsafe { alloc.free(fanout_dir); } }
                if (!fsIsDirectory(fanout_dir)) {
                    fsMkdir(fanout_dir) catch {};
                }
                if (obj_file := gixJoinPath(alloc, fanout_dir, hex[2..])) {
                    defer { unsafe { alloc.free(obj_file); } }
                    if (!fsExists(obj_file)) {
                        if (raw_loose := encodeLooseObjectBytes(alloc, kind, payload)) {
                            defer { unsafe { alloc.free(raw_loose); } }
                            if (compressed := compressZlib(alloc, raw_loose) catch null) {
                                defer { unsafe { alloc.free(compressed); } }
                                fsWriteFileSync(obj_file, compressed) catch {};
                            }
                        }
                    }
                }
            }
        }
    }

    return .{ id: oid, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Tag Object Parsing (mirroring `src/object/tag.rs`)
// ---------------------------------------------------------------------------

pub struct ParsedTag {
    pub target_id: ObjectId,
    pub target_kind: ObjectKind,
    pub name: []const u8,
    pub tagger: ActorSignature?,
    pub message: []const u8,
    pub pgp_signature: ([]const u8)?,
}

pub fn parseTagData(data: []const u8) -> ParsedTag? {
    let target_id: ObjectId? = null;
    let target_kind: ObjectKind? = null;
    let tag_name: []const u8 = "";
    let tagger: ActorSignature? = null;

    let pos: usize = 0;
    let msg_start: usize = data.len;

    while (pos < data.len) {
        let line_end = pos;
        while (line_end < data.len and data[line_end] != '\n') {
            line_end += 1;
        }
        const line = data[pos..line_end];
        pos = if (line_end < data.len) line_end + 1 else data.len;

        if (line.len == 0) {
            msg_start = pos;
            break;
        }
        if (startsWith(line, "object ")) {
            const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[7..]));
            if (decoded.ok) target_id = decoded.value;
        } else if (startsWith(line, "type ")) {
            target_kind = ObjectKind.fromBytes(trimAsciiWhitespace(line[5..]));
        } else if (startsWith(line, "tag ")) {
            tag_name = line[4..];
        } else if (startsWith(line, "tagger ")) {
            tagger = ActorSignature.parse(line[7..]);
        }
    }

    const tid = target_id orelse return null;
    const tkind = target_kind orelse return null;
    const full_msg = if (msg_start <= data.len) data[msg_start..] else "";

    // Split optional PGP/SSH signature block
    let message = full_msg;
    let sig: ([]const u8)? = null;
    if (sig_idx := std.mem.indexOf(u8, full_msg, "-----BEGIN PGP SIGNATURE-----")) {
        message = full_msg[0..sig_idx];
        sig = full_msg[sig_idx..];
    } else if (ssh_idx := std.mem.indexOf(u8, full_msg, "-----BEGIN SSH SIGNATURE-----")) {
        message = full_msg[0..ssh_idx];
        sig = full_msg[ssh_idx..];
    }

    return ParsedTag{
        target_id: tid,
        target_kind: tkind,
        name: tag_name,
        tagger: tagger,
        message: message,
        pgp_signature: sig,
    };
}

pub fn encodeTagBytes(
    allocator: std.mem.Allocator,
    target_id: ObjectId,
    target_kind: ObjectKind,
    tag_name: []const u8,
    tagger: ActorSignature?,
    message: []const u8,
) -> ([]u8)? {
    let buf = ByteBuf.empty();
    let hex_buf: [64]u8 = undefined;
    const hex = target_id.toHexInto(&hex_buf);

    if (!buf.appendSlice(allocator, "object ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, hex)) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, "\ntype ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, target_kind.asStr())) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, "\ntag ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, tag_name)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }

    if (tg := tagger) {
        if (formatted := tg.format(allocator)) {
            defer { unsafe { allocator.free(formatted); } }
            if (!buf.appendSlice(allocator, "tagger ")) { buf.deinit(allocator); return null; }
            if (!buf.appendSlice(allocator, formatted)) { buf.deinit(allocator); return null; }
            if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
        }
    }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, message)) { buf.deinit(allocator); return null; }

    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// High-Level Object, Blob, Tag Wrappers (mirroring src/object/{mod,blob,tag,peel}.rs)
// ---------------------------------------------------------------------------

pub struct Blob {
    pub id: ObjectId,
    pub data: []u8,
    pub repo: *const Repository,

    pub static fn init(id: ObjectId, data: []u8, repo: *const Repository) -> Blob {
        return Blob{ id: id, data: data, repo: repo };
    }

    pub fn size() -> usize {
        return _.data.len;
    }

    pub fn isEmpty() -> bool {
        return _.data.len == 0;
    }

    /// Heuristic binary check matching Git's `buffer_is_binary` (NUL byte in first 8000 bytes).
    pub fn isBinary() -> bool {
        const check_len = if (_.data.len < 8000) _.data.len else 8000;
        return std.mem.indexOfScalar(u8, _.data[0..check_len], 0) != null;
    }

    pub fn lineCount() -> usize {
        if (_.data.len == 0) return 0;
        let count: usize = 0;
        for (b of _.data) {
            if (b == '\n') count += 1;
        }
        if (_.data[_.data.len - 1] != '\n') count += 1;
        return count;
    }

    pub fn lines(allocator: std.mem.Allocator) -> GixList<[]const u8> {
        let out = GixList<[]const u8>.empty();
        let pos: usize = 0;
        while (pos < _.data.len) {
            let end = pos;
            while (end < _.data.len and _.data[end] != '\n') {
                end += 1;
            }
            * = out.append(allocator, _.data[pos..end]);
            pos = if (end < _.data.len) end + 1 else _.data.len;
        }
        return out;
    }

    pub fn idHandle() -> Id {
        return Id.fromId(_.id, _.repo);
    }

    pub fn detach() -> ObjectDetached {
        return ObjectDetached.init(_.id, ObjectKind.Blob, _.data);
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.data);
        _.data = emptyU8Slice();
    }
}

pub struct Tag {
    pub id: ObjectId,
    pub data: []u8,
    pub repo: *const Repository,

    pub static fn init(id: ObjectId, data: []u8, repo: *const Repository) -> Tag {
        return Tag{ id: id, data: data, repo: repo };
    }

    pub fn decode() -> ParsedTag? {
        return parseTagData(_.data);
    }

    pub fn name() -> ([]const u8)? {
        const parsed = _.decode() orelse return null;
        return parsed.name;
    }

    pub fn targetId() -> ObjectId? {
        const parsed = _.decode() orelse return null;
        return parsed.target_id;
    }

    pub fn targetKind() -> ObjectKind? {
        const parsed = _.decode() orelse return null;
        return parsed.target_kind;
    }

    pub fn tagger() -> ActorSignature? {
        const parsed = _.decode() orelse return null;
        return parsed.tagger;
    }

    pub fn message() -> ([]const u8)? {
        const parsed = _.decode() orelse return null;
        return parsed.message;
    }

    pub fn pgpSignature() -> ([]const u8)? {
        const parsed = _.decode() orelse return null;
        return parsed.pgp_signature;
    }

    pub fn idHandle() -> Id {
        return Id.fromId(_.id, _.repo);
    }

    pub fn detach() -> ObjectDetached {
        return ObjectDetached.init(_.id, ObjectKind.Tag, _.data);
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.data);
        _.data = emptyU8Slice();
    }
}

pub struct ObjectResult {
    pub object: Object?,
    pub err: GixError,

    pub static fn ok(obj: Object) -> ObjectResult {
        return ObjectResult{ object: obj, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> ObjectResult {
        return ObjectResult{ object: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.object != null;
    }
}

/// Extract tree OID from raw commit bytes (`tree <hex>\n`).
pub fn extractCommitTreeId(commit_data: []const u8) -> ObjectId? {
    let pos: usize = 0;
    while (pos < commit_data.len) {
        let end = pos;
        while (end < commit_data.len and commit_data[end] != '\n') {
            end += 1;
        }
        const line = commit_data[pos..end];
        if (line.len == 0) break;
        if (startsWith(line, "tree ")) {
            const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[5..]));
            if (decoded.ok) return decoded.value;
        }
        pos = if (end < commit_data.len) end + 1 else commit_data.len;
    }
    return null;
}

/// A decoded Git object with a reference to its owning `Repository`.
pub struct Object {
    pub id: ObjectId,
    pub kind: ObjectKind,
    pub data: []u8,
    pub repo: *const Repository,

    pub static fn init(id: ObjectId, kind: ObjectKind, data: []u8, repo: *const Repository) -> Object {
        return Object{ id: id, kind: kind, data: data, repo: repo };
    }

    pub static fn fromDetached(det: ObjectDetached, repo: *const Repository) -> Object {
        return Object{ id: det.id, kind: det.kind, data: det.data, repo: repo };
    }

    pub fn size() -> usize {
        return _.data.len;
    }

    pub fn header() -> ObjectHeader {
        return ObjectHeader.init(_.kind, @as(u64, _.data.len));
    }

    pub fn idHandle() -> Id {
        return Id.fromId(_.id, _.repo);
    }

    pub fn shortId() -> Prefix {
        return _.idHandle().shorten();
    }

    pub fn detach() -> ObjectDetached {
        return ObjectDetached.init(_.id, _.kind, _.data);
    }

    pub fn tryIntoBlob() -> Blob? {
        if (_.kind != ObjectKind.Blob) return null;
        return Blob.init(_.id, _.data, _.repo);
    }

    pub fn tryIntoTag() -> Tag? {
        if (_.kind != ObjectKind.Tag) return null;
        return Tag.init(_.id, _.data, _.repo);
    }

    /// Peel annotated tags repeatedly until reaching a non-tag object (max depth 64).
    pub fn peelTagsToEnd() -> ObjectResult {
        let cur_id = _.id;
        let cur_kind = _.kind;
        let cur_data = dupBytes(_.repo.allocator, _.data) orelse {
            return ObjectResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom"));
        };

        let hops: usize = 0;
        while (cur_kind == ObjectKind.Tag and hops < 64) : (hops += 1) {
            const parsed = parseTagData(cur_data) orelse {
                freeBytes(_.repo.allocator, cur_data);
                return ObjectResult.fail(GixError.make(GixErrorKind.InvalidObject, "invalid tag object during peel"));
            };
            freeBytes(_.repo.allocator, cur_data);
            const next_res = findObjectDetached(_.repo, parsed.target_id);
            if (next_res.err.isErr()) return ObjectResult.fail(next_res.err);
            const next_obj = next_res.obj orelse {
                return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "tag target object not found"));
            };
            cur_id = next_obj.id;
            cur_kind = next_obj.kind;
            cur_data = next_obj.data;
        }
        if (cur_kind == ObjectKind.Tag) {
            freeBytes(_.repo.allocator, cur_data);
            return ObjectResult.fail(GixError.make(GixErrorKind.CycleDetected, "tag peel depth limit exceeded"));
        }
        return ObjectResult.ok(Object.init(cur_id, cur_kind, cur_data, _.repo));
    }

    /// Peel this object to a specific `ObjectKind` (peels tags -> commit -> tree as needed).
    pub fn peelToKind(target_kind: ObjectKind) -> ObjectResult {
        if (_.kind == target_kind) {
            const copy = dupBytes(_.repo.allocator, _.data) orelse {
                return ObjectResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom"));
            };
            return ObjectResult.ok(Object.init(_.id, _.kind, copy, _.repo));
        }

        const peeled_res = if (_.kind == ObjectKind.Tag) _.peelTagsToEnd() else blk: {
            const copy = dupBytes(_.repo.allocator, _.data) orelse {
                break :blk ObjectResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom"));
            };
            break :blk ObjectResult.ok(Object.init(_.id, _.kind, copy, _.repo));
        };
        if (peeled_res.err.isErr()) return peeled_res;
        let cur = peeled_res.object orelse return ObjectResult.fail(GixError.make(GixErrorKind.PeelError, "peel failed"));

        if (cur.kind == target_kind) return ObjectResult.ok(cur);

        // Commit -> Tree peeling
        if (cur.kind == ObjectKind.Commit and target_kind == ObjectKind.Tree) {
            const tree_oid = extractCommitTreeId(cur.data) orelse {
                cur.deinit();
                return ObjectResult.fail(GixError.make(GixErrorKind.InvalidObject, "commit missing tree header"));
            };
            cur.deinit();
            const tree_res = findObjectDetached(_.repo, tree_oid);
            if (tree_res.err.isErr()) return ObjectResult.fail(tree_res.err);
            const tree_det = tree_res.obj orelse {
                return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "commit tree object not found"));
            };
            return ObjectResult.ok(Object.fromDetached(tree_det, _.repo));
        }

        cur.deinit();
        return ObjectResult.fail(GixError.withDetail(
            GixErrorKind.ObjectKindMismatch,
            "cannot peel object to requested kind",
            target_kind.asStr(),
        ));
    }

    pub fn peelToId(target_kind: ObjectKind) -> ObjectCoreIdRes1 {
        const res = _.peelToKind(target_kind);
        if (res.err.isErr()) return .{ id: null, err: res.err };
        let obj = res.object orelse return .{ id: null, err: GixError.make(GixErrorKind.PeelError, "peel failed") };
        const oid = obj.id;
        obj.deinit();
        return .{ id: oid, err: GixError.ok() };
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.data);
        _.data = emptyU8Slice();
    }
}

// Named result structs for optional fields
pub struct ObjectCoreIdRes1 {
    pub id: ObjectId?,
    pub err: GixError,
}

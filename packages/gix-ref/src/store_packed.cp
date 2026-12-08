// Packed references store: header/record decode, binary search, sorted buffer, iterator, and transaction.
// 1:1 port of `gix-ref/src/store/packed/{mod,buffer,find,iter,transaction}.rs` and `decode/mod.rs`.

const std = @import("std");
import { Kind as HashKind, ObjectId, Ordering, compareBytes } from "gix-hash";
import { ObjectKind, TagRefIter, MemoryObjectStore } from "gix-object";
import {
    ByteBuf,
    RefList,
    SharedPermissions,
    LockFail,
    RefLockFile,
    RefLockMarker,
    appendSlice,
    readFileToBuf,
    deleteFileIfExists,
} from "./buf.cp";
import { CategoryKind, PartialNameRef } from "./name.cp";
import { FullName, FullNameRef } from "./fullname.cp";
import { Namespace } from "./namespace.cp";
import { Target } from "./target.cp";
import { Reference } from "./raw.cp";
import { hexHash, newline, untilLineEndWithoutSeparator } from "./parse.cp";

/// Standard header line written at the top of generated `packed-refs` files.
pub const PACKED_HEADER_LINE: []const u8 = "# pack-refs with: peeled fully-peeled sorted \n";

/// Peeling status reported in a `packed-refs` header.
pub enum PackedPeeled {
    Unspecified,
    Partial,
    Fully,
}

/// Information parsed from the `# pack-refs with: ...` header of a packed-refs file.
pub struct PackedHeader {
    pub peeled: PackedPeeled = PackedPeeled.Unspecified;
    pub sorted: bool = false;

    pub static fn default(): PackedHeader {
        return PackedHeader { peeled: PackedPeeled.Unspecified, sorted: false };
    }

    pub fn eql(other: PackedHeader): bool {
        return _.peeled == other.peeled && _.sorted == other.sorted;
    }
}

/// Error kind for packed-refs operations.
pub enum PackedErrorKind {
    None,
    InvalidHeader,
    MalformedRecord,
    InvalidRefName,
    NotFound,
    IoError,
    ObjectNotFound,
    TagDecodeError,
    LockError,
    SymbolicInPacked,
}

/// Detailed error from packed-refs operations.
pub struct PackedError {
    pub kind: PackedErrorKind = PackedErrorKind.None;
    pub message: []const u8 = "";
    pub line_number: usize = 0;

    pub static fn ok(): PackedError { return PackedError {}; }
    pub static fn make(kind: PackedErrorKind, msg: []const u8): PackedError {
        return PackedError { kind: kind, message: msg, line_number: 0 };
    }
    pub static fn atLine(kind: PackedErrorKind, msg: []const u8, line_num: usize): PackedError {
        return PackedError { kind: kind, message: msg, line_number: line_num };
    }

    pub fn isOk(): bool { return _.kind == PackedErrorKind.None; }
    pub fn isErr(): bool { return _.kind != PackedErrorKind.None; }
}

/// Parse a `packed-refs` header line, advancing `input` past the header line ending.
pub fn decodePackedHeader(input: *([]const u8)): PackedHeader? {
    const slice = input.*;
    if (!std.mem.startsWith(u8, slice, "# pack-refs with: ")) {
        return null;
    }
    let rest = slice[18..slice.len];
    const traits = untilLineEndWithoutSeparator(&rest) ?? return null;
    input.* = rest;

    let peeled = PackedPeeled.Unspecified;
    let sorted = false;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= traits.len) {
        if (i == traits.len || traits[i] == ' ') {
            const token = traits[start..i];
            if (std.mem.eql(u8, token, "fully-peeled")) {
                peeled = PackedPeeled.Fully;
            } else if (std.mem.eql(u8, token, "peeled")) {
                peeled = PackedPeeled.Partial;
            } else if (std.mem.eql(u8, token, "sorted")) {
                sorted = true;
            }
            start = i + 1;
        }
        i += 1;
    }
    return PackedHeader { peeled: peeled, sorted: sorted };
}

/// A reference as parsed from a `packed-refs` buffer (`gix_ref::packed::Reference`).
pub struct PackedReference {
    pub name: FullNameRef = FullNameRef {},
    pub target_hex: []const u8 = "";
    pub object_hex: ([]const u8)? = null;

    pub fn target(): ObjectId {
        const res = ObjectId.fromHex(_.target_hex);
        if (!res.ok) @panic("BUG: PackedReference.target_hex validated on parse");
        return res.value;
    }

    pub fn object(): ObjectId {
        if (hex := _.object_hex) {
            const res = ObjectId.fromHex(hex);
            if (!res.ok) @panic("BUG: PackedReference.object_hex validated on parse");
            return res.value;
        }
        return _.target();
    }

    pub fn toReference(): Reference {
        let peeled_id: ObjectId? = null;
        if (hex := _.object_hex) {
            const res = ObjectId.fromHex(hex);
            if (res.ok) peeled_id = res.value;
        }
        return Reference {
            name: _.name.toOwned(),
            target: Target.object(_.target()),
            peeled: peeled_id,
        };
    }

    pub fn toReferenceWithBuffer(name_buf: *ByteBuf): Reference {
        let peeled_id: ObjectId? = null;
        if (hex := _.object_hex) {
            const res = ObjectId.fromHex(hex);
            if (res.ok) peeled_id = res.value;
        }
        return Reference {
            name: _.name.toOwnedWithBuffer(name_buf),
            target: Target.object(_.target()),
            peeled: peeled_id,
        };
    }

    pub fn eql(other: PackedReference): bool {
        if (!_.name.eql(other.name)) return false;
        if (!std.mem.eql(u8, _.target_hex, other.target_hex)) return false;
        if (o1 := _.object_hex) {
            if (o2 := other.object_hex) return std.mem.eql(u8, o1, o2);
            return false;
        }
        return other.object_hex == null;
    }
}

/// Result of parsing or finding a `PackedReference`.
pub struct PackedReferenceResult {
    pub ok: bool = false;
    pub value: PackedReference = PackedReference {},
    pub err: PackedError = PackedError {},

    pub static fn success(v: PackedReference): PackedReferenceResult {
        return PackedReferenceResult { ok: true, value: v, err: PackedError.ok() };
    }

    pub static fn failure(e: PackedError): PackedReferenceResult {
        return PackedReferenceResult { ok: false, value: PackedReference {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

/// Result of `PackedIter.nextWithRecord()`.
pub struct PackedRecordItem {
    pub ok: bool = false;
    pub reference: PackedReference = PackedReference {},
    pub raw_record: []const u8 = "",
    pub err: PackedError = PackedError {},
}

/// Parse one packed reference entry and its optional peeled `^<hex>` line.
pub fn decodePackedReference(input: *([]const u8), object_hash: HashKind): PackedReferenceResult {
    const target = hexHash(input, object_hash) ?? return PackedReferenceResult.failure(
        PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference: invalid hex hash"),
    );
    if (!std.mem.startsWith(u8, input.*, " ")) {
        return PackedReferenceResult.failure(
            PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference: missing space"),
        );
    }
    input.* = input.*[1..input.*.len];

    const raw_name = untilLineEndWithoutSeparator(input) ?? return PackedReferenceResult.failure(
        PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference: missing newline"),
    );
    const name_res = FullNameRef.tryFrom(raw_name);
    if (!name_res.ok) {
        return PackedReferenceResult.failure(
            PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference: invalid ref name"),
        );
    }

    let peeled_obj: ([]const u8)? = null;
    if (std.mem.startsWith(u8, input.*, "^")) {
        input.* = input.*[1..input.*.len];
        const obj_hex = hexHash(input, object_hash) ?? return PackedReferenceResult.failure(
            PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference: invalid peeled hash"),
        );
        if (newline(input) == null) {
            return PackedReferenceResult.failure(
                PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference: missing peeled newline"),
            );
        }
        peeled_obj = obj_hex;
    }

    return PackedReferenceResult.success(PackedReference {
        name: name_res.value,
        target_hex: target,
        object_hex: peeled_obj,
    });
}

/// Extract the name bytes from a packed-refs record start without full validation.
pub fn nameAtRecordStart(input: []const u8, object_hash: HashKind): ([]const u8)? {
    const hex_len = object_hash.lenInHex();
    if (input.len <= hex_len || input[hex_len] != ' ') {
        return null;
    }
    const after = input[hex_len + 1..input.len];
    let end: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < after.len) {
        if (after[i] == '\r' || after[i] == '\n') {
            end = i;
            found = true;
            break;
        }
        i += 1;
    }
    if (!found || end == 0) return null;
    if (after[end] == '\r' && (end + 1 >= after.len || after[end + 1] != '\n')) {
        return null;
    }
    return after[0..end];
}

/// Return the byte offset of the packed-refs record containing `offset`.
pub fn recordStartAtOffset(input: []const u8, offset: usize): usize {
    const clamped = if (offset > input.len) input.len else offset;
    const pos = std.mem.lastIndexOfScalar(u8, input[0..clamped], '\n') ?? return 0;
    const candidate = pos + 1;
    if (candidate >= input.len) return 0;
    if (input[candidate] == '^') {
        if (prev_nl := std.mem.lastIndexOfScalar(u8, input[0..pos], '\n')) {
            return prev_nl + 1;
        }
        return 0;
    }
    return candidate;
}

/// Return the slice starting at the packed-refs record containing `offset`.
pub fn recordAtOffset(input: []const u8, offset: usize): []const u8 {
    return input[recordStartAtOffset(input, offset)..input.len];
}

/// Transform a `FullNameRef` for lookup in `packed-refs`.
pub fn transformFullNameForLookup(name: FullNameRef): FullNameRef? {
    const cs = name.categoryAndShortName() ?? return name;
    return switch (cs.category.kind) {
        CategoryKind.MainRef, CategoryKind.LinkedRef => FullNameRef.newUnchecked(cs.short_name),
        CategoryKind.Tag,
        CategoryKind.RemoteBranch,
        CategoryKind.LocalBranch,
        CategoryKind.Bisect,
        CategoryKind.Rewritten,
        CategoryKind.Note => name,
        CategoryKind.MainPseudoRef,
        CategoryKind.PseudoRef,
        CategoryKind.LinkedPseudoRef,
        CategoryKind.WorktreePrivate => null,
    };
}

/// Result of binary searching a `PackedBuffer`.
pub struct BinarySearchResult {
    pub found: bool = false;
    pub offset: usize = 0;
    pub parse_failure: bool = false;
}

/// Iterator over references in a `packed-refs` buffer (`gix_ref::packed::Iter`).
pub struct PackedIter {
    pub cursor: []const u8 = "",
    pub object_hash: HashKind = HashKind.Sha1;
    pub current_line: usize = 1;
    pub prefix: ([]const u8)? = null;

    pub static fn init(packed_bytes: []const u8, object_hash: HashKind): PackedIterResult {
        return PackedIter.initWithPrefix(packed_bytes, object_hash, null);
    }

    pub static fn initWithPrefix(
        packed_bytes: []const u8,
        object_hash: HashKind,
        prefix: ([]const u8)?,
    ): PackedIterResult {
        if (packed_bytes.len == 0) {
            return PackedIterResult.success(PackedIter {
                cursor: packed_bytes,
                object_hash: object_hash,
                current_line: 1,
                prefix: prefix,
            });
        }
        if (packed_bytes[0] == '#') {
            let input = packed_bytes;
            if (decodePackedHeader(&input) == null) {
                return PackedIterResult.failure(
                    PackedError.atLine(PackedErrorKind.InvalidHeader, "Invalid packed reference header", 1),
                );
            }
            return PackedIterResult.success(PackedIter {
                cursor: input,
                object_hash: object_hash,
                current_line: 2,
                prefix: prefix,
            });
        }
        return PackedIterResult.success(PackedIter {
            cursor: packed_bytes,
            object_hash: object_hash,
            current_line: 1,
            prefix: prefix,
        });
    }

    pub fn next(*_): PackedReferenceResult? {
        if (_.cursor.len == 0) return null;

        const start = _.cursor;
        const decoded = decodePackedReference(&_.cursor, _.object_hash);
        if (decoded.ok) {
            const ref_val = decoded.value;
            const extra: usize = if (ref_val.object_hex != null) 1 else 0;
            _.current_line += 1 + extra;
            if (pfx := _.prefix) {
                if (!std.mem.startsWith(u8, ref_val.name.asBstr(), pfx)) {
                    _.cursor = "";
                    return null;
                }
            }
            return PackedReferenceResult.success(ref_val);
        }

        _.cursor = start;
        const line_num = _.current_line;
        _.current_line += 1;
        if (nl := std.mem.indexOfScalar(u8, _.cursor, '\n')) {
            _.cursor = _.cursor[nl + 1.._.cursor.len];
        } else {
            _.cursor = "";
        }
        return PackedReferenceResult.failure(
            PackedError.atLine(PackedErrorKind.MalformedRecord, "Invalid packed reference", line_num),
        );
    }

    pub fn nextWithRecord(*_): PackedRecordItem? {
        const start = _.cursor;
        const item = _.next() ?? return null;
        if (!item.ok) {
            return PackedRecordItem {
                ok: false,
                reference: PackedReference {},
                raw_record: "",
                err: item.err,
            };
        }
        const consumed = start.len - _.cursor.len;
        return PackedRecordItem {
            ok: true,
            reference: item.value,
            raw_record: start[0..consumed],
            err: PackedError.ok(),
        };
    }

    pub fn peek(): PackedReferenceResult? {
        let copy = PackedIter {
            cursor: _.cursor,
            object_hash: _.object_hash,
            current_line: _.current_line,
            prefix: _.prefix,
        };
        return copy.next();
    }
}

/// Result of constructing a `PackedIter`.
pub struct PackedIterResult {
    pub ok: bool = false;
    pub value: PackedIter = PackedIter {},
    pub err: PackedError = PackedError {},

    pub static fn success(it: PackedIter): PackedIterResult {
        return PackedIterResult { ok: true, value: it, err: PackedError.ok() };
    }

    pub static fn failure(e: PackedError): PackedIterResult {
        return PackedIterResult { ok: false, value: PackedIter {}, err: e };
    }
}

/// Result of opening or constructing a `PackedBuffer`.
pub struct PackedBufferResult {
    pub ok: bool = false;
    pub value: PackedBuffer = PackedBuffer {},
    pub err: PackedError = PackedError {},

    pub static fn success(b: PackedBuffer): PackedBufferResult {
        return PackedBufferResult { ok: true, value: b, err: PackedError.ok() };
    }

    pub static fn failure(e: PackedError): PackedBufferResult {
        return PackedBufferResult { ok: false, value: PackedBuffer {}, err: e };
    }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

fn sortPackedEntries(entries: *RefList<PackedReference>) {
    if (entries.len <= 1) return;
    let i: usize = 1;
    while (i < entries.len) {
        let j = i;
        while (j > 0) {
            const a = entries.get(j - 1).?;
            const b = entries.get(j).?;
            if (compareBytes(a.name.asBstr(), b.name.asBstr()) == Ordering.Greater) {
                entries.set(j - 1, b);
                entries.set(j, a);
                j -= 1;
            } else {
                break;
            }
        }
        i += 1;
    }
}

/// A buffer containing a sorted `packed-refs` file (`gix_ref::packed::Buffer`).
pub struct PackedBuffer {
    pub data: ByteBuf = ByteBuf.new(),
    pub object_hash: HashKind = HashKind.Sha1;
    pub offset: usize = 0;
    pub path: ByteBuf = ByteBuf.new(),

    pub static fn open(path: []const u8, object_hash: HashKind): PackedBufferResult {
        let raw = ByteBuf.new();
        if (!readFileToBuf(path, &raw)) {
            raw.deinit();
            return PackedBufferResult.failure(
                PackedError.make(PackedErrorKind.IoError, "Could not open packed refs"),
            );
        }
        return PackedBuffer.fromOwnedBytes(raw, path, object_hash);
    }

    pub static fn fromBytes(bytes: []const u8, object_hash: HashKind): PackedBufferResult {
        return PackedBuffer.fromOwnedBytes(ByteBuf.fromSlice(bytes), "<memory>", object_hash);
    }

    pub static fn fromOwnedBytes(
        raw_data: ByteBuf,
        path_str: []const u8,
        object_hash: HashKind,
    ): PackedBufferResult {
        let data_buf = raw_data.clone();
        let offset: usize = 0;
        let is_sorted = false;

        const slice = data_buf.asSlice();
        if (slice.len > 0 && slice[0] == '#') {
            let cur = slice;
            const hdr_opt = decodePackedHeader(&cur);
            if (hdr_opt == null) {
                data_buf.deinit();
                return PackedBufferResult.failure(
                    PackedError.make(
                        PackedErrorKind.InvalidHeader,
                        "The header could not be parsed, even though first line started with '#'",
                    ),
                );
            }
            const hdr = hdr_opt.?;
            offset = slice.len - cur.len;
            is_sorted = hdr.sorted;
        }

        if (!is_sorted && offset < data_buf.len) {
            const iter_res = PackedIter.init(data_buf.asSlice()[offset..data_buf.len], object_hash);
            if (!iter_res.ok) {
                data_buf.deinit();
                return PackedBufferResult.failure(iter_res.err);
            }
            let it = iter_res.value;
            let entries = RefList<PackedReference>.new();
            defer entries.deinit();
            while (item := it.next()) {
                if (!item.ok) {
                    data_buf.deinit();
                    return PackedBufferResult.failure(item.err);
                }
                entries.push(item.value);
            }
            sortPackedEntries(&entries);
            let serialized = ByteBuf.new();
            let idx: usize = 0;
            while (idx < entries.len) {
                const e = entries.get(idx).?;
                appendSlice(&serialized, e.target_hex);
                serialized.push(' ');
                appendSlice(&serialized, e.name.asBstr());
                serialized.push('\n');
                if (obj := e.object_hex) {
                    serialized.push('^');
                    appendSlice(&serialized, obj);
                    serialized.push('\n');
                }
                idx += 1;
            }
            data_buf.deinit();
            data_buf = serialized;
            offset = 0;
        }

        return PackedBufferResult.success(PackedBuffer {
            data: data_buf,
            object_hash: object_hash,
            offset: offset,
            path: ByteBuf.fromSlice(path_str),
        });
    }

    pub fn deinit(*_) {
        _.data.deinit();
        _.path.deinit();
    }

    pub fn asBytes(): []const u8 {
        const s = _.data.asSlice();
        if (_.offset >= s.len) return "";
        return s[_.offset..s.len];
    }

    pub fn pathStr(): []const u8 { return _.path.asSlice(); }

    pub fn binarySearchBy(full_name: []const u8): BinarySearchResult {
        const a = _.asBytes();
        if (a.len == 0) {
            return BinarySearchResult { found: false, offset: 0, parse_failure: false };
        }
        let lo: usize = 0;
        let hi: usize = a.len;
        let encountered_parse_failure = false;

        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const line = recordAtOffset(a, mid);
            const rec_name_opt = nameAtRecordStart(line, _.object_hash);
            let rec_name: []const u8 = "";
            if (rn := rec_name_opt) {
                rec_name = rn;
            } else {
                encountered_parse_failure = true;
            }
            const ord = compareBytes(rec_name, full_name);
            if (ord == Ordering.Equal) {
                return BinarySearchResult {
                    found: true,
                    offset: recordStartAtOffset(a, mid),
                    parse_failure: false,
                };
            } else if (ord == Ordering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return BinarySearchResult {
            found: false,
            offset: recordStartAtOffset(a, lo),
            parse_failure: encountered_parse_failure,
        };
    }

    pub fn tryFindFullName(name: FullNameRef): PackedReferenceResult? {
        const search = _.binarySearchBy(name.asBstr());
        if (search.found) {
            let slice = _.asBytes()[search.offset.._.asBytes().len];
            return decodePackedReference(&slice, _.object_hash);
        }
        if (search.parse_failure) {
            return PackedReferenceResult.failure(
                PackedError.make(PackedErrorKind.MalformedRecord, "Malformed packed reference record"),
            );
        }
        return null;
    }

    pub fn tryFind(name_bytes: []const u8): PackedReferenceResult? {
        const partial_res = PartialNameRef.tryFrom(name_bytes);
        if (!partial_res.ok) {
            return PackedReferenceResult.failure(
                PackedError.make(PackedErrorKind.InvalidRefName, "The ref name or path is not a valid ref name"),
            );
        }
        const partial = partial_res.value;
        let buf = ByteBuf.new();
        defer buf.deinit();

        const inbetweens: [4][]const u8 = [ "", "tags", "heads", "remotes" ];
        for (inb of inbetweens) {
            let full_name = FullNameRef {};
            let was_absolute = false;
            if (partial.looksLikeFullName(false)) {
                const candidate = FullNameRef.newUnchecked(partial.asBstr());
                const transformed = transformFullNameForLookup(candidate) ?? return null;
                full_name = transformed;
                was_absolute = true;
            } else {
                const constructed = partial.constructFullNameBytes(inb, &buf, false);
                full_name = FullNameRef.newUnchecked(constructed);
            }

            if (found := _.tryFindFullName(full_name)) {
                return found;
            }
            if (was_absolute) return null;
        }
        return null;
    }

    pub fn find(name_bytes: []const u8): PackedReferenceResult {
        if (res := _.tryFind(name_bytes)) {
            return res;
        }
        return PackedReferenceResult.failure(
            PackedError.make(PackedErrorKind.NotFound, "Packed reference not found"),
        );
    }

    pub fn iter(): PackedIterResult {
        return PackedIter.init(_.asBytes(), _.object_hash);
    }

    pub fn iterPrefixed(prefix: []const u8): PackedIterResult {
        const search = _.binarySearchBy(prefix);
        const start = search.offset;
        const body = _.asBytes();
        const slice = if (start <= body.len) body[start..body.len] else "";
        return PackedIter.initWithPrefix(slice, _.object_hash, prefix);
    }
}

/// Write a packed reference entry using LF line endings.
pub fn writePackedRefBytes(out: *ByteBuf, pref: PackedReference, raw_record: []const u8) {
    if (std.mem.indexOfScalar(u8, raw_record, '\r') == null && raw_record.len > 0) {
        appendSlice(out, raw_record);
        return;
    }
    appendSlice(out, pref.target_hex);
    out.push(' ');
    appendSlice(out, pref.name.asBstr());
    out.push('\n');
    if (obj := pref.object_hex) {
        out.push('^');
        appendSlice(out, obj);
        out.push('\n');
    }
}

/// An edit prepared for a `PackedTransaction`.
pub struct PackedEdit {
    pub name: FullName = FullName {},
    pub is_delete: bool = false;
    pub target_oid: ObjectId = ObjectId.nullSha1(),
    pub peeled: ObjectId? = null;

    pub static fn update(name: FullName, oid_in: ObjectId, peeled: ObjectId?): PackedEdit {
        return PackedEdit { name: name, is_delete: false, target_oid: oid_in, peeled: peeled };
    }

    pub static fn delete(name: FullName): PackedEdit {
        return PackedEdit { name: name, is_delete: true, target_oid: ObjectId.nullSha1(), peeled: null };
    }

    pub fn deinit(*_) { _.name.deinit(); }

    pub fn clone(): PackedEdit {
        return PackedEdit {
            name: _.name.clone(),
            is_delete: _.is_delete,
            target_oid: _.target_oid,
            peeled: _.peeled,
        };
    }
}

fn sortPackedEdits(edits: *RefList<PackedEdit>) {
    if (edits.len <= 1) return;
    let i: usize = 1;
    while (i < edits.len) {
        let j = i;
        while (j > 0) {
            const a = edits.get(j - 1).?;
            const b = edits.get(j).?;
            if (compareBytes(a.name.asBstr(), b.name.asBstr()) == Ordering.Greater) {
                edits.set(j - 1, b);
                edits.set(j, a);
                j -= 1;
            } else {
                break;
            }
        }
        i += 1;
    }
}

fn writePackedEditBytes(out: *ByteBuf, edit: PackedEdit, lines_written: *usize) {
    if (edit.is_delete) return;
    out.writeOidHex(edit.target_oid);
    out.push(' ');
    appendSlice(out, edit.name.asBstr());
    out.push('\n');
    if (peeled := edit.peeled) {
        out.push('^');
        out.writeOidHex(peeled);
        out.push('\n');
    }
    lines_written.* += 1;
}

/// Peel an `ObjectId` through any chain of annotated tags in `objects`.
pub fn peelTagChainInMemoryStore(
    oid_in: ObjectId,
    objects: *MemoryObjectStore,
): ObjectId? {
    let next_id = oid_in;
    while (true) {
        const res = objects.find(next_id);
        if (!res.ok) return null;
        if (res.data.kind == ObjectKind.Tag) {
            let tag_iter = TagRefIter.fromBytes(res.data.data);
            const target_opt = tag_iter.targetId();
            const target_id = target_opt ?? return null;
            next_id = target_id;
        } else {
            if (next_id.eql(oid_in)) return null;
            return next_id;
        }
    }
}

/// A transaction for atomically editing a `packed-refs` file (`gix_ref::packed::Transaction`).
pub struct PackedTransaction {
    pub buffer: (*const PackedBuffer)? = null;
    pub edits: RefList<PackedEdit> = RefList<PackedEdit>.new(),
    pub prepared: bool = false;
    pub lock: RefLockFile? = null;
    pub closed_lock: RefLockMarker? = null;
    pub precompose_unicode: bool = false;
    pub namespace: Namespace? = null;

    pub static fn init(
        packed_refs_path: []const u8,
        buffer: (*const PackedBuffer)?,
        _lock_mode: LockFail,
        _shared_perms: SharedPermissions,
        precompose_unicode: bool,
        namespace: Namespace?,
    ): PackedTransactionResult {
        * = _lock_mode;
        * = _shared_perms;
        const lock_file = RefLockFile.acquireToUpdateResource(packed_refs_path, null) ?? {
            return PackedTransactionResult.failure(
                PackedError.make(PackedErrorKind.LockError, "Could not acquire packed-refs lock"),
            );
        };
        let ns_clone: Namespace? = null;
        if (ns := namespace) {
            ns_clone = ns.clone();
        }
        return PackedTransactionResult.success(PackedTransaction {
            buffer: buffer,
            edits: RefList<PackedEdit>.new(),
            prepared: false,
            lock: lock_file,
            closed_lock: null,
            precompose_unicode: precompose_unicode,
            namespace: ns_clone,
        });
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.edits.len) {
            if (e := _.edits.getPtr(i)) e.deinit();
            i += 1;
        }
        _.edits.deinit();
        if (_.lock != null) {
            _.lock.?.deinit();
            _.lock = null;
        }
        if (_.closed_lock != null) {
            _.closed_lock.?.deinit();
            _.closed_lock = null;
        }
        if (_.namespace != null) {
            _.namespace.?.deinit();
            _.namespace = null;
        }
    }

    pub fn prepare(*_, input_edits: []const PackedEdit, objects: (*MemoryObjectStore)?): PackedError {
        if (_.prepared) {
            @panic("BUG: cannot call PackedTransaction.prepare() more than once");
        }
        for (raw_edit of input_edits) {
            let edit = raw_edit.clone();
            if (ns := _.namespace) {
                const ns_name = ns.intoNamespacedName(edit.name.asRef());
                edit.name.deinit();
                edit.name = ns_name;
            }
            if (edit.is_delete) {
                if (buf := _.buffer) {
                    if (buf.tryFindFullName(edit.name.asRef()) == null) {
                        edit.deinit();
                        continue;
                    }
                } else {
                    edit.deinit();
                    continue;
                }
            } else if (edit.peeled == null) {
                if (objs := objects) {
                    edit.peeled = peelTagChainInMemoryStore(edit.target_oid, objs);
                }
            }
            _.edits.push(edit);
        }

        if (_.edits.len == 0) {
            if (lf := _.lock) {
                let mut_lf = lf;
                _.lock = null;
                _.closed_lock = mut_lf.close();
            }
        }
        _.prepared = true;
        return PackedError.ok();
    }

    pub fn commit(*_): PackedError {
        if (!_.prepared) {
            @panic("BUG: cannot call PackedTransaction.commit() before prepare()");
        }
        if (_.edits.len == 0) {
            return PackedError.ok();
        }
        let lock_file = _.lock ?? return PackedError.make(PackedErrorKind.LockError, "Missing packed-refs lock");
        _.lock = null;

        sortPackedEdits(&_.edits);

        let out = ByteBuf.new();
        defer out.deinit();
        appendSlice(&out, PACKED_HEADER_LINE);

        let has_iter = false;
        let packed_iter = PackedIter {};
        if (buf := _.buffer) {
            const it_res = buf.iter();
            if (!it_res.ok) {
                lock_file.deinit();
                return it_res.err;
            }
            packed_iter = it_res.value;
            has_iter = true;
        }

        let next_packed: PackedRecordItem? = if (has_iter) packed_iter.nextWithRecord() else null;
        let edit_idx: usize = 0;
        let lines_written: usize = 0;

        while (next_packed != null || edit_idx < _.edits.len) {
            if (np := next_packed) {
                if (!np.ok) {
                    lock_file.deinit();
                    return np.err;
                }
                if (edit_idx < _.edits.len) {
                    const edit = _.edits.get(edit_idx).?;
                    const ord = compareBytes(np.reference.name.asBstr(), edit.name.asBstr());
                    if (ord == Ordering.Less) {
                        writePackedRefBytes(&out, np.reference, np.raw_record);
                        lines_written += 1;
                        next_packed = packed_iter.nextWithRecord();
                    } else if (ord == Ordering.Greater) {
                        writePackedEditBytes(&out, edit, &lines_written);
                        edit_idx += 1;
                    } else {
                        writePackedEditBytes(&out, edit, &lines_written);
                        next_packed = packed_iter.nextWithRecord();
                        edit_idx += 1;
                    }
                } else {
                    writePackedRefBytes(&out, np.reference, np.raw_record);
                    lines_written += 1;
                    next_packed = packed_iter.nextWithRecord();
                }
            } else {
                const edit = _.edits.get(edit_idx).?;
                writePackedEditBytes(&out, edit, &lines_written);
                edit_idx += 1;
            }
        }

        if (lines_written == 0) {
            * = deleteFileIfExists(lock_file.resourcePath());
            lock_file.deinit();
            return PackedError.ok();
        }

        if (!lock_file.writeAll(out.asSlice())) {
            lock_file.deinit();
            return PackedError.make(PackedErrorKind.IoError, "Could not write packed-refs lock file");
        }
        if (!lock_file.commit()) {
            lock_file.deinit();
            return PackedError.make(PackedErrorKind.LockError, "Could not commit packed-refs lock file");
        }
        lock_file.deinit();
        return PackedError.ok();
    }
}

/// Result of initializing a `PackedTransaction`.
pub struct PackedTransactionResult {
    pub ok: bool = false;
    pub value: PackedTransaction = PackedTransaction {},
    pub err: PackedError = PackedError {},

    pub static fn success(tx: PackedTransaction): PackedTransactionResult {
        return PackedTransactionResult { ok: true, value: tx, err: PackedError.ok() };
    }

    pub static fn failure(e: PackedError): PackedTransactionResult {
        return PackedTransactionResult { ok: false, value: PackedTransaction {}, err: e };
    }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

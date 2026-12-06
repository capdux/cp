// cap/test/testPkgGixHash.cp — Comprehensive tests for gix-hash package
import { test, expect } from "cap:test";
import { Vec } from "cap:collections";
import {
    Kind,
    Ordering,
    HashErrorKind,
    Oid,
    ObjectId,
    Prefix,
    ChangeId,
    Hasher,
    hasher,
    HashProgress,
    HashWriter,
    bytes,
    SIZE_OF_SHA1_DIGEST,
    SIZE_OF_SHA256_DIGEST,
} from "gix-hash";

const std = @import("std");

test("gix-hash: Kind parsing, sizes, and empty Git objects", () => {
    expect(Kind.fromStr("sha1") == Kind.Sha1).toBe(true);
    expect(Kind.fromStr("SHA-256") == Kind.Sha256).toBe(true);
    expect(Kind.fromStr("md5") == null).toBe(true);
    expect(Kind.tryFromU8(1) == Kind.Sha1).toBe(true);
    expect(Kind.tryFromU8(2) == Kind.Sha256).toBe(true);
    expect(Kind.Sha1.lenInBytes() == SIZE_OF_SHA1_DIGEST).toBe(true);
    expect(Kind.Sha256.lenInBytes() == SIZE_OF_SHA256_DIGEST).toBe(true);

    const decoded = ObjectId.fromHex("e69de29bb2d1d6434b8b29ae775ad8c2e48c5391");
    expect(decoded.ok).toBe(true);
    expect(decoded.value.kind() == Kind.Sha1).toBe(true);
    expect(decoded.value.isEmptyBlob()).toBe(true);
    expect(decoded.value.isNull()).toBe(false);
    expect(decoded.value.eqStr("e69de29bb2d1d6434b8b29ae775ad8c2e48c5391")).toBe(true);
    expect(ObjectId.emptyTree(Kind.Sha1).isEmptyTree()).toBe(true);
    expect(ObjectId.nullSha1().isNull()).toBe(true);
});

test("gix-hash: Prefix truncation, hex, reverse-hex, and cmpObjectId", () => {
    const id = ObjectId.emptyBlob(Kind.Sha1);
    const pref_res = Prefix.new(id, 7);
    expect(pref_res.ok).toBe(true);
    expect(pref_res.value.hexLen() == 7).toBe(true);
    expect(pref_res.value.eqStr("e69de29")).toBe(true);
    expect(pref_res.value.cmpObjectId(id) == Ordering.Equal).toBe(true);

    // Too short prefix fails validation
    const short_res = Prefix.new(id, 3);
    expect(!short_res.ok && short_res.err_kind == HashErrorKind.PrefixTooShort).toBe(true);

    // Nonempty prefix allows length 3
    const p3 = Prefix.fromHexNonempty("e69");
    expect(p3.ok && p3.value.hexLen() == 3).toBe(true);
    expect(p3.value.cmpObjectId(id) == Ordering.Equal).toBe(true);
});

test("gix-hash: ChangeId reverse-hex roundtrip", () => {
    const id = ObjectId.emptyBlob(Kind.Sha1);
    const cid = ChangeId.fromObjectId(id);
    let rev_vec = cid.toReverseHex().toVec();
    defer rev_vec.deinit();
    expect(rev_vec.len == 40).toBe(true);
    // 'e' (14) -> 'l', '6' (6) -> 't'
    expect(rev_vec.asSlice()[0] == 'l' && rev_vec.asSlice()[1] == 't').toBe(true);

    const parsed = ChangeId.fromReverseHex(rev_vec.asSlice());
    expect(parsed.ok).toBe(true);
    expect(parsed.value.eql(cid)).toBe(true);
});

test("gix-hash: Hasher (SHA-1 & SHA-256), io.bytes, and HashWriter", () => {
    // Git empty blob: "blob 0\0" -> e69de29bb2d1d6434b8b29ae775ad8c2e48c5391
    let h1 = hasher(Kind.Sha1);
    h1.update("blob 0\x00");
    const empty_blob_computed = h1.tryFinalize();
    expect(empty_blob_computed.isEmptyBlob()).toBe(true);
    expect(empty_blob_computed.verify(ObjectId.emptyBlob(Kind.Sha1)) == HashErrorKind.None).toBe(true);

    // SHA-256 empty blob: "blob 0\0"
    let h2 = hasher(Kind.Sha256);
    h2.update("blob 0\x00");
    const empty_blob_256 = h2.tryFinalize();
    expect(empty_blob_256.isEmptyBlob()).toBe(true);

    // HashWriter passthrough
    let writer = HashWriter.new(Kind.Sha1);
    defer writer.deinit();
    * = writer.write("blob ");
    * = writer.write("0\x00");
    expect(writer.finalize().isEmptyBlob()).toBe(true);

    // io.bytes with progress
    let prog = HashProgress.new();
    const res = bytes("blob 0\x00extra", 7, Kind.Sha1, &prog);
    expect(res.ok && res.id.isEmptyBlob()).toBe(true);
    expect(prog.processed_bytes == 7).toBe(true);
});

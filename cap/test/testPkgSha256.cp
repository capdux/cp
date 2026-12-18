// cap/test/testPkgSha256.cp — Comprehensive tests for sha256 package
import { test, expect } from "cap:test";
import { writeFileSync, remove } from "cap:fs";
import { bytesEq } from "cap:bin";
import {
    DIGEST_BYTES_LEN,
    DIGEST_HEX_LEN,
    HexDigest,
    Sha256Calculator,
    SliceInput,
    digest,
    digestRaw,
    digestStack,
    digestBytes,
    digestChar,
    calc,
    tryDigest,
    tryDigestInto,
    digestFile,
    tryAsyncDigest,
    tryAsyncOpensslDigest,
    verifyDigest,
    tryVerifyFile,
} from "sha256";

test("sha256: standard string, empty, bytes, and Unicode char vectors", () => {
    expect(DIGEST_BYTES_LEN == 32).toBe(true);
    expect(DIGEST_HEX_LEN == 64).toBe(true);

    // Upstream doctest vector: "hello"
    const h_hello = digest("hello");
    expect(bytesEq(h_hello, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);

    // Empty string NIST vector
    const h_empty = digest("");
    expect(bytesEq(h_empty, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")).toBe(true);

    // digestBytes alias
    const h_bytes = digestBytes("hello");
    expect(bytesEq(h_bytes, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);

    // Upstream doctest vector: 'π' (U+03C0)
    const h_pi = digestChar(0x03C0) catch unreachable;
    expect(bytesEq(h_pi, "2617fcb92baa83a96341de050f07a3186657090881eae6b833f66a035600f35a")).toBe(true);

    // Stack zero-alloc digest + verifyDigest (case-insensitive)
    const st = digestStack("hello");
    expect(st.eqlSlice("2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);
    expect(verifyDigest("hello", "2CF24DBA5FB0A30E26E83B2AC5B9E29E1B161E5C1FA7425E73043362938B9824")).toBe(true);
    expect(verifyDigest("hello", "0000000000000000000000000000000000000000000000000000000000000000")).toBe(false);
});

test("sha256: streaming SliceInput + Sha256Calculator", () => {
    let reader = SliceInput.init("hello");
    let selector = Sha256Calculator.init();
    const h = calc(&reader, &selector) catch unreachable;
    expect(bytesEq(h, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);
    expect(reader.remaining() == 0).toBe(true);

    let calc2 = Sha256Calculator.init();
    calc2.update("hel");
    calc2.update("lo");
    const hd = calc2.finishHex();
    expect(hd.eqlSlice("2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);

    const raw = digestRaw("hello");
    const hd2 = HexDigest.fromRaw(raw);
    expect(hd.eql(hd2)).toBe(true);
});

test("sha256: tryDigest, digestFile, tryAsyncDigest, and error paths", () => {
    const tmp_path = "/tmp/cp_test_pkg_sha256_sample.txt";
    writeFileSync(tmp_path, "hello");
    defer remove(tmp_path);

    const d1 = tryDigest(tmp_path) catch unreachable;
    expect(bytesEq(d1, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);

    const d2 = digestFile(tmp_path) catch unreachable;
    expect(bytesEq(d2, d1)).toBe(true);

    const d3 = tryAsyncDigest(tmp_path) catch unreachable;
    expect(bytesEq(d3, d1)).toBe(true);

    const d4 = tryAsyncOpensslDigest(tmp_path) catch unreachable;
    expect(bytesEq(d4, d1)).toBe(true);

    let buf: [64]u8 = undefined;
    tryDigestInto(tmp_path, &buf) catch unreachable;
    expect(bytesEq(buf[0..64], d1)).toBe(true);

    const ok_verify = tryVerifyFile(tmp_path, d1) catch unreachable;
    expect(ok_verify).toBe(true);

    // Non-existent file returns error
    let missing_err = false;
    if (v := tryDigest("/tmp/cp_test_pkg_sha256_does_not_exist_99999.txt") catch null) {
        * = v;
    } else {
        missing_err = true;
    }
    expect(missing_err).toBe(true);

    // Directory returns error
    let dir_err = false;
    if (v := tryDigest("/tmp") catch null) {
        * = v;
    } else {
        dir_err = true;
    }
    expect(dir_err).toBe(true);
});

// cap/test/testPkgBlake2bSimd.cp — Comprehensive tests for blake2b-simd package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    OUTBYTES,
    KEYBYTES,
    SALTBYTES,
    PERSONALBYTES,
    BLOCKBYTES,
    Hash,
    Params,
    State,
    blake2b,
    degree,
    UpdatePair,
    updateMany,
    HashManyJob,
    hashMany,
    Blake2bpParams,
    Blake2bpState,
    blake2bp,
    paintTestInput,
    blake2b256,
    blake2b512,
    blake2bpReference,
    verifyBackendsMatch,
    verifyBlake2bpMatchesReference,
} from "blake2b-simd";

test("blake2b-simd: official BLAKE2b test vectors (empty, foo, keyed+personal)", () => {
    // Official BLAKE2b("") = 786a02f742015903c6c6fd852552d272912f4740e15847618a86e217f71f5419d25e1031afee585313896444934eb04b903a685b1448b755d56f701afe9be2ce
    const h_empty = blake2b("");
    const hex_empty = h_empty.toHex();
    expect(hex_empty.eqStr("786a02f742015903c6c6fd852552d272912f4740e15847618a86e217f71f5419d25e1031afee585313896444934eb04b903a685b1448b755d56f701afe9be2ce")).toBe(true);

    // Official BLAKE2b("foo") from blake2b_simd crate docs
    const h_foo = blake2b("foo");
    const hex_foo = h_foo.toHex();
    expect(hex_foo.eqStr("ca002330e69d3e6b84a46a56a6533fd79d51d97a3bb7cad6c2ff43b354185d6dc1e723fb3db4ae0737e120378424c714bb982d9dc5bbd7a0ab318240ddd18f8d")).toBe(true);

    // Keyed + personalized 16-byte BLAKE2b from crate docs
    let p = Params.init();
    * = p.hashLength(16);
    * = p.key("The Magic Words are Squeamish Ossifrage");
    * = p.personal("L. P. Waterhouse");
    let st = p.toState();
    * = st.update("foo");
    * = st.update("bar");
    * = st.update("baz");
    expect(st.count() == 9).toBe(true);
    const h_mac = st.finalize();
    const hex_mac = h_mac.toHex();
    expect(hex_mac.eqStr("ee8ff4e9be887297cf79348dc35dab56")).toBe(true);

    // Cross-backend agreement (Portable, SSE4.1, AVX2)
    expect(verifyBackendsMatch("foo")).toBe(true);
    expect(blake2b256("foo").len() == 32).toBe(true);
    expect(blake2b512("foo").eq(h_foo)).toBe(true);
});

test("blake2b-simd: incremental State idempotence and multi-block streaming", () => {
    let big: [512]u8 = [0; 512];
    paintTestInput(big[0..]);

    const expected = blake2b(big[0..]);
    let st = State.init();
    * = st.update(big[0..37]);
    * = st.update(big[37..200]);
    * = st.update(big[200..512]);
    expect(st.count() == 512).toBe(true);
    const h1 = st.finalize();
    const h2 = st.finalize();
    expect(h1.eq(expected)).toBe(true);
    expect(h2.eq(expected)).toBe(true);
    expect(verifyBackendsMatch(big[0..])).toBe(true);
});

test("blake2b-simd: many::hashMany and many::updateMany 4-way & 2-way parallel hashing", () => {
    const alloc = std.heap.page_allocator;
    expect(degree() == 4).toBe(true);

    let p = Params.init();
    * = p.hashLength(16);

    let jobs: [5]HashManyJob = [
        HashManyJob.init(&p, "foo"),
        HashManyJob.init(&p, "bar"),
        HashManyJob.init(&p, "baz"),
        HashManyJob.init(&p, "bing"),
        HashManyJob.init(&p, "longer input spanning more bytes than the others"),
    ];
    const ran = hashMany(alloc, jobs[0..]) catch unreachable;
    expect(ran == 5).toBe(true);

    expect(jobs[0].toHash().eq(p.hash("foo"))).toBe(true);
    expect(jobs[1].toHash().eq(p.hash("bar"))).toBe(true);
    expect(jobs[2].toHash().eq(p.hash("baz"))).toBe(true);
    expect(jobs[3].toHash().eq(p.hash("bing"))).toBe(true);
    expect(jobs[4].toHash().eq(p.hash("longer input spanning more bytes than the others"))).toBe(true);

    let s0 = State.init();
    let s1 = State.init();
    let s2 = State.init();
    let s3 = State.init();
    let pairs: [4]UpdatePair = [
        UpdatePair.init(&s0, "foo"),
        UpdatePair.init(&s1, "bar"),
        UpdatePair.init(&s2, "baz"),
        UpdatePair.init(&s3, "bing"),
    ];
    * = updateMany(alloc, pairs[0..]) catch unreachable;
    expect(s0.finalize().eq(blake2b("foo"))).toBe(true);
    expect(s1.finalize().eq(blake2b("bar"))).toBe(true);
    expect(s2.finalize().eq(blake2b("baz"))).toBe(true);
    expect(s3.finalize().eq(blake2b("bing"))).toBe(true);
});

test("blake2b-simd: BLAKE2bp official vectors and reference parity", () => {
    // Official BLAKE2bp("foo") from crate docs
    const h_foo = blake2bp("foo");
    const hex_foo = h_foo.toHex();
    expect(hex_foo.eqStr("8ca9ccee7946afcb686fe7556628b5ba1bf9a691da37ca58cd049354d99f37042c007427e5f219b9ab5063707ec6823872dee413ee014b4d02f2ebb6abb5f643")).toBe(true);

    // Official BLAKE2bp("foobar") incremental from crate docs
    let st = Blake2bpState.init();
    * = st.update("foo");
    * = st.update("bar");
    expect(st.count() == 6).toBe(true);
    const hex_foobar = st.finalize().toHex();
    expect(hex_foobar.eqStr("e654427b6ef02949471712263e59071abbb6aa94855674c1daeed6cfaf127c33dfa3205f7f7f71e4f0673d25fa82a368488911f446bccd323af3ab03f53e56e5")).toBe(true);

    // Official keyed BLAKE2bp 16-byte MAC from crate docs
    let p = Blake2bpParams.init();
    * = p.hashLength(16);
    * = p.key("The Magic Words are Squeamish Ossifrage");
    let mst = p.toState();
    * = mst.update("foo");
    * = mst.update("bar");
    * = mst.update("baz");
    expect(mst.count() == 9).toBe(true);
    const hex_mac = mst.finalize().toHex();
    expect(hex_mac.eqStr("e69c7d2c42a5ac14948772231c68c552")).toBe(true);

    // Large multi-stride parity with reference implementation
    let big: [1500]u8 = [0; 1500];
    paintTestInput(big[0..]);
    expect(verifyBlake2bpMatchesReference(big[0..], "", OUTBYTES)).toBe(true);
    expect(verifyBlake2bpMatchesReference(big[0..], "secret-key", 32)).toBe(true);
});

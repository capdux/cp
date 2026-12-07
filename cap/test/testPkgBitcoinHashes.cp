// Tests for bitcoin-hashes (crates.io/bitcoin_hashes@1.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    fixedTimeEq,
    Sha256Hash,
    Sha256Engine,
    Midstate,
    Sha256dHash,
    Sha256tHash,
    Sha256tEngine,
    TAG_BIP340_CHALLENGE,
    tapLeafHash,
    tapBranchHash,
    Sha512Hash,
    Sha512_256Hash,
    Sha384Hash,
    Sha3_256Hash,
    Sha1Hash,
    Ripemd160Hash,
    Hash160,
    HmacSha256,
    HmacSha256Engine,
    HmacSha512,
    HmacSha1,
    HmacRipemd160,
    HkdfSha256,
    HkdfSha512,
    SipHash24,
    SipHash24Engine,
    MuHash3072,
    computeMerkleRoot,
    computeMerkleRootWithMutationFlag,
    verifyMerkleProof,
    merkleParent,
    sha256Batch4,
    sha256dBatch4,
    sha256Batch8,
    merkleParentBatch4,
    sha512Batch2,
    sha512_256Batch2,
    Txid,
    Wtxid,
    BlockHash,
    TxMerkleNode,
    PubkeyHash,
    TapLeafHash,
    TapBranchHash,
    ShortTxidKey,
    bip158HashToRange,
    bip32MasterHash,
    bip324DeriveSessionKeys,
    HashAlg,
    DynamicDigest,
    MultiHasher,
    encodeCompactSize,
    decodeCompactSize,
    BitcoinMerkleTree,
    CompactTarget,
    Target256,
    BlockHeader,
    base58CheckEncode,
    base58CheckDecode,
    bech32CreateChecksum,
    bech32VerifyChecksum,
    BECH32_CONST,
    BECH32M_CONST,
    sha3_256Pure,
    keccak256,
    shake256,
    HmacDrbgSha256,
    rfc6979NonceForMessage,
    pbkdf2HmacSha256,
    pbkdf2HmacSha512,
} from "bitcoin-hashes";

test("bitcoin-hashes: SHA256, streaming engine, and Midstate match NIST vectors", () => {
    const h = Sha256Hash.hash("abc");
    const hex = h.toHex();
    expect(std.mem.eql(u8, &hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")).toBe(true);

    let eng = Sha256Engine.init();
    eng.input("a");
    eng.input("bc");
    expect(eng.nBytesHashed()).toBe(3);
    expect(eng.finalize().eql(h)).toBe(true);

    // Midstate continuity test: hash 64 bytes + "hello" via Midstate == one-shot
    let block64: [64]u8 = undefined;
    for (i of 0..64) block64[i] = @intCast(i);
    let eng1 = Sha256Engine.init();
    eng1.input(&block64);
    const ms = eng1.midstate();
    expect(ms.bytes_hashed).toBe(64);

    let eng2 = Sha256Engine.fromMidstate(ms);
    eng2.input("hello");
    const via_ms = eng2.finalize();

    eng1.input("hello");
    const direct = eng1.finalize();
    expect(via_ms.eql(direct)).toBe(true);
});

test("bitcoin-hashes: SHA256d reverse-byte Bitcoin display order & Merkle root", () => {
    const alloc = std.testing.allocator;
    // SHA256d("hello") forward vs Bitcoin reversed display order
    const d = Sha256dHash.hash("hello");
    const rev_hex = d.toHex();
    const parsed = try Sha256dHash.fromHex(&rev_hex);
    expect(parsed.eql(d)).toBe(true);
    expect(std.mem.eql(u8, &d.toForwardHex(), &rev_hex)).toBe(false);

    // Merkle root of 3 leaves: parent(parent(a, b), parent(c, c))
    const a = Sha256dHash.hash("tx0");
    const b = Sha256dHash.hash("tx1");
    const c = Sha256dHash.hash("tx2");
    const leaves: [3]Sha256dHash = [a, b, c];
    const root = (try computeMerkleRoot(alloc, &leaves)).?;

    const ab = merkleParent(a, b);
    const cc = merkleParent(c, c);
    const expected_root = merkleParent(ab, cc);
    expect(root.eql(expected_root)).toBe(true);

    // Merkle inclusion proof for leaf 0 (a): siblings [b, cc]
    const branch: [2]Sha256dHash = [b, cc];
    expect(verifyMerkleProof(a, 0, &branch, root)).toBe(true);
    expect(verifyMerkleProof(b, 0, &branch, root)).toBe(false);

    // Duplicate sibling mutation flag
    const dup_leaves: [2]Sha256dHash = [a, a];
    const res = try computeMerkleRootWithMutationFlag(alloc, &dup_leaves);
    expect(res.mutated).toBe(true);
});

test("bitcoin-hashes: BIP-340 tagged hashes (SHA256t) and Taproot leaf/branch", () => {
    // Verify tagged hash equals SHA256(SHA256(tag) || SHA256(tag) || msg)
    const tag = TAG_BIP340_CHALLENGE;
    const th = Sha256tHash.hashWithTag(tag, "bitcoin");

    const tag_h = Sha256Hash.hash(tag);
    let eng = Sha256Engine.init();
    eng.input(&tag_h.bytes);
    eng.input(&tag_h.bytes);
    eng.input("bitcoin");
    expect(std.mem.eql(u8, &th.bytes, &eng.finalize().bytes)).toBe(true);

    const l1 = tapLeafHash(0xc0, "script1");
    const l2 = tapLeafHash(0xc0, "script2");
    // TapBranch is commutative (sorted lexicographically)
    expect(tapBranchHash(l1, l2).eql(tapBranchHash(l2, l1))).toBe(true);
});

test("bitcoin-hashes: SHA512, SHA512/256, SHA384, SHA3-256, SHA1, RIPEMD160, HASH160", () => {
    // SHA-512("abc")
    const h512 = Sha512Hash.hash("abc");
    expect(std.mem.startsWith(u8, &h512.toHex(), "ddaf35a193617abacc417349ae204131")).toBe(true);

    // SHA-512/256("abc")
    const h512_256 = Sha512_256Hash.hash("abc");
    expect(std.mem.eql(u8, &h512_256.toHex(), "53048e2681941ef99b2e29b76b4c7dabe4c2d0c634fc6d46e0e2f13107e7af23")).toBe(true);

    // SHA-384("abc")
    const h384 = Sha384Hash.hash("abc");
    expect(std.mem.startsWith(u8, &h384.toHex(), "cb00753f45a35e8bb5a03d699ac65007")).toBe(true);

    // SHA3-256("abc")
    const h3 = Sha3_256Hash.hash("abc");
    expect(std.mem.eql(u8, &h3.toHex(), "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532")).toBe(true);

    // SHA-1("abc")
    const h1 = Sha1Hash.hash("abc");
    expect(std.mem.eql(u8, &h1.toHex(), "a9993e364706816aba3e25717850c26c9cd0d89d")).toBe(true);

    // RIPEMD-160("abc")
    const rmd = Ripemd160Hash.hash("abc");
    expect(std.mem.eql(u8, &rmd.toHex(), "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc")).toBe(true);

    // HASH160("") = b472a266d0bd89c13706a4132ccfb16f7c3b9fcb
    const h160 = Hash160.hash("");
    expect(std.mem.eql(u8, &h160.toHex(), "b472a266d0bd89c13706a4132ccfb16f7c3b9fcb")).toBe(true);
});

test("bitcoin-hashes: HMAC, HKDF, SipHash24, and MuHash3072", () => {
    // RFC 4231 Test Case 2: key="Jefe", data="what do ya want for nothing?"
    const mac = HmacSha256.compute("Jefe", "what do ya want for nothing?");
    expect(std.mem.eql(u8, &mac.toHex(), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843")).toBe(true);
    expect(mac.verify("Jefe", "what do ya want for nothing?")).toBe(true);

    let mac_eng = HmacSha256Engine.init("Jefe");
    mac_eng.input("what do ya ");
    mac_eng.input("want for nothing?");
    expect(mac_eng.finalize().eql(mac)).toBe(true);

    const mac512 = HmacSha512.compute("Jefe", "what do ya want for nothing?");
    expect(std.mem.startsWith(u8, &mac512.toHex(), "164b7a7bfcf819e2e395fbe73b56e0a3")).toBe(true);

    // HKDF-SHA256 deterministic derivation
    let okm1: [42]u8 = undefined;
    let okm2: [42]u8 = undefined;
    try HkdfSha256.derive("salt", "ikm", "info", &okm1);
    const kdf = HkdfSha256.init("salt", "ikm");
    try kdf.expand("info", &okm2);
    expect(fixedTimeEq(&okm1, &okm2)).toBe(true);

    // SipHash-2-4 official test vector (key 00..0f, 15 bytes 00..0e -> 0xa129ca6149be45e5)
    const sip_key: [16]u8 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15];
    const sip_msg: [15]u8 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14];
    let sip_eng = SipHash24Engine.withKeyBytes(sip_key);
    sip_eng.input(&sip_msg);
    expect(sip_eng.finalize().asU64()).toBe(0xa129ca6149be45e5);

    // MuHash3072: order-independent insert + remove cancellation
    let mu1 = MuHash3072.init();
    mu1.insert("utxo-1");
    mu1.insert("utxo-2");

    let mu2 = MuHash3072.init();
    mu2.insert("utxo-2");
    mu2.insert("utxo-3");
    mu2.insert("utxo-1");
    mu2.remove("utxo-3");

    expect(mu1.finalize().eql(mu2.finalize())).toBe(true);
});

test("bitcoin-hashes: SIMD 4-way/8-way SHA256, 2-way SHA512, and BitcoinMerkleTree", () => {
    const alloc = std.testing.allocator;
    const in4: [4][]const u8 = ["abc", "hello", "bitcoin", ""];
    const b4 = sha256Batch4(in4);
    for (i of 0..4) {
        expect(b4[i].eql(Sha256Hash.hash(in4[i]))).toBe(true);
    }

    const bd4 = sha256dBatch4(in4);
    for (i of 0..4) {
        expect(bd4[i].eql(Sha256dHash.hash(in4[i]))).toBe(true);
    }

    const in8: [8][]const u8 = ["0", "1", "2", "3", "4", "5", "6", "7"];
    const b8 = sha256Batch8(in8);
    for (i of 0..8) {
        expect(b8[i].eql(Sha256Hash.hash(in8[i]))).toBe(true);
    }

    const in2: [2][]const u8 = ["abc", "bitcoin"];
    const s512 = sha512Batch2(in2);
    expect(s512[0].eql(Sha512Hash.hash("abc"))).toBe(true);
    expect(s512[1].eql(Sha512Hash.hash("bitcoin"))).toBe(true);

    const s512_256 = sha512_256Batch2(in2);
    expect(s512_256[0].eql(Sha512_256Hash.hash("abc"))).toBe(true);
    expect(s512_256[1].eql(Sha512_256Hash.hash("bitcoin"))).toBe(true);

    // Build 9-leaf BitcoinMerkleTree (exercises both SIMD 4-way and scalar tail)
    let leaves: [9]Sha256dHash = undefined;
    for (i of 0..9) {
        const b: [1]u8 = [@intCast('a' + i)];
        leaves[i] = Sha256dHash.hash(&b);
    }
    let tree = try BitcoinMerkleTree.build(alloc, &leaves);
    defer tree.deinit();
    const root = tree.root().?;
    const expected_root = (try computeMerkleRoot(alloc, &leaves)).?;
    expect(root.eql(expected_root)).toBe(true);

    let proof = try tree.generateProof(alloc, 5);
    defer proof.deinit();
    expect(proof.verify(leaves[5], root)).toBe(true);
    expect(proof.verify(leaves[4], root)).toBe(false);
});

test("bitcoin-hashes: Bitcoin newtypes, BIP-152/158/32/324, PoW, Base58Check, Bech32, Keccak, DRBG, PBKDF2", () => {
    const alloc = std.testing.allocator;

    // Bitcoin newtypes + BIP-152 short txid + BIP-158 hashToRange
    const txid = Txid.hash("raw-tx");
    const wtxid = Wtxid.hash("raw-wtx");
    const bh = BlockHash.hash("header");
    const key = ShortTxidKey.fromHeaderAndNonce("header", 12345);
    const sid = key.shortId(wtxid);
    expect(sid.len).toBe(6);
    expect(bip158HashToRange(bh, "script", 1000) < 1000).toBe(true);
    expect(txid.isAllZeros()).toBe(false);

    // BIP-32 + BIP-324
    const master = bip32MasterHash("000102030405060708090a0b0c0d0e0f");
    expect(master.left.len).toBe(32);
    const secret: [32]u8 = Sha256Hash.hash("ecdh").bytes;
    const magic: [4]u8 = [0xf9, 0xbe, 0xb4, 0xd9];
    const sess = try bip324DeriveSessionKeys(magic, &secret);
    expect(!fixedTimeEq(&sess.initiator_l, &sess.responder_l)).toBe(true);

    // MultiHasher & CompactSize
    let mh = MultiHasher.init();
    mh.input("abc");
    const md = mh.finalize();
    expect(md.sha256.eql(Sha256Hash.hash("abc"))).toBe(true);
    expect(md.hash160.eql(Hash160.hash("abc"))).toBe(true);
    expect(DynamicDigest.verifyHex(HashAlg.Sha256, "abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")).toBe(true);

    let cs_buf: [9]u8 = undefined;
    const cs_enc = try encodeCompactSize(0x1234, &cs_buf);
    const cs_dec = try decodeCompactSize(cs_enc);
    expect(cs_dec.value).toBe(0x1234);

    // CompactTarget roundtrip & Regtest PoW mining
    const ct = CompactTarget.fromBits(0x1d00ffff);
    expect(CompactTarget.fromTarget(ct.toTarget()).bits).toBe(0x1d00ffff);
    let hdr = BlockHeader{
        .version = 1,
        .prev_blockhash = BlockHash.allZeros(),
        .merkle_root = TxMerkleNode.fromTxid(txid),
        .time = 1700000000,
        .bits = CompactTarget.fromBits(0x207fffff),
        .nonce = 0,
    };
    const mined = hdr.mineNonceRange(1000).?;
    expect(hdr.validatePow()).toBe(true);
    expect(mined.eql(hdr.blockHash())).toBe(true);

    // Base58Check & Bech32m checksum
    const b58 = try base58CheckEncode(alloc, "bitcoin");
    defer alloc.free(b58);
    const b58_dec = try base58CheckDecode(alloc, b58);
    defer alloc.free(b58_dec);
    expect(std.mem.eql(u8, b58_dec, "bitcoin")).toBe(true);

    const data5: [4]u8 = [1, 2, 3, 4];
    const ck = try bech32CreateChecksum(alloc, "bc", &data5, BECH32M_CONST);
    let full5: [10]u8 = undefined;
    @memcpy(full5[0..4], &data5);
    @memcpy(full5[4..10], &ck);
    expect(try bech32VerifyChecksum(alloc, "bc", &full5, BECH32M_CONST)).toBe(true);

    // Pure-CP Keccak-f[1600] SHA3-256 matches stdlib SHA3-256
    expect(sha3_256Pure("abc").eql(Sha3_256Hash.hash("abc"))).toBe(true);
    let xof: [48]u8 = undefined;
    shake256("abc", &xof);
    expect(xof.len).toBe(48);

    // RFC 6979 HMAC-DRBG determinism
    const k1 = rfc6979NonceForMessage(&secret, "tx-sighash");
    const k2 = rfc6979NonceForMessage(&secret, "tx-sighash");
    expect(fixedTimeEq(&k1, &k2)).toBe(true);

    // PBKDF2-HMAC-SHA256 RFC 6070 vector: password="password", salt="salt", c=1
    let dk: [32]u8 = undefined;
    try pbkdf2HmacSha256("password", "salt", 1, &dk);
    expect(dk[0]).toBe(0x12);
    expect(dk[1]).toBe(0x0f);
    expect(dk[2]).toBe(0xb6);
    expect(dk[3]).toBe(0xcf);
});

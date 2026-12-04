// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Version 3 (MD5) and Version 5 (SHA-1) name-based UUID generators
// mirroring Rust uuid/src/{md5.rs, sha1.rs, v3.rs, v5.rs}.

import { strEq } from "./error.cp";
import { Bytes, Uuid, NonNilUuid, Variant, Version, NAMESPACE_DNS, NAMESPACE_URL, NAMESPACE_OID, NAMESPACE_X500 } from "./uuid.cp";
import { Builder } from "./builder.cp";
import { parseStr } from "./parser.cp";
import { Hyphenated } from "./fmt.cp";

const FEATURE_V3: bool = true;
const FEATURE_V5: bool = true;
const FEATURE_MD5: bool = true;
const FEATURE_SHA1: bool = true;
const FEATURE_TEST: bool = true;

/// Left-rotates a 32-bit unsigned integer by `n` bits (`0 < n < 32`).
fn rotl32(x: u32, n: u5): u32 {
    const r: u5 = (32 - (n as u32)) as u5;
    return (x << n) | (x >> r);
}

/// Reads a little-endian `u32` from `block[offset..offset+4]`.
fn readU32Le(block: [64]u8, offset: usize): u32 {
    return (block[offset] as u32)
        | ((block[offset + 1] as u32) << 8)
        | ((block[offset + 2] as u32) << 16)
        | ((block[offset + 3] as u32) << 24);
}

/// Reads a big-endian `u32` from `block[offset..offset+4]`.
fn readU32Be(block: [64]u8, offset: usize): u32 {
    return ((block[offset] as u32) << 24)
        | ((block[offset + 1] as u32) << 16)
        | ((block[offset + 2] as u32) << 8)
        | (block[offset + 3] as u32);
}

/// RFC 1321 MD5 streaming hasher state for self-contained Version 3 UUID generation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Md5State {
    /// Four 32-bit digest registers `(A, B, C, D)`.
    pub h: [4]u32,
    /// Partial 64-byte input block buffer.
    pub buf: [64]u8,
    /// Number of valid bytes currently buffered in `buf` (`0..64`).
    pub buf_len: usize,
    /// Total message length in bytes.
    pub total_len: u64,

    /// Initializes a fresh RFC 1321 MD5 state.
    pub static fn init(): Md5State {
        let zero_buf: [64]u8 = undefined;
        let i: usize = 0;
        while (i < 64) {
            zero_buf[i] = 0;
            i += 1;
        }
        return Md5State {
            h: [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476],
            buf: zero_buf,
            buf_len: 0,
            total_len: 0,
        };
    }

    /// Compresses a single 64-byte block into the MD5 digest state.
    pub fn compress(*_, block: [64]u8) {
        const k_table: [64]u32 = [
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee,
            0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
            0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
            0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
            0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
            0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
            0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
            0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
            0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
            0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
            0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
            0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
            0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039,
            0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
            0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
        ];
        const s_table: [64]u5 = [
            7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
            5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
            4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
            6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
        ];

        let m: [16]u32 = undefined;
        let idx: usize = 0;
        while (idx < 16) {
            m[idx] = readU32Le(block, idx * 4);
            idx += 1;
        }

        let a: u32 = _.h[0];
        let b: u32 = _.h[1];
        let c: u32 = _.h[2];
        let d: u32 = _.h[3];

        let i: usize = 0;
        while (i < 64) {
            let f: u32 = 0;
            let g: usize = 0;
            if (i < 16) {
                f = (b & c) | ((~b) & d);
                g = i;
            } else if (i < 32) {
                f = (d & b) | ((~d) & c);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = b ^ c ^ d;
                g = (3 * i + 5) % 16;
            } else {
                f = c ^ (b | (~d));
                g = (7 * i) % 16;
            }

            const temp: u32 = d;
            d = c;
            c = b;
            b = b +% rotl32(a +% f +% k_table[i] +% m[g], s_table[i]);
            a = temp;
            i += 1;
        }

        _.h[0] = _.h[0] +% a;
        _.h[1] = _.h[1] +% b;
        _.h[2] = _.h[2] +% c;
        _.h[3] = _.h[3] +% d;
    }

    /// Feeds `data` into the MD5 hasher.
    pub fn update(*_, data: []const u8) {
        _.total_len = _.total_len +% (data.len as u64);
        let i: usize = 0;
        while (i < data.len) {
            _.buf[_.buf_len] = data[i];
            _.buf_len += 1;
            if (_.buf_len == 64) {
                _.compress(_.buf);
                _.buf_len = 0;
            }
            i += 1;
        }
    }

    /// Finalizes the MD5 digest and returns the 16-byte hash.
    pub fn finalize(*_): Bytes {
        const bit_len: u64 = _.total_len *% 8;
        _.buf[_.buf_len] = 0x80;
        _.buf_len += 1;

        if (_.buf_len > 56) {
            while (_.buf_len < 64) {
                _.buf[_.buf_len] = 0;
                _.buf_len += 1;
            }
            _.compress(_.buf);
            _.buf_len = 0;
        }

        while (_.buf_len < 56) {
            _.buf[_.buf_len] = 0;
            _.buf_len += 1;
        }

        _.buf[56] = (bit_len & 0xFF) as u8;
        _.buf[57] = ((bit_len >> 8) & 0xFF) as u8;
        _.buf[58] = ((bit_len >> 16) & 0xFF) as u8;
        _.buf[59] = ((bit_len >> 24) & 0xFF) as u8;
        _.buf[60] = ((bit_len >> 32) & 0xFF) as u8;
        _.buf[61] = ((bit_len >> 40) & 0xFF) as u8;
        _.buf[62] = ((bit_len >> 48) & 0xFF) as u8;
        _.buf[63] = ((bit_len >> 56) & 0xFF) as u8;
        _.compress(_.buf);

        let out: [16]u8 = undefined;
        let j: usize = 0;
        while (j < 4) {
            const w: u32 = _.h[j];
            out[j * 4] = (w & 0xFF) as u8;
            out[j * 4 + 1] = ((w >> 8) & 0xFF) as u8;
            out[j * 4 + 2] = ((w >> 16) & 0xFF) as u8;
            out[j * 4 + 3] = ((w >> 24) & 0xFF) as u8;
            j += 1;
        }
        return out;
    }
}

/// FIPS 180-4 SHA-1 streaming hasher state for self-contained Version 5 UUID generation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Sha1State {
    /// Five 32-bit digest registers `(H0, H1, H2, H3, H4)`.
    pub h: [5]u32,
    /// Partial 64-byte input block buffer.
    pub buf: [64]u8,
    /// Number of valid bytes currently buffered in `buf` (`0..64`).
    pub buf_len: usize,
    /// Total message length in bytes.
    pub total_len: u64,

    /// Initializes a fresh FIPS 180-4 SHA-1 state.
    pub static fn init(): Sha1State {
        let zero_buf: [64]u8 = undefined;
        let i: usize = 0;
        while (i < 64) {
            zero_buf[i] = 0;
            i += 1;
        }
        return Sha1State {
            h: [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0],
            buf: zero_buf,
            buf_len: 0,
            total_len: 0,
        };
    }

    /// Compresses a single 64-byte block into the SHA-1 digest state.
    pub fn compress(*_, block: [64]u8) {
        let w: [80]u32 = undefined;
        let i: usize = 0;
        while (i < 16) {
            w[i] = readU32Be(block, i * 4);
            i += 1;
        }
        while (i < 80) {
            w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
            i += 1;
        }

        let a: u32 = _.h[0];
        let b: u32 = _.h[1];
        let c: u32 = _.h[2];
        let d: u32 = _.h[3];
        let e: u32 = _.h[4];

        let r: usize = 0;
        while (r < 80) {
            let f: u32 = 0;
            let k: u32 = 0;
            if (r < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999;
            } else if (r < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (r < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }

            const temp: u32 = rotl32(a, 5) +% f +% e +% k +% w[r];
            e = d;
            d = c;
            c = rotl32(b, 30);
            b = a;
            a = temp;
            r += 1;
        }

        _.h[0] = _.h[0] +% a;
        _.h[1] = _.h[1] +% b;
        _.h[2] = _.h[2] +% c;
        _.h[3] = _.h[3] +% d;
        _.h[4] = _.h[4] +% e;
    }

    /// Feeds `data` into the SHA-1 hasher.
    pub fn update(*_, data: []const u8) {
        _.total_len = _.total_len +% (data.len as u64);
        let i: usize = 0;
        while (i < data.len) {
            _.buf[_.buf_len] = data[i];
            _.buf_len += 1;
            if (_.buf_len == 64) {
                _.compress(_.buf);
                _.buf_len = 0;
            }
            i += 1;
        }
    }

    /// Finalizes the SHA-1 digest and returns the first 16 bytes (128 bits) for UUIDv5.
    pub fn finalizeFirst16(*_): Bytes {
        const bit_len: u64 = _.total_len *% 8;
        _.buf[_.buf_len] = 0x80;
        _.buf_len += 1;

        if (_.buf_len > 56) {
            while (_.buf_len < 64) {
                _.buf[_.buf_len] = 0;
                _.buf_len += 1;
            }
            _.compress(_.buf);
            _.buf_len = 0;
        }

        while (_.buf_len < 56) {
            _.buf[_.buf_len] = 0;
            _.buf_len += 1;
        }

        _.buf[56] = ((bit_len >> 56) & 0xFF) as u8;
        _.buf[57] = ((bit_len >> 48) & 0xFF) as u8;
        _.buf[58] = ((bit_len >> 40) & 0xFF) as u8;
        _.buf[59] = ((bit_len >> 32) & 0xFF) as u8;
        _.buf[60] = ((bit_len >> 24) & 0xFF) as u8;
        _.buf[61] = ((bit_len >> 16) & 0xFF) as u8;
        _.buf[62] = ((bit_len >> 8) & 0xFF) as u8;
        _.buf[63] = (bit_len & 0xFF) as u8;
        _.compress(_.buf);

        let out: [16]u8 = undefined;
        let j: usize = 0;
        while (j < 4) {
            const word: u32 = _.h[j];
            out[j * 4] = ((word >> 24) & 0xFF) as u8;
            out[j * 4 + 1] = ((word >> 16) & 0xFF) as u8;
            out[j * 4 + 2] = ((word >> 8) & 0xFF) as u8;
            out[j * 4 + 3] = (word & 0xFF) as u8;
            j += 1;
        }
        return out;
    }
}

/// Computes the 16-byte MD5 digest over `ns || src`, mirroring Rust `uuid/src/md5.rs`.
@cfg(FEATURE_MD5)
pub fn md5Hash(ns: []const u8, src: []const u8): Bytes {
    let st = Md5State.init();
    st.update(ns);
    st.update(src);
    return st.finalize();
}

/// Computes the first 16 bytes of the SHA-1 digest over `ns || src`, mirroring Rust `uuid/src/sha1.rs`.
@cfg(FEATURE_SHA1)
pub fn sha1Hash(ns: []const u8, src: []const u8): Bytes {
    let st = Sha1State.init();
    st.update(ns);
    st.update(src);
    return st.finalizeFirst16();
}

/// Creates a Version 3 UUID using a name from a namespace, based on the MD5 hash.
///
/// # References
///
/// * [UUID Version 3 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.3)
/// * [Name-Based UUID Generation in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-6.5)
@cfg(FEATURE_V3)
pub fn newV3(namespace: Uuid, name: []const u8): Uuid {
    const ns_bytes = namespace.asBytes();
    const digest = md5Hash(ns_bytes[0..16], name);
    return Builder.fromMd5Bytes(digest).intoUuid();
}

/// Creates a guaranteed non-nil Version 3 UUID from a namespace and name.
@cfg(FEATURE_V3)
pub fn nonNilNewV3(namespace: Uuid, name: []const u8): NonNilUuid {
    return NonNilUuid.newUnchecked(newV3(namespace, name));
}

/// Creates a Version 5 UUID using a name from a namespace, based on the SHA-1 hash.
///
/// # References
///
/// * [UUID Version 5 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.5)
/// * [Name-Based UUID Generation in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-6.5)
@cfg(FEATURE_V5)
pub fn newV5(namespace: Uuid, name: []const u8): Uuid {
    const ns_bytes = namespace.asBytes();
    const digest = sha1Hash(ns_bytes[0..16], name);
    return Builder.fromSha1Bytes(digest).intoUuid();
}

/// Creates a guaranteed non-nil Version 5 UUID from a namespace and name.
@cfg(FEATURE_V5)
pub fn nonNilNewV5(namespace: Uuid, name: []const u8): NonNilUuid {
    return NonNilUuid.newUnchecked(newV5(namespace, name));
}

/// Test fixture entry for v3/v5 verification.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
struct NameFixture {
    ns: Uuid,
    name: string,
    expected: string,
}

/// Self-test suite verifying all 16 MD5 (v3) and 16 SHA-1 (v5) RFC test vectors
/// from Rust `uuid/src/v3.rs` and `uuid/src/v5.rs`.
@cfg(FEATURE_TEST)
pub fn runV3V5SelfTests(): bool {
    let buf: [45]u8 = undefined;

    const v3_fixtures: [16]NameFixture = [
        NameFixture { ns: NAMESPACE_DNS, name: "example.org", expected: "04738bdf-b25a-3829-a801-b21a1d25095b" },
        NameFixture { ns: NAMESPACE_DNS, name: "rust-lang.org", expected: "c6db027c-615c-3b4d-959e-1a917747ca5a" },
        NameFixture { ns: NAMESPACE_DNS, name: "42", expected: "5aab6e0c-b7d3-379c-92e3-2bfbb5572511" },
        NameFixture { ns: NAMESPACE_DNS, name: "lorem ipsum", expected: "4f8772e9-b59c-3cc9-91a9-5c823df27281" },
        NameFixture { ns: NAMESPACE_URL, name: "example.org", expected: "39682ca1-9168-3da2-a1bb-f4dbcde99bf9" },
        NameFixture { ns: NAMESPACE_URL, name: "rust-lang.org", expected: "7ed45aaf-e75b-3130-8e33-ee4d9253b19f" },
        NameFixture { ns: NAMESPACE_URL, name: "42", expected: "08998a0c-fcf4-34a9-b444-f2bfc15731dc" },
        NameFixture { ns: NAMESPACE_URL, name: "lorem ipsum", expected: "e55ad2e6-fb89-34e8-b012-c5dde3cd67f0" },
        NameFixture { ns: NAMESPACE_OID, name: "example.org", expected: "f14eec63-2812-3110-ad06-1625e5a4a5b2" },
        NameFixture { ns: NAMESPACE_OID, name: "rust-lang.org", expected: "6506a0ec-4d79-3e18-8c2b-f2b6b34f2b6d" },
        NameFixture { ns: NAMESPACE_OID, name: "42", expected: "ce6925a5-2cd7-327b-ab1c-4b375ac044e4" },
        NameFixture { ns: NAMESPACE_OID, name: "lorem ipsum", expected: "5dd8654f-76ba-3d47-bc2e-4d6d3a78cb09" },
        NameFixture { ns: NAMESPACE_X500, name: "example.org", expected: "64606f3f-bd63-363e-b946-fca13611b6f7" },
        NameFixture { ns: NAMESPACE_X500, name: "rust-lang.org", expected: "bcee7a9c-52f1-30c6-a3cc-8c72ba634990" },
        NameFixture { ns: NAMESPACE_X500, name: "42", expected: "c1073fa2-d4a6-3104-b21d-7a6bdcf39a23" },
        NameFixture { ns: NAMESPACE_X500, name: "lorem ipsum", expected: "02f09a3f-1624-3b1d-8409-44eff7708208" },
    ];

    let i: usize = 0;
    while (i < 16) {
        const fx = v3_fixtures[i];
        const u = newV3(fx.ns, fx.name);
        if (!nonNilNewV3(fx.ns, fx.name).equalsUuid(u)) { return false; }
        if (u.getVersionNum() != 3 || u.getVariant() != Variant.RFC4122) { return false; }
        const s = Hyphenated.fromUuid(u).encodeLower(buf[0..45]);
        if (!strEq(s, fx.expected)) { return false; }
        i += 1;
    }

    const v5_fixtures: [16]NameFixture = [
        NameFixture { ns: NAMESPACE_DNS, name: "example.org", expected: "aad03681-8b63-5304-89e0-8ca8f49461b5" },
        NameFixture { ns: NAMESPACE_DNS, name: "rust-lang.org", expected: "c66bbb60-d62e-5f17-a399-3a0bd237c503" },
        NameFixture { ns: NAMESPACE_DNS, name: "42", expected: "7c411b5e-9d3f-50b5-9c28-62096e41c4ed" },
        NameFixture { ns: NAMESPACE_DNS, name: "lorem ipsum", expected: "97886a05-8a68-5743-ad55-56ab2d61cf7b" },
        NameFixture { ns: NAMESPACE_URL, name: "example.org", expected: "54a35416-963c-5dd6-a1e2-5ab7bb5bafc7" },
        NameFixture { ns: NAMESPACE_URL, name: "rust-lang.org", expected: "c48d927f-4122-5413-968c-598b1780e749" },
        NameFixture { ns: NAMESPACE_URL, name: "42", expected: "5c2b23de-4bad-58ee-a4b3-f22f3b9cfd7d" },
        NameFixture { ns: NAMESPACE_URL, name: "lorem ipsum", expected: "15c67689-4b85-5253-86b4-49fbb138569f" },
        NameFixture { ns: NAMESPACE_OID, name: "example.org", expected: "34784df9-b065-5094-92c7-00bb3da97a30" },
        NameFixture { ns: NAMESPACE_OID, name: "rust-lang.org", expected: "8ef61ecb-977a-5844-ab0f-c25ef9b8d5d6" },
        NameFixture { ns: NAMESPACE_OID, name: "42", expected: "ba293c61-ad33-57b9-9671-f3319f57d789" },
        NameFixture { ns: NAMESPACE_OID, name: "lorem ipsum", expected: "6485290d-f79e-5380-9e64-cb4312c7b4a6" },
        NameFixture { ns: NAMESPACE_X500, name: "example.org", expected: "e3635e86-f82b-5bbc-a54a-da97923e5c76" },
        NameFixture { ns: NAMESPACE_X500, name: "rust-lang.org", expected: "26c9c3e9-49b7-56da-8b9f-a0fb916a71a3" },
        NameFixture { ns: NAMESPACE_X500, name: "42", expected: "e4b88014-47c6-5fe0-a195-13710e5f6e27" },
        NameFixture { ns: NAMESPACE_X500, name: "lorem ipsum", expected: "b11f79a5-1e6d-57ce-a4b5-ba8531ea03d0" },
    ];

    let j: usize = 0;
    while (j < 16) {
        const fx = v5_fixtures[j];
        const u = newV5(fx.ns, fx.name);
        if (!nonNilNewV5(fx.ns, fx.name).equalsUuid(u)) { return false; }
        if (u.getVersionNum() != 5 || u.getVariant() != Variant.RFC4122) { return false; }
        const s = Hyphenated.fromUuid(u).encodeLower(buf[0..45]);
        if (!strEq(s, fx.expected)) { return false; }
        const p = parseStr(fx.expected);
        if (!p.isOk() || !p.value.equals(u)) { return false; }
        j += 1;
    }

    return true;
}

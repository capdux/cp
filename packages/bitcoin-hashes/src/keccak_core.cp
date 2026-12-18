// Pure-CP Keccak-f[1600] sponge permutation (`keccakF1600`, `KeccakSponge`, `keccak256`,
// `sha3_256Pure`, `shake128`, `shake256`), mirroring `bitcoin_hashes::sha3_256`.

const std = @import("std");
import { Sha3_256Hash } from "./sha3_256.cp";

const KECCAK_RC: [24]u64 = [
    0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000,
    0x000000000000808b, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
    0x000000000000008a, 0x0000000000000088, 0x0000000080008009, 0x000000008000000a,
    0x000000008000808b, 0x800000000000008b, 0x8000000000008089, 0x8000000000008003,
    0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a,
    0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008,
];

const KECCAK_ROTC: [24]u6 = [
    1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 2, 14,
    27, 41, 56, 8, 25, 43, 62, 18, 39, 61, 20, 44,
];

const KECCAK_PILN: [24]usize = [
    10, 7, 11, 17, 18, 3, 5, 16, 8, 21, 24, 4,
    15, 23, 19, 13, 12, 2, 20, 14, 22, 9, 6, 1,
];

fn rotl64(x: u64, n: u6): u64 {
    return std.math.rotl(u64, x, n);
}

/// Executes the 24-round Keccak-f[1600] permutation in place on a 25-lane `u64` state.
pub fn keccakF1600(st: *[25]u64) {
    let bc: [5]u64 = undefined;

    for (round of 0..24) {
        // Theta
        for (i of 0..5) {
            bc[i] = st[i] ^ st[i + 5] ^ st[i + 10] ^ st[i + 15] ^ st[i + 20];
        }
        for (i of 0..5) {
            const t = bc[(i + 4) % 5] ^ rotl64(bc[(i + 1) % 5], 1);
            let j: usize = 0;
            while (j < 25) {
                st[j + @as(usize, @intCast(i))] ^= t;
                j += 5;
            }
        }

        // Rho + Pi
        let t = st[1];
        for (i of 0..24) {
            const j = KECCAK_PILN[i];
            bc[0] = st[j];
            st[j] = rotl64(t, KECCAK_ROTC[i]);
            t = bc[0];
        }

        // Chi
        let j: usize = 0;
        while (j < 25) {
            for (i of 0..5) {
                bc[i] = st[j + @as(usize, @intCast(i))];
            }
            for (i of 0..5) {
                st[j + @as(usize, @intCast(i))] ^= (~bc[(i + 1) % 5]) & bc[(i + 2) % 5];
            }
            j += 5;
        }

        // Iota
        st[0] ^= KECCAK_RC[round];
    }
}

/// Configurable Keccak-1600 sponge supporting SHA3-256 (rate 136, ds 0x06),
/// Keccak-256 (rate 136, ds 0x01), SHAKE128 (rate 168, ds 0x1f), and SHAKE256 (rate 136, ds 0x1f).
pub struct KeccakSponge {
    state: [25]u64,
    rate: usize,
    pos: usize,
    domain_sep: u8,
    finalized: bool,

    pub static fn init(rate: usize, domain_sep: u8): KeccakSponge {
        let st: [25]u64 = undefined;
        @memset(&st, 0);
        return KeccakSponge{
            .state = st,
            .rate = rate,
            .pos = 0,
            .domain_sep = domain_sep,
            .finalized = false,
        };
    }

    pub static fn sha3_256(): KeccakSponge {
        return KeccakSponge.init(136, 0x06);
    }

    pub static fn keccak256(): KeccakSponge {
        return KeccakSponge.init(136, 0x01);
    }

    pub static fn shake128(): KeccakSponge {
        return KeccakSponge.init(168, 0x1f);
    }

    pub static fn shake256(): KeccakSponge {
        return KeccakSponge.init(136, 0x1f);
    }

    fn xorByte(*_, byte_idx: usize, val: u8) {
        const lane = byte_idx / 8;
        const shift: u6 = @intCast((byte_idx % 8) * 8);
        _.state[lane] ^= (@as(u64, val)) << shift;
    }

    fn getByte(byte_idx: usize): u8 {
        const lane = byte_idx / 8;
        const shift: u6 = @intCast((byte_idx % 8) * 8);
        return @intCast((_.state[lane] >> shift) & 0xff);
    }

    /// Absorbs arbitrary input bytes into the sponge state.
    pub fn absorb(*_, data: []const u8) {
        for (i of 0..data.len) {
            _.xorByte(_.pos, data[i]);
            _.pos += 1;
            if (_.pos == _.rate) {
                keccakF1600(&_.state);
                _.pos = 0;
            }
        }
    }

    /// Applies pad10*1 domain separation and squeezes `out.len` bytes from the sponge.
    pub fn squeeze(*_, out: []u8) {
        if (!_.finalized) {
            _.xorByte(_.pos, _.domain_sep);
            _.xorByte(_.rate - 1, 0x80);
            keccakF1600(&_.state);
            _.pos = 0;
            _.finalized = true;
        }
        for (i of 0..out.len) {
            if (_.pos == _.rate) {
                keccakF1600(&_.state);
                _.pos = 0;
            }
            out[i] = _.getByte(_.pos);
            _.pos += 1;
        }
    }
}

/// Computes pure-CP FIPS 202 SHA3-256 (`domain_sep = 0x06`).
pub fn sha3_256Pure(data: []const u8): Sha3_256Hash {
    let sp = KeccakSponge.sha3_256();
    sp.absorb(data);
    let out: [32]u8 = undefined;
    sp.squeeze(&out);
    return Sha3_256Hash.fromByteArray(out);
}

/// Computes legacy Keccak-256 (`domain_sep = 0x01`, used in Ethereum/cross-chain bridges).
pub fn keccak256(data: []const u8): [32]u8 {
    let sp = KeccakSponge.keccak256();
    sp.absorb(data);
    let out: [32]u8 = undefined;
    sp.squeeze(&out);
    return out;
}

/// Computes SHAKE128 extendable-output digest into `out`.
pub fn shake128(data: []const u8, out: []u8) {
    let sp = KeccakSponge.shake128();
    sp.absorb(data);
    sp.squeeze(out);
}

/// Computes SHAKE256 extendable-output digest into `out`.
pub fn shake256(data: []const u8, out: []u8) {
    let sp = KeccakSponge.shake256();
    sp.absorb(data);
    sp.squeeze(out);
}

// Minimal implementation of STROBE-128 (Keccak-f[1600]) for Merlin transcripts.
const std = @import("std");

/// Strobe R value; security level 128 is hardcoded.
pub const STROBE_R: u8 = 166;

pub const FLAG_I: u8 = 1;
pub const FLAG_A: u8 = 1 << 1;
pub const FLAG_C: u8 = 1 << 2;
pub const FLAG_T: u8 = 1 << 3;
pub const FLAG_M: u8 = 1 << 4;
pub const FLAG_K: u8 = 1 << 5;

const RC: [24]u64 = [
    0x0000000000000001, 0x0000000000008082,
    0x800000000000808A, 0x8000000080008000,
    0x000000000000808B, 0x0000000080000001,
    0x8000000080008081, 0x8000000000008009,
    0x000000000000008A, 0x0000000000000088,
    0x0000000080008009, 0x000000008000000A,
    0x000000008000808B, 0x800000000000008B,
    0x8000000000008089, 0x8000000000008003,
    0x8000000000008002, 0x8000000000000080,
    0x000000000000800A, 0x800000008000000A,
    0x8000000080008081, 0x8000000000008080,
    0x0000000080000001, 0x8000000080008008,
];

const PILN: [24]usize = [
    10, 7, 11, 17, 18, 3,
    5, 16, 8, 21, 24, 4,
    15, 23, 19, 13, 12, 2,
    20, 14, 22, 9, 6, 1,
];

const ROTC: [24]u6 = [
    1, 3, 6, 10, 15, 21,
    28, 36, 45, 55, 2, 14,
    27, 41, 56, 8, 25, 43,
    62, 18, 39, 61, 20, 44,
];

/// In-place Keccak-f[1600] permutation over 25 little-endian 64-bit lanes.
pub fn keccakF1600(lanes: *[25]u64) {
    let bc: [5]u64 = undefined;

    for (round of 0..24) {
        // Theta
        for (x of 0..5) {
            bc[x] = lanes[x] ^ lanes[x + 5] ^ lanes[x + 10] ^ lanes[x + 15] ^ lanes[x + 20];
        }
        let x: usize = 0;
        while (x < 5) : (x += 1) {
            const t = bc[(x + 4) % 5] ^ std.math.rotl(u64, bc[(x + 1) % 5], 1);
            let y: usize = 0;
            while (y < 25) {
                lanes[y + x] ^= t;
                y += 5;
            }
        }

        // Rho & Pi
        let cur = lanes[1];
        for (i of 0..24) {
            const j = PILN[i];
            const tmp = lanes[j];
            lanes[j] = std.math.rotl(u64, cur, ROTC[i]);
            cur = tmp;
        }

        // Chi
        let row: usize = 0;
        while (row < 25) {
            bc[0] = lanes[row];
            bc[1] = lanes[row + 1];
            bc[2] = lanes[row + 2];
            bc[3] = lanes[row + 3];
            bc[4] = lanes[row + 4];
            lanes[row] = bc[0] ^ ((~bc[1]) & bc[2]);
            lanes[row + 1] = bc[1] ^ ((~bc[2]) & bc[3]);
            lanes[row + 2] = bc[2] ^ ((~bc[3]) & bc[4]);
            lanes[row + 3] = bc[3] ^ ((~bc[4]) & bc[0]);
            lanes[row + 4] = bc[4] ^ ((~bc[0]) & bc[1]);
            row += 5;
        }

        // Iota
        lanes[0] ^= RC[round];
    }
}

/// Apply Keccak-f[1600] to a 200-byte state buffer in little-endian lane order.
fn permuteStateBytes(bytes: *[200]u8) {
    let lanes: [25]u64 = undefined;
    for (i of 0..25) {
        const off: usize = @intCast(i * 8);
        lanes[i] = std.mem.readInt(u64, bytes[off..][0..8], .little);
    }
    keccakF1600(&lanes);
    for (i of 0..25) {
        const off: usize = @intCast(i * 8);
        std.mem.writeInt(u64, bytes[off..][0..8], lanes[i], .little);
    }
}

/// A 200-byte Keccak state buffer with explicit zeroization support.
pub struct AlignedKeccakState {
    pub data: [200]u8;

    pub static fn zeroed(): AlignedKeccakState {
        return AlignedKeccakState {
            data: std.mem.zeroes([200]u8),
        };
    }

    pub fn zeroize(*_) {
        std.crypto.secureZero(u8, &_.data);
    }
}

/// A Strobe context for the 128-bit security level.
///
/// Only `meta-AD`, `AD`, `KEY`, and `PRF` operations are supported.
pub struct Strobe128 {
    pub state: AlignedKeccakState;
    pub pos: u8;
    pub pos_begin: u8;
    pub cur_flags: u8;

    /// Initialize a new STROBE-128 context with `protocol_label`.
    pub static fn new(protocol_label: []const u8): Strobe128 {
        let st = AlignedKeccakState.zeroed();
        const header: [6]u8 = [1, STROBE_R + 2, 1, 0, 1, 96];
        @memcpy(st.data[0..6], &header);
        @memcpy(st.data[6..18], "STROBEv1.0.2");
        permuteStateBytes(&st.data);

        let strobe = Strobe128 {
            state: st,
            pos: 0,
            pos_begin: 0,
            cur_flags: 0,
        };
        strobe.metaAd(protocol_label, false);
        return strobe;
    }

    /// Return a copy of this Strobe128 state.
    pub fn clone(): Strobe128 {
        return _;
    }

    /// Securely zeroize all internal Strobe state.
    pub fn zeroize(*_) {
        _.state.zeroize();
        _.pos = 0;
        _.pos_begin = 0;
        _.cur_flags = 0;
    }

    /// Redacted debug representation to prevent accidental secret leakage.
    pub fn debugLabel(): []const u8 {
        return "Strobe128: STATE OMITTED";
    }

    /// Absorb metadata associated data (`meta-AD`).
    pub fn metaAd(*_, data: []const u8, more: bool) {
        _.beginOp(FLAG_M | FLAG_A, more);
        _.absorb(data);
    }

    /// Absorb associated data (`AD`).
    pub fn ad(*_, data: []const u8, more: bool) {
        _.beginOp(FLAG_A, more);
        _.absorb(data);
    }

    /// Squeeze pseudorandom output (`PRF`).
    pub fn prf(*_, data: []u8, more: bool) {
        _.beginOp(FLAG_I | FLAG_A | FLAG_C, more);
        _.squeeze(data);
    }

    /// Rekey internal state by overwriting sponge bytes (`KEY`).
    pub fn key(*_, data: []const u8, more: bool) {
        _.beginOp(FLAG_A | FLAG_C, more);
        _.overwrite(data);
    }

    /// Ratchet forward security by zeroing `len` bytes of the sponge (`RATCHET`).
    pub fn ratchet(*_, len: usize, more: bool) {
        _.beginOp(FLAG_C, more);
        for (i of 0..len) {
            * = i;
            _.state.data[@as(usize, _.pos)] = 0;
            _.pos += 1;
            if (_.pos == STROBE_R) {
                _.runF();
            }
        }
    }

    fn runF(*_) {
        _.state.data[@as(usize, _.pos)] ^= _.pos_begin;
        _.state.data[@as(usize, _.pos) + 1] ^= 0x04;
        _.state.data[@as(usize, STROBE_R) + 1] ^= 0x80;
        permuteStateBytes(&_.state.data);
        _.pos = 0;
        _.pos_begin = 0;
    }

    fn absorb(*_, data: []const u8) {
        for (byte of data) {
            _.state.data[@as(usize, _.pos)] ^= byte;
            _.pos += 1;
            if (_.pos == STROBE_R) {
                _.runF();
            }
        }
    }

    fn overwrite(*_, data: []const u8) {
        for (byte of data) {
            _.state.data[@as(usize, _.pos)] = byte;
            _.pos += 1;
            if (_.pos == STROBE_R) {
                _.runF();
            }
        }
    }

    fn squeeze(*_, data: []u8) {
        for (i of 0..data.len) {
            data[i] = _.state.data[@as(usize, _.pos)];
            _.state.data[@as(usize, _.pos)] = 0;
            _.pos += 1;
            if (_.pos == STROBE_R) {
                _.runF();
            }
        }
    }

    fn beginOp(*_, flags: u8, more: bool) {
        if (more) {
            std.debug.assert(_.cur_flags == flags);
            return;
        }

        // T flag is not supported by this minimal Strobe implementation.
        std.debug.assert((flags & FLAG_T) == 0);

        const old_begin = _.pos_begin;
        _.pos_begin = _.pos + 1;
        _.cur_flags = flags;

        const op_bytes: [2]u8 = [old_begin, flags];
        _.absorb(&op_bytes);

        // Force running F if C or K is set.
        const force_f = (flags & (FLAG_C | FLAG_K)) != 0;
        if (force_f and _.pos != 0) {
            _.runF();
        }
    }
}

// Secp256k1 256-bit scalar arithmetic modulo curve order N (8x32-bit limbs).
// 1:1 port of crates.io/libsecp256k1-core/src/scalar.rs

pub const SECP256K1_N: [8]u32 = [
    0xD0364141, 0xBFD25E8C, 0xAF48A03B, 0xBAAEDCE6,
    0xFFFFFFFE, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
];

const SECP256K1_N_C_0: u32 = (~SECP256K1_N[0]) +% 1;
const SECP256K1_N_C_1: u32 = ~SECP256K1_N[1];
const SECP256K1_N_C_2: u32 = ~SECP256K1_N[2];
const SECP256K1_N_C_3: u32 = ~SECP256K1_N[3];
const SECP256K1_N_C_4: u32 = 1;

const SECP256K1_N_H_0: u32 = 0x681B20A0;
const SECP256K1_N_H_1: u32 = 0xDFE92F46;
const SECP256K1_N_H_2: u32 = 0x57A4501D;
const SECP256K1_N_H_3: u32 = 0x5D576E73;
const SECP256K1_N_H_4: u32 = 0xFFFFFFFF;
const SECP256K1_N_H_5: u32 = 0xFFFFFFFF;
const SECP256K1_N_H_6: u32 = 0xFFFFFFFF;
const SECP256K1_N_H_7: u32 = 0x7FFFFFFF;

/// 96-bit carry accumulator used in 256x256->512-bit scalar multiplication and reduction.
struct Accum3 {
    c0: u32,
    c1: u32,
    c2: u32,

    fn muladd(*_, a: u32, b: u32) {
        let t: u64 = @as(u64, a) * @as(u64, b);
        let th: u32 = @as(u32, @truncate(t >> 32));
        let tl: u32 = @as(u32, @truncate(t));
        _.c0 = _.c0 +% tl;
        th = th +% (if (_.c0 < tl) { @as(u32, 1) } else { @as(u32, 0) });
        _.c1 = _.c1 +% th;
        _.c2 = _.c2 +% (if (_.c1 < th) { @as(u32, 1) } else { @as(u32, 0) });
    }

    fn muladdFast(*_, a: u32, b: u32) {
        let t: u64 = @as(u64, a) * @as(u64, b);
        let th: u32 = @as(u32, @truncate(t >> 32));
        let tl: u32 = @as(u32, @truncate(t));
        _.c0 = _.c0 +% tl;
        th = th +% (if (_.c0 < tl) { @as(u32, 1) } else { @as(u32, 0) });
        _.c1 = _.c1 +% th;
    }

    fn muladd2(*_, a: u32, b: u32) {
        let t: u64 = @as(u64, a) * @as(u64, b);
        let th: u32 = @as(u32, @truncate(t >> 32));
        let tl: u32 = @as(u32, @truncate(t));
        let th2: u32 = th +% th;
        _.c2 = _.c2 +% (if (th2 < th) { @as(u32, 1) } else { @as(u32, 0) });
        let tl2: u32 = tl +% tl;
        th2 = th2 +% (if (tl2 < tl) { @as(u32, 1) } else { @as(u32, 0) });
        _.c0 = _.c0 +% tl2;
        th2 = th2 +% (if (_.c0 < tl2) { @as(u32, 1) } else { @as(u32, 0) });
        _.c2 = _.c2 +% (if ((_.c0 < tl2) && (th2 == 0)) { @as(u32, 1) } else { @as(u32, 0) });
        _.c1 = _.c1 +% th2;
        _.c2 = _.c2 +% (if (_.c1 < th2) { @as(u32, 1) } else { @as(u32, 0) });
    }

    fn sumadd(*_, a: u32) {
        _.c0 = _.c0 +% a;
        let over: u32 = if (_.c0 < a) { 1 } else { 0 };
        _.c1 = _.c1 +% over;
        _.c2 = _.c2 +% (if (_.c1 < over) { @as(u32, 1) } else { @as(u32, 0) });
    }

    fn sumaddFast(*_, a: u32) {
        _.c0 = _.c0 +% a;
        _.c1 = _.c1 +% (if (_.c0 < a) { @as(u32, 1) } else { @as(u32, 0) });
    }

    fn extract(*_): u32 {
        let n: u32 = _.c0;
        _.c0 = _.c1;
        _.c1 = _.c2;
        _.c2 = 0;
        return n;
    }

    fn extractFast(*_): u32 {
        let n: u32 = _.c0;
        _.c0 = _.c1;
        _.c1 = 0;
        return n;
    }
}

/// A 256-bit scalar value modulo secp256k1 order N.
pub struct Scalar {
    pub d: [8]u32,

    pub static fn default(): Scalar {
        return Scalar { d: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn fromInt(v: u32): Scalar {
        return Scalar { d: [v, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub fn clear(*_) {
        _.d[0] = 0; _.d[1] = 0; _.d[2] = 0; _.d[3] = 0; _.d[4] = 0; _.d[5] = 0; _.d[6] = 0; _.d[7] = 0;
    }

    pub fn setInt(*_, v: u32) {
        _.d[0] = v; _.d[1] = 0; _.d[2] = 0; _.d[3] = 0; _.d[4] = 0; _.d[5] = 0; _.d[6] = 0; _.d[7] = 0;
    }

    pub fn bits(offset: usize, count: usize): u32 {
        let shift: u5 = @as(u5, @truncate(offset & 0x1F));
        let mask: u32 = if (count >= 32) { 0xFFFFFFFF } else { (@as(u32, 1) << @as(u5, @truncate(count))) - 1 };
        return (_.d[offset >> 5] >> shift) & mask;
    }

    pub fn bitsVar(offset: usize, count: usize): u32 {
        if (((offset + count - 1) >> 5) == (offset >> 5)) {
            return _.bits(offset, count);
        }
        let s_lo: u5 = @as(u5, @truncate(offset & 0x1f));
        let s_hi: u5 = @as(u5, @truncate(32 - (offset & 0x1f)));
        let mask: u32 = (@as(u32, 1) << @as(u5, @truncate(count))) - 1;
        return ((_.d[offset >> 5] >> s_lo) | (_.d[(offset >> 5) + 1] << s_hi)) & mask;
    }

    pub fn checkOverflow(): u8 {
        let yes: u8 = 0;
        let no: u8 = 0;
        if (_.d[7] < SECP256K1_N[7]) { no |= 1; }
        if (_.d[6] < SECP256K1_N[6]) { no |= 1; }
        if (_.d[5] < SECP256K1_N[5]) { no |= 1; }
        if (_.d[4] < SECP256K1_N[4]) { no |= 1; }
        yes |= (if (_.d[4] > SECP256K1_N[4]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        no |= (if (_.d[3] < SECP256K1_N[3]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        yes |= (if (_.d[3] > SECP256K1_N[3]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        no |= (if (_.d[2] < SECP256K1_N[2]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        yes |= (if (_.d[2] > SECP256K1_N[2]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        no |= (if (_.d[1] < SECP256K1_N[1]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        yes |= (if (_.d[1] > SECP256K1_N[1]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        yes |= (if (_.d[0] >= SECP256K1_N[0]) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        return yes;
    }

    fn reduce(*_, overflow: u8) {
        let o: u64 = @as(u64, overflow);
        let t: u64 = @as(u64, _.d[0]) + o * @as(u64, SECP256K1_N_C_0);
        _.d[0] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[1]) + o * @as(u64, SECP256K1_N_C_1);
        _.d[1] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[2]) + o * @as(u64, SECP256K1_N_C_2);
        _.d[2] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[3]) + o * @as(u64, SECP256K1_N_C_3);
        _.d[3] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[4]) + o * @as(u64, SECP256K1_N_C_4);
        _.d[4] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[5]);
        _.d[5] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[6]);
        _.d[6] = @as(u32, @truncate(t));
        t >>= 32;

        t += @as(u64, _.d[7]);
        _.d[7] = @as(u32, @truncate(t));
    }

    pub fn caddBit(*_, bit_in: usize, flag: bool) {
        if (!flag) { return; }
        let bit: usize = bit_in;
        let shift: u6 = @as(u6, @truncate(bit & 0x1F));
        let word: usize = bit >> 5;
        let t: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let add_val: u64 = if (word == i) { (@as(u64, 1) << shift) } else { @as(u64, 0) };
            t += @as(u64, _.d[i]) + add_val;
            _.d[i] = @as(u32, @truncate(t));
            t >>= 32;
        }
    }

    /// Set a scalar from a big-endian 32-byte array. Returns true if it overflowed (>= N).
    pub fn setB32(*_, bytes: [32]u8): bool {
        _.d[0] = @as(u32, bytes[31]) | (@as(u32, bytes[30]) << 8) | (@as(u32, bytes[29]) << 16) | (@as(u32, bytes[28]) << 24);
        _.d[1] = @as(u32, bytes[27]) | (@as(u32, bytes[26]) << 8) | (@as(u32, bytes[25]) << 16) | (@as(u32, bytes[24]) << 24);
        _.d[2] = @as(u32, bytes[23]) | (@as(u32, bytes[22]) << 8) | (@as(u32, bytes[21]) << 16) | (@as(u32, bytes[20]) << 24);
        _.d[3] = @as(u32, bytes[19]) | (@as(u32, bytes[18]) << 8) | (@as(u32, bytes[17]) << 16) | (@as(u32, bytes[16]) << 24);
        _.d[4] = @as(u32, bytes[15]) | (@as(u32, bytes[14]) << 8) | (@as(u32, bytes[13]) << 16) | (@as(u32, bytes[12]) << 24);
        _.d[5] = @as(u32, bytes[11]) | (@as(u32, bytes[10]) << 8) | (@as(u32, bytes[9]) << 16) | (@as(u32, bytes[8]) << 24);
        _.d[6] = @as(u32, bytes[7]) | (@as(u32, bytes[6]) << 8) | (@as(u32, bytes[5]) << 16) | (@as(u32, bytes[4]) << 24);
        _.d[7] = @as(u32, bytes[3]) | (@as(u32, bytes[2]) << 8) | (@as(u32, bytes[1]) << 16) | (@as(u32, bytes[0]) << 24);
        let overflow: u8 = _.checkOverflow();
        _.reduce(overflow);
        return overflow != 0;
    }

    pub fn fillB32(bin: *[32]u8) {
        bin[0] = @as(u8, @truncate(_.d[7] >> 24));
        bin[1] = @as(u8, @truncate(_.d[7] >> 16));
        bin[2] = @as(u8, @truncate(_.d[7] >> 8));
        bin[3] = @as(u8, @truncate(_.d[7]));
        bin[4] = @as(u8, @truncate(_.d[6] >> 24));
        bin[5] = @as(u8, @truncate(_.d[6] >> 16));
        bin[6] = @as(u8, @truncate(_.d[6] >> 8));
        bin[7] = @as(u8, @truncate(_.d[6]));
        bin[8] = @as(u8, @truncate(_.d[5] >> 24));
        bin[9] = @as(u8, @truncate(_.d[5] >> 16));
        bin[10] = @as(u8, @truncate(_.d[5] >> 8));
        bin[11] = @as(u8, @truncate(_.d[5]));
        bin[12] = @as(u8, @truncate(_.d[4] >> 24));
        bin[13] = @as(u8, @truncate(_.d[4] >> 16));
        bin[14] = @as(u8, @truncate(_.d[4] >> 8));
        bin[15] = @as(u8, @truncate(_.d[4]));
        bin[16] = @as(u8, @truncate(_.d[3] >> 24));
        bin[17] = @as(u8, @truncate(_.d[3] >> 16));
        bin[18] = @as(u8, @truncate(_.d[3] >> 8));
        bin[19] = @as(u8, @truncate(_.d[3]));
        bin[20] = @as(u8, @truncate(_.d[2] >> 24));
        bin[21] = @as(u8, @truncate(_.d[2] >> 16));
        bin[22] = @as(u8, @truncate(_.d[2] >> 8));
        bin[23] = @as(u8, @truncate(_.d[2]));
        bin[24] = @as(u8, @truncate(_.d[1] >> 24));
        bin[25] = @as(u8, @truncate(_.d[1] >> 16));
        bin[26] = @as(u8, @truncate(_.d[1] >> 8));
        bin[27] = @as(u8, @truncate(_.d[1]));
        bin[28] = @as(u8, @truncate(_.d[0] >> 24));
        bin[29] = @as(u8, @truncate(_.d[0] >> 16));
        bin[30] = @as(u8, @truncate(_.d[0] >> 8));
        bin[31] = @as(u8, @truncate(_.d[0]));
    }

    pub fn b32(): [32]u8 {
        let bin: [32]u8 = [0; 32];
        _.fillB32(&bin);
        return bin;
    }

    pub fn isZero(): bool {
        return (_.d[0] | _.d[1] | _.d[2] | _.d[3] | _.d[4] | _.d[5] | _.d[6] | _.d[7]) == 0;
    }

    pub fn isOne(): bool {
        return ((_.d[0] ^ 1) | _.d[1] | _.d[2] | _.d[3] | _.d[4] | _.d[5] | _.d[6] | _.d[7]) == 0;
    }

    pub fn isEven(): bool {
        return (_.d[0] & 1) == 0;
    }

    pub fn isHigh(): bool {
        let yes: u8 = 0;
        let no: u8 = 0;
        if (_.d[7] < SECP256K1_N_H_7) { no |= 1; }
        yes |= (if (_.d[7] > SECP256K1_N_H_7) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        no |= (if (_.d[6] < SECP256K1_N_H_6) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        no |= (if (_.d[5] < SECP256K1_N_H_5) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        no |= (if (_.d[4] < SECP256K1_N_H_4) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        no |= (if (_.d[3] < SECP256K1_N_H_3) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        yes |= (if (_.d[3] > SECP256K1_N_H_3) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        no |= (if (_.d[2] < SECP256K1_N_H_2) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        yes |= (if (_.d[2] > SECP256K1_N_H_2) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        no |= (if (_.d[1] < SECP256K1_N_H_1) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - yes);
        yes |= (if (_.d[1] > SECP256K1_N_H_1) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        yes |= (if (_.d[0] >= SECP256K1_N_H_0) { @as(u8, 1) } else { @as(u8, 0) }) & (1 - no);
        return yes != 0;
    }

    pub fn condNegAssign(*_, flag: bool) {
        let f: u32 = if (flag) { 1 } else { 0 };
        let mask: u32 = if (flag) { 0xFFFFFFFF } else { 0 };
        let nonzero: u64 = if (!_.isZero()) { 0xFFFFFFFF } else { 0 };
        let t: u64 = @as(u64, f);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            t += @as(u64, _.d[i] ^ mask) + @as(u64, SECP256K1_N[i] & mask);
            _.d[i] = @as(u32, @truncate(t & nonzero));
            t >>= 32;
        }
    }

    pub fn neg(): Scalar {
        let r = Scalar { d: _.d };
        r.condNegAssign(true);
        return r;
    }

    pub fn addAssign(*_, other: Scalar) {
        let t: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            t += @as(u64, _.d[i]) + @as(u64, other.d[i]);
            _.d[i] = @as(u32, @truncate(t));
            t >>= 32;
        }
        let overflow: u8 = @as(u8, @truncate(t)) | _.checkOverflow();
        _.reduce(overflow);
    }

    pub fn add(other: Scalar): Scalar {
        let r = Scalar { d: _.d };
        r.addAssign(other);
        return r;
    }

    pub fn eq(other: Scalar): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.d[i] != other.d[i]) { return false; }
        }
        return true;
    }

    fn reduce512(*_, l: [16]u32) {
        let acc = Accum3 { c0: 0, c1: 0, c2: 0 };
        let c: u64;
        let n0: u32 = l[8]; let n1: u32 = l[9]; let n2: u32 = l[10]; let n3: u32 = l[11];
        let n4: u32 = l[12]; let n5: u32 = l[13]; let n6: u32 = l[14]; let n7: u32 = l[15];
        let m0: u32 = 0; let m1: u32 = 0; let m2: u32 = 0; let m3: u32 = 0;
        let m4: u32 = 0; let m5: u32 = 0; let m6: u32 = 0; let m7: u32 = 0;
        let m8: u32 = 0; let m9: u32 = 0; let m10: u32 = 0; let m11: u32 = 0; let m12: u32 = 0;
        let p0: u32 = 0; let p1: u32 = 0; let p2: u32 = 0; let p3: u32 = 0;
        let p4: u32 = 0; let p5: u32 = 0; let p6: u32 = 0; let p7: u32 = 0; let p8: u32 = 0;
        acc.c0 = l[0];
        acc.c1 = 0;
        acc.c2 = 0;
        acc.muladdFast(n0, SECP256K1_N_C_0);
        m0 = acc.extractFast();
        acc.sumaddFast(l[1]);
        acc.muladd(n1, SECP256K1_N_C_0);
        acc.muladd(n0, SECP256K1_N_C_1);
        m1 = acc.extract();
        acc.sumadd(l[2]);
        acc.muladd(n2, SECP256K1_N_C_0);
        acc.muladd(n1, SECP256K1_N_C_1);
        acc.muladd(n0, SECP256K1_N_C_2);
        m2 = acc.extract();
        acc.sumadd(l[3]);
        acc.muladd(n3, SECP256K1_N_C_0);
        acc.muladd(n2, SECP256K1_N_C_1);
        acc.muladd(n1, SECP256K1_N_C_2);
        acc.muladd(n0, SECP256K1_N_C_3);
        m3 = acc.extract();
        acc.sumadd(l[4]);
        acc.muladd(n4, SECP256K1_N_C_0);
        acc.muladd(n3, SECP256K1_N_C_1);
        acc.muladd(n2, SECP256K1_N_C_2);
        acc.muladd(n1, SECP256K1_N_C_3);
        acc.sumadd(n0);
        m4 = acc.extract();
        acc.sumadd(l[5]);
        acc.muladd(n5, SECP256K1_N_C_0);
        acc.muladd(n4, SECP256K1_N_C_1);
        acc.muladd(n3, SECP256K1_N_C_2);
        acc.muladd(n2, SECP256K1_N_C_3);
        acc.sumadd(n1);
        m5 = acc.extract();
        acc.sumadd(l[6]);
        acc.muladd(n6, SECP256K1_N_C_0);
        acc.muladd(n5, SECP256K1_N_C_1);
        acc.muladd(n4, SECP256K1_N_C_2);
        acc.muladd(n3, SECP256K1_N_C_3);
        acc.sumadd(n2);
        m6 = acc.extract();
        acc.sumadd(l[7]);
        acc.muladd(n7, SECP256K1_N_C_0);
        acc.muladd(n6, SECP256K1_N_C_1);
        acc.muladd(n5, SECP256K1_N_C_2);
        acc.muladd(n4, SECP256K1_N_C_3);
        acc.sumadd(n3);
        m7 = acc.extract();
        acc.muladd(n7, SECP256K1_N_C_1);
        acc.muladd(n6, SECP256K1_N_C_2);
        acc.muladd(n5, SECP256K1_N_C_3);
        acc.sumadd(n4);
        m8 = acc.extract();
        acc.muladd(n7, SECP256K1_N_C_2);
        acc.muladd(n6, SECP256K1_N_C_3);
        acc.sumadd(n5);
        m9 = acc.extract();
        acc.muladd(n7, SECP256K1_N_C_3);
        acc.sumadd(n6);
        m10 = acc.extract();
        acc.sumaddFast(n7);
        m11 = acc.extractFast();
        m12 = acc.c0;
        /* Reduce 385 bits into 258. */
        /* p[0..8] = m[0..7] + m[8..12] * SECP256K1_N_C. */
        acc.c0 = m0;
        acc.c1 = 0;
        acc.c2 = 0;
        acc.muladdFast(m8, SECP256K1_N_C_0);
        p0 = acc.extractFast();
        acc.sumaddFast(m1);
        acc.muladd(m9, SECP256K1_N_C_0);
        acc.muladd(m8, SECP256K1_N_C_1);
        p1 = acc.extract();
        acc.sumadd(m2);
        acc.muladd(m10, SECP256K1_N_C_0);
        acc.muladd(m9, SECP256K1_N_C_1);
        acc.muladd(m8, SECP256K1_N_C_2);
        p2 = acc.extract();
        acc.sumadd(m3);
        acc.muladd(m11, SECP256K1_N_C_0);
        acc.muladd(m10, SECP256K1_N_C_1);
        acc.muladd(m9, SECP256K1_N_C_2);
        acc.muladd(m8, SECP256K1_N_C_3);
        p3 = acc.extract();
        acc.sumadd(m4);
        acc.muladd(m12, SECP256K1_N_C_0);
        acc.muladd(m11, SECP256K1_N_C_1);
        acc.muladd(m10, SECP256K1_N_C_2);
        acc.muladd(m9, SECP256K1_N_C_3);
        acc.sumadd(m8);
        p4 = acc.extract();
        acc.sumadd(m5);
        acc.muladd(m12, SECP256K1_N_C_1);
        acc.muladd(m11, SECP256K1_N_C_2);
        acc.muladd(m10, SECP256K1_N_C_3);
        acc.sumadd(m9);
        p5 = acc.extract();
        acc.sumadd(m6);
        acc.muladd(m12, SECP256K1_N_C_2);
        acc.muladd(m11, SECP256K1_N_C_3);
        acc.sumadd(m10);
        p6 = acc.extract();
        acc.sumaddFast(m7);
        acc.muladdFast(m12, SECP256K1_N_C_3);
        acc.sumaddFast(m11);
        p7 = acc.extractFast();
        p8 = acc.c0 +% m12;
        /* Reduce 258 bits into 256. */
        /* r[0..7] = p[0..7] + p[8] * SECP256K1_N_C. */
        c = @as(u64, p0) + @as(u64, SECP256K1_N_C_0) * @as(u64, p8);
        _.d[0] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p1) + @as(u64, SECP256K1_N_C_1) * @as(u64, p8);
        _.d[1] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p2) + @as(u64, SECP256K1_N_C_2) * @as(u64, p8);
        _.d[2] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p3) + @as(u64, SECP256K1_N_C_3) * @as(u64, p8);
        _.d[3] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p4) + @as(u64, p8);
        _.d[4] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p5);
        _.d[5] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p6);
        _.d[6] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        c += @as(u64, p7);
        _.d[7] = @as(u32, @truncate(c & 0xFFFFFFFF));
        c >>= 32;
        let overflow = _.checkOverflow();
        _.reduce((if (c != 0) { @as(u8, 1) } else { @as(u8, 0) }) | overflow);
    }

    fn mul512(b: Scalar, l: *[16]u32) {
        let acc = Accum3 { c0: 0, c1: 0, c2: 0 };
        /* l[0..15] = a[0..7] * b[0..7]. */
        acc.muladdFast(_.d[0], b.d[0]);
        l[0] = acc.extractFast();
        acc.muladd(_.d[0], b.d[1]);
        acc.muladd(_.d[1], b.d[0]);
        l[1] = acc.extract();
        acc.muladd(_.d[0], b.d[2]);
        acc.muladd(_.d[1], b.d[1]);
        acc.muladd(_.d[2], b.d[0]);
        l[2] = acc.extract();
        acc.muladd(_.d[0], b.d[3]);
        acc.muladd(_.d[1], b.d[2]);
        acc.muladd(_.d[2], b.d[1]);
        acc.muladd(_.d[3], b.d[0]);
        l[3] = acc.extract();
        acc.muladd(_.d[0], b.d[4]);
        acc.muladd(_.d[1], b.d[3]);
        acc.muladd(_.d[2], b.d[2]);
        acc.muladd(_.d[3], b.d[1]);
        acc.muladd(_.d[4], b.d[0]);
        l[4] = acc.extract();
        acc.muladd(_.d[0], b.d[5]);
        acc.muladd(_.d[1], b.d[4]);
        acc.muladd(_.d[2], b.d[3]);
        acc.muladd(_.d[3], b.d[2]);
        acc.muladd(_.d[4], b.d[1]);
        acc.muladd(_.d[5], b.d[0]);
        l[5] = acc.extract();
        acc.muladd(_.d[0], b.d[6]);
        acc.muladd(_.d[1], b.d[5]);
        acc.muladd(_.d[2], b.d[4]);
        acc.muladd(_.d[3], b.d[3]);
        acc.muladd(_.d[4], b.d[2]);
        acc.muladd(_.d[5], b.d[1]);
        acc.muladd(_.d[6], b.d[0]);
        l[6] = acc.extract();
        acc.muladd(_.d[0], b.d[7]);
        acc.muladd(_.d[1], b.d[6]);
        acc.muladd(_.d[2], b.d[5]);
        acc.muladd(_.d[3], b.d[4]);
        acc.muladd(_.d[4], b.d[3]);
        acc.muladd(_.d[5], b.d[2]);
        acc.muladd(_.d[6], b.d[1]);
        acc.muladd(_.d[7], b.d[0]);
        l[7] = acc.extract();
        acc.muladd(_.d[1], b.d[7]);
        acc.muladd(_.d[2], b.d[6]);
        acc.muladd(_.d[3], b.d[5]);
        acc.muladd(_.d[4], b.d[4]);
        acc.muladd(_.d[5], b.d[3]);
        acc.muladd(_.d[6], b.d[2]);
        acc.muladd(_.d[7], b.d[1]);
        l[8] = acc.extract();
        acc.muladd(_.d[2], b.d[7]);
        acc.muladd(_.d[3], b.d[6]);
        acc.muladd(_.d[4], b.d[5]);
        acc.muladd(_.d[5], b.d[4]);
        acc.muladd(_.d[6], b.d[3]);
        acc.muladd(_.d[7], b.d[2]);
        l[9] = acc.extract();
        acc.muladd(_.d[3], b.d[7]);
        acc.muladd(_.d[4], b.d[6]);
        acc.muladd(_.d[5], b.d[5]);
        acc.muladd(_.d[6], b.d[4]);
        acc.muladd(_.d[7], b.d[3]);
        l[10] = acc.extract();
        acc.muladd(_.d[4], b.d[7]);
        acc.muladd(_.d[5], b.d[6]);
        acc.muladd(_.d[6], b.d[5]);
        acc.muladd(_.d[7], b.d[4]);
        l[11] = acc.extract();
        acc.muladd(_.d[5], b.d[7]);
        acc.muladd(_.d[6], b.d[6]);
        acc.muladd(_.d[7], b.d[5]);
        l[12] = acc.extract();
        acc.muladd(_.d[6], b.d[7]);
        acc.muladd(_.d[7], b.d[6]);
        l[13] = acc.extract();
        acc.muladdFast(_.d[7], b.d[7]);
        l[14] = acc.extractFast();
        l[15] = acc.c0;
    }

    fn sqr512(l: *[16]u32) {
        let acc = Accum3 { c0: 0, c1: 0, c2: 0 };
        /* l[0..15] = a[0..7]^2. */
        acc.muladdFast(_.d[0], _.d[0]);
        l[0] = acc.extractFast();
        acc.muladd2(_.d[0], _.d[1]);
        l[1] = acc.extract();
        acc.muladd2(_.d[0], _.d[2]);
        acc.muladd(_.d[1], _.d[1]);
        l[2] = acc.extract();
        acc.muladd2(_.d[0], _.d[3]);
        acc.muladd2(_.d[1], _.d[2]);
        l[3] = acc.extract();
        acc.muladd2(_.d[0], _.d[4]);
        acc.muladd2(_.d[1], _.d[3]);
        acc.muladd(_.d[2], _.d[2]);
        l[4] = acc.extract();
        acc.muladd2(_.d[0], _.d[5]);
        acc.muladd2(_.d[1], _.d[4]);
        acc.muladd2(_.d[2], _.d[3]);
        l[5] = acc.extract();
        acc.muladd2(_.d[0], _.d[6]);
        acc.muladd2(_.d[1], _.d[5]);
        acc.muladd2(_.d[2], _.d[4]);
        acc.muladd(_.d[3], _.d[3]);
        l[6] = acc.extract();
        acc.muladd2(_.d[0], _.d[7]);
        acc.muladd2(_.d[1], _.d[6]);
        acc.muladd2(_.d[2], _.d[5]);
        acc.muladd2(_.d[3], _.d[4]);
        l[7] = acc.extract();
        acc.muladd2(_.d[1], _.d[7]);
        acc.muladd2(_.d[2], _.d[6]);
        acc.muladd2(_.d[3], _.d[5]);
        acc.muladd(_.d[4], _.d[4]);
        l[8] = acc.extract();
        acc.muladd2(_.d[2], _.d[7]);
        acc.muladd2(_.d[3], _.d[6]);
        acc.muladd2(_.d[4], _.d[5]);
        l[9] = acc.extract();
        acc.muladd2(_.d[3], _.d[7]);
        acc.muladd2(_.d[4], _.d[6]);
        acc.muladd(_.d[5], _.d[5]);
        l[10] = acc.extract();
        acc.muladd2(_.d[4], _.d[7]);
        acc.muladd2(_.d[5], _.d[6]);
        l[11] = acc.extract();
        acc.muladd2(_.d[5], _.d[7]);
        acc.muladd(_.d[6], _.d[6]);
        l[12] = acc.extract();
        acc.muladd2(_.d[6], _.d[7]);
        l[13] = acc.extract();
        acc.muladdFast(_.d[7], _.d[7]);
        l[14] = acc.extractFast();
        l[15] = acc.c0;
    }

    pub fn mulInPlace(*_, a: Scalar, b: Scalar) {
        let l: [16]u32 = [0; 16];
        a.mul512(b, &l);
        _.reduce512(l);
    }

    pub fn mul(other: Scalar): Scalar {
        let ret = Scalar.default();
        ret.mulInPlace(Scalar { d: _.d }, other);
        return ret;
    }

    pub fn mulAssign(*_, other: Scalar) {
        let a = Scalar { d: _.d };
        _.mulInPlace(a, other);
    }

    pub fn shrInt(*_, n: usize): u32 {
        let shift: u5 = @as(u5, @truncate(n));
        let rshift: u5 = @as(u5, @truncate(32 - n));
        let ret: u32 = _.d[0] & ((@as(u32, 1) << shift) - 1);
        _.d[0] = (_.d[0] >> shift) + (_.d[1] << rshift);
        _.d[1] = (_.d[1] >> shift) + (_.d[2] << rshift);
        _.d[2] = (_.d[2] >> shift) + (_.d[3] << rshift);
        _.d[3] = (_.d[3] >> shift) + (_.d[4] << rshift);
        _.d[4] = (_.d[4] >> shift) + (_.d[5] << rshift);
        _.d[5] = (_.d[5] >> shift) + (_.d[6] << rshift);
        _.d[6] = (_.d[6] >> shift) + (_.d[7] << rshift);
        _.d[7] = (_.d[7] >> shift);
        return ret;
    }

    pub fn sqrInPlace(*_, a: Scalar) {
        let l: [16]u32 = [0; 16];
        a.sqr512(&l);
        _.reduce512(l);
    }

    pub fn sqr(): Scalar {
        let ret = Scalar.default();
        ret.sqrInPlace(Scalar { d: _.d });
        return ret;
    }

    pub fn invInPlace(*_, x: Scalar) {
        let v2 = x.sqr();
        let x2 = v2.mul(x);
        let v5 = v2.mul(x2);
        let x3 = v5.mul(v2);
        let v9 = x3.mul(v2);
        let v11 = v9.mul(v2);
        let v13 = v11.mul(v2);
        let x6 = v13.sqr();
        x6 = x6.sqr();
        x6.mulAssign(v11);
        let x8 = x6.sqr();
        x8 = x8.sqr();
        x8.mulAssign(x2);
        let x14 = x8.sqr();
        { let _k: usize = 0; while (_k < 5) : (_k += 1) {
        x14 = x14.sqr();
        } }
        x14.mulAssign(x6);
        let x28 = x14.sqr();
        { let _k: usize = 0; while (_k < 13) : (_k += 1) {
        x28 = x28.sqr();
        } }
        x28.mulAssign(x14);
        let x56 = x28.sqr();
        { let _k: usize = 0; while (_k < 27) : (_k += 1) {
        x56 = x56.sqr();
        } }
        x56.mulAssign(x28);
        let x112 = x56.sqr();
        { let _k: usize = 0; while (_k < 55) : (_k += 1) {
        x112 = x112.sqr();
        } }
        x112.mulAssign(x56);
        let x126 = x112.sqr();
        { let _k: usize = 0; while (_k < 13) : (_k += 1) {
        x126 = x126.sqr();
        } }
        x126.mulAssign(x14);
        let t = x126;
        { let _k: usize = 0; while (_k < 3) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v5);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x3);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v5);
        { let _k: usize = 0; while (_k < 5) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v11);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v11);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x3);
        { let _k: usize = 0; while (_k < 5) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x3);
        { let _k: usize = 0; while (_k < 6) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v13);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v5);
        { let _k: usize = 0; while (_k < 3) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x3);
        { let _k: usize = 0; while (_k < 5) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v9);
        { let _k: usize = 0; while (_k < 6) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v5);
        { let _k: usize = 0; while (_k < 10) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x3);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x3);
        { let _k: usize = 0; while (_k < 9) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x8);
        { let _k: usize = 0; while (_k < 5) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v9);
        { let _k: usize = 0; while (_k < 6) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v11);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v13);
        { let _k: usize = 0; while (_k < 5) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x2);
        { let _k: usize = 0; while (_k < 6) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v13);
        { let _k: usize = 0; while (_k < 10) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v13);
        { let _k: usize = 0; while (_k < 4) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(v9);
        { let _k: usize = 0; while (_k < 6) : (_k += 1) {
        t = t.sqr();
        } }
        t.mulAssign(x);
        { let _k: usize = 0; while (_k < 8) : (_k += 1) {
        t = t.sqr();
        } }
        _.mulInPlace(t, x6);
    }

    pub fn inv(): Scalar {
        let ret = Scalar.default();
        ret.invInPlace(Scalar { d: _.d });
        return ret;
    }

    pub fn invVar(): Scalar {
        return _.inv();
    }
}

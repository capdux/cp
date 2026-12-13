// Secp256k1 finite field arithmetic (10x26-bit limb representation).
// 1:1 port of crates.io/libsecp256k1-core/src/field.rs

/// Ordering result for field element comparison.
pub struct FieldSqrtResult {
    pub val: Field,
    pub ok: bool,
}

pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Compact 8x32-bit storage representation of a normalized field element.
pub struct FieldStorage {
    pub n: [8]u32,

    pub static fn default(): FieldStorage {
        return FieldStorage { n: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn new(
        d7: u32,
        d6: u32,
        d5: u32,
        d4: u32,
        d3: u32,
        d2: u32,
        d1: u32,
        d0: u32,
    ): FieldStorage {
        return FieldStorage { n: [d0, d1, d2, d3, d4, d5, d6, d7] };
    }

    pub fn cmov(*_, other: FieldStorage, flag: bool) {
        let mask0: u32 = if (flag) { 0 } else { 0xffffffff };
        let mask1: u32 = ~mask0;
        _.n[0] = (_.n[0] & mask0) | (other.n[0] & mask1);
        _.n[1] = (_.n[1] & mask0) | (other.n[1] & mask1);
        _.n[2] = (_.n[2] & mask0) | (other.n[2] & mask1);
        _.n[3] = (_.n[3] & mask0) | (other.n[3] & mask1);
        _.n[4] = (_.n[4] & mask0) | (other.n[4] & mask1);
        _.n[5] = (_.n[5] & mask0) | (other.n[5] & mask1);
        _.n[6] = (_.n[6] & mask0) | (other.n[6] & mask1);
        _.n[7] = (_.n[7] & mask0) | (other.n[7] & mask1);
    }

    pub fn toField(): Field {
        return Field {
            n: [
                _.n[0] & 0x3ffffff,
                (_.n[0] >> 26) | ((_.n[1] & 0xfffff) << 6),
                (_.n[1] >> 20) | ((_.n[2] & 0x3fff) << 12),
                (_.n[2] >> 14) | ((_.n[3] & 0xff) << 18),
                (_.n[3] >> 8) | ((_.n[4] & 0x3) << 24),
                (_.n[4] >> 2) & 0x3ffffff,
                (_.n[4] >> 28) | ((_.n[5] & 0x3fffff) << 4),
                (_.n[5] >> 22) | ((_.n[6] & 0xffff) << 10),
                (_.n[6] >> 16) | ((_.n[7] & 0x3ff) << 16),
                (_.n[7] >> 10),
            ],
            magnitude: 1,
            normalized: true,
        };
    }

    pub fn eq(other: FieldStorage): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.n[i] != other.n[i]) { return false; }
        }
        return true;
    }
}

/// Field element for secp256k1: X = sum(i=0..9, n[i]*2^(i*26)) mod p, p = 2^256 - 0x1000003D1.
pub struct Field {
    pub n: [10]u32,
    pub magnitude: u32,
    pub normalized: bool,

    pub static fn default(): Field {
        return Field {
            n: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            magnitude: 0,
            normalized: true,
        };
    }

    pub static fn newRaw(
        d9: u32, d8: u32, d7: u32, d6: u32, d5: u32,
        d4: u32, d3: u32, d2: u32, d1: u32, d0: u32,
    ): Field {
        return Field {
            n: [d0, d1, d2, d3, d4, d5, d6, d7, d8, d9],
            magnitude: 1,
            normalized: false,
        };
    }

    pub static fn new(
        d7: u32, d6: u32, d5: u32, d4: u32,
        d3: u32, d2: u32, d1: u32, d0: u32,
    ): Field {
        return Field {
            n: [
                d0 & 0x3ffffff,
                (d0 >> 26) | ((d1 & 0xfffff) << 6),
                (d1 >> 20) | ((d2 & 0x3fff) << 12),
                (d2 >> 14) | ((d3 & 0xff) << 18),
                (d3 >> 8) | ((d4 & 0x3) << 24),
                (d4 >> 2) & 0x3ffffff,
                (d4 >> 28) | ((d5 & 0x3fffff) << 4),
                (d5 >> 22) | ((d6 & 0xffff) << 10),
                (d6 >> 16) | ((d7 & 0x3ff) << 16),
                (d7 >> 10),
            ],
            magnitude: 1,
            normalized: true,
        };
    }

    pub static fn fromInt(a: u32): Field {
        let f = Field.default();
        f.setInt(a);
        return f;
    }

    pub static fn fromStorage(s: FieldStorage): Field {
        return s.toField();
    }

    pub fn toStorage(): FieldStorage {
        let f = Field { n: _.n, magnitude: _.magnitude, normalized: _.normalized };
        if (!f.normalized) {
            f.normalize();
        }
        return FieldStorage {
            n: [
                f.n[0] | (f.n[1] << 26),
                (f.n[1] >> 6) | (f.n[2] << 20),
                (f.n[2] >> 12) | (f.n[3] << 14),
                (f.n[3] >> 18) | (f.n[4] << 8),
                (f.n[4] >> 24) | (f.n[5] << 2) | (f.n[6] << 28),
                (f.n[6] >> 4) | (f.n[7] << 22),
                (f.n[7] >> 10) | (f.n[8] << 16),
                (f.n[8] >> 16) | (f.n[9] << 10),
            ],
        };
    }

    pub fn verify(): bool {
        let m: u32 = (if (_.normalized) { @as(u32, 1) } else { @as(u32, 2) }) * _.magnitude;
        let r: bool = true;
        r = r && (_.n[0] <= 0x3ffffff * m);
        r = r && (_.n[1] <= 0x3ffffff * m);
        r = r && (_.n[2] <= 0x3ffffff * m);
        r = r && (_.n[3] <= 0x3ffffff * m);
        r = r && (_.n[4] <= 0x3ffffff * m);
        r = r && (_.n[5] <= 0x3ffffff * m);
        r = r && (_.n[6] <= 0x3ffffff * m);
        r = r && (_.n[7] <= 0x3ffffff * m);
        r = r && (_.n[8] <= 0x3ffffff * m);
        r = r && (_.n[9] <= 0x03fffff * m);
        r = r && (_.magnitude <= 32);
        if (_.normalized) {
            r = r && (_.magnitude <= 1);
            if (r && (_.n[9] == 0x03fffff)) {
                let mid: u32 = _.n[8] & _.n[7] & _.n[6] & _.n[5] & _.n[4] & _.n[3] & _.n[2];
                if (mid == 0x3ffffff) {
                    r = r && ((_.n[1] + 0x40 + ((_.n[0] + 0x3d1) >> 26)) <= 0x3ffffff);
                }
            }
        }
        return r;
    }

    /// Normalize a field element (constant-time).
    pub fn normalize(*_) {
        let t0: u32 = _.n[0];
        let t1: u32 = _.n[1];
        let t2: u32 = _.n[2];
        let t3: u32 = _.n[3];
        let t4: u32 = _.n[4];
        let t5: u32 = _.n[5];
        let t6: u32 = _.n[6];
        let t7: u32 = _.n[7];
        let t8: u32 = _.n[8];
        let t9: u32 = _.n[9];

        let m: u32 = 0;
        let x: u32 = t9 >> 22;
        t9 &= 0x03fffff;

        t0 += x * 0x3d1;
        t1 += x << 6;
        t1 += t0 >> 26;
        t0 &= 0x3ffffff;
        t2 += t1 >> 26;
        t1 &= 0x3ffffff;
        t3 += t2 >> 26;
        t2 &= 0x3ffffff;
        m = t2;
        t4 += t3 >> 26;
        t3 &= 0x3ffffff;
        m &= t3;
        t5 += t4 >> 26;
        t4 &= 0x3ffffff;
        m &= t4;
        t6 += t5 >> 26;
        t5 &= 0x3ffffff;
        m &= t5;
        t7 += t6 >> 26;
        t6 &= 0x3ffffff;
        m &= t6;
        t8 += t7 >> 26;
        t7 &= 0x3ffffff;
        m &= t7;
        t9 += t8 >> 26;
        t8 &= 0x3ffffff;
        m &= t8;

        let cond_t9: u32 = if (t9 == 0x03fffff) { 1 } else { 0 };
        let cond_m: u32 = if (m == 0x3ffffff) { 1 } else { 0 };
        let cond_lo: u32 = if ((t1 + 0x40 + ((t0 + 0x3d1) >> 26)) > 0x3ffffff) { 1 } else { 0 };
        x = (t9 >> 22) | (cond_t9 & cond_m & cond_lo);

        t0 += x * 0x3d1;
        t1 += x << 6;
        t1 += t0 >> 26;
        t0 &= 0x3ffffff;
        t2 += t1 >> 26;
        t1 &= 0x3ffffff;
        t3 += t2 >> 26;
        t2 &= 0x3ffffff;
        t4 += t3 >> 26;
        t3 &= 0x3ffffff;
        t5 += t4 >> 26;
        t4 &= 0x3ffffff;
        t6 += t5 >> 26;
        t5 &= 0x3ffffff;
        t7 += t6 >> 26;
        t6 &= 0x3ffffff;
        t8 += t7 >> 26;
        t7 &= 0x3ffffff;
        t9 += t8 >> 26;
        t8 &= 0x3ffffff;
        t9 &= 0x03fffff;

        _.n[0] = t0; _.n[1] = t1; _.n[2] = t2; _.n[3] = t3; _.n[4] = t4; _.n[5] = t5; _.n[6] = t6; _.n[7] = t7; _.n[8] = t8; _.n[9] = t9;
        _.magnitude = 1;
        _.normalized = true;
    }

    /// Weakly normalize a field element: reduce its magnitude to 1 without full modular reduction.
    pub fn normalizeWeak(*_) {
        let t0: u32 = _.n[0];
        let t1: u32 = _.n[1];
        let t2: u32 = _.n[2];
        let t3: u32 = _.n[3];
        let t4: u32 = _.n[4];
        let t5: u32 = _.n[5];
        let t6: u32 = _.n[6];
        let t7: u32 = _.n[7];
        let t8: u32 = _.n[8];
        let t9: u32 = _.n[9];

        let x: u32 = t9 >> 22;
        t9 &= 0x03fffff;

        t0 += x * 0x3d1;
        t1 += x << 6;
        t1 += t0 >> 26;
        t0 &= 0x3ffffff;
        t2 += t1 >> 26;
        t1 &= 0x3ffffff;
        t3 += t2 >> 26;
        t2 &= 0x3ffffff;
        t4 += t3 >> 26;
        t3 &= 0x3ffffff;
        t5 += t4 >> 26;
        t4 &= 0x3ffffff;
        t6 += t5 >> 26;
        t5 &= 0x3ffffff;
        t7 += t6 >> 26;
        t6 &= 0x3ffffff;
        t8 += t7 >> 26;
        t7 &= 0x3ffffff;
        t9 += t8 >> 26;
        t8 &= 0x3ffffff;

        _.n[0] = t0; _.n[1] = t1; _.n[2] = t2; _.n[3] = t3; _.n[4] = t4; _.n[5] = t5; _.n[6] = t6; _.n[7] = t7; _.n[8] = t8; _.n[9] = t9;
        _.magnitude = 1;
    }

    /// Normalize a field element without constant-time guarantee.
    pub fn normalizeVar(*_) {
        let t0: u32 = _.n[0];
        let t1: u32 = _.n[1];
        let t2: u32 = _.n[2];
        let t3: u32 = _.n[3];
        let t4: u32 = _.n[4];
        let t5: u32 = _.n[5];
        let t6: u32 = _.n[6];
        let t7: u32 = _.n[7];
        let t8: u32 = _.n[8];
        let t9: u32 = _.n[9];

        let m: u32 = 0;
        let x: u32 = t9 >> 22;
        t9 &= 0x03fffff;

        t0 += x * 0x3d1;
        t1 += x << 6;
        t1 += t0 >> 26;
        t0 &= 0x3ffffff;
        t2 += t1 >> 26;
        t1 &= 0x3ffffff;
        t3 += t2 >> 26;
        t2 &= 0x3ffffff;
        m = t2;
        t4 += t3 >> 26;
        t3 &= 0x3ffffff;
        m &= t3;
        t5 += t4 >> 26;
        t4 &= 0x3ffffff;
        m &= t4;
        t6 += t5 >> 26;
        t5 &= 0x3ffffff;
        m &= t5;
        t7 += t6 >> 26;
        t6 &= 0x3ffffff;
        m &= t6;
        t8 += t7 >> 26;
        t7 &= 0x3ffffff;
        m &= t7;
        t9 += t8 >> 26;
        t8 &= 0x3ffffff;
        m &= t8;

        x = (t9 >> 22) | (if ((t9 == 0x03fffff) && (m == 0x3ffffff) && ((t1 + 0x40 + ((t0 + 0x3d1) >> 26)) > 0x3ffffff)) { @as(u32, 1) } else { @as(u32, 0) });

        if (x != 0) {
            t0 += 0x3d1;
            t1 += 0x40 + (t0 >> 26);
            t0 &= 0x3ffffff;
            t2 += t1 >> 26;
            t1 &= 0x3ffffff;
            t3 += t2 >> 26;
            t2 &= 0x3ffffff;
            t4 += t3 >> 26;
            t3 &= 0x3ffffff;
            t5 += t4 >> 26;
            t4 &= 0x3ffffff;
            t6 += t5 >> 26;
            t5 &= 0x3ffffff;
            t7 += t6 >> 26;
            t6 &= 0x3ffffff;
            t8 += t7 >> 26;
            t7 &= 0x3ffffff;
            t9 += t8 >> 26;
            t8 &= 0x3ffffff;
            t9 &= 0x03fffff;
        }

        _.n[0] = t0; _.n[1] = t1; _.n[2] = t2; _.n[3] = t3; _.n[4] = t4; _.n[5] = t5; _.n[6] = t6; _.n[7] = t7; _.n[8] = t8; _.n[9] = t9;
        _.magnitude = 1;
        _.normalized = true;
    }

    /// Check if this field element normalizes to zero (constant-time).
    pub fn normalizesToZero(): bool {
        let t0: u32 = _.n[0];
        let t1: u32 = _.n[1];
        let t2: u32 = _.n[2];
        let t3: u32 = _.n[3];
        let t4: u32 = _.n[4];
        let t5: u32 = _.n[5];
        let t6: u32 = _.n[6];
        let t7: u32 = _.n[7];
        let t8: u32 = _.n[8];
        let t9: u32 = _.n[9];

        let x: u32 = t9 >> 22;
        t9 &= 0x03fffff;

        t0 += x * 0x3d1;
        t1 += x << 6;
        t1 += t0 >> 26;
        t0 &= 0x3ffffff;
        t2 += t1 >> 26;
        t1 &= 0x3ffffff;
        t3 += t2 >> 26;
        t2 &= 0x3ffffff;
        t4 += t3 >> 26;
        t3 &= 0x3ffffff;
        t5 += t4 >> 26;
        t4 &= 0x3ffffff;
        t6 += t5 >> 26;
        t5 &= 0x3ffffff;
        t7 += t6 >> 26;
        t6 &= 0x3ffffff;
        t8 += t7 >> 26;
        t7 &= 0x3ffffff;
        t9 += t8 >> 26;
        t8 &= 0x3ffffff;

        let z0: u32 = t0 | t1 | t2 | t3 | t4 | t5 | t6 | t7 | t8 | t9;
        let z1: u32 = (t0 ^ 0x3fffc2f) | (t1 ^ 0x3ffffbf) | (t2 ^ 0x3ffffff) |
            (t3 ^ 0x3ffffff) | (t4 ^ 0x3ffffff) | (t5 ^ 0x3ffffff) |
            (t6 ^ 0x3ffffff) | (t7 ^ 0x3ffffff) | (t8 ^ 0x3ffffff) | (t9 ^ 0x03fffff);
        return (z0 == 0) || (z1 == 0);
    }

    /// Check if this field element normalizes to zero (variable-time fast path).
    pub fn normalizesToZeroVar(): bool {
        let t0: u32 = _.n[0];
        let t1: u32 = _.n[1];
        let t2: u32 = _.n[2];
        let t3: u32 = _.n[3];
        let t4: u32 = _.n[4];
        let t5: u32 = _.n[5];
        let t6: u32 = _.n[6];
        let t7: u32 = _.n[7];
        let t8: u32 = _.n[8];
        let t9: u32 = _.n[9];

        let x: u32 = t9 >> 22;
        t0 += x * 0x3d1;
        let z0: u32 = t0 & 0x3ffffff;
        let z1: u32 = z0 ^ 0x3d0;
        if ((z0 != 0) && (z1 != 0x3ffffff)) {
            return false;
        }
        return _.normalizesToZero();
    }

    pub fn setInt(*_, a: u32) {
        _.n[0] = a; _.n[1] = 0; _.n[2] = 0; _.n[3] = 0; _.n[4] = 0; _.n[5] = 0; _.n[6] = 0; _.n[7] = 0; _.n[8] = 0; _.n[9] = 0;
        _.magnitude = if (a != 0) { 1 } else { 0 };
        _.normalized = true;
    }

    pub fn isZero(): bool {
        return (_.n[0] | _.n[1] | _.n[2] | _.n[3] | _.n[4] |
                _.n[5] | _.n[6] | _.n[7] | _.n[8] | _.n[9]) == 0;
    }

    pub fn isOdd(): bool {
        return (_.n[0] & 1) != 0;
    }

    pub fn clear(*_) {
        _.magnitude = 0;
        _.normalized = true;
        _.n[0] = 0; _.n[1] = 0; _.n[2] = 0; _.n[3] = 0; _.n[4] = 0; _.n[5] = 0; _.n[6] = 0; _.n[7] = 0; _.n[8] = 0; _.n[9] = 0;
    }

    /// Set field element from 32 big-endian bytes. Returns true if < p (no overflow).
    pub fn setB32(*_, a: [32]u8): bool {
        _.n[0] = @as(u32, a[31]) | (@as(u32, a[30]) << 8) | (@as(u32, a[29]) << 16) | ((@as(u32, a[28]) & 0x3) << 24);
        _.n[1] = ((@as(u32, a[28]) >> 2) & 0x3f) | (@as(u32, a[27]) << 6) | (@as(u32, a[26]) << 14) | ((@as(u32, a[25]) & 0xf) << 22);
        _.n[2] = ((@as(u32, a[25]) >> 4) & 0xf) | (@as(u32, a[24]) << 4) | (@as(u32, a[23]) << 12) | ((@as(u32, a[22]) & 0x3f) << 20);
        _.n[3] = ((@as(u32, a[22]) >> 6) & 0x3) | (@as(u32, a[21]) << 2) | (@as(u32, a[20]) << 10) | (@as(u32, a[19]) << 18);
        _.n[4] = @as(u32, a[18]) | (@as(u32, a[17]) << 8) | (@as(u32, a[16]) << 16) | ((@as(u32, a[15]) & 0x3) << 24);
        _.n[5] = ((@as(u32, a[15]) >> 2) & 0x3f) | (@as(u32, a[14]) << 6) | (@as(u32, a[13]) << 14) | ((@as(u32, a[12]) & 0xf) << 22);
        _.n[6] = ((@as(u32, a[12]) >> 4) & 0xf) | (@as(u32, a[11]) << 4) | (@as(u32, a[10]) << 12) | ((@as(u32, a[9]) & 0x3f) << 20);
        _.n[7] = ((@as(u32, a[9]) >> 6) & 0x3) | (@as(u32, a[8]) << 2) | (@as(u32, a[7]) << 10) | (@as(u32, a[6]) << 18);
        _.n[8] = @as(u32, a[5]) | (@as(u32, a[4]) << 8) | (@as(u32, a[3]) << 16) | ((@as(u32, a[2]) & 0x3) << 24);
        _.n[9] = ((@as(u32, a[2]) >> 2) & 0x3f) | (@as(u32, a[1]) << 6) | (@as(u32, a[0]) << 14);

        if ((_.n[9] == 0x03fffff) &&
            ((_.n[8] & _.n[7] & _.n[6] & _.n[5] & _.n[4] & _.n[3] & _.n[2]) == 0x3ffffff) &&
            ((_.n[1] + 0x40 + ((_.n[0] + 0x3d1) >> 26)) > 0x3ffffff))
        {
            return false;
        }
        _.magnitude = 1;
        _.normalized = true;
        return true;
    }

    pub fn fillB32(r: *[32]u8) {
        r[0] = @as(u8, @truncate(_.n[9] >> 14));
        r[1] = @as(u8, @truncate(_.n[9] >> 6));
        r[2] = @as(u8, @truncate((_.n[9] << 2) | (_.n[8] >> 24)));
        r[3] = @as(u8, @truncate(_.n[8] >> 16));
        r[4] = @as(u8, @truncate(_.n[8] >> 8));
        r[5] = @as(u8, @truncate(_.n[8]));
        r[6] = @as(u8, @truncate(_.n[7] >> 18));
        r[7] = @as(u8, @truncate(_.n[7] >> 10));
        r[8] = @as(u8, @truncate(_.n[7] >> 2));
        r[9] = @as(u8, @truncate((_.n[7] << 6) | (_.n[6] >> 20)));
        r[10] = @as(u8, @truncate(_.n[6] >> 12));
        r[11] = @as(u8, @truncate(_.n[6] >> 4));
        r[12] = @as(u8, @truncate((_.n[6] << 4) | (_.n[5] >> 22)));
        r[13] = @as(u8, @truncate(_.n[5] >> 14));
        r[14] = @as(u8, @truncate(_.n[5] >> 6));
        r[15] = @as(u8, @truncate((_.n[5] << 2) | (_.n[4] >> 24)));
        r[16] = @as(u8, @truncate(_.n[4] >> 16));
        r[17] = @as(u8, @truncate(_.n[4] >> 8));
        r[18] = @as(u8, @truncate(_.n[4]));
        r[19] = @as(u8, @truncate(_.n[3] >> 18));
        r[20] = @as(u8, @truncate(_.n[3] >> 10));
        r[21] = @as(u8, @truncate(_.n[3] >> 2));
        r[22] = @as(u8, @truncate((_.n[3] << 6) | (_.n[2] >> 20)));
        r[23] = @as(u8, @truncate(_.n[2] >> 12));
        r[24] = @as(u8, @truncate(_.n[2] >> 4));
        r[25] = @as(u8, @truncate((_.n[2] << 4) | (_.n[1] >> 22)));
        r[26] = @as(u8, @truncate(_.n[1] >> 14));
        r[27] = @as(u8, @truncate(_.n[1] >> 6));
        r[28] = @as(u8, @truncate((_.n[1] << 2) | (_.n[0] >> 24)));
        r[29] = @as(u8, @truncate(_.n[0] >> 16));
        r[30] = @as(u8, @truncate(_.n[0] >> 8));
        r[31] = @as(u8, @truncate(_.n[0]));
    }

    pub fn b32(): [32]u8 {
        let r: [32]u8 = [0; 32];
        _.fillB32(&r);
        return r;
    }

    pub fn negInPlace(*_, other: Field, m: u32) {
        let k: u32 = m + 1;
        _.n[0] = (0x3fffc2f * 2 * k) - other.n[0];
        _.n[1] = (0x3ffffbf * 2 * k) - other.n[1];
        _.n[2] = (0x3ffffff * 2 * k) - other.n[2];
        _.n[3] = (0x3ffffff * 2 * k) - other.n[3];
        _.n[4] = (0x3ffffff * 2 * k) - other.n[4];
        _.n[5] = (0x3ffffff * 2 * k) - other.n[5];
        _.n[6] = (0x3ffffff * 2 * k) - other.n[6];
        _.n[7] = (0x3ffffff * 2 * k) - other.n[7];
        _.n[8] = (0x3ffffff * 2 * k) - other.n[8];
        _.n[9] = (0x03fffff * 2 * k) - other.n[9];
        _.magnitude = m + 1;
        _.normalized = false;
    }

    pub fn neg(m: u32): Field {
        let ret = Field.default();
        ret.negInPlace(_, m);
        return ret;
    }

    pub fn mulInt(*_, a: u32) {
        _.n[0] *= a;
        _.n[1] *= a;
        _.n[2] *= a;
        _.n[3] *= a;
        _.n[4] *= a;
        _.n[5] *= a;
        _.n[6] *= a;
        _.n[7] *= a;
        _.n[8] *= a;
        _.n[9] *= a;
        _.magnitude *= a;
        _.normalized = false;
    }

    pub fn addAssign(*_, other: Field) {
        _.n[0] += other.n[0];
        _.n[1] += other.n[1];
        _.n[2] += other.n[2];
        _.n[3] += other.n[3];
        _.n[4] += other.n[4];
        _.n[5] += other.n[5];
        _.n[6] += other.n[6];
        _.n[7] += other.n[7];
        _.n[8] += other.n[8];
        _.n[9] += other.n[9];
        _.magnitude += other.magnitude;
        _.normalized = false;
    }

    pub fn add(other: Field): Field {
        let r = Field { n: _.n, magnitude: _.magnitude, normalized: _.normalized };
        r.addAssign(other);
        return r;
    }

    pub fn cmpVar(other: Field): Ordering {
        let a = Field { n: _.n, magnitude: _.magnitude, normalized: _.normalized };
        let b = Field { n: other.n, magnitude: other.magnitude, normalized: other.normalized };
        if (!a.normalized) { a.normalizeVar(); }
        if (!b.normalized) { b.normalizeVar(); }
        let i: i32 = 9;
        while (i >= 0) : (i -= 1) {
            let idx: usize = @as(usize, @intCast(i));
            if (a.n[idx] > b.n[idx]) { return Ordering.Greater; }
            if (a.n[idx] < b.n[idx]) { return Ordering.Less; }
        }
        return Ordering.Equal;
    }

    pub fn eqVar(other: Field): bool {
        let na = _.neg(_.magnitude);
        na.addAssign(other);
        return na.normalizesToZeroVar();
    }

    pub fn eq(other: Field): bool {
        let a = Field { n: _.n, magnitude: _.magnitude, normalized: _.normalized };
        let b = Field { n: other.n, magnitude: other.magnitude, normalized: other.normalized };
        a.normalize();
        b.normalize();
        let i: usize = 0;
        while (i < 10) : (i += 1) {
            if (a.n[i] != b.n[i]) { return false; }
        }
        return true;
    }

    fn mulInner(*_, a: Field, b: Field) {
        const M: u64 = 0x3ffffff;
        const R0: u64 = 0x3d10;
        const R1: u64 = 0x400;
        let c: u64 = 0;
        let d: u64 = 0;
        let v0: u64 = 0;
        let v1: u64 = 0;
        let v2: u64 = 0;
        let v3: u64 = 0;
        let v4: u64 = 0;
        let v5: u64 = 0;
        let v6: u64 = 0;
        let v7: u64 = 0;
        let v8: u64 = 0;
        let t9: u32 = 0;
        let t1: u32 = 0;
        let t0: u32 = 0;
        let t2: u32 = 0;
        let t3: u32 = 0;
        let t4: u32 = 0;
        let t5: u32 = 0;
        let t6: u32 = 0;
        let t7: u32 = 0;
        // [... a b c] is a shorthand for ... + a<<52 + b<<26 + c<<0 mod n.
        // px is a shorthand for sum(a[i]*b[x-i], i=0..x).
        // Note that [x 0 0 0 0 0 0 0 0 0 0] = [x*R1 x*R0].
        d = ((@as(u64, a.n[0])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[0])));
        // debug_assert_bits!(d, 64);
        /* [d 0 0 0 0 0 0 0 0 0] = [p9 0 0 0 0 0 0 0 0 0] */
        t9 = @as(u32, @truncate(d & M));
        d >>= 26;
        /* [d t9 0 0 0 0 0 0 0 0 0] = [p9 0 0 0 0 0 0 0 0 0] */
        c = (@as(u64, a.n[0])) * (@as(u64, b.n[0]));
        /* [d t9 0 0 0 0 0 0 0 0 c] = [p9 0 0 0 0 0 0 0 0 p0] */
        d = d  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[1])));
        /* [d t9 0 0 0 0 0 0 0 0 c] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        v0 = d & M;
        d >>= 26;
        c = c +% v0 * R0;
        /* [d u0 t9 0 0 0 0 0 0 0 0 c-u0*R0] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        t0 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v0 * R1;
        /* [d u0 t9 0 0 0 0 0 0 0 c-u0*R1 t0-u0*R0] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        /* [d 0 t9 0 0 0 0 0 0 0 c t0] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[0])));
        /* [d 0 t9 0 0 0 0 0 0 0 c t0] = [p10 p9 0 0 0 0 0 0 0 p1 p0] */
        d = d  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[2])));
        /* [d 0 t9 0 0 0 0 0 0 0 c t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        v1 = d & M;
        d >>= 26;
        c = c +% v1 * R0;
        /* [d u1 0 t9 0 0 0 0 0 0 0 c-u1*R0 t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        t1 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v1 * R1;
        /* [d u1 0 t9 0 0 0 0 0 0 c-u1*R1 t1-u1*R0 t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        /* [d 0 0 t9 0 0 0 0 0 0 c t1 t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[0])));
        /* [d 0 0 t9 0 0 0 0 0 0 c t1 t0] = [p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        d = d  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[3])));
        /* [d 0 0 t9 0 0 0 0 0 0 c t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        v2 = d & M;
        d >>= 26;
        c = c +% v2 * R0;
        /* [d u2 0 0 t9 0 0 0 0 0 0 c-u2*R0 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        t2 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v2 * R1;
        /* [d u2 0 0 t9 0 0 0 0 0 c-u2*R1 t2-u2*R0 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        /* [d 0 0 0 t9 0 0 0 0 0 c t2 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[0])));
        /* [d 0 0 0 t9 0 0 0 0 0 c t2 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        d = d  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[4])));
        /* [d 0 0 0 t9 0 0 0 0 0 c t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        v3 = d & M;
        d >>= 26;
        c = c +% v3 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u3 0 0 0 t9 0 0 0 0 0 c-u3*R0 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        t3 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v3 * R1;
        /* [d u3 0 0 0 t9 0 0 0 0 c-u3*R1 t3-u3*R0 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        /* [d 0 0 0 0 t9 0 0 0 0 c t3 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[0])));
        /* [d 0 0 0 0 t9 0 0 0 0 c t3 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        d = d  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[5])));
        /* [d 0 0 0 0 t9 0 0 0 0 c t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        v4 = d & M;
        d >>= 26;
        c = c +% v4 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u4 0 0 0 0 t9 0 0 0 0 c-u4*R0 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        t4 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v4 * R1;
        /* [d u4 0 0 0 0 t9 0 0 0 c-u4*R1 t4-u4*R0 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 t9 0 0 0 c t4 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[0])));
        /* [d 0 0 0 0 0 t9 0 0 0 c t4 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        d = d  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[6])));
        /* [d 0 0 0 0 0 t9 0 0 0 c t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        v5 = d & M;
        d >>= 26;
        c = c +% v5 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u5 0 0 0 0 0 t9 0 0 0 c-u5*R0 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        t5 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v5 * R1;
        /* [d u5 0 0 0 0 0 t9 0 0 c-u5*R1 t5-u5*R0 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 t9 0 0 c t5 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[0])));
        /* [d 0 0 0 0 0 0 t9 0 0 c t5 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        d = d  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[7])));
        /* [d 0 0 0 0 0 0 t9 0 0 c t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        v6 = d & M;
        d >>= 26;
        c = c +% v6 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u6 0 0 0 0 0 0 t9 0 0 c-u6*R0 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        t6 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v6 * R1;
        /* [d u6 0 0 0 0 0 0 t9 0 c-u6*R1 t6-u6*R0 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 t9 0 c t6 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[0])));
        // debug_assert_bits!(c, 64);
        /* [d 0 0 0 0 0 0 0 t9 0 c t6 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[9])))  +% ((@as(u64, a.n[9])) * (@as(u64, b.n[8])));
        /* [d 0 0 0 0 0 0 0 t9 0 c t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        v7 = d & M;
        d >>= 26;
        c = c +% v7 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u7 0 0 0 0 0 0 0 t9 0 c-u7*R0 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        t7 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v7 * R1;
        /* [d u7 0 0 0 0 0 0 0 t9 c-u7*R1 t7-u7*R0 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 0 t9 c t7 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        c = c  +% ((@as(u64, a.n[0])) * (@as(u64, b.n[8])))  +% ((@as(u64, a.n[1])) * (@as(u64, b.n[7])))  +% ((@as(u64, a.n[2])) * (@as(u64, b.n[6])))  +% ((@as(u64, a.n[3])) * (@as(u64, b.n[5])))  +% ((@as(u64, a.n[4])) * (@as(u64, b.n[4])))  +% ((@as(u64, a.n[5])) * (@as(u64, b.n[3])))  +% ((@as(u64, a.n[6])) * (@as(u64, b.n[2])))  +% ((@as(u64, a.n[7])) * (@as(u64, b.n[1])))  +% ((@as(u64, a.n[8])) * (@as(u64, b.n[0])));
        // debug_assert_bits!(c, 64);
        /* [d 0 0 0 0 0 0 0 0 t9 c t7 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% ((@as(u64, a.n[9])) * (@as(u64, b.n[9])));
        /* [d 0 0 0 0 0 0 0 0 t9 c t7 t6 t5 t4 t3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        v8 = d & M;
        d >>= 26;
        c = c +% v8 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 t5 t4 t3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[3] = t3;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 t5 t4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[4] = t4;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 t5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[5] = t5;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[6] = t6;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[7] = t7;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[8] = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v8 * R1;
        /* [d u8 0 0 0 0 0 0 0 0 t9+c-u8*R1 r8-u8*R0 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 0 0 t9+c r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        c = c +% d * R0 + @as(u64, t9);
        /* [d 0 0 0 0 0 0 0 0 0 c-d*R0 r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[9] = (c & (M >> 4)) as u32;
        c >>= 22;
        c = c +% d * (R1 << 4);
        /* [d 0 0 0 0 0 0 0 0 r9+((c-d*R1<<4)<<22)-d*R0 r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 -d*R1 r9+(c<<22)-d*R0 r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = c * (R0 >> 4) + @as(u64, t0);
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 t1 d-c*R0>>4] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[0] = @as(u32, @truncate(d & M));
        d >>= 26;
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 t1+d r0-c*R0>>4] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% c * (R1 >> 4) + @as(u64, t1);
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 d-c*R1>>4 r0-c*R0>>4] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [r9 r8 r7 r6 r5 r4 r3 t2 d r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[1] = @as(u32, @truncate(d & M));
        d >>= 26;
        /* [r9 r8 r7 r6 r5 r4 r3 t2+d r1 r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% @as(u64, t2);
        /* [r9 r8 r7 r6 r5 r4 r3 d r1 r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[2] = @as(u32, @truncate(d));
        /* [r9 r8 r7 r6 r5 r4 r3 r2 r1 r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
    }

    fn sqrInner(*_, a: Field) {
        const M: u64 = 0x3ffffff;
        const R0: u64 = 0x3d10;
        const R1: u64 = 0x400;
        let c: u64 = 0;
        let d: u64 = 0;
        let v0: u64 = 0;
        let v1: u64 = 0;
        let v2: u64 = 0;
        let v3: u64 = 0;
        let v4: u64 = 0;
        let v5: u64 = 0;
        let v6: u64 = 0;
        let v7: u64 = 0;
        let v8: u64 = 0;
        let t9: u32 = 0;
        let t1: u32 = 0;
        let t0: u32 = 0;
        let t2: u32 = 0;
        let t3: u32 = 0;
        let t4: u32 = 0;
        let t5: u32 = 0;
        let t6: u32 = 0;
        let t7: u32 = 0;
        // [... a b c] is a shorthand for ... + a<<52 + b<<26 + c<<0 mod n.
        // px is a shorthand for sum(a.n[i]*a.n[x-i], i=0..x).
        // Note that [x 0 0 0 0 0 0 0 0 0 0] = [x*R1 x*R0].
        d = (((a.n[0] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[8])))  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[7])))  +% (((a.n[3] * 2) as u64) * (@as(u64, a.n[6])))  +% (((a.n[4] * 2) as u64) * (@as(u64, a.n[5])));
        // debug_assert_bits!(d, 64);
        /* [d 0 0 0 0 0 0 0 0 0] = [p9 0 0 0 0 0 0 0 0 0] */
        t9 = @as(u32, @truncate(d & M));
        d >>= 26;
        /* [d t9 0 0 0 0 0 0 0 0 0] = [p9 0 0 0 0 0 0 0 0 0] */
        c = (@as(u64, a.n[0])) * (@as(u64, a.n[0]));
        /* [d t9 0 0 0 0 0 0 0 0 c] = [p9 0 0 0 0 0 0 0 0 p0] */
        d = d  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[8])))  +% (((a.n[3] * 2) as u64) * (@as(u64, a.n[7])))  +% (((a.n[4] * 2) as u64) * (@as(u64, a.n[6])))  +% ((@as(u64, a.n[5])) * (@as(u64, a.n[5])));
        /* [d t9 0 0 0 0 0 0 0 0 c] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        v0 = d & M;
        d >>= 26;
        c = c +% v0 * R0;
        /* [d u0 t9 0 0 0 0 0 0 0 0 c-u0*R0] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        t0 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v0 * R1;
        /* [d u0 t9 0 0 0 0 0 0 0 c-u0*R1 t0-u0*R0] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        /* [d 0 t9 0 0 0 0 0 0 0 c t0] = [p10 p9 0 0 0 0 0 0 0 0 p0] */
        c = c +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[1])));
        /* [d 0 t9 0 0 0 0 0 0 0 c t0] = [p10 p9 0 0 0 0 0 0 0 p1 p0] */
        d = d  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[3] * 2) as u64) * (@as(u64, a.n[8])))  +% (((a.n[4] * 2) as u64) * (@as(u64, a.n[7])))  +% (((a.n[5] * 2) as u64) * (@as(u64, a.n[6])));
        /* [d 0 t9 0 0 0 0 0 0 0 c t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        v1 = d & M;
        d >>= 26;
        c = c +% v1 * R0;
        /* [d u1 0 t9 0 0 0 0 0 0 0 c-u1*R0 t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        t1 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v1 * R1;
        /* [d u1 0 t9 0 0 0 0 0 0 c-u1*R1 t1-u1*R0 t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        /* [d 0 0 t9 0 0 0 0 0 0 c t1 t0] = [p11 p10 p9 0 0 0 0 0 0 0 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[2])))  +% ((@as(u64, a.n[1])) * (@as(u64, a.n[1])));
        /* [d 0 0 t9 0 0 0 0 0 0 c t1 t0] = [p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        d = d  +% (((a.n[3] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[4] * 2) as u64) * (@as(u64, a.n[8])))  +% (((a.n[5] * 2) as u64) * (@as(u64, a.n[7])))  +% ((@as(u64, a.n[6])) * (@as(u64, a.n[6])));
        /* [d 0 0 t9 0 0 0 0 0 0 c t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        v2 = d & M;
        d >>= 26;
        c = c +% v2 * R0;
        /* [d u2 0 0 t9 0 0 0 0 0 0 c-u2*R0 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        t2 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v2 * R1;
        /* [d u2 0 0 t9 0 0 0 0 0 c-u2*R1 t2-u2*R0 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        /* [d 0 0 0 t9 0 0 0 0 0 c t2 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 0 p2 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[3])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[2])));
        /* [d 0 0 0 t9 0 0 0 0 0 c t2 t1 t0] = [p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        d = d  +% (((a.n[4] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[5] * 2) as u64) * (@as(u64, a.n[8])))  +% (((a.n[6] * 2) as u64) * (@as(u64, a.n[7])));
        /* [d 0 0 0 t9 0 0 0 0 0 c t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        v3 = d & M;
        d >>= 26;
        c = c +% v3 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u3 0 0 0 t9 0 0 0 0 0 c-u3*R0 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        t3 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v3 * R1;
        /* [d u3 0 0 0 t9 0 0 0 0 c-u3*R1 t3-u3*R0 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        /* [d 0 0 0 0 t9 0 0 0 0 c t3 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 0 p3 p2 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[4])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[3])))  +% ((@as(u64, a.n[2])) * (@as(u64, a.n[2])));
        /* [d 0 0 0 0 t9 0 0 0 0 c t3 t2 t1 t0] = [p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        d = d  +% (((a.n[5] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[6] * 2) as u64) * (@as(u64, a.n[8])))  +% ((@as(u64, a.n[7])) * (@as(u64, a.n[7])));
        /* [d 0 0 0 0 t9 0 0 0 0 c t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        v4 = d & M;
        d >>= 26;
        c = c +% v4 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u4 0 0 0 0 t9 0 0 0 0 c-u4*R0 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        t4 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v4 * R1;
        /* [d u4 0 0 0 0 t9 0 0 0 c-u4*R1 t4-u4*R0 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 t9 0 0 0 c t4 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 0 p4 p3 p2 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[5])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[4])))  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[3])));
        /* [d 0 0 0 0 0 t9 0 0 0 c t4 t3 t2 t1 t0] = [p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        d = d  +% (((a.n[6] * 2) as u64) * (@as(u64, a.n[9])))  +% (((a.n[7] * 2) as u64) * (@as(u64, a.n[8])));
        /* [d 0 0 0 0 0 t9 0 0 0 c t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        v5 = d & M;
        d >>= 26;
        c = c +% v5 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u5 0 0 0 0 0 t9 0 0 0 c-u5*R0 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        t5 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v5 * R1;
        /* [d u5 0 0 0 0 0 t9 0 0 c-u5*R1 t5-u5*R0 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 t9 0 0 c t5 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 0 p5 p4 p3 p2 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[6])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[5])))  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[4])))  +% ((@as(u64, a.n[3])) * (@as(u64, a.n[3])));
        /* [d 0 0 0 0 0 0 t9 0 0 c t5 t4 t3 t2 t1 t0] = [p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        d = d  +% (((a.n[7] * 2) as u64) * (@as(u64, a.n[9])))  +% ((@as(u64, a.n[8])) * (@as(u64, a.n[8])));
        /* [d 0 0 0 0 0 0 t9 0 0 c t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        v6 = d & M;
        d >>= 26;
        c = c +% v6 * R0;
        // debug_assert_bits!(c, 64);
        /* [d u6 0 0 0 0 0 0 t9 0 0 c-u6*R0 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        t6 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v6 * R1;
        /* [d u6 0 0 0 0 0 0 t9 0 c-u6*R1 t6-u6*R0 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 t9 0 c t6 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 0 p6 p5 p4 p3 p2 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[7])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[6])))  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[5])))  +% (((a.n[3] * 2) as u64) * (@as(u64, a.n[4])));
        // debug_assert_bits!(c, 64);
        /* [d 0 0 0 0 0 0 0 t9 0 c t6 t5 t4 t3 t2 t1 t0] = [p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% (((a.n[8] * 2) as u64) * (@as(u64, a.n[9])));
        /* [d 0 0 0 0 0 0 0 t9 0 c t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        v7 = d & M;
        d >>= 26;
        c = c +% v7 * R0;
        /* debug_assert_bits!(c, 64); */
        /* [d u7 0 0 0 0 0 0 0 t9 0 c-u7*R0 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        t7 = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v7 * R1;
        /* [d u7 0 0 0 0 0 0 0 t9 c-u7*R1 t7-u7*R0 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 0 t9 c t7 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 0 p7 p6 p5 p4 p3 p2 p1 p0] */
        c = c  +% (((a.n[0] * 2) as u64) * (@as(u64, a.n[8])))  +% (((a.n[1] * 2) as u64) * (@as(u64, a.n[7])))  +% (((a.n[2] * 2) as u64) * (@as(u64, a.n[6])))  +% (((a.n[3] * 2) as u64) * (@as(u64, a.n[5])))  +% ((@as(u64, a.n[4])) * (@as(u64, a.n[4])));
        // debug_assert_bits!(c, 64);
        /* [d 0 0 0 0 0 0 0 0 t9 c t7 t6 t5 t4 t3 t2 t1 t0] = [p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% ((@as(u64, a.n[9])) * (@as(u64, a.n[9])));
        /* [d 0 0 0 0 0 0 0 0 t9 c t7 t6 t5 t4 t3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        v8 = d & M;
        d >>= 26;
        c = c +% v8 * R0;
        /* debug_assert_bits!(c, 64); */
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 t5 t4 t3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[3] = t3;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 t5 t4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[4] = t4;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 t5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[5] = t5;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 t6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[6] = t6;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 t7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[7] = t7;
        /* [d u8 0 0 0 0 0 0 0 0 t9 c-u8*R0 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[8] = @as(u32, @truncate(c & M));
        c >>= 26;
        c = c +% v8 * R1;
        /* [d u8 0 0 0 0 0 0 0 0 t9+c-u8*R1 r8-u8*R0 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 0 0 t9+c r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        c = c +% d * R0 + @as(u64, t9);
        /* [d 0 0 0 0 0 0 0 0 0 c-d*R0 r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[9] = (c & (M >> 4)) as u32;
        c >>= 22;
        c = c +% d * (R1 << 4);
        /* [d 0 0 0 0 0 0 0 0 r9+((c-d*R1<<4)<<22)-d*R0 r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [d 0 0 0 0 0 0 0 -d*R1 r9+(c<<22)-d*R0 r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 t1 t0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = c * (R0 >> 4) + @as(u64, t0);
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 t1 d-c*R0>>4] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[0] = @as(u32, @truncate(d & M));
        d >>= 26;
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 t1+d r0-c*R0>>4] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% c * (R1 >> 4) + @as(u64, t1);
        /* [r9+(c<<22) r8 r7 r6 r5 r4 r3 t2 d-c*R1>>4 r0-c*R0>>4] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        /* [r9 r8 r7 r6 r5 r4 r3 t2 d r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[1] = @as(u32, @truncate(d & M));
        d >>= 26;
        /* [r9 r8 r7 r6 r5 r4 r3 t2+d r1 r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        d = d +% @as(u64, t2);
        /* [r9 r8 r7 r6 r5 r4 r3 d r1 r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
        _.n[2] = @as(u32, @truncate(d));
        /* [r9 r8 r7 r6 r5 r4 r3 r2 r1 r0] = [p18 p17 p16 p15 p14 p13 p12 p11 p10 p9 p8 p7 p6 p5 p4 p3 p2 p1 p0] */
    }

    pub fn mulInPlace(*_, a: Field, b: Field) {
        _.mulInner(a, b);
        _.magnitude = 1;
        _.normalized = false;
    }

    pub fn mul(other: Field): Field {
        let ret = Field.default();
        ret.mulInPlace(_, other);
        return ret;
    }

    pub fn mulAssign(*_, other: Field) {
        let a = Field { n: _.n, magnitude: _.magnitude, normalized: _.normalized };
        _.mulInPlace(a, other);
    }

    pub fn sqrInPlace(*_, a: Field) {
        _.sqrInner(a);
        _.magnitude = 1;
        _.normalized = false;
    }

    pub fn sqr(): Field {
        let ret = Field.default();
        ret.sqrInPlace(_);
        return ret;
    }

    pub fn sqrt(): FieldSqrtResult {
        let x2 = _.sqr();
        x2.mulAssign(_);

        let x3 = x2.sqr();
        x3.mulAssign(_);

        let x6 = x3;
        let i: usize = 0;
        while (i < 3) : (i += 1) { x6 = x6.sqr(); }
        x6.mulAssign(x3);

        let x9 = x6;
        i = 0;
        while (i < 3) : (i += 1) { x9 = x9.sqr(); }
        x9.mulAssign(x3);

        let x11 = x9;
        i = 0;
        while (i < 2) : (i += 1) { x11 = x11.sqr(); }
        x11.mulAssign(x2);

        let x22 = x11;
        i = 0;
        while (i < 11) : (i += 1) { x22 = x22.sqr(); }
        x22.mulAssign(x11);

        let x44 = x22;
        i = 0;
        while (i < 22) : (i += 1) { x44 = x44.sqr(); }
        x44.mulAssign(x22);

        let x88 = x44;
        i = 0;
        while (i < 44) : (i += 1) { x88 = x88.sqr(); }
        x88.mulAssign(x44);

        let x176 = x88;
        i = 0;
        while (i < 88) : (i += 1) { x176 = x176.sqr(); }
        x176.mulAssign(x88);

        let x220 = x176;
        i = 0;
        while (i < 44) : (i += 1) { x220 = x220.sqr(); }
        x220.mulAssign(x44);

        let x223 = x220;
        i = 0;
        while (i < 3) : (i += 1) { x223 = x223.sqr(); }
        x223.mulAssign(x3);

        let t1 = x223;
        i = 0;
        while (i < 23) : (i += 1) { t1 = t1.sqr(); }
        t1.mulAssign(x22);
        i = 0;
        while (i < 6) : (i += 1) { t1 = t1.sqr(); }
        t1.mulAssign(x2);
        t1 = t1.sqr();
        let r = t1.sqr();

        t1 = r.sqr();
        return FieldSqrtResult { val: r, ok: t1.eq(_) };
    }

    pub fn inv(): Field {
        let x2 = _.sqr();
        x2.mulAssign(_);

        let x3 = x2.sqr();
        x3.mulAssign(_);

        let x6 = x3;
        let i: usize = 0;
        while (i < 3) : (i += 1) { x6 = x6.sqr(); }
        x6.mulAssign(x3);

        let x9 = x6;
        i = 0;
        while (i < 3) : (i += 1) { x9 = x9.sqr(); }
        x9.mulAssign(x3);

        let x11 = x9;
        i = 0;
        while (i < 2) : (i += 1) { x11 = x11.sqr(); }
        x11.mulAssign(x2);

        let x22 = x11;
        i = 0;
        while (i < 11) : (i += 1) { x22 = x22.sqr(); }
        x22.mulAssign(x11);

        let x44 = x22;
        i = 0;
        while (i < 22) : (i += 1) { x44 = x44.sqr(); }
        x44.mulAssign(x22);

        let x88 = x44;
        i = 0;
        while (i < 44) : (i += 1) { x88 = x88.sqr(); }
        x88.mulAssign(x44);

        let x176 = x88;
        i = 0;
        while (i < 88) : (i += 1) { x176 = x176.sqr(); }
        x176.mulAssign(x88);

        let x220 = x176;
        i = 0;
        while (i < 44) : (i += 1) { x220 = x220.sqr(); }
        x220.mulAssign(x44);

        let x223 = x220;
        i = 0;
        while (i < 3) : (i += 1) { x223 = x223.sqr(); }
        x223.mulAssign(x3);

        let t1 = x223;
        i = 0;
        while (i < 23) : (i += 1) { t1 = t1.sqr(); }
        t1.mulAssign(x22);
        i = 0;
        while (i < 5) : (i += 1) { t1 = t1.sqr(); }
        t1.mulAssign(_);
        i = 0;
        while (i < 3) : (i += 1) { t1 = t1.sqr(); }
        t1.mulAssign(x2);
        i = 0;
        while (i < 2) : (i += 1) { t1 = t1.sqr(); }
        return _.mul(t1);
    }

    pub fn invVar(): Field {
        return _.inv();
    }

    pub fn isQuadVar(): bool {
        let res = _.sqrt();
        return res.ok;
    }

    pub fn cmov(*_, other: Field, flag: bool) {
        let mask0: u32 = if (flag) { 0 } else { 0xffffffff };
        let mask1: u32 = ~mask0;
        _.n[0] = (_.n[0] & mask0) | (other.n[0] & mask1);
        _.n[1] = (_.n[1] & mask0) | (other.n[1] & mask1);
        _.n[2] = (_.n[2] & mask0) | (other.n[2] & mask1);
        _.n[3] = (_.n[3] & mask0) | (other.n[3] & mask1);
        _.n[4] = (_.n[4] & mask0) | (other.n[4] & mask1);
        _.n[5] = (_.n[5] & mask0) | (other.n[5] & mask1);
        _.n[6] = (_.n[6] & mask0) | (other.n[6] & mask1);
        _.n[7] = (_.n[7] & mask0) | (other.n[7] & mask1);
        _.n[8] = (_.n[8] & mask0) | (other.n[8] & mask1);
        _.n[9] = (_.n[9] & mask0) | (other.n[9] & mask1);
        if (flag) {
            _.magnitude = other.magnitude;
            _.normalized = other.normalized;
        }
    }
}

// packages/simba/src/simd/simd_bool.cp — SimdBool lane masks (1, 2, 4, 8, 16 lanes).
// Ported from Rust `simba` 0.10.2 (`src/simd/simd_bool.rs`).

// ============================================================================
// Scalar SimdBool Operations for `bool`
// ============================================================================

pub fn boolBitmask(b: bool): u64 { return if (b) 1 else 0; }
pub fn boolAnd(b: bool): bool { return b; }
pub fn boolOr(b: bool): bool { return b; }
pub fn boolXor(b: bool): bool { return b; }
pub fn boolAll(b: bool): bool { return b; }
pub fn boolAny(b: bool): bool { return b; }
pub fn boolNone(b: bool): bool { return !b; }
pub fn boolIfElseF32(cond: bool, ifVal: f32, elseVal: f32): f32 { return if (cond) ifVal else elseVal; }
pub fn boolIfElseF64(cond: bool, ifVal: f64, elseVal: f64): f64 { return if (cond) ifVal else elseVal; }
pub fn boolIfElseI32(cond: bool, ifVal: i32, elseVal: i32): i32 { return if (cond) ifVal else elseVal; }

// ============================================================================
// SimdBool2 — 2-lane SIMD Boolean Mask
// ============================================================================

pub struct SimdBool2 {
    pub lanes: [2]bool,

    pub static fn splat(v: bool): SimdBool2 {
        return SimdBool2 { lanes: [v, v] };
    }

    pub static fn new(a: bool, b: bool): SimdBool2 {
        return SimdBool2 { lanes: [a, b] };
    }

    pub static fn fromBitmask(mask: u64): SimdBool2 {
        return SimdBool2 {
            lanes: [(mask & 1) != 0, (mask & 2) != 0],
        };
    }

    pub fn bitmask(): u64 {
        let m: u64 = 0;
        if (_.lanes[0]) { m = m | 1; }
        if (_.lanes[1]) { m = m | 2; }
        return m;
    }

    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }

    pub fn andReduce(): bool { return _.lanes[0] && _.lanes[1]; }
    pub fn orReduce(): bool { return _.lanes[0] || _.lanes[1]; }
    pub fn xorReduce(): bool { return _.lanes[0] != _.lanes[1]; }
    pub fn all(): bool { return _.lanes[0] && _.lanes[1]; }
    pub fn any(): bool { return _.lanes[0] || _.lanes[1]; }
    pub fn none(): bool { return !_.lanes[0] && !_.lanes[1]; }

    pub fn bitAnd(other: SimdBool2): SimdBool2 {
        return SimdBool2 { lanes: [_.lanes[0] && other.lanes[0], _.lanes[1] && other.lanes[1]] };
    }

    pub fn bitOr(other: SimdBool2): SimdBool2 {
        return SimdBool2 { lanes: [_.lanes[0] || other.lanes[0], _.lanes[1] || other.lanes[1]] };
    }

    pub fn bitXor(other: SimdBool2): SimdBool2 {
        return SimdBool2 { lanes: [_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1]] };
    }

    pub fn bitNot(): SimdBool2 {
        return SimdBool2 { lanes: [!_.lanes[0], !_.lanes[1]] };
    }

    pub fn eq(other: SimdBool2): bool {
        return _.lanes[0] == other.lanes[0] && _.lanes[1] == other.lanes[1];
    }

    pub fn countOnes(): usize {
        let c: usize = 0;
        if (_.lanes[0]) { c += 1; }
        if (_.lanes[1]) { c += 1; }
        return c;
    }

    pub fn firstTrue(): usize? {
        if (_.lanes[0]) { return 0; }
        if (_.lanes[1]) { return 1; }
        return null;
    }

    pub fn ifElseF32(ifVal: [2]f32, elseVal: [2]f32): [2]f32 {
        return [
            if (_.lanes[0]) ifVal[0] else elseVal[0],
            if (_.lanes[1]) ifVal[1] else elseVal[1],
        ];
    }

    pub fn ifElseF64(ifVal: [2]f64, elseVal: [2]f64): [2]f64 {
        return [
            if (_.lanes[0]) ifVal[0] else elseVal[0],
            if (_.lanes[1]) ifVal[1] else elseVal[1],
        ];
    }

    pub fn ifElse2F64(ifVal: [2]f64, elseIfMask: SimdBool2, elseIfVal: [2]f64, elseVal: [2]f64): [2]f64 {
        let out: [2]f64 = undefined;
        let i: usize = 0;
        while (i < 2) {
            if (_.lanes[i]) {
                out[i] = ifVal[i];
            } else if (elseIfMask.lanes[i]) {
                out[i] = elseIfVal[i];
            } else {
                out[i] = elseVal[i];
            }
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// SimdBool4 — 4-lane SIMD Boolean Mask
// ============================================================================

pub struct SimdBool4 {
    pub lanes: [4]bool,

    pub static fn splat(v: bool): SimdBool4 {
        return SimdBool4 { lanes: [v, v, v, v] };
    }

    pub static fn new(a: bool, b: bool, c: bool, d: bool): SimdBool4 {
        return SimdBool4 { lanes: [a, b, c, d] };
    }

    pub static fn fromBitmask(mask: u64): SimdBool4 {
        return SimdBool4 {
            lanes: [
                (mask & 1) != 0,
                (mask & 2) != 0,
                (mask & 4) != 0,
                (mask & 8) != 0,
            ],
        };
    }

    pub fn bitmask(): u64 {
        let m: u64 = 0;
        if (_.lanes[0]) { m = m | 1; }
        if (_.lanes[1]) { m = m | 2; }
        if (_.lanes[2]) { m = m | 4; }
        if (_.lanes[3]) { m = m | 8; }
        return m;
    }

    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }

    pub fn andReduce(): bool {
        return _.lanes[0] && _.lanes[1] && _.lanes[2] && _.lanes[3];
    }

    pub fn orReduce(): bool {
        return _.lanes[0] || _.lanes[1] || _.lanes[2] || _.lanes[3];
    }

    pub fn xorReduce(): bool {
        let acc: bool = false;
        let i: usize = 0;
        while (i < 4) {
            if (_.lanes[i]) {
                acc = !acc;
            }
            i += 1;
        }
        return acc;
    }

    pub fn all(): bool { return _.andReduce(); }
    pub fn any(): bool { return _.orReduce(); }
    pub fn none(): bool { return !_.orReduce(); }

    pub fn bitAnd(other: SimdBool4): SimdBool4 {
        return SimdBool4 {
            lanes: [
                _.lanes[0] && other.lanes[0],
                _.lanes[1] && other.lanes[1],
                _.lanes[2] && other.lanes[2],
                _.lanes[3] && other.lanes[3],
            ],
        };
    }

    pub fn bitOr(other: SimdBool4): SimdBool4 {
        return SimdBool4 {
            lanes: [
                _.lanes[0] || other.lanes[0],
                _.lanes[1] || other.lanes[1],
                _.lanes[2] || other.lanes[2],
                _.lanes[3] || other.lanes[3],
            ],
        };
    }

    pub fn bitXor(other: SimdBool4): SimdBool4 {
        return SimdBool4 {
            lanes: [
                _.lanes[0] != other.lanes[0],
                _.lanes[1] != other.lanes[1],
                _.lanes[2] != other.lanes[2],
                _.lanes[3] != other.lanes[3],
            ],
        };
    }

    pub fn bitNot(): SimdBool4 {
        return SimdBool4 {
            lanes: [!_.lanes[0], !_.lanes[1], !_.lanes[2], !_.lanes[3]],
        };
    }

    pub fn eq(other: SimdBool4): bool {
        return _.lanes[0] == other.lanes[0]
            && _.lanes[1] == other.lanes[1]
            && _.lanes[2] == other.lanes[2]
            && _.lanes[3] == other.lanes[3];
    }

    pub fn countOnes(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < 4) {
            if (_.lanes[i]) { c += 1; }
            i += 1;
        }
        return c;
    }

    pub fn firstTrue(): usize? {
        let i: usize = 0;
        while (i < 4) {
            if (_.lanes[i]) { return i; }
            i += 1;
        }
        return null;
    }

    pub fn ifElseF32(ifVal: [4]f32, elseVal: [4]f32): [4]f32 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            out[i] = if (_.lanes[i]) ifVal[i] else elseVal[i];
            i += 1;
        }
        return out;
    }

    pub fn ifElseF64(ifVal: [4]f64, elseVal: [4]f64): [4]f64 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) {
            out[i] = if (_.lanes[i]) ifVal[i] else elseVal[i];
            i += 1;
        }
        return out;
    }

    pub fn ifElse2F32(ifVal: [4]f32, elseIfMask: SimdBool4, elseIfVal: [4]f32, elseVal: [4]f32): [4]f32 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            if (_.lanes[i]) {
                out[i] = ifVal[i];
            } else if (elseIfMask.lanes[i]) {
                out[i] = elseIfVal[i];
            } else {
                out[i] = elseVal[i];
            }
            i += 1;
        }
        return out;
    }

    pub fn ifElse3F32(
        ifVal: [4]f32,
        elseIfMask1: SimdBool4,
        elseIfVal1: [4]f32,
        elseIfMask2: SimdBool4,
        elseIfVal2: [4]f32,
        elseVal: [4]f32,
    ): [4]f32 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            if (_.lanes[i]) {
                out[i] = ifVal[i];
            } else if (elseIfMask1.lanes[i]) {
                out[i] = elseIfVal1[i];
            } else if (elseIfMask2.lanes[i]) {
                out[i] = elseIfVal2[i];
            } else {
                out[i] = elseVal[i];
            }
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// SimdBool8 — 8-lane SIMD Boolean Mask
// ============================================================================

pub struct SimdBool8 {
    pub lanes: [8]bool,

    pub static fn splat(v: bool): SimdBool8 {
        return SimdBool8 { lanes: [v, v, v, v, v, v, v, v] };
    }

    pub static fn fromArray(arr: [8]bool): SimdBool8 {
        return SimdBool8 { lanes: arr };
    }

    pub static fn fromBitmask(mask: u64): SimdBool8 {
        let arr: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) {
            const shift: u6 = i as u6;
            arr[i] = ((mask >> shift) & 1) != 0;
            i += 1;
        }
        return SimdBool8 { lanes: arr };
    }

    pub fn bitmask(): u64 {
        let m: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i]) {
                const shift: u6 = i as u6;
                m = m | (@as(u64, 1) << shift);
            }
            i += 1;
        }
        return m;
    }

    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }

    pub fn andReduce(): bool {
        let i: usize = 0;
        while (i < 8) {
            if (!_.lanes[i]) { return false; }
            i += 1;
        }
        return true;
    }

    pub fn orReduce(): bool {
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i]) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn xorReduce(): bool {
        let acc: bool = false;
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i]) { acc = !acc; }
            i += 1;
        }
        return acc;
    }

    pub fn all(): bool { return _.andReduce(); }
    pub fn any(): bool { return _.orReduce(); }
    pub fn none(): bool { return !_.orReduce(); }

    pub fn bitAnd(other: SimdBool8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.lanes[i] && other.lanes[i];
            i += 1;
        }
        return SimdBool8 { lanes: out };
    }

    pub fn bitOr(other: SimdBool8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.lanes[i] || other.lanes[i];
            i += 1;
        }
        return SimdBool8 { lanes: out };
    }

    pub fn bitXor(other: SimdBool8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.lanes[i] != other.lanes[i];
            i += 1;
        }
        return SimdBool8 { lanes: out };
    }

    pub fn bitNot(): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) {
            out[i] = !_.lanes[i];
            i += 1;
        }
        return SimdBool8 { lanes: out };
    }

    pub fn eq(other: SimdBool8): bool {
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i] != other.lanes[i]) { return false; }
            i += 1;
        }
        return true;
    }

    pub fn countOnes(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i]) { c += 1; }
            i += 1;
        }
        return c;
    }

    pub fn firstTrue(): usize? {
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i]) { return i; }
            i += 1;
        }
        return null;
    }

    pub fn ifElseF32(ifVal: [8]f32, elseVal: [8]f32): [8]f32 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.lanes[i]) ifVal[i] else elseVal[i];
            i += 1;
        }
        return out;
    }

    pub fn ifElseF64(ifVal: [8]f64, elseVal: [8]f64): [8]f64 {
        let out: [8]f64 = undefined;
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.lanes[i]) ifVal[i] else elseVal[i];
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// SimdBool16 — 16-lane SIMD Boolean Mask
// ============================================================================

pub struct SimdBool16 {
    pub lanes: [16]bool,

    pub static fn splat(v: bool): SimdBool16 {
        let arr: [16]bool = undefined;
        let i: usize = 0;
        while (i < 16) {
            arr[i] = v;
            i += 1;
        }
        return SimdBool16 { lanes: arr };
    }

    pub static fn fromBitmask(mask: u64): SimdBool16 {
        let arr: [16]bool = undefined;
        let i: usize = 0;
        while (i < 16) {
            const shift: u6 = i as u6;
            arr[i] = ((mask >> shift) & 1) != 0;
            i += 1;
        }
        return SimdBool16 { lanes: arr };
    }

    pub fn bitmask(): u64 {
        let m: u64 = 0;
        let i: usize = 0;
        while (i < 16) {
            if (_.lanes[i]) {
                const shift: u6 = i as u6;
                m = m | (@as(u64, 1) << shift);
            }
            i += 1;
        }
        return m;
    }

    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }

    pub fn andReduce(): bool {
        let i: usize = 0;
        while (i < 16) {
            if (!_.lanes[i]) { return false; }
            i += 1;
        }
        return true;
    }

    pub fn orReduce(): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.lanes[i]) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn xorReduce(): bool {
        let acc: bool = false;
        let i: usize = 0;
        while (i < 16) {
            if (_.lanes[i]) { acc = !acc; }
            i += 1;
        }
        return acc;
    }

    pub fn all(): bool { return _.andReduce(); }
    pub fn any(): bool { return _.orReduce(); }
    pub fn none(): bool { return !_.orReduce(); }

    pub fn bitAnd(other: SimdBool16): SimdBool16 {
        let out: [16]bool = undefined;
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.lanes[i] && other.lanes[i];
            i += 1;
        }
        return SimdBool16 { lanes: out };
    }

    pub fn bitOr(other: SimdBool16): SimdBool16 {
        let out: [16]bool = undefined;
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.lanes[i] || other.lanes[i];
            i += 1;
        }
        return SimdBool16 { lanes: out };
    }

    pub fn bitXor(other: SimdBool16): SimdBool16 {
        let out: [16]bool = undefined;
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.lanes[i] != other.lanes[i];
            i += 1;
        }
        return SimdBool16 { lanes: out };
    }

    pub fn bitNot(): SimdBool16 {
        let out: [16]bool = undefined;
        let i: usize = 0;
        while (i < 16) {
            out[i] = !_.lanes[i];
            i += 1;
        }
        return SimdBool16 { lanes: out };
    }

    pub fn countOnes(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            if (_.lanes[i]) { c += 1; }
            i += 1;
        }
        return c;
    }

    pub fn firstTrue(): usize? {
        let i: usize = 0;
        while (i < 16) {
            if (_.lanes[i]) { return i; }
            i += 1;
        }
        return null;
    }
}

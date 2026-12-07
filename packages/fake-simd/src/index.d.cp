// Type definitions for CP

export class U32x4 {
    v0: u32,
    v1: u32,
    v2: u32,
    v3: u32,
    fn init(v0: u32, v1: u32, v2: u32, v3: u32): U32x4;
    fn add(rhs: U32x4): U32x4;
    fn sub(rhs: U32x4): U32x4;
    fn bitand(rhs: U32x4): U32x4;
    fn bitor(rhs: U32x4): U32x4;
    fn bitxor(rhs: U32x4): U32x4;
    fn shl(amt: usize): U32x4;
    fn shlVec(rhs: U32x4): U32x4;
    fn shr(amt: usize): U32x4;
    fn shrVec(rhs: U32x4): U32x4;
    fn eql(rhs: U32x4): bool;
}

export class U64x2 {
    v0: u64,
    v1: u64,
    fn init(v0: u64, v1: u64): U64x2;
    fn add(rhs: U64x2): U64x2;
    fn eql(rhs: U64x2): bool;
}


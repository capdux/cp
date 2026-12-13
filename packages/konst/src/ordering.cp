// konst/src/ordering.cp — Const Ordering, CmpWrapper, and full primitive comparison/min/max/clamp operations.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/cmp/*`, `src/primitive/cmp.rs`, `src/other/cmp.rs`).

pub enum Ordering {
    Less,
    Equal,
    Greater,
}

pub fn orderingIsEq(o: Ordering): bool { return o == Ordering.Equal; }
pub fn orderingIsNe(o: Ordering): bool { return o != Ordering.Equal; }
pub fn orderingIsLt(o: Ordering): bool { return o == Ordering.Less; }
pub fn orderingIsLe(o: Ordering): bool { return o != Ordering.Greater; }
pub fn orderingIsGt(o: Ordering): bool { return o == Ordering.Greater; }
pub fn orderingIsGe(o: Ordering): bool { return o != Ordering.Less; }

pub fn orderingReverse(o: Ordering): Ordering {
    match (o) {
        Ordering.Less => return Ordering.Greater,
        Ordering.Equal => return Ordering.Equal,
        Ordering.Greater => return Ordering.Less,
    }
}

pub fn orderingThen(a: Ordering, b: Ordering): Ordering {
    if (a == Ordering.Equal) {
        return b;
    }
    return a;
}

pub fn eqBool(a: bool, b: bool): bool { return a == b; }
pub fn neBool(a: bool, b: bool): bool { return a != b; }
pub fn cmpBool(a: bool, b: bool): Ordering {
    if (a == b) { return Ordering.Equal; }
    if (!a && b) { return Ordering.Less; }
    return Ordering.Greater;
}
pub fn minBool(a: bool, b: bool): bool { return a && b; }
pub fn maxBool(a: bool, b: bool): bool { return a || b; }

pub fn eqF32(a: f32, b: f32): bool { return a == b; }
pub fn neF32(a: f32, b: f32): bool { return a != b; }
pub fn minF32(a: f32, b: f32): f32 { return if (a <= b) a else b; }
pub fn maxF32(a: f32, b: f32): f32 { return if (a >= b) a else b; }
pub fn clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

pub fn eqF64(a: f64, b: f64): bool { return a == b; }
pub fn neF64(a: f64, b: f64): bool { return a != b; }
pub fn minF64(a: f64, b: f64): f64 { return if (a <= b) a else b; }
pub fn maxF64(a: f64, b: f64): f64 { return if (a >= b) a else b; }
pub fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

pub fn eqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}

pub fn neBytes(a: []const u8, b: []const u8): bool { return !eqBytes(a, b); }

pub fn cmpBytes(a: []const u8, b: []const u8): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}

pub fn ltBytes(a: []const u8, b: []const u8): bool { return cmpBytes(a, b) == Ordering.Less; }
pub fn leBytes(a: []const u8, b: []const u8): bool { return cmpBytes(a, b) != Ordering.Greater; }
pub fn gtBytes(a: []const u8, b: []const u8): bool { return cmpBytes(a, b) == Ordering.Greater; }
pub fn geBytes(a: []const u8, b: []const u8): bool { return cmpBytes(a, b) != Ordering.Less; }
pub fn minBytes(a: []const u8, b: []const u8): []const u8 { return if (leBytes(a, b)) a else b; }
pub fn maxBytes(a: []const u8, b: []const u8): []const u8 { return if (geBytes(a, b)) a else b; }

// --- u8 comparison & arithmetic helpers ---
pub fn eqU8(a: u8, b: u8): bool { return a == b; }
pub fn neU8(a: u8, b: u8): bool { return a != b; }
pub fn ltU8(a: u8, b: u8): bool { return a < b; }
pub fn leU8(a: u8, b: u8): bool { return a <= b; }
pub fn gtU8(a: u8, b: u8): bool { return a > b; }
pub fn geU8(a: u8, b: u8): bool { return a >= b; }
pub fn cmpU8(a: u8, b: u8): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minU8(a: u8, b: u8): u8 { return if (a <= b) a else b; }
pub fn maxU8(a: u8, b: u8): u8 { return if (a >= b) a else b; }
pub fn clampU8(v: u8, lo: u8, hi: u8): u8 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointU8(a: u8, b: u8): u8 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptU8(a: u8?, b: u8?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptU8(a: u8?, b: u8?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpU8(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperU8 {
    value: u8 = 0;
    pub static fn new(v: u8): CmpWrapperU8 { return CmpWrapperU8{ value: v }; }
    pub fn get(): u8 { return _.value; }
    pub fn constEq(other: u8): bool { return _.value == other; }
    pub fn constCmp(other: u8): Ordering { return cmpU8(_.value, other); }
    pub fn minWith(other: u8): u8 { return minU8(_.value, other); }
    pub fn maxWith(other: u8): u8 { return maxU8(_.value, other); }
    pub fn clampBetween(lo: u8, hi: u8): u8 { return clampU8(_.value, lo, hi); }
}

// --- u16 comparison & arithmetic helpers ---
pub fn eqU16(a: u16, b: u16): bool { return a == b; }
pub fn neU16(a: u16, b: u16): bool { return a != b; }
pub fn ltU16(a: u16, b: u16): bool { return a < b; }
pub fn leU16(a: u16, b: u16): bool { return a <= b; }
pub fn gtU16(a: u16, b: u16): bool { return a > b; }
pub fn geU16(a: u16, b: u16): bool { return a >= b; }
pub fn cmpU16(a: u16, b: u16): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minU16(a: u16, b: u16): u16 { return if (a <= b) a else b; }
pub fn maxU16(a: u16, b: u16): u16 { return if (a >= b) a else b; }
pub fn clampU16(v: u16, lo: u16, hi: u16): u16 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointU16(a: u16, b: u16): u16 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptU16(a: u16?, b: u16?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptU16(a: u16?, b: u16?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpU16(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperU16 {
    value: u16 = 0;
    pub static fn new(v: u16): CmpWrapperU16 { return CmpWrapperU16{ value: v }; }
    pub fn get(): u16 { return _.value; }
    pub fn constEq(other: u16): bool { return _.value == other; }
    pub fn constCmp(other: u16): Ordering { return cmpU16(_.value, other); }
    pub fn minWith(other: u16): u16 { return minU16(_.value, other); }
    pub fn maxWith(other: u16): u16 { return maxU16(_.value, other); }
    pub fn clampBetween(lo: u16, hi: u16): u16 { return clampU16(_.value, lo, hi); }
}

// --- u32 comparison & arithmetic helpers ---
pub fn eqU32(a: u32, b: u32): bool { return a == b; }
pub fn neU32(a: u32, b: u32): bool { return a != b; }
pub fn ltU32(a: u32, b: u32): bool { return a < b; }
pub fn leU32(a: u32, b: u32): bool { return a <= b; }
pub fn gtU32(a: u32, b: u32): bool { return a > b; }
pub fn geU32(a: u32, b: u32): bool { return a >= b; }
pub fn cmpU32(a: u32, b: u32): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minU32(a: u32, b: u32): u32 { return if (a <= b) a else b; }
pub fn maxU32(a: u32, b: u32): u32 { return if (a >= b) a else b; }
pub fn clampU32(v: u32, lo: u32, hi: u32): u32 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointU32(a: u32, b: u32): u32 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptU32(a: u32?, b: u32?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptU32(a: u32?, b: u32?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpU32(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperU32 {
    value: u32 = 0;
    pub static fn new(v: u32): CmpWrapperU32 { return CmpWrapperU32{ value: v }; }
    pub fn get(): u32 { return _.value; }
    pub fn constEq(other: u32): bool { return _.value == other; }
    pub fn constCmp(other: u32): Ordering { return cmpU32(_.value, other); }
    pub fn minWith(other: u32): u32 { return minU32(_.value, other); }
    pub fn maxWith(other: u32): u32 { return maxU32(_.value, other); }
    pub fn clampBetween(lo: u32, hi: u32): u32 { return clampU32(_.value, lo, hi); }
}

// --- u64 comparison & arithmetic helpers ---
pub fn eqU64(a: u64, b: u64): bool { return a == b; }
pub fn neU64(a: u64, b: u64): bool { return a != b; }
pub fn ltU64(a: u64, b: u64): bool { return a < b; }
pub fn leU64(a: u64, b: u64): bool { return a <= b; }
pub fn gtU64(a: u64, b: u64): bool { return a > b; }
pub fn geU64(a: u64, b: u64): bool { return a >= b; }
pub fn cmpU64(a: u64, b: u64): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minU64(a: u64, b: u64): u64 { return if (a <= b) a else b; }
pub fn maxU64(a: u64, b: u64): u64 { return if (a >= b) a else b; }
pub fn clampU64(v: u64, lo: u64, hi: u64): u64 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointU64(a: u64, b: u64): u64 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptU64(a: u64?, b: u64?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptU64(a: u64?, b: u64?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpU64(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperU64 {
    value: u64 = 0;
    pub static fn new(v: u64): CmpWrapperU64 { return CmpWrapperU64{ value: v }; }
    pub fn get(): u64 { return _.value; }
    pub fn constEq(other: u64): bool { return _.value == other; }
    pub fn constCmp(other: u64): Ordering { return cmpU64(_.value, other); }
    pub fn minWith(other: u64): u64 { return minU64(_.value, other); }
    pub fn maxWith(other: u64): u64 { return maxU64(_.value, other); }
    pub fn clampBetween(lo: u64, hi: u64): u64 { return clampU64(_.value, lo, hi); }
}

// --- usize comparison & arithmetic helpers ---
pub fn eqUsize(a: usize, b: usize): bool { return a == b; }
pub fn neUsize(a: usize, b: usize): bool { return a != b; }
pub fn ltUsize(a: usize, b: usize): bool { return a < b; }
pub fn leUsize(a: usize, b: usize): bool { return a <= b; }
pub fn gtUsize(a: usize, b: usize): bool { return a > b; }
pub fn geUsize(a: usize, b: usize): bool { return a >= b; }
pub fn cmpUsize(a: usize, b: usize): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minUsize(a: usize, b: usize): usize { return if (a <= b) a else b; }
pub fn maxUsize(a: usize, b: usize): usize { return if (a >= b) a else b; }
pub fn clampUsize(v: usize, lo: usize, hi: usize): usize {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointUsize(a: usize, b: usize): usize {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptUsize(a: usize?, b: usize?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptUsize(a: usize?, b: usize?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpUsize(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperUsize {
    value: usize = 0;
    pub static fn new(v: usize): CmpWrapperUsize { return CmpWrapperUsize{ value: v }; }
    pub fn get(): usize { return _.value; }
    pub fn constEq(other: usize): bool { return _.value == other; }
    pub fn constCmp(other: usize): Ordering { return cmpUsize(_.value, other); }
    pub fn minWith(other: usize): usize { return minUsize(_.value, other); }
    pub fn maxWith(other: usize): usize { return maxUsize(_.value, other); }
    pub fn clampBetween(lo: usize, hi: usize): usize { return clampUsize(_.value, lo, hi); }
}

// --- i8 comparison & arithmetic helpers ---
pub fn eqI8(a: i8, b: i8): bool { return a == b; }
pub fn neI8(a: i8, b: i8): bool { return a != b; }
pub fn ltI8(a: i8, b: i8): bool { return a < b; }
pub fn leI8(a: i8, b: i8): bool { return a <= b; }
pub fn gtI8(a: i8, b: i8): bool { return a > b; }
pub fn geI8(a: i8, b: i8): bool { return a >= b; }
pub fn cmpI8(a: i8, b: i8): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minI8(a: i8, b: i8): i8 { return if (a <= b) a else b; }
pub fn maxI8(a: i8, b: i8): i8 { return if (a >= b) a else b; }
pub fn clampI8(v: i8, lo: i8, hi: i8): i8 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointI8(a: i8, b: i8): i8 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptI8(a: i8?, b: i8?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptI8(a: i8?, b: i8?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpI8(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperI8 {
    value: i8 = 0;
    pub static fn new(v: i8): CmpWrapperI8 { return CmpWrapperI8{ value: v }; }
    pub fn get(): i8 { return _.value; }
    pub fn constEq(other: i8): bool { return _.value == other; }
    pub fn constCmp(other: i8): Ordering { return cmpI8(_.value, other); }
    pub fn minWith(other: i8): i8 { return minI8(_.value, other); }
    pub fn maxWith(other: i8): i8 { return maxI8(_.value, other); }
    pub fn clampBetween(lo: i8, hi: i8): i8 { return clampI8(_.value, lo, hi); }
}

// --- i16 comparison & arithmetic helpers ---
pub fn eqI16(a: i16, b: i16): bool { return a == b; }
pub fn neI16(a: i16, b: i16): bool { return a != b; }
pub fn ltI16(a: i16, b: i16): bool { return a < b; }
pub fn leI16(a: i16, b: i16): bool { return a <= b; }
pub fn gtI16(a: i16, b: i16): bool { return a > b; }
pub fn geI16(a: i16, b: i16): bool { return a >= b; }
pub fn cmpI16(a: i16, b: i16): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minI16(a: i16, b: i16): i16 { return if (a <= b) a else b; }
pub fn maxI16(a: i16, b: i16): i16 { return if (a >= b) a else b; }
pub fn clampI16(v: i16, lo: i16, hi: i16): i16 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointI16(a: i16, b: i16): i16 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptI16(a: i16?, b: i16?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptI16(a: i16?, b: i16?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpI16(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperI16 {
    value: i16 = 0;
    pub static fn new(v: i16): CmpWrapperI16 { return CmpWrapperI16{ value: v }; }
    pub fn get(): i16 { return _.value; }
    pub fn constEq(other: i16): bool { return _.value == other; }
    pub fn constCmp(other: i16): Ordering { return cmpI16(_.value, other); }
    pub fn minWith(other: i16): i16 { return minI16(_.value, other); }
    pub fn maxWith(other: i16): i16 { return maxI16(_.value, other); }
    pub fn clampBetween(lo: i16, hi: i16): i16 { return clampI16(_.value, lo, hi); }
}

// --- i32 comparison & arithmetic helpers ---
pub fn eqI32(a: i32, b: i32): bool { return a == b; }
pub fn neI32(a: i32, b: i32): bool { return a != b; }
pub fn ltI32(a: i32, b: i32): bool { return a < b; }
pub fn leI32(a: i32, b: i32): bool { return a <= b; }
pub fn gtI32(a: i32, b: i32): bool { return a > b; }
pub fn geI32(a: i32, b: i32): bool { return a >= b; }
pub fn cmpI32(a: i32, b: i32): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minI32(a: i32, b: i32): i32 { return if (a <= b) a else b; }
pub fn maxI32(a: i32, b: i32): i32 { return if (a >= b) a else b; }
pub fn clampI32(v: i32, lo: i32, hi: i32): i32 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointI32(a: i32, b: i32): i32 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptI32(a: i32?, b: i32?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptI32(a: i32?, b: i32?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpI32(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperI32 {
    value: i32 = 0;
    pub static fn new(v: i32): CmpWrapperI32 { return CmpWrapperI32{ value: v }; }
    pub fn get(): i32 { return _.value; }
    pub fn constEq(other: i32): bool { return _.value == other; }
    pub fn constCmp(other: i32): Ordering { return cmpI32(_.value, other); }
    pub fn minWith(other: i32): i32 { return minI32(_.value, other); }
    pub fn maxWith(other: i32): i32 { return maxI32(_.value, other); }
    pub fn clampBetween(lo: i32, hi: i32): i32 { return clampI32(_.value, lo, hi); }
}

// --- i64 comparison & arithmetic helpers ---
pub fn eqI64(a: i64, b: i64): bool { return a == b; }
pub fn neI64(a: i64, b: i64): bool { return a != b; }
pub fn ltI64(a: i64, b: i64): bool { return a < b; }
pub fn leI64(a: i64, b: i64): bool { return a <= b; }
pub fn gtI64(a: i64, b: i64): bool { return a > b; }
pub fn geI64(a: i64, b: i64): bool { return a >= b; }
pub fn cmpI64(a: i64, b: i64): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minI64(a: i64, b: i64): i64 { return if (a <= b) a else b; }
pub fn maxI64(a: i64, b: i64): i64 { return if (a >= b) a else b; }
pub fn clampI64(v: i64, lo: i64, hi: i64): i64 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointI64(a: i64, b: i64): i64 {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptI64(a: i64?, b: i64?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptI64(a: i64?, b: i64?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpI64(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperI64 {
    value: i64 = 0;
    pub static fn new(v: i64): CmpWrapperI64 { return CmpWrapperI64{ value: v }; }
    pub fn get(): i64 { return _.value; }
    pub fn constEq(other: i64): bool { return _.value == other; }
    pub fn constCmp(other: i64): Ordering { return cmpI64(_.value, other); }
    pub fn minWith(other: i64): i64 { return minI64(_.value, other); }
    pub fn maxWith(other: i64): i64 { return maxI64(_.value, other); }
    pub fn clampBetween(lo: i64, hi: i64): i64 { return clampI64(_.value, lo, hi); }
}

// --- isize comparison & arithmetic helpers ---
pub fn eqIsize(a: isize, b: isize): bool { return a == b; }
pub fn neIsize(a: isize, b: isize): bool { return a != b; }
pub fn ltIsize(a: isize, b: isize): bool { return a < b; }
pub fn leIsize(a: isize, b: isize): bool { return a <= b; }
pub fn gtIsize(a: isize, b: isize): bool { return a > b; }
pub fn geIsize(a: isize, b: isize): bool { return a >= b; }
pub fn cmpIsize(a: isize, b: isize): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn minIsize(a: isize, b: isize): isize { return if (a <= b) a else b; }
pub fn maxIsize(a: isize, b: isize): isize { return if (a >= b) a else b; }
pub fn clampIsize(v: isize, lo: isize, hi: isize): isize {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}
pub fn midpointIsize(a: isize, b: isize): isize {
    if (a <= b) { return a + (b - a) / 2; }
    return b + (a - b) / 2;
}
pub fn eqOptIsize(a: isize?, b: isize?): bool {
    if (av := a) {
        if (bv := b) { return av == bv; }
        return false;
    }
    return b == null;
}
pub fn cmpOptIsize(a: isize?, b: isize?): Ordering {
    if (av := a) {
        if (bv := b) { return cmpIsize(av, bv); }
        return Ordering.Greater;
    }
    if (b != null) { return Ordering.Less; }
    return Ordering.Equal;
}
pub struct CmpWrapperIsize {
    value: isize = 0;
    pub static fn new(v: isize): CmpWrapperIsize { return CmpWrapperIsize{ value: v }; }
    pub fn get(): isize { return _.value; }
    pub fn constEq(other: isize): bool { return _.value == other; }
    pub fn constCmp(other: isize): Ordering { return cmpIsize(_.value, other); }
    pub fn minWith(other: isize): isize { return minIsize(_.value, other); }
    pub fn maxWith(other: isize): isize { return maxIsize(_.value, other); }
    pub fn clampBetween(lo: isize, hi: isize): isize { return clampIsize(_.value, lo, hi); }
}


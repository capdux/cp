// Source: npm/ob1@0.88.1 (https://github.com/react/metro, MIT) | Upstream LOC: 41 -> CP LOC: 47 (114.6%)
/// Zero-based integer offset (opaque wrapper preventing 0-based/1-based mixups).
pub struct Number0 {
    pub value: i64,
}

/// One-based integer offset (opaque wrapper preventing 0-based/1-based mixups).
pub struct Number1 {
    pub value: i64,
}

/// Add two 0-based offsets -> 0-based offset.
pub fn add(a: Number0, b: Number0): Number0 {
    return Number0 { value: a.value + b.value };
}

/// Add a 1-based offset and a 0-based offset -> 1-based offset.
pub fn add10(a: Number1, b: Number0): Number1 {
    return Number1 { value: a.value + b.value };
}

/// Subtract two 0-based offsets -> 0-based offset.
pub fn sub(a: Number0, b: Number0): Number0 {
    return Number0 { value: a.value - b.value };
}

/// Subtract two 1-based offsets -> 0-based offset.
pub fn sub11(a: Number1, b: Number1): Number0 {
    return Number0 { value: a.value - b.value };
}

/// Extract raw 0-based integer from `Number0`.
pub fn get0(x: Number0): i64 { return x.value; }
/// Extract raw 1-based integer from `Number1`.
pub fn get1(x: Number1): i64 { return x.value; }
/// Convert a raw 0-based offset or `Number0` to a 1-based `Number1` (`x + 1`).
pub fn add1(x: i64): Number1 { return Number1 { value: x + 1 }; }
/// Convert a 1-based `Number1` to a 0-based `Number0` (`x - 1`).
pub fn sub1(x: Number1): Number0 { return Number0 { value: x.value - 1 }; }
/// Negate a 0-based `Number0`.
pub fn neg(x: Number0): Number0 { return Number0 { value: -x.value }; }
/// Wrap a raw integer as a 0-based `Number0`.
pub fn add0(x: i64): Number0 { return Number0 { value: x }; }
/// Increment a 0-based `Number0` by 1.
pub fn inc(x: Number0): Number0 { return Number0 { value: x.value + 1 }; }
/// Increment a 1-based `Number1` by 1.
pub fn inc1(x: Number1): Number1 { return Number1 { value: x.value + 1 }; }

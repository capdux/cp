// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export enum IntErrorKind {
    Empty,
    InvalidDigit,
    PosOverflow,
    NegOverflow,
    Zero,
    InvalidRadix
}

export fn pie(kind: IntErrorKind): ParseIntError;
export fn parseErrorKind(err: ParseIntError): IntErrorKind;
export fn OverflowResult(comptime T: type): type;
export fn DivRemResult(comptime T: type): type;
export fn OverflowDivRemResult(comptime T: type): type;
export fn WideningMulResult(comptime T: type): type;
export fn CarryResult(comptime T: type): type;
export class U256Carry {
    words: [2]u128,
    overflow: bool,
}

export class I256Carry {
    words: [2]i128,
    overflow: bool,
}

export class U256DivMod {
    quot: [2]u128,
    rem: [2]u128,
}

export class I256DivMod {
    quot: [2]i128,
    rem: [2]i128,
}

export class U512Words {
    low: [2]u128,
    high: [2]u128,
}

export fn uwordsToIwords(w: [2]u128): [2]i128;
export fn iwordsToUwords(w: [2]i128): [2]u128;
export fn uwordsToNative(w: [2]u128): u256;
export fn nativeToUwords(v: u256): [2]u128;
export fn iwordsToNative(w: [2]i128): i256;
export fn nativeToIwords(v: i256): [2]i128;
export fn uadd3(a: [2]u128, b: [2]u128): [2]u128;
export fn uadd2(a: &mut [2]u128, b: [2]u128);
export fn uaddc(a: [2]u128, b: [2]u128): U256Carry;
export fn uaddCarryIn(a: [2]u128, b: [2]u128, carry_in: bool): U256Carry;
export fn iadd3(a: [2]i128, b: [2]i128): [2]i128;
export fn iaddc(a: [2]i128, b: [2]i128): I256Carry;
export fn usub3(a: [2]u128, b: [2]u128): [2]u128;
export fn usub2(a: &mut [2]u128, b: [2]u128);
export fn usubc(a: [2]u128, b: [2]u128): U256Carry;
export fn usubBorrowIn(a: [2]u128, b: [2]u128, borrow_in: bool): U256Carry;
export fn isub3(a: [2]i128, b: [2]i128): [2]i128;
export fn isubc(a: [2]i128, b: [2]i128): I256Carry;
export fn umul128Wide(a: u128, b: u128): [2]u128;
export fn umul3(a: [2]u128, b: [2]u128): [2]u128;
export fn umul2(a: &mut [2]u128, b: [2]u128);
export fn umulWide(a: [2]u128, b: [2]u128): U512Words;
export fn umulc(a: [2]u128, b: [2]u128): U256Carry;
export fn imulc(a: [2]i128, b: [2]i128): I256Carry;
export fn ushl3(a: [2]u128, shift: u32): [2]u128;
export fn ushl2(a: &mut [2]u128, shift: u32);
export fn ushr3(a: [2]u128, shift: u32): [2]u128;
export fn ushr2(a: &mut [2]u128, shift: u32);
export fn ishr3(a: [2]i128, shift: u32): [2]i128;
export fn ishr2(a: &mut [2]i128, shift: u32);
export fn urotl(a: [2]u128, n: u32): [2]u128;
export fn urotr(a: [2]u128, n: u32): [2]u128;
export fn uctz(a: [2]u128): u32;
export fn uclz(a: [2]u128): u32;
export fn upopcnt(a: [2]u128): u32;
export fn ucmp(a: [2]u128, b: [2]u128): i8;
export fn icmp(a: [2]i128, b: [2]i128): i8;
export fn uneg(a: [2]u128): [2]u128;
export fn udivmod4(a: [2]u128, b: [2]u128): U256DivMod;
export fn udiv3(a: [2]u128, b: [2]u128): [2]u128;
export fn udiv2(a: &mut [2]u128, b: [2]u128);
export fn urem3(a: [2]u128, b: [2]u128): [2]u128;
export fn urem2(a: &mut [2]u128, b: [2]u128);
export fn idivmod4(a: [2]i128, b: [2]i128): I256DivMod;
export fn idiv3(a: [2]i128, b: [2]i128): [2]i128;
export fn idiv2(a: &mut [2]i128, b: [2]i128);
export fn irem3(a: [2]i128, b: [2]i128): [2]i128;
export fn irem2(a: &mut [2]i128, b: [2]i128);
export fn uswapBytes(a: [2]u128): [2]u128;
export fn ureverseBits(a: [2]u128): [2]u128;
export class U256 {
    words: [2]u128,
    fn new(value: u128): U256;
    fn fromWords(hi: u128, lo: u128): U256;
    fn fromU64Words(w3: u64, w2: u64, w1: u64, w0: u64): U256;
    fn fromNative(v: u256): U256;
    fn toNative(): u256;
    fn intoWords(): struct { hi: u128, lo: u128 };
    fn low(): u128;
    fn lowMut(_: auto): &mut u128;
    fn high(): u128;
    fn highMut(_: auto): &mut u128;
    fn fromU8(v: u8): U256;
    fn fromU16(v: u16): U256;
    fn fromU32(v: u32): U256;
    fn fromU64(v: u64): U256;
    fn fromUsize(v: usize): U256;
    fn fromBool(v: bool): U256;
    fn tryFromI8(v: i8): U256 ! TryFromIntError;
    fn tryFromI16(v: i16): U256 ! TryFromIntError;
    fn tryFromI32(v: i32): U256 ! TryFromIntError;
    fn tryFromI64(v: i64): U256 ! TryFromIntError;
    fn tryFromI128(v: i128): U256 ! TryFromIntError;
    fn tryFromIsize(v: isize): U256 ! TryFromIntError;
    fn fromBeBytes(bytes: [32]u8): U256;
    fn fromBeSlice(slice: &[]u8): U256 ! TryFromIntError;
    fn fromLeBytes(bytes: [32]u8): U256;
    fn fromLeSlice(slice: &[]u8): U256 ! TryFromIntError;
    fn fromNeBytes(bytes: [32]u8): U256;
    fn toBeBytes(): [32]u8;
    fn toLeBytes(): [32]u8;
    fn toNeBytes(): [32]u8;
    fn swapBytes(): U256;
    fn reverseBits(): U256;
    fn fromBe(x: U256): U256;
    fn fromLe(x: U256): U256;
    fn toBe(): U256;
    fn toLe(): U256;
    fn asU8(): u8;
    fn asU16(): u16;
    fn asU32(): u32;
    fn asU64(): u64;
    fn asU128(): u128;
    fn asUsize(): usize;
    fn asI8(): i8;
    fn asI16(): i16;
    fn asI32(): i32;
    fn asI64(): i64;
    fn asI128(): i128;
    fn asIsize(): isize;
    fn asF64(): f64;
    fn asF32(): f32;
    fn fromF64(v: f64): U256;
    fn fromF32(v: f32): U256;
    fn tryIntoU8(): u8 ! TryFromIntError;
    fn tryIntoU16(): u16 ! TryFromIntError;
    fn tryIntoU32(): u32 ! TryFromIntError;
    fn tryIntoU64(): u64 ! TryFromIntError;
    fn tryIntoU128(): u128 ! TryFromIntError;
    fn tryIntoUsize(): usize ! TryFromIntError;
    fn tryIntoI8(): i8 ! TryFromIntError;
    fn tryIntoI16(): i16 ! TryFromIntError;
    fn tryIntoI32(): i32 ! TryFromIntError;
    fn tryIntoI64(): i64 ! TryFromIntError;
    fn tryIntoI128(): i128 ! TryFromIntError;
    fn isZero(): bool;
    fn eql(other: U256): bool;
    fn cmp(other: U256): Ordering;
    fn lt(other: U256): bool;
    fn le(other: U256): bool;
    fn gt(other: U256): bool;
    fn ge(other: U256): bool;
    fn min(other: U256): U256;
    fn max(other: U256): U256;
    fn clamp(lo: U256, hi: U256): U256;
    fn bitAnd(rhs: U256): U256;
    fn bitOr(rhs: U256): U256;
    fn bitXor(rhs: U256): U256;
    fn bitNot(): U256;
    fn countOnes(): u32;
    fn countZeros(): u32;
    fn leadingZeros(): u32;
    fn trailingZeros(): u32;
    fn leadingOnes(): u32;
    fn trailingOnes(): u32;
    fn bitLength(): u32;
    fn rotateLeft(n: u32): U256;
    fn rotateRight(n: u32): U256;
    fn isPowerOfTwo(): bool;
    fn checkedNextPowerOfTwo(): U256?;
    fn nextPowerOfTwo(): U256;
    fn wrappingAdd(rhs: U256): U256;
    fn wrappingSub(rhs: U256): U256;
    fn wrappingMul(rhs: U256): U256;
    fn wrappingDiv(rhs: U256): U256;
    fn wrappingRem(rhs: U256): U256;
    fn wrappingDivRem(rhs: U256): DivRemResult(U256);
    fn wrappingDivEuclid(rhs: U256): U256;
    fn wrappingRemEuclid(rhs: U256): U256;
    fn wrappingDivRemEuclid(rhs: U256): DivRemResult(U256);
    fn wrappingNeg(): U256;
    fn wrappingShl(rhs: u32): U256;
    fn wrappingShr(rhs: u32): U256;
    fn wrappingPow(exp: u32): U256;
    fn overflowingAdd(rhs: U256): OverflowResult(U256);
    fn overflowingSub(rhs: U256): OverflowResult(U256);
    fn overflowingMul(rhs: U256): OverflowResult(U256);
    fn overflowingDiv(rhs: U256): OverflowResult(U256);
    fn overflowingRem(rhs: U256): OverflowResult(U256);
    fn overflowingDivRem(rhs: U256): OverflowDivRemResult(U256);
    fn overflowingDivEuclid(rhs: U256): OverflowResult(U256);
    fn overflowingRemEuclid(rhs: U256): OverflowResult(U256);
    fn overflowingDivRemEuclid(rhs: U256): OverflowDivRemResult(U256);
    fn overflowingNeg(): OverflowResult(U256);
    fn overflowingShl(rhs: u32): OverflowResult(U256);
    fn overflowingShr(rhs: u32): OverflowResult(U256);
    fn overflowingPow(exp: u32): OverflowResult(U256);
    fn checkedAdd(rhs: U256): U256?;
    fn checkedSub(rhs: U256): U256?;
    fn checkedMul(rhs: U256): U256?;
    fn checkedDiv(rhs: U256): U256?;
    fn checkedRem(rhs: U256): U256?;
    fn checkedDivRem(rhs: U256): DivRemResult(U256)?;
    fn checkedDivEuclid(rhs: U256): U256?;
    fn checkedRemEuclid(rhs: U256): U256?;
    fn checkedDivRemEuclid(rhs: U256): DivRemResult(U256)?;
    fn checkedNeg(): U256?;
    fn checkedShl(rhs: u32): U256?;
    fn checkedShr(rhs: u32): U256?;
    fn checkedPow(exp: u32): U256?;
    fn saturatingAdd(rhs: U256): U256;
    fn saturatingSub(rhs: U256): U256;
    fn saturatingMul(rhs: U256): U256;
    fn saturatingDiv(rhs: U256): U256;
    fn saturatingDivRem(rhs: U256): DivRemResult(U256);
    fn saturatingDivRemEuclid(rhs: U256): DivRemResult(U256);
    fn saturatingPow(exp: u32): U256;
    fn add(rhs: U256): U256;
    fn sub(rhs: U256): U256;
    fn mul(rhs: U256): U256;
    fn div(rhs: U256): U256;
    fn rem(rhs: U256): U256;
    fn divRem(rhs: U256): DivRemResult(U256);
    fn divEuclid(rhs: U256): U256;
    fn remEuclid(rhs: U256): U256;
    fn divRemEuclid(rhs: U256): DivRemResult(U256);
    fn pow(exp: u32): U256;
    fn shl(rhs: u32): U256;
    fn shr(rhs: u32): U256;
    fn absDiff(other: U256): U256;
    fn carryingAdd(rhs: U256, carry: bool): CarryResult(U256);
    fn borrowingSub(rhs: U256, borrow: bool): CarryResult(U256);
    fn wideningMul(rhs: U256): WideningMulResult(U256);
    fn divCeil(rhs: U256): U256;
    fn checkedNextMultipleOf(rhs: U256): U256?;
    fn midpoint(rhs: U256): U256;
    fn checkedIlog2(): u32?;
    fn checkedIlog10(): u32?;
    fn checkedIlog(base: U256): u32?;
    fn isqrt(): U256;
    fn hash64(): u64;
}

export class I256 {
    words: [2]i128,
    fn new(value: i128): I256;
    fn fromWords(hi: i128, lo: i128): I256;
    fn fromNative(v: i256): I256;
    fn toNative(): i256;
    fn intoWords(): struct { hi: i128, lo: i128 };
    fn low(): i128;
    fn lowMut(_: auto): &mut i128;
    fn high(): i128;
    fn highMut(_: auto): &mut i128;
    fn asU256(): U256;
    fn fromU256Bits(u: U256): I256;
    fn tryFromU256(u: U256): I256 ! TryFromIntError;
    fn tryIntoU256(): U256 ! TryFromIntError;
    fn fromI8(v: i8): I256;
    fn fromI16(v: i16): I256;
    fn fromI32(v: i32): I256;
    fn fromI64(v: i64): I256;
    fn fromIsize(v: isize): I256;
    fn fromU8(v: u8): I256;
    fn fromU16(v: u16): I256;
    fn fromU32(v: u32): I256;
    fn fromU64(v: u64): I256;
    fn fromU128(v: u128): I256;
    fn fromUsize(v: usize): I256;
    fn fromBool(v: bool): I256;
    fn fromBeBytes(bytes: [32]u8): I256;
    fn fromBeSlice(slice: &[]u8): I256 ! TryFromIntError;
    fn fromLeBytes(bytes: [32]u8): I256;
    fn fromLeSlice(slice: &[]u8): I256 ! TryFromIntError;
    fn fromNeBytes(bytes: [32]u8): I256;
    fn toBeBytes(): [32]u8;
    fn toLeBytes(): [32]u8;
    fn toNeBytes(): [32]u8;
    fn swapBytes(): I256;
    fn reverseBits(): I256;
    fn fromBe(x: I256): I256;
    fn fromLe(x: I256): I256;
    fn toBe(): I256;
    fn toLe(): I256;
    fn asI8(): i8;
    fn asI16(): i16;
    fn asI32(): i32;
    fn asI64(): i64;
    fn asI128(): i128;
    fn asIsize(): isize;
    fn asU8(): u8;
    fn asU16(): u16;
    fn asU32(): u32;
    fn asU64(): u64;
    fn asU128(): u128;
    fn asUsize(): usize;
    fn asF64(): f64;
    fn asF32(): f32;
    fn fromF64(v: f64): I256;
    fn fromF32(v: f32): I256;
    fn tryIntoI128(): i128 ! TryFromIntError;
    fn tryIntoI64(): i64 ! TryFromIntError;
    fn tryIntoI32(): i32 ! TryFromIntError;
    fn tryIntoI16(): i16 ! TryFromIntError;
    fn tryIntoI8(): i8 ! TryFromIntError;
    fn tryIntoU128(): u128 ! TryFromIntError;
    fn tryIntoU64(): u64 ! TryFromIntError;
    fn tryIntoU32(): u32 ! TryFromIntError;
    fn isZero(): bool;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn signum(): I256;
    fn eql(other: I256): bool;
    fn cmp(other: I256): Ordering;
    fn lt(other: I256): bool;
    fn le(other: I256): bool;
    fn gt(other: I256): bool;
    fn ge(other: I256): bool;
    fn min(other: I256): I256;
    fn max(other: I256): I256;
    fn clamp(lo: I256, hi: I256): I256;
    fn bitAnd(rhs: I256): I256;
    fn bitOr(rhs: I256): I256;
    fn bitXor(rhs: I256): I256;
    fn bitNot(): I256;
    fn countOnes(): u32;
    fn countZeros(): u32;
    fn leadingZeros(): u32;
    fn trailingZeros(): u32;
    fn leadingOnes(): u32;
    fn trailingOnes(): u32;
    fn rotateLeft(n: u32): I256;
    fn rotateRight(n: u32): I256;
    fn wrappingAdd(rhs: I256): I256;
    fn wrappingAddUnsigned(rhs: U256): I256;
    fn wrappingSub(rhs: I256): I256;
    fn wrappingSubUnsigned(rhs: U256): I256;
    fn wrappingMul(rhs: I256): I256;
    fn wrappingDiv(rhs: I256): I256;
    fn wrappingRem(rhs: I256): I256;
    fn wrappingDivRem(rhs: I256): DivRemResult(I256);
    fn wrappingDivRemEuclid(rhs: I256): DivRemResult(I256);
    fn wrappingDivEuclid(rhs: I256): I256;
    fn wrappingRemEuclid(rhs: I256): I256;
    fn wrappingNeg(): I256;
    fn wrappingAbs(): I256;
    fn unsignedAbs(): U256;
    fn absDiff(other: I256): U256;
    fn wrappingShl(rhs: u32): I256;
    fn wrappingShr(rhs: u32): I256;
    fn wrappingPow(exp: u32): I256;
    fn overflowingAdd(rhs: I256): OverflowResult(I256);
    fn overflowingAddUnsigned(rhs: U256): OverflowResult(I256);
    fn overflowingSub(rhs: I256): OverflowResult(I256);
    fn overflowingSubUnsigned(rhs: U256): OverflowResult(I256);
    fn overflowingMul(rhs: I256): OverflowResult(I256);
    fn overflowingDivRem(rhs: I256): OverflowDivRemResult(I256);
    fn overflowingDiv(rhs: I256): OverflowResult(I256);
    fn overflowingRem(rhs: I256): OverflowResult(I256);
    fn overflowingDivRemEuclid(rhs: I256): OverflowDivRemResult(I256);
    fn overflowingDivEuclid(rhs: I256): OverflowResult(I256);
    fn overflowingRemEuclid(rhs: I256): OverflowResult(I256);
    fn overflowingNeg(): OverflowResult(I256);
    fn overflowingAbs(): OverflowResult(I256);
    fn overflowingShl(rhs: u32): OverflowResult(I256);
    fn overflowingShr(rhs: u32): OverflowResult(I256);
    fn overflowingPow(exp: u32): OverflowResult(I256);
    fn checkedAdd(rhs: I256): I256?;
    fn checkedAddUnsigned(rhs: U256): I256?;
    fn checkedSub(rhs: I256): I256?;
    fn checkedSubUnsigned(rhs: U256): I256?;
    fn checkedMul(rhs: I256): I256?;
    fn checkedDivRem(rhs: I256): DivRemResult(I256)?;
    fn checkedDiv(rhs: I256): I256?;
    fn checkedRem(rhs: I256): I256?;
    fn checkedDivRemEuclid(rhs: I256): DivRemResult(I256)?;
    fn checkedDivEuclid(rhs: I256): I256?;
    fn checkedRemEuclid(rhs: I256): I256?;
    fn checkedNeg(): I256?;
    fn checkedAbs(): I256?;
    fn checkedShl(rhs: u32): I256?;
    fn checkedShr(rhs: u32): I256?;
    fn checkedPow(exp: u32): I256?;
    fn saturatingAdd(rhs: I256): I256;
    fn saturatingAddUnsigned(rhs: U256): I256;
    fn saturatingSub(rhs: I256): I256;
    fn saturatingSubUnsigned(rhs: U256): I256;
    fn saturatingNeg(): I256;
    fn saturatingAbs(): I256;
    fn saturatingMul(rhs: I256): I256;
    fn saturatingDivRem(rhs: I256): DivRemResult(I256);
    fn saturatingDiv(rhs: I256): I256;
    fn saturatingDivRemEuclid(rhs: I256): DivRemResult(I256);
    fn saturatingPow(exp: u32): I256;
    fn add(rhs: I256): I256;
    fn sub(rhs: I256): I256;
    fn mul(rhs: I256): I256;
    fn div(rhs: I256): I256;
    fn rem(rhs: I256): I256;
    fn divRem(rhs: I256): DivRemResult(I256);
    fn divEuclid(rhs: I256): I256;
    fn remEuclid(rhs: I256): I256;
    fn divRemEuclid(rhs: I256): DivRemResult(I256);
    fn neg(): I256;
    fn abs(): I256;
    fn pow(exp: u32): I256;
    fn shl(rhs: u32): I256;
    fn shr(rhs: u32): I256;
    fn midpoint(rhs: I256): I256;
    fn checkedIlog2(): u32?;
    fn checkedIlog10(): u32?;
    fn checkedIlog(base: I256): u32?;
    fn hash64(): u64;
}

export fn u256AsI256(u: U256): I256;
export fn u256TryFromI256(v: I256): U256 ! TryFromIntError;
export fn i256TryFromU256(v: U256): I256 ! TryFromIntError;
export fn u256WrappingAddSigned(u: U256, rhs: I256): U256;
export fn u256OverflowingAddSigned(u: U256, rhs: I256): OverflowResult(U256);
export fn u256CheckedAddSigned(u: U256, rhs: I256): U256?;
export fn u256SaturatingAddSigned(u: U256, rhs: I256): U256;
export fn asU256(val: auto): U256;
export fn asI256(val: auto): I256;
export fn sumU256(items: &[]U256): U256;
export fn checkedSumU256(items: &[]U256): U256?;
export fn productU256(items: &[]U256): U256;
export fn checkedProductU256(items: &[]U256): U256?;
export fn sumI256(items: &[]I256): I256;
export fn checkedSumI256(items: &[]I256): I256?;
export fn productI256(items: &[]I256): I256;
export fn checkedProductI256(items: &[]I256): I256?;
export class FormatOptions {
    radix: u32,
    uppercase: bool,
    alternate: bool,
    sign_plus: bool,
    min_width: usize,
    zero_pad: bool,
    fn decimal(): FormatOptions;
    fn lowerHex(): FormatOptions;
    fn upperHex(): FormatOptions;
    fn prefixedLowerHex(): FormatOptions;
    fn prefixedUpperHex(): FormatOptions;
    fn octal(): FormatOptions;
    fn binary(): FormatOptions;
}

export fn formatU256WithOptions(v: U256, opts: FormatOptions, dst: []u8): &[]u8 ! FormatError;
export fn formatU256Dec(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256Hex(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256UpperHex(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256HexPrefixed(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256UpperHexPrefixed(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256HexPadded64(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256Oct(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256Bin(v: U256, dst: []u8): &[]u8 ! FormatError;
export fn formatU256Radix(v: U256, radix: u32, uppercase: bool, dst: []u8): &[]u8 ! FormatError;
export fn formatU256DecAlloc(alloc: std.mem.Allocator, v: U256): []u8 ! FormatError;
export fn formatU256HexPrefixedAlloc(alloc: std.mem.Allocator, v: U256): []u8 ! FormatError;
export fn formatI256WithOptions(v: I256, opts: FormatOptions, dst: []u8): &[]u8 ! FormatError;
export fn formatI256SignedHexPrefixed(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256Dec(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256Hex(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256UpperHex(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256HexPrefixed(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256Oct(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256Bin(v: I256, dst: []u8): &[]u8 ! FormatError;
export fn formatI256DecAlloc(alloc: std.mem.Allocator, v: I256): []u8 ! FormatError;
export fn parseDigit(ch: u8, radix: u32): u32?;
export fn parseU256Radix(src: &[]u8, radix: u32): U256 ! ParseIntError;
export fn parseU256Dec(src: &[]u8): U256 ! ParseIntError;
export fn parseU256Hex(src: &[]u8): U256 ! ParseIntError;
export fn parseU256HexRaw(src: &[]u8): U256 ! ParseIntError;
export fn parseU256Prefixed(src: &[]u8): U256 ! ParseIntError;
export fn parseI256Radix(src: &[]u8, radix: u32): I256 ! ParseIntError;
export fn parseI256Dec(src: &[]u8): I256 ! ParseIntError;
export fn parseI256Hex(src: &[]u8): I256 ! ParseIntError;
export fn parseI256Prefixed(src: &[]u8): I256 ! ParseIntError;
export fn serializeU256Decimal(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256Decimal(src: &[]u8): U256 ! SerdeError;
export fn serializeI256Decimal(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeI256Decimal(src: &[]u8): I256 ! SerdeError;
export fn serializeU256Prefixed(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256Prefixed(src: &[]u8): U256 ! SerdeError;
export fn serializeI256Prefixed(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeI256Prefixed(src: &[]u8): I256 ! SerdeError;
export fn serializeU256Unprefixed(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256Unprefixed(src: &[]u8): U256 ! SerdeError;
export fn deserializeU256Flexible(src: &[]u8): U256 ! SerdeError;
export fn deserializeI256Flexible(src: &[]u8): I256 ! SerdeError;
export fn serializeU256HexWord(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeU256HexWordRaw(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeU256BytesBe(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256BytesBe(src: &[]u8): U256 ! SerdeError;
export fn serializeU256BytesLe(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256BytesLe(src: &[]u8): U256 ! SerdeError;
export fn serializeI256BytesBe(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeI256BytesBe(src: &[]u8): I256 ! SerdeError;
export fn serializeI256BytesLe(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeI256BytesLe(src: &[]u8): I256 ! SerdeError;
export class Limbs4 {
    limbs: [4]u64,
    fn fromU256(v: U256): Limbs4;
    fn toU256(): U256;
    fn activeLen(): usize;
    fn isZero(): bool;
    fn topLimbIndex(): usize?;
}

export class DivRemU64 {
    quot: U256,
    rem: u64,
}

export class DivRemU128 {
    quot: U256,
    rem: u128,
}

export fn udiv256By64(dividend: U256, divisor: u64): DivRemU64;
export fn checkedUdiv256By64(dividend: U256, divisor: u64): DivRemU64?;
export fn udiv256By128(dividend: U256, divisor: u128): DivRemU128;
export fn checkedUdiv256By128(dividend: U256, divisor: u128): DivRemU128?;
export fn udivmod4Knuth(dividend: U256, divisor: U256): DivRemResult(U256);
export fn remU512ByU256(high: U256, low: U256, modulus: U256): U256;
export fn addMod256(a: U256, b: U256, m: U256): U256;
export fn subMod256(a: U256, b: U256, m: U256): U256;
export fn mulMod256(a: U256, b: U256, m: U256): U256;
export fn expMod256(base: U256, exp: U256, m: U256): U256;
export fn gcd256(a_in: U256, b_in: U256): U256;
export fn checkedLcm256(a: U256, b: U256): U256?;
export fn invMod256(a: U256, m: U256): U256?;
export fn gweiToWei(gwei: U256): U256?;
export fn etherToWei(eth: U256): U256?;
export fn weiToGwei(wei: U256): struct { gwei: U256, rem_wei: U256 };
export fn weiToEther(wei: U256): struct { ether: U256, rem_wei: U256 };
export fn formatWeiAsEther(wei: U256, dst: []u8): &[]u8 ! FormatError;
export fn evmAdd(a: U256, b: U256): U256;
export fn evmMul(a: U256, b: U256): U256;
export fn evmSub(a: U256, b: U256): U256;
export fn evmDiv(a: U256, b: U256): U256;
export fn evmSdiv(a: U256, b: U256): U256;
export fn evmMod(a: U256, b: U256): U256;
export fn evmSmod(a: U256, b: U256): U256;
export fn evmAddMod(a: U256, b: U256, n: U256): U256;
export fn evmMulMod(a: U256, b: U256, n: U256): U256;
export fn evmExp(base: U256, exp: U256): U256;
export fn evmSignExtend(byte_idx: U256, x: U256): U256;
export fn evmLt(a: U256, b: U256): U256;
export fn evmGt(a: U256, b: U256): U256;
export fn evmSlt(a: U256, b: U256): U256;
export fn evmSgt(a: U256, b: U256): U256;
export fn evmEq(a: U256, b: U256): U256;
export fn evmIsZero(a: U256): U256;
export fn evmByte(i: U256, x: U256): U256;
export fn evmShl(shift: U256, value: U256): U256;
export fn evmShr(shift: U256, value: U256): U256;
export fn evmSar(shift: U256, value: U256): U256;
export fn toMinimalBeBytes(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn fromMinimalBeBytes(src: &[]u8): U256 ! SerdeError;
export fn fromBeBytesVar(src: &[]u8): U256 ! SerdeError;
export fn u256AddAssign(dst: &mut U256, rhs: U256);
export fn u256SubAssign(dst: &mut U256, rhs: U256);
export fn u256MulAssign(dst: &mut U256, rhs: U256);
export fn u256DivAssign(dst: &mut U256, rhs: U256);
export fn u256RemAssign(dst: &mut U256, rhs: U256);
export fn u256BitAndAssign(dst: &mut U256, rhs: U256);
export fn u256BitOrAssign(dst: &mut U256, rhs: U256);
export fn u256BitXorAssign(dst: &mut U256, rhs: U256);
export fn u256ShlAssign(dst: &mut U256, rhs: u32);
export fn u256ShrAssign(dst: &mut U256, rhs: u32);
export fn i256AddAssign(dst: &mut I256, rhs: I256);
export fn i256SubAssign(dst: &mut I256, rhs: I256);
export fn i256MulAssign(dst: &mut I256, rhs: I256);
export fn i256DivAssign(dst: &mut I256, rhs: I256);
export fn i256RemAssign(dst: &mut I256, rhs: I256);
export fn i256BitAndAssign(dst: &mut I256, rhs: I256);
export fn i256BitOrAssign(dst: &mut I256, rhs: I256);
export fn i256BitXorAssign(dst: &mut I256, rhs: I256);
export fn i256ShlAssign(dst: &mut I256, rhs: u32);
export fn i256ShrAssign(dst: &mut I256, rhs: u32);
export fn u256AddU64(a: U256, b: u64): U256;
export fn u256SubU64(a: U256, b: u64): U256;
export fn u256MulU64(a: U256, b: u64): U256;
export fn u256DivU64(a: U256, b: u64): U256;
export fn u256RemU64(a: U256, b: u64): u64;
export fn u256CheckedAddU64(a: U256, b: u64): U256?;
export fn u256CheckedSubU64(a: U256, b: u64): U256?;
export fn u256CheckedMulU64(a: U256, b: u64): U256?;
export fn u256CheckedDivU64(a: U256, b: u64): U256?;
export fn u256SaturatingAddU64(a: U256, b: u64): U256;
export fn u256SaturatingSubU64(a: U256, b: u64): U256;
export fn u256SaturatingMulU64(a: U256, b: u64): U256;
export fn u256AddU128(a: U256, b: u128): U256;
export fn u256SubU128(a: U256, b: u128): U256;
export fn u256MulU128(a: U256, b: u128): U256;
export fn u256DivU128(a: U256, b: u128): U256;
export fn u256RemU128(a: U256, b: u128): u128;
export fn u256CheckedAddU128(a: U256, b: u128): U256?;
export fn u256CheckedSubU128(a: U256, b: u128): U256?;
export fn u256CheckedMulU128(a: U256, b: u128): U256?;
export fn u256CheckedDivU128(a: U256, b: u128): U256?;
export fn u256SaturatingAddU128(a: U256, b: u128): U256;
export fn u256SaturatingSubU128(a: U256, b: u128): U256;
export fn u256SaturatingMulU128(a: U256, b: u128): U256;
export fn i256AddI64(a: I256, b: i64): I256;
export fn i256SubI64(a: I256, b: i64): I256;
export fn i256MulI64(a: I256, b: i64): I256;
export fn i256DivI64(a: I256, b: i64): I256;
export fn i256RemI64(a: I256, b: i64): i64;
export fn i256CheckedAddI64(a: I256, b: i64): I256?;
export fn i256CheckedSubI64(a: I256, b: i64): I256?;
export fn i256CheckedMulI64(a: I256, b: i64): I256?;
export fn i256CheckedDivI64(a: I256, b: i64): I256?;
export fn i256AddI128(a: I256, b: i128): I256;
export fn i256SubI128(a: I256, b: i128): I256;
export fn i256MulI128(a: I256, b: i128): I256;
export fn i256DivI128(a: I256, b: i128): I256;
export fn i256RemI128(a: I256, b: i128): i128;
export fn i256CheckedAddI128(a: I256, b: i128): I256?;
export fn i256CheckedSubI128(a: I256, b: i128): I256?;
export fn i256CheckedMulI128(a: I256, b: i128): I256?;
export fn i256CheckedDivI128(a: I256, b: i128): I256?;
export fn u256Bit(v: U256, idx: u32): bool;
export fn u256SetBit(v: U256, idx: u32): U256;
export fn u256ClearBit(v: U256, idx: u32): U256;
export fn u256ToggleBit(v: U256, idx: u32): U256;
export fn u256BitRange(v: U256, start: u32, width: u32): U256;
export fn i256Bit(v: I256, idx: u32): bool;
export fn u256UnboundedShl(v: U256, rhs: u32): U256;
export fn u256UnboundedShr(v: U256, rhs: u32): U256;
export fn i256UnboundedShl(v: I256, rhs: u32): I256;
export fn i256UnboundedShr(v: I256, rhs: u32): I256;
export enum SerdeFormat {
    Decimal,
    PrefixedHex,
    UnprefixedHex,
    PaddedHexWord,
    BytesBe,
    BytesLe,
    BytesNe,
    CompactBe
}

export class U256Codec {
    format: SerdeFormat,
    fn init(format: SerdeFormat): U256Codec;
    fn encode(v: U256, dst: []u8): &[]u8 ! SerdeError;
    fn decode(src: &[]u8): U256 ! SerdeError;
}

export class I256Codec {
    format: SerdeFormat,
    fn init(format: SerdeFormat): I256Codec;
    fn encode(v: I256, dst: []u8): &[]u8 ! SerdeError;
    fn decode(src: &[]u8): I256 ! SerdeError;
}

export fn serializeU256BytesNe(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256BytesNe(src: &[]u8): U256 ! SerdeError;
export fn serializeI256BytesNe(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeI256BytesNe(src: &[]u8): I256 ! SerdeError;
export fn deserializeU256FixedHex(src: &[]u8): U256 ! SerdeError;
export fn serializeI256Unprefixed(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeI256Unprefixed(src: &[]u8): I256 ! SerdeError;
export fn serializeU256UpperPrefixed(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeU256UpperUnprefixed(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeI256UpperHex(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeU256JsonHex(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeU256JsonDecimal(v: U256, dst: []u8): &[]u8 ! SerdeError;
export fn serializeI256JsonDecimal(v: I256, dst: []u8): &[]u8 ! SerdeError;
export fn deserializeU256Json(src: &[]u8): U256 ! SerdeError;
export fn deserializeI256Json(src: &[]u8): I256 ! SerdeError;
export fn encodeAbiU256Slice(values: &[]U256, dst: []u8): &[]u8 ! SerdeError;
export fn decodeAbiU256Slice(src: &[]u8, out: []U256): usize ! SerdeError;
export fn encodeAbiI256Slice(values: &[]I256, dst: []u8): &[]u8 ! SerdeError;
export fn decodeAbiI256Slice(src: &[]u8, out: []I256): usize ! SerdeError;
export class U512 {
    low: U256,
    high: U256,
    fn fromU256(v: U256): U512;
    fn fromHalves(high: U256, low: U256): U512;
    fn mulU256(a: U256, b: U256): U512;
    fn isZero(): bool;
    fn fitsInU256(): bool;
    fn tryIntoU256(): U256?;
    fn asU256(): U256;
    fn eql(other: U512): bool;
    fn cmp(other: U512): Ordering;
    fn lt(other: U512): bool;
    fn le(other: U512): bool;
    fn gt(other: U512): bool;
    fn ge(other: U512): bool;
    fn bitAnd(rhs: U512): U512;
    fn bitOr(rhs: U512): U512;
    fn bitXor(rhs: U512): U512;
    fn bitNot(): U512;
    fn leadingZeros(): u32;
    fn trailingZeros(): u32;
    fn countOnes(): u32;
    fn bitLength(): u32;
    fn overflowingAdd(rhs: U512): OverflowResult(U512);
    fn wrappingAdd(rhs: U512): U512;
    fn checkedAdd(rhs: U512): U512?;
    fn overflowingSub(rhs: U512): OverflowResult(U512);
    fn wrappingSub(rhs: U512): U512;
    fn checkedSub(rhs: U512): U512?;
    fn shl(shift: u32): U512;
    fn shr(shift: u32): U512;
    fn divRem(divisor: U512): DivRemResult(U512);
    fn checkedDivRem(divisor: U512): DivRemResult(U512)?;
    fn checkedDivByU256(divisor: U256): U256?;
    fn toBeBytes(): [64]u8;
    fn fromBeBytes(bytes: [64]u8): U512;
}

export fn mulDivFloor(a: U256, b: U256, denom: U256): U256?;
export fn mulDivCeil(a: U256, b: U256, denom: U256): U256?;
export fn u256StrictAdd(a: U256, b: U256): U256 ! ArithError;
export fn u256StrictSub(a: U256, b: U256): U256 ! ArithError;
export fn u256StrictMul(a: U256, b: U256): U256 ! ArithError;
export fn u256StrictDiv(a: U256, b: U256): U256 ! ArithError;
export fn u256StrictRem(a: U256, b: U256): U256 ! ArithError;
export fn u256StrictPow(a: U256, exp: u32): U256 ! ArithError;
export fn u256StrictShl(a: U256, rhs: u32): U256 ! ArithError;
export fn u256StrictShr(a: U256, rhs: u32): U256 ! ArithError;
export fn i256StrictAdd(a: I256, b: I256): I256 ! ArithError;
export fn i256StrictSub(a: I256, b: I256): I256 ! ArithError;
export fn i256StrictMul(a: I256, b: I256): I256 ! ArithError;
export fn i256StrictDiv(a: I256, b: I256): I256 ! ArithError;
export fn i256StrictRem(a: I256, b: I256): I256 ! ArithError;
export fn i256StrictNeg(a: I256): I256 ! ArithError;
export fn i256StrictAbs(a: I256): I256 ! ArithError;
export fn i256StrictPow(a: I256, exp: u32): I256 ! ArithError;
export fn u256CarryingMul(a: U256, b: U256, carry: U256): WideningMulResult(U256);
export fn u256CarryingMulAdd(a: U256, b: U256, add1: U256, add2: U256): WideningMulResult(U256);
export fn u256CheckedDivCeil(a: U256, b: U256): U256?;
export fn u256IsMultipleOf(a: U256, b: U256): bool;
export fn i256DivFloor(a: I256, b: I256): I256;
export fn i256DivCeil(a: I256, b: I256): I256;
export fn i256CheckedDivFloor(a: I256, b: I256): I256?;
export fn i256CheckedDivCeil(a: I256, b: I256): I256?;
export fn u256OverflowingSubSigned(u: U256, rhs: I256): OverflowResult(U256);
export fn u256CheckedSubSigned(u: U256, rhs: I256): U256?;
export fn u256SaturatingSubSigned(u: U256, rhs: I256): U256;
export class U256Range {
    cur: U256,
    end: U256,
    step: U256,
    done: bool,
    fn init(start: U256, end: U256): U256Range;
    fn initStep(start: U256, end: U256, step: U256): U256Range;
    fn next(_: auto): U256?;
}

export class I256Range {
    cur: I256,
    end: I256,
    step: I256,
    done: bool,
    fn init(start: I256, end: I256): I256Range;
    fn initStep(start: I256, end: I256, step: I256): I256Range;
    fn next(_: auto): I256?;
}

export fn u256FromStr(src: &[]u8): U256 ! ParseIntError;
export fn u256FromStrHex(src: &[]u8): U256 ! ParseIntError;
export fn u256FromStrPrefixed(src: &[]u8): U256 ! ParseIntError;
export fn u256FromStrRadix(src: &[]u8, radix: u32): U256 ! ParseIntError;
export fn i256FromStr(src: &[]u8): I256 ! ParseIntError;
export fn i256FromStrHex(src: &[]u8): I256 ! ParseIntError;
export fn i256FromStrPrefixed(src: &[]u8): I256 ! ParseIntError;
export fn i256FromStrRadix(src: &[]u8, radix: u32): I256 ! ParseIntError;
export fn u256ToString(alloc: std.mem.Allocator, v: U256): []u8 ! FormatError;
export fn u256ToHexString(alloc: std.mem.Allocator, v: U256): []u8 ! FormatError;
export fn i256ToString(alloc: std.mem.Allocator, v: I256): []u8 ! FormatError;
export fn wadMulDown(a: U256, b: U256): U256?;
export fn wadMulUp(a: U256, b: U256): U256?;
export fn wadMul(a: U256, b: U256): U256?;
export fn wadDivDown(a: U256, b: U256): U256?;
export fn wadDivUp(a: U256, b: U256): U256?;
export fn wadDiv(a: U256, b: U256): U256?;
export fn wadPow(base: U256, exp: u64): U256?;
export fn rayMulDown(a: U256, b: U256): U256?;
export fn rayMulUp(a: U256, b: U256): U256?;
export fn rayMul(a: U256, b: U256): U256?;
export fn rayDivDown(a: U256, b: U256): U256?;
export fn rayDivUp(a: U256, b: U256): U256?;
export fn rayDiv(a: U256, b: U256): U256?;
export fn rayPow(base: U256, exp: u64): U256?;
export fn wadToRay(wad: U256): U256?;
export fn rayToWad(ray: U256): U256;
export fn bpsOfDown(amount: U256, bps: U256): U256?;
export fn bpsOfUp(amount: U256, bps: U256): U256?;
export fn percentOfDown(amount: U256, pct: U256): U256?;
export fn percentOfUp(amount: U256, pct: U256): U256?;
export fn signedWadMul(a: I256, b: I256): I256?;
export fn signedWadDiv(a: I256, b: I256): I256?;
export class PrimeField256 {
    modulus: U256,
    fn init(p: U256): PrimeField256?;
    fn secp256k1(): PrimeField256;
    fn secp256k1Scalar(): PrimeField256;
    fn bn254Fq(): PrimeField256;
    fn bn254Fr(): PrimeField256;
    fn reduce(a: U256): U256;
    fn isCanonical(a: U256): bool;
    fn add(a: U256, b: U256): U256;
    fn sub(a: U256, b: U256): U256;
    fn neg(a: U256): U256;
    fn double(a: U256): U256;
    fn mul(a: U256, b: U256): U256;
    fn square(a: U256): U256;
    fn pow(a: U256, exp: U256): U256;
    fn inv(a: U256): U256?;
    fn div(a: U256, b: U256): U256?;
    fn legendre(a: U256): i8;
    fn isQuadraticResidue(a: U256): bool;
    fn sqrtMod3Mod4(a: U256): U256?;
    fn batchInvert(inputs: &[]U256, outputs: []U256): bool;
    fn dotProduct(a: &[]U256, b: &[]U256): U256;
    fn evalPoly(coeffs: &[]U256, x: U256): U256;
}

export class BitSet256Iter {
    remaining: U256,
    fn next(_: auto): u32?;
    fn countRemaining(): u32;
}

export class BitSet256 {
    bits: U256,
    fn empty(): BitSet256;
    fn full(): BitSet256;
    fn fromU256(mask: U256): BitSet256;
    fn singleton(idx: u32): BitSet256;
    fn lowMask(n: u32): BitSet256;
    fn toU256(): U256;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn count(): u32;
    fn contains(idx: u32): bool;
    fn insert(_: auto, idx: u32): bool;
    fn remove(_: auto, idx: u32): bool;
    fn toggle(_: auto, idx: u32);
    fn clear(_: auto);
    fn unionWith(other: BitSet256): BitSet256;
    fn intersectWith(other: BitSet256): BitSet256;
    fn differenceWith(other: BitSet256): BitSet256;
    fn symDiffWith(other: BitSet256): BitSet256;
    fn complement(): BitSet256;
    fn eql(other: BitSet256): bool;
    fn isSubsetOf(other: BitSet256): bool;
    fn isSupersetOf(other: BitSet256): bool;
    fn isDisjoint(other: BitSet256): bool;
    fn firstOne(): u32?;
    fn lastOne(): u32?;
    fn popFirst(_: auto): u32?;
    fn iter(): BitSet256Iter;
}


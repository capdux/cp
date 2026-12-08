// packages/simba/src/scalar/field.cp — Field, ClosedAdd/Sub/Mul/Div/Neg algebraic helpers.
// Ported from Rust `simba` 0.10.2 (`src/scalar/field.rs`).

import {
    RealF32,
    RealF64,
    realPowiF32,
    realPowiF64,
    realMulAddF32,
    realMulAddF64,
} from "./real.cp";
import {
    Complex32,
    Complex64,
} from "./complex.cp";

// ============================================================================
// Closed Arithmetic Operations for f32
// ============================================================================

pub fn closedAddF32(a: f32, b: f32): f32 { return a + b; }
pub fn closedSubF32(a: f32, b: f32): f32 { return a - b; }
pub fn closedMulF32(a: f32, b: f32): f32 { return a * b; }
pub fn closedDivF32(a: f32, b: f32): f32 { return a / b; }
pub fn closedNegF32(a: f32): f32 { return -a; }
pub fn closedAddAssignF32(dst: *f32, rhs: f32) { dst.* = dst.* + rhs; }
pub fn closedSubAssignF32(dst: *f32, rhs: f32) { dst.* = dst.* - rhs; }
pub fn closedMulAssignF32(dst: *f32, rhs: f32) { dst.* = dst.* * rhs; }
pub fn closedDivAssignF32(dst: *f32, rhs: f32) { dst.* = dst.* / rhs; }

// ============================================================================
// Closed Arithmetic Operations for f64
// ============================================================================

pub fn closedAddF64(a: f64, b: f64): f64 { return a + b; }
pub fn closedSubF64(a: f64, b: f64): f64 { return a - b; }
pub fn closedMulF64(a: f64, b: f64): f64 { return a * b; }
pub fn closedDivF64(a: f64, b: f64): f64 { return a / b; }
pub fn closedNegF64(a: f64): f64 { return -a; }
pub fn closedAddAssignF64(dst: *f64, rhs: f64) { dst.* = dst.* + rhs; }
pub fn closedSubAssignF64(dst: *f64, rhs: f64) { dst.* = dst.* - rhs; }
pub fn closedMulAssignF64(dst: *f64, rhs: f64) { dst.* = dst.* * rhs; }
pub fn closedDivAssignF64(dst: *f64, rhs: f64) { dst.* = dst.* / rhs; }

// ============================================================================
// Closed Arithmetic Operations for Integers
// ============================================================================

pub fn closedAddI32(a: i32, b: i32): i32 { return a + b; }
pub fn closedSubI32(a: i32, b: i32): i32 { return a - b; }
pub fn closedMulI32(a: i32, b: i32): i32 { return a * b; }
pub fn closedDivI32(a: i32, b: i32): i32 { return @divTrunc(a, b); }
pub fn closedNegI32(a: i32): i32 { return -a; }
pub fn closedAddAssignI32(dst: *i32, rhs: i32) { dst.* = dst.* + rhs; }
pub fn closedSubAssignI32(dst: *i32, rhs: i32) { dst.* = dst.* - rhs; }
pub fn closedMulAssignI32(dst: *i32, rhs: i32) { dst.* = dst.* * rhs; }
pub fn closedDivAssignI32(dst: *i32, rhs: i32) { dst.* = @divTrunc(dst.*, rhs); }

pub fn closedAddI64(a: i64, b: i64): i64 { return a + b; }
pub fn closedSubI64(a: i64, b: i64): i64 { return a - b; }
pub fn closedMulI64(a: i64, b: i64): i64 { return a * b; }
pub fn closedDivI64(a: i64, b: i64): i64 { return @divTrunc(a, b); }
pub fn closedNegI64(a: i64): i64 { return -a; }
pub fn closedAddAssignI64(dst: *i64, rhs: i64) { dst.* = dst.* + rhs; }
pub fn closedSubAssignI64(dst: *i64, rhs: i64) { dst.* = dst.* - rhs; }
pub fn closedMulAssignI64(dst: *i64, rhs: i64) { dst.* = dst.* * rhs; }
pub fn closedDivAssignI64(dst: *i64, rhs: i64) { dst.* = @divTrunc(dst.*, rhs); }

// ============================================================================
// Closed Arithmetic Operations for Complex32 / Complex64
// ============================================================================

pub fn closedAddComplex32(a: Complex32, b: Complex32): Complex32 { return a.add(b); }
pub fn closedSubComplex32(a: Complex32, b: Complex32): Complex32 { return a.sub(b); }
pub fn closedMulComplex32(a: Complex32, b: Complex32): Complex32 { return a.mul(b); }
pub fn closedDivComplex32(a: Complex32, b: Complex32): Complex32 { return a.div(b); }
pub fn closedNegComplex32(a: Complex32): Complex32 { return a.neg(); }
pub fn closedAddAssignComplex32(dst: *Complex32, rhs: Complex32) { dst.* = dst.*.add(rhs); }
pub fn closedSubAssignComplex32(dst: *Complex32, rhs: Complex32) { dst.* = dst.*.sub(rhs); }
pub fn closedMulAssignComplex32(dst: *Complex32, rhs: Complex32) { dst.* = dst.*.mul(rhs); }
pub fn closedDivAssignComplex32(dst: *Complex32, rhs: Complex32) { dst.* = dst.*.div(rhs); }

pub fn closedAddComplex64(a: Complex64, b: Complex64): Complex64 { return a.add(b); }
pub fn closedSubComplex64(a: Complex64, b: Complex64): Complex64 { return a.sub(b); }
pub fn closedMulComplex64(a: Complex64, b: Complex64): Complex64 { return a.mul(b); }
pub fn closedDivComplex64(a: Complex64, b: Complex64): Complex64 { return a.div(b); }
pub fn closedNegComplex64(a: Complex64): Complex64 { return a.neg(); }
pub fn closedAddAssignComplex64(dst: *Complex64, rhs: Complex64) { dst.* = dst.*.add(rhs); }
pub fn closedSubAssignComplex64(dst: *Complex64, rhs: Complex64) { dst.* = dst.*.sub(rhs); }
pub fn closedMulAssignComplex64(dst: *Complex64, rhs: Complex64) { dst.* = dst.*.mul(rhs); }
pub fn closedDivAssignComplex64(dst: *Complex64, rhs: Complex64) { dst.* = dst.*.div(rhs); }

// ============================================================================
// Field Trait-Equivalent Algebra Helpers
// ============================================================================

pub fn fieldZeroF32(): f32 { return 0.0; }
pub fn fieldOneF32(): f32 { return 1.0; }
pub fn fieldIsZeroF32(x: f32): bool { return x == 0.0; }
pub fn fieldIsOneF32(x: f32): bool { return x == 1.0; }
pub fn fieldRecipF32(x: f32): f32 { return 1.0 / x; }
pub fn fieldPowiF32(x: f32, n: i32): f32 { return realPowiF32(x, n); }
pub fn fieldFmaF32(a: f32, b: f32, c: f32): f32 { return realMulAddF32(a, b, c); }

pub fn fieldZeroF64(): f64 { return 0.0; }
pub fn fieldOneF64(): f64 { return 1.0; }
pub fn fieldIsZeroF64(x: f64): bool { return x == 0.0; }
pub fn fieldIsOneF64(x: f64): bool { return x == 1.0; }
pub fn fieldRecipF64(x: f64): f64 { return 1.0 / x; }
pub fn fieldPowiF64(x: f64, n: i32): f64 { return realPowiF64(x, n); }
pub fn fieldFmaF64(a: f64, b: f64, c: f64): f64 { return realMulAddF64(a, b, c); }

pub fn fieldZeroComplex32(): Complex32 { return Complex32.zero(); }
pub fn fieldOneComplex32(): Complex32 { return Complex32.one(); }
pub fn fieldIsZeroComplex32(z: Complex32): bool { return z.isZero(); }
pub fn fieldIsOneComplex32(z: Complex32): bool { return z.re == 1.0 && z.im == 0.0; }
pub fn fieldRecipComplex32(z: Complex32): Complex32 { return z.recip(); }
pub fn fieldPowiComplex32(z: Complex32, n: i32): Complex32 { return z.powi(n); }
pub fn fieldFmaComplex32(a: Complex32, b: Complex32, c: Complex32): Complex32 { return a.mulAdd(b, c); }

pub fn fieldZeroComplex64(): Complex64 { return Complex64.zero(); }
pub fn fieldOneComplex64(): Complex64 { return Complex64.one(); }
pub fn fieldIsZeroComplex64(z: Complex64): bool { return z.isZero(); }
pub fn fieldIsOneComplex64(z: Complex64): bool { return z.re == 1.0 && z.im == 0.0; }
pub fn fieldRecipComplex64(z: Complex64): Complex64 { return z.recip(); }
pub fn fieldPowiComplex64(z: Complex64, n: i32): Complex64 { return z.powi(n); }
pub fn fieldFmaComplex64(a: Complex64, b: Complex64, c: Complex64): Complex64 { return a.mulAdd(b, c); }

// ============================================================================
// Field Element Polymorphic Tagged Wrapper
// ============================================================================

pub enum FieldKind {
    F32,
    F64,
    C32,
    C64,
}

pub struct FieldElement {
    pub kind: FieldKind,
    pub re: f64,
    pub im: f64,

    pub static fn fromF32(v: f32): FieldElement {
        return FieldElement { kind: FieldKind.F32, re: v as f64, im: 0.0 };
    }

    pub static fn fromF64(v: f64): FieldElement {
        return FieldElement { kind: FieldKind.F64, re: v, im: 0.0 };
    }

    pub static fn fromRealF32(v: RealF32): FieldElement {
        return FieldElement { kind: FieldKind.F32, re: v.value as f64, im: 0.0 };
    }

    pub static fn fromRealF64(v: RealF64): FieldElement {
        return FieldElement { kind: FieldKind.F64, re: v.value, im: 0.0 };
    }

    pub static fn fromComplex32(z: Complex32): FieldElement {
        return FieldElement { kind: FieldKind.C32, re: z.re as f64, im: z.im as f64 };
    }

    pub static fn fromComplex64(z: Complex64): FieldElement {
        return FieldElement { kind: FieldKind.C64, re: z.re, im: z.im };
    }

    pub fn toComplex64(): Complex64 {
        return Complex64 { re: _.re, im: _.im };
    }

    pub fn toComplex32(): Complex32 {
        return Complex32 { re: _.re as f32, im: _.im as f32 };
    }

    pub fn toF64(): f64 {
        return _.re;
    }

    pub fn toF32(): f32 {
        return _.re as f32;
    }

    pub fn isZero(): bool {
        return _.re == 0.0 && _.im == 0.0;
    }

    pub fn add(other: FieldElement): FieldElement {
        const res: Complex64 = _.toComplex64().add(other.toComplex64());
        return FieldElement { kind: _.kind, re: res.re, im: res.im };
    }

    pub fn sub(other: FieldElement): FieldElement {
        const res: Complex64 = _.toComplex64().sub(other.toComplex64());
        return FieldElement { kind: _.kind, re: res.re, im: res.im };
    }

    pub fn mul(other: FieldElement): FieldElement {
        const res: Complex64 = _.toComplex64().mul(other.toComplex64());
        return FieldElement { kind: _.kind, re: res.re, im: res.im };
    }

    pub fn div(other: FieldElement): FieldElement {
        const res: Complex64 = _.toComplex64().div(other.toComplex64());
        return FieldElement { kind: _.kind, re: res.re, im: res.im };
    }

    pub fn neg(): FieldElement {
        return FieldElement { kind: _.kind, re: -_.re, im: -_.im };
    }

    pub fn conj(): FieldElement {
        return FieldElement { kind: _.kind, re: _.re, im: -_.im };
    }

    pub fn recip(): FieldElement {
        const res: Complex64 = _.toComplex64().recip();
        return FieldElement { kind: _.kind, re: res.re, im: res.im };
    }

    pub fn norm(): f64 {
        return _.toComplex64().norm();
    }
}

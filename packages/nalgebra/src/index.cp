// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Unified public exports for @cap/nalgebra (1:1 port of Rust nalgebra).
// Re-exports all 36 submodules across base, geometry, linalg, sparse, debug/io/proptest,
// and third_party (alga, mint, glam, encase) plus thin legacy mint-compatible wrappers.

export * from "./scalar.cp";
export * from "./dimension.cp";
export * from "./storage.cp";
export * from "./coordinates.cp";
export * from "./vector.cp";
export * from "./vector_f32.cp";
export * from "./matrix_static.cp";
export * from "./matrix_f32.cp";
export * from "./matrix_dynamic.cp";
export * from "./blas.cp";
export * from "./cg.cp";
export * from "./statistics_simba.cp";
export * from "./point.cp";
export * from "./translation_scale.cp";
export * from "./rotation.cp";
export * from "./quaternion.cp";
export * from "./dual_quaternion.cp";
export * from "./unit_complex.cp";
export * from "./isometry.cp";
export * from "./similarity.cp";
export * from "./transform.cp";
export * from "./projection_reflection.cp";
export * from "./geometry_f32.cp";
export * from "./householder_givens.cp";
export * from "./lu.cp";
export * from "./qr.cp";
export * from "./cholesky_ldl.cp";
export * from "./svd.cp";
export * from "./eigen.cp";
export * from "./schur.cp";
export * from "./exp_convolution.cp";
export * from "./complex_linalg.cp";
export * from "./sparse_matrix.cp";
export * from "./debug_io_proptest.cp";
export * from "./third_party_alga.cp";
export * from "./third_party_interop.cp";

import {
    Vector2 as MintVector2,
    Vector3 as MintVector3,
    Vector4 as MintVector4,
    RowMatrix2 as MintRowMatrix2Legacy,
    RowMatrix3 as MintRowMatrix3Legacy,
    RowMatrix4 as MintRowMatrix4Legacy,
} from "../../mint/src/index.cp";
export {
    Vector2 as MintVector2,
    Vector3 as MintVector3,
    Vector4 as MintVector4,
    RowMatrix2 as MintRowMatrix2Legacy,
    RowMatrix3 as MintRowMatrix3Legacy,
    RowMatrix4 as MintRowMatrix4Legacy,
} from "../../mint/src/index.cp";
import { na_sqrt } from "./scalar.cp";

/// Legacy thin wrapper: 2D vector addition.
pub fn vec2Add(a: MintVector2, b: MintVector2): MintVector2 {
    return MintVector2.new(a.x + b.x, a.y + b.y);
}

/// Legacy thin wrapper: 2D vector subtraction.
pub fn vec2Sub(a: MintVector2, b: MintVector2): MintVector2 {
    return MintVector2.new(a.x - b.x, a.y - b.y);
}

/// Legacy thin wrapper: 2D vector scalar multiplication.
pub fn vec2Scale(v: MintVector2, s: f64): MintVector2 {
    return MintVector2.new(v.x * s, v.y * s);
}

/// Legacy thin wrapper: 2D vector Euclidean norm.
pub fn vec2Norm(v: MintVector2): f64 {
    return na_sqrt(v.lenSq());
}

/// Legacy thin wrapper: 3D vector addition.
pub fn vec3Add(a: MintVector3, b: MintVector3): MintVector3 {
    return MintVector3.new(a.x + b.x, a.y + b.y, a.z + b.z);
}

/// Legacy thin wrapper: 3D vector subtraction.
pub fn vec3Sub(a: MintVector3, b: MintVector3): MintVector3 {
    return MintVector3.new(a.x - b.x, a.y - b.y, a.z - b.z);
}

/// Legacy thin wrapper: 3D vector scalar multiplication.
pub fn vec3Scale(v: MintVector3, s: f64): MintVector3 {
    return MintVector3.new(v.x * s, v.y * s, v.z * s);
}

/// Legacy thin wrapper: 3D vector Euclidean norm.
pub fn vec3Norm(v: MintVector3): f64 {
    return na_sqrt(v.lenSq());
}

/// Legacy thin wrapper: 3D vector normalization.
pub fn vec3Normalize(v: MintVector3): MintVector3? {
    let n = vec3Norm(v);
    if (n <= 1.0e-15) { return null; }
    return MintVector3.new(v.x / n, v.y / n, v.z / n);
}

/// Legacy thin wrapper: 3D vector linear interpolation.
pub fn vec3Lerp(a: MintVector3, b: MintVector3, t: f64): MintVector3 {
    return MintVector3.new(
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
    );
}

/// Legacy thin wrapper: 3D Euclidean distance.
pub fn vec3Distance(a: MintVector3, b: MintVector3): f64 {
    return vec3Norm(vec3Sub(a, b));
}

/// Legacy thin wrapper: 2x2 row-matrix multiplication.
pub fn mat2Mul(a: MintRowMatrix2Legacy, b: MintRowMatrix2Legacy): MintRowMatrix2Legacy {
    let bt = b.transpose();
    return MintRowMatrix2Legacy {
        x: MintVector2.new(a.x.dot(bt.x), a.x.dot(bt.y)),
        y: MintVector2.new(a.y.dot(bt.x), a.y.dot(bt.y)),
    };
}

/// Legacy thin wrapper: 2x2 row-matrix inverse.
pub fn mat2Inverse(m: MintRowMatrix2Legacy): MintRowMatrix2Legacy? {
    let d = m.det();
    let ad = if (d < 0.0) { -d } else { d };
    if (ad <= 1.0e-15) { return null; }
    let inv = 1.0 / d;
    return MintRowMatrix2Legacy {
        x: MintVector2.new(m.y.y * inv, -m.x.y * inv),
        y: MintVector2.new(-m.y.x * inv, m.x.x * inv),
    };
}

/// Legacy thin wrapper: 3x3 row-matrix determinant.
pub fn mat3Det(m: MintRowMatrix3Legacy): f64 {
    let c0 = m.y.y * m.z.z - m.y.z * m.z.y;
    let c1 = m.y.x * m.z.z - m.y.z * m.z.x;
    let c2 = m.y.x * m.z.y - m.y.y * m.z.x;
    return m.x.x * c0 - m.x.y * c1 + m.x.z * c2;
}

/// Legacy thin wrapper: 3x3 row-matrix multiplication.
pub fn mat3Mul(a: MintRowMatrix3Legacy, b: MintRowMatrix3Legacy): MintRowMatrix3Legacy {
    let bt = b.transpose();
    return MintRowMatrix3Legacy {
        x: MintVector3.new(a.x.dot(bt.x), a.x.dot(bt.y), a.x.dot(bt.z)),
        y: MintVector3.new(a.y.dot(bt.x), a.y.dot(bt.y), a.y.dot(bt.z)),
        z: MintVector3.new(a.z.dot(bt.x), a.z.dot(bt.y), a.z.dot(bt.z)),
    };
}

/// Legacy thin wrapper: 3x3 row-matrix inverse.
pub fn mat3Inverse(m: MintRowMatrix3Legacy): MintRowMatrix3Legacy? {
    let d = mat3Det(m);
    let ad = if (d < 0.0) { -d } else { d };
    if (ad <= 1.0e-15) { return null; }
    let inv = 1.0 / d;
    return MintRowMatrix3Legacy {
        x: MintVector3.new(
            (m.y.y * m.z.z - m.y.z * m.z.y) * inv,
            (m.x.z * m.z.y - m.x.y * m.z.z) * inv,
            (m.x.y * m.y.z - m.x.z * m.y.y) * inv,
        ),
        y: MintVector3.new(
            (m.y.z * m.z.x - m.y.x * m.z.z) * inv,
            (m.x.x * m.z.z - m.x.z * m.z.x) * inv,
            (m.x.z * m.y.x - m.x.x * m.y.z) * inv,
        ),
        z: MintVector3.new(
            (m.y.x * m.z.y - m.y.y * m.z.x) * inv,
            (m.x.y * m.z.x - m.x.x * m.z.y) * inv,
            (m.x.x * m.y.y - m.x.y * m.y.x) * inv,
        ),
    };
}

/// Legacy thin wrapper: 4x4 row-matrix multiplication.
pub fn mat4Mul(a: MintRowMatrix4Legacy, b: MintRowMatrix4Legacy): MintRowMatrix4Legacy {
    let bt = b.transpose();
    return MintRowMatrix4Legacy {
        x: MintVector4.new(a.x.dot(bt.x), a.x.dot(bt.y), a.x.dot(bt.z), a.x.dot(bt.w)),
        y: MintVector4.new(a.y.dot(bt.x), a.y.dot(bt.y), a.y.dot(bt.z), a.y.dot(bt.w)),
        z: MintVector4.new(a.z.dot(bt.x), a.z.dot(bt.y), a.z.dot(bt.z), a.z.dot(bt.w)),
        w: MintVector4.new(a.w.dot(bt.x), a.w.dot(bt.y), a.w.dot(bt.z), a.w.dot(bt.w)),
    };
}

/// Legacy thin wrapper: 4x4 translation matrix.
pub fn mat4Translation(tx: f64, ty: f64, tz: f64): MintRowMatrix4Legacy {
    return MintRowMatrix4Legacy {
        x: MintVector4.new(1.0, 0.0, 0.0, tx),
        y: MintVector4.new(0.0, 1.0, 0.0, ty),
        z: MintVector4.new(0.0, 0.0, 1.0, tz),
        w: MintVector4.new(0.0, 0.0, 0.0, 1.0),
    };
}

/// Legacy thin wrapper: 4x4 scaling matrix.
pub fn mat4Scaling(sx: f64, sy: f64, sz: f64): MintRowMatrix4Legacy {
    return MintRowMatrix4Legacy {
        x: MintVector4.new(sx, 0.0, 0.0, 0.0),
        y: MintVector4.new(0.0, sy, 0.0, 0.0),
        z: MintVector4.new(0.0, 0.0, sz, 0.0),
        w: MintVector4.new(0.0, 0.0, 0.0, 1.0),
    };
}

/// Legacy thin wrapper: 4x4 point transformation.
pub fn mat4TransformPoint(m: MintRowMatrix4Legacy, p: MintVector3): MintVector3 {
    let r = m.mulVec4(MintVector4.new(p.x, p.y, p.z, 1.0));
    return MintVector3.new(r.x, r.y, r.z);
}

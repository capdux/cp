// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Third-party interop conversions for `mint`, `glam`, and `encase` (WGSL shader
import { na_abs, NA_EPSILON } from "./scalar.cp";
// layout alignment & serialization), migrating all 7 glam/mint macro_rules!
// ported 1:1 from nalgebra::third_party::{mint, glam, encase}.

import { Vector2, Vector3, Vector4, UnitVector2, UnitVector3 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point2, Point3 } from "./point.cp";
import { Translation2, Translation3 } from "./translation_scale.cp";
import { Quaternion, UnitQuaternion } from "./quaternion.cp";

const FEATURE_MINT: bool = true;
const FEATURE_GLAM: bool = true;
const FEATURE_ENCASE: bool = true;

/// Mint-compatible 2D vector layout (`mint::Vector2<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintVec2 {
    /// X coordinate.
    pub x: f64;
    /// Y coordinate.
    pub y: f64;
}

/// Mint-compatible 3D vector layout (`mint::Vector3<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintVec3 {
    /// X coordinate.
    pub x: f64;
    /// Y coordinate.
    pub y: f64;
    /// Z coordinate.
    pub z: f64;
}

/// Mint-compatible 4D vector layout (`mint::Vector4<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintVec4 {
    /// X coordinate.
    pub x: f64;
    /// Y coordinate.
    pub y: f64;
    /// Z coordinate.
    pub z: f64;
    /// W coordinate.
    pub w: f64;
}

/// Mint-compatible quaternion layout (`mint::Quaternion<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintQuat {
    /// Scalar part `s`.
    pub s: f64;
    /// Vector imaginary part `v`.
    pub v: MintVec3;
}

/// Migrated `impl_from_into_mint_1D!` macro helper: `Vector2 <-> MintVec2`.
@cfg(FEATURE_MINT)
pub fn mint_from_vec2(v: Vector2): MintVec2 {
    return MintVec2{ x: v.x, y: v.y };
}

/// Migrated `impl_from_into_mint_1D!` macro helper: `MintVec2 -> Vector2`.
@cfg(FEATURE_MINT)
pub fn mint_to_vec2(m: MintVec2): Vector2 {
    return Vector2.new(m.x, m.y);
}

/// Migrated `impl_from_into_mint_1D!` macro helper: `Vector3 -> MintVec3`.
@cfg(FEATURE_MINT)
pub fn mint_from_vec3(v: Vector3): MintVec3 {
    return MintVec3{ x: v.x, y: v.y, z: v.z };
}

/// Migrated `impl_from_into_mint_1D!` macro helper: `MintVec3 -> Vector3`.
@cfg(FEATURE_MINT)
pub fn mint_to_vec3(m: MintVec3): Vector3 {
    return Vector3.new(m.x, m.y, m.z);
}

/// Migrated `impl_from_into_mint_1D!` (point) macro helper: `Point3 -> MintVec3`.
@cfg(FEATURE_MINT)
pub fn mint_from_point3(p: Point3): MintVec3 {
    return MintVec3{ x: p.coords.x, y: p.coords.y, z: p.coords.z };
}

/// Migrated `impl_from_into_mint_1D!` (point) macro helper: `MintVec3 -> Point3`.
@cfg(FEATURE_MINT)
pub fn mint_to_point3(m: MintVec3): Point3 {
    return Point3.new(m.x, m.y, m.z);
}

/// Convert `Quaternion` to `MintQuat`.
@cfg(FEATURE_MINT)
pub fn mint_from_quaternion(q: Quaternion): MintQuat {
    return MintQuat{
        s: q.coords.w,
        v: MintVec3{ x: q.coords.x, y: q.coords.y, z: q.coords.z },
    };
}

/// Convert `MintQuat` to `Quaternion`.
@cfg(FEATURE_MINT)
pub fn mint_to_quaternion(m: MintQuat): Quaternion {
    return Quaternion.new(m.s, m.v.x, m.v.y, m.v.z);
}

/// Migrated `impl_from_into_mint_2D!` macro helper: `Matrix3` to column-major `[9]f64`.
@cfg(FEATURE_MINT)
pub fn mint_from_mat3(m: Matrix3): [9]f64 {
    return m.data;
}

/// Migrated `impl_from_into_mint_2D!` macro helper: `Matrix4` to column-major `[16]f64`.
@cfg(FEATURE_MINT)
pub fn mint_from_mat4(m: Matrix4): [16]f64 {
    return m.data;
}

/// Glam-compatible double-precision 3D vector (`glam::DVec3`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDVec3 {
    /// X coordinate.
    pub x: f64;
    /// Y coordinate.
    pub y: f64;
    /// Z coordinate.
    pub z: f64;
}

/// Glam-compatible double-precision 4x4 matrix (`glam::DMat4`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDMat4 {
    /// Column-major 16 entries.
    pub cols: [16]f64;
}

/// Migrated `impl_vec_conversion!` macro helper (`third_party/glam`): `Vector3 <-> GlamDVec3`.
@cfg(FEATURE_GLAM)
pub fn glam_from_vec3(v: Vector3): GlamDVec3 {
    return GlamDVec3{ x: v.x, y: v.y, z: v.z };
}

/// Migrated `impl_vec_conversion!` macro helper: `GlamDVec3 -> Vector3`.
@cfg(FEATURE_GLAM)
pub fn glam_to_vec3(g: GlamDVec3): Vector3 {
    return Vector3.new(g.x, g.y, g.z);
}

/// Migrated `impl_unit_vec_conversion!` macro helper: `UnitVector3 -> GlamDVec3`.
@cfg(FEATURE_GLAM)
pub fn glam_from_unit_vec3(u: UnitVector3): GlamDVec3 {
    return GlamDVec3{ x: u.value.x, y: u.value.y, z: u.value.z };
}

/// Migrated `impl_point_conversion!` macro helper: `Point3 -> GlamDVec3`.
@cfg(FEATURE_GLAM)
pub fn glam_from_point3(p: Point3): GlamDVec3 {
    return GlamDVec3{ x: p.coords.x, y: p.coords.y, z: p.coords.z };
}

/// Migrated `impl_translation_conversion!` macro helper: `Translation3 -> GlamDVec3`.
@cfg(FEATURE_GLAM)
pub fn glam_from_translation3(t: Translation3): GlamDVec3 {
    return GlamDVec3{ x: t.vector.x, y: t.vector.y, z: t.vector.z };
}

/// Convert `Matrix4` to `GlamDMat4`.
@cfg(FEATURE_GLAM)
pub fn glam_from_mat4(m: Matrix4): GlamDMat4 {
    return GlamDMat4{ cols: m.data };
}

/// Convert `GlamDMat4` to `Matrix4`.
@cfg(FEATURE_GLAM)
pub fn glam_to_mat4(g: GlamDMat4): Matrix4 {
    return Matrix4{ data: g.cols };
}

/// WGSL `encase` shader buffer layout metadata (`nalgebra::third_party::encase`).
@cfg(FEATURE_ENCASE)
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EncaseLayout {
    /// Required byte alignment (`4`, `8`, or `16`).
    pub alignment: usize;
    /// Byte size in WGSL uniform/storage buffers.
    pub byte_size: usize;
    /// Column stride in bytes for matrix types.
    pub col_stride: usize;

    /// Compute WGSL `encase` layout for a `rows x cols` `f32` matrix.
    pub static fn for_mat_f32(nr: usize, nc: usize): EncaseLayout {
        let align: usize = if (nr == 2) { 8 } else { 16 };
        let stride = if (nr == 2) { 8 } else { 16 };
        return EncaseLayout{ alignment: align, byte_size: stride * nc, col_stride: stride };
    }

    /// Compute WGSL `encase` layout for a `len`-component `f32` vector.
    pub static fn for_vec_f32(len: usize): EncaseLayout {
        let align: usize = if (len <= 1) { 4 } else if (len == 2) { 8 } else { 16 };
        return EncaseLayout{ alignment: align, byte_size: len * 4, col_stride: 0 };
    }
}
/// Glam-compatible double-precision 2D vector (`glam::DVec2`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDVec2 {
    /// X coordinate.
    pub x: f64;
    /// Y coordinate.
    pub y: f64;
}

/// Glam-compatible double-precision 4D vector (`glam::DVec4`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDVec4 {
    /// X coordinate.
    pub x: f64;
    /// Y coordinate.
    pub y: f64;
    /// Z coordinate.
    pub z: f64;
    /// W coordinate.
    pub w: f64;
}

/// Glam-compatible double-precision quaternion (`glam::DQuat`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDQuat {
    /// X imaginary part.
    pub x: f64;
    /// Y imaginary part.
    pub y: f64;
    /// Z imaginary part.
    pub z: f64;
    /// W scalar part.
    pub w: f64;
}

/// Glam-compatible double-precision 3x3 matrix (`glam::DMat3`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDMat3 {
    /// Column-major 9 entries.
    pub cols: [9]f64;
}

/// Glam-compatible double-precision 2x2 matrix (`glam::DMat2`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDMat2 {
    /// Column-major 4 entries.
    pub cols: [4]f64;
}

/// Convert `Vector2` to `GlamDVec2`.
@cfg(FEATURE_GLAM)
pub fn glam_from_vec2(v: Vector2): GlamDVec2 { return GlamDVec2{ x: v.x, y: v.y }; }
/// Convert `GlamDVec2` to `Vector2`.
@cfg(FEATURE_GLAM)
pub fn glam_to_vec2(g: GlamDVec2): Vector2 { return Vector2.new(g.x, g.y); }
/// Convert `Vector4` to `GlamDVec4`.
@cfg(FEATURE_GLAM)
pub fn glam_from_vec4(v: Vector4): GlamDVec4 { return GlamDVec4{ x: v.x, y: v.y, z: v.z, w: v.w }; }
/// Convert `GlamDVec4` to `Vector4`.
@cfg(FEATURE_GLAM)
pub fn glam_to_vec4(g: GlamDVec4): Vector4 { return Vector4.new(g.x, g.y, g.z, g.w); }
/// Convert `UnitQuaternion` to `GlamDQuat`.
@cfg(FEATURE_GLAM)
pub fn glam_from_unit_quat(q: UnitQuaternion): GlamDQuat {
    return GlamDQuat{ x: q.q.coords.x, y: q.q.coords.y, z: q.q.coords.z, w: q.q.coords.w };
}
/// Convert `GlamDQuat` to `UnitQuaternion`.
@cfg(FEATURE_GLAM)
pub fn glam_to_unit_quat(g: GlamDQuat): UnitQuaternion {
    return UnitQuaternion.from_quaternion(Quaternion.new(g.w, g.x, g.y, g.z));
}
/// Convert `Matrix2` to `GlamDMat2`.
@cfg(FEATURE_GLAM)
pub fn glam_from_mat2(m: Matrix2): GlamDMat2 { return GlamDMat2{ cols: m.data }; }
/// Convert `GlamDMat2` to `Matrix2`.
@cfg(FEATURE_GLAM)
pub fn glam_to_mat2(g: GlamDMat2): Matrix2 { return Matrix2{ data: g.cols }; }
/// Convert `Matrix3` to `GlamDMat3`.
@cfg(FEATURE_GLAM)
pub fn glam_from_mat3(m: Matrix3): GlamDMat3 { return GlamDMat3{ cols: m.data }; }
/// Convert `GlamDMat3` to `Matrix3`.
@cfg(FEATURE_GLAM)
pub fn glam_to_mat3(g: GlamDMat3): Matrix3 { return Matrix3{ data: g.cols }; }
/// Convert `Point2` to `GlamDVec2`.
@cfg(FEATURE_GLAM)
pub fn glam_from_point2(p: Point2): GlamDVec2 { return GlamDVec2{ x: p.coords.x, y: p.coords.y }; }
/// Convert `Translation2` to `GlamDVec2`.
@cfg(FEATURE_GLAM)
pub fn glam_from_translation2(t: Translation2): GlamDVec2 { return GlamDVec2{ x: t.vector.x, y: t.vector.y }; }
/// Convert `UnitVector2` to `GlamDVec2`.
@cfg(FEATURE_GLAM)
pub fn glam_from_unit_vec2(u: UnitVector2): GlamDVec2 { return GlamDVec2{ x: u.value.x, y: u.value.y }; }

/// Pack a `Matrix3` into WGSL std140/encase padded `f32` array (3 columns x 4 floats = 12 floats).
@cfg(FEATURE_ENCASE)
pub fn encase_pack_mat3_f32(m: Matrix3): [12]f32 {
    let out: [12]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, 0.0 as f32,
        m.data[3] as f32, m.data[4] as f32, m.data[5] as f32, 0.0 as f32,
        m.data[6] as f32, m.data[7] as f32, m.data[8] as f32, 0.0 as f32,
    ];
    return out;
}

/// Unpack a WGSL std140/encase padded 12-float array back into `Matrix3`.
@cfg(FEATURE_ENCASE)
pub fn encase_unpack_mat3_f32(buf: [12]f32): Matrix3 {
    let d: [9]f64 = [
        buf[0] as f64, buf[1] as f64, buf[2] as f64,
        buf[4] as f64, buf[5] as f64, buf[6] as f64,
        buf[8] as f64, buf[9] as f64, buf[10] as f64,
    ];
    return Matrix3{ data: d };
}

/// Pack a `Matrix4` into tightly-packed 16 `f32` WGSL uniform entries.
@cfg(FEATURE_ENCASE)
pub fn encase_pack_mat4_f32(m: Matrix4): [16]f32 {
    let out: [16]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32,
        m.data[4] as f32, m.data[5] as f32, m.data[6] as f32, m.data[7] as f32,
        m.data[8] as f32, m.data[9] as f32, m.data[10] as f32, m.data[11] as f32,
        m.data[12] as f32, m.data[13] as f32, m.data[14] as f32, m.data[15] as f32,
    ];
    return out;
}

/// Mint-compatible row-major 2x2 matrix (`mint::RowMatrix2<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintRowMatrix2 {
    /// Row 0.
    pub x: MintVec2;
    /// Row 1.
    pub y: MintVec2;
}

/// Mint-compatible row-major 3x3 matrix (`mint::RowMatrix3<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintRowMatrix3 {
    /// Row 0.
    pub x: MintVec3;
    /// Row 1.
    pub y: MintVec3;
    /// Row 2.
    pub z: MintVec3;
}

/// Mint-compatible row-major 4x4 matrix (`mint::RowMatrix4<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintRowMatrix4 {
    /// Row 0.
    pub x: MintVec4;
    /// Row 1.
    pub y: MintVec4;
    /// Row 2.
    pub z: MintVec4;
    /// Row 3.
    pub w: MintVec4;
}

/// Convert `Matrix2` to `MintRowMatrix2`.
@cfg(FEATURE_MINT)
pub fn mint_row_mat2_from_mat2(m: Matrix2): MintRowMatrix2 {
    return MintRowMatrix2{
        x: MintVec2{ x: m.get(0, 0), y: m.get(0, 1) },
        y: MintVec2{ x: m.get(1, 0), y: m.get(1, 1) },
    };
}

/// Convert `MintRowMatrix2` to `Matrix2`.
@cfg(FEATURE_MINT)
pub fn mat2_from_mint_row_mat2(m: MintRowMatrix2): Matrix2 {
    return Matrix2.new(m.x.x, m.x.y, m.y.x, m.y.y);
}

/// Convert `Matrix3` to `MintRowMatrix3`.
@cfg(FEATURE_MINT)
pub fn mint_row_mat3_from_mat3(m: Matrix3): MintRowMatrix3 {
    return MintRowMatrix3{
        x: MintVec3{ x: m.get(0, 0), y: m.get(0, 1), z: m.get(0, 2) },
        y: MintVec3{ x: m.get(1, 0), y: m.get(1, 1), z: m.get(1, 2) },
        z: MintVec3{ x: m.get(2, 0), y: m.get(2, 1), z: m.get(2, 2) },
    };
}

/// Convert `MintRowMatrix3` to `Matrix3`.
@cfg(FEATURE_MINT)
pub fn mat3_from_mint_row_mat3(m: MintRowMatrix3): Matrix3 {
    return Matrix3.new(
        m.x.x, m.x.y, m.x.z,
        m.y.x, m.y.y, m.y.z,
        m.z.x, m.z.y, m.z.z,
    );
}

/// Convert `Matrix4` to `MintRowMatrix4`.
@cfg(FEATURE_MINT)
pub fn mint_row_mat4_from_mat4(m: Matrix4): MintRowMatrix4 {
    return MintRowMatrix4{
        x: MintVec4{ x: m.get(0, 0), y: m.get(0, 1), z: m.get(0, 2), w: m.get(0, 3) },
        y: MintVec4{ x: m.get(1, 0), y: m.get(1, 1), z: m.get(1, 2), w: m.get(1, 3) },
        z: MintVec4{ x: m.get(2, 0), y: m.get(2, 1), z: m.get(2, 2), w: m.get(2, 3) },
        w: MintVec4{ x: m.get(3, 0), y: m.get(3, 1), z: m.get(3, 2), w: m.get(3, 3) },
    };
}

/// Convert `MintRowMatrix4` to `Matrix4`.
@cfg(FEATURE_MINT)
pub fn mat4_from_mint_row_mat4(m: MintRowMatrix4): Matrix4 {
    return Matrix4.new(
        m.x.x, m.x.y, m.x.z, m.x.w,
        m.y.x, m.y.y, m.y.z, m.y.w,
        m.z.x, m.z.y, m.z.z, m.z.w,
        m.w.x, m.w.y, m.w.z, m.w.w,
    );
}

/// Glam-compatible single-precision 2D/3D/4D vectors and quaternion (`glam v0.30..v0.33`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamVec2 {
    /// X coordinate.
    pub x: f32;
    /// Y coordinate.
    pub y: f32;
}

/// Glam single-precision 3D vector (`glam::Vec3`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamVec3 {
    /// X coordinate.
    pub x: f32;
    /// Y coordinate.
    pub y: f32;
    /// Z coordinate.
    pub z: f32;
}

/// Glam single-precision 4D vector (`glam::Vec4`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamVec4 {
    /// X coordinate.
    pub x: f32;
    /// Y coordinate.
    pub y: f32;
    /// Z coordinate.
    pub z: f32;
    /// W coordinate.
    pub w: f32;
}

/// Glam single-precision quaternion (`glam::Quat`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamQuat {
    /// X imaginary part.
    pub x: f32;
    /// Y imaginary part.
    pub y: f32;
    /// Z imaginary part.
    pub z: f32;
    /// W scalar part.
    pub w: f32;
}

/// Glam double-precision 3D affine transform (`glam::DAffine3`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDAffine3 {
    /// Linear 3x3 matrix part.
    pub matrix3: GlamDMat3;
    /// Translation 3D vector part.
    pub translation: GlamDVec3;

    /// Convert to homogeneous `Matrix4`.
    pub fn to_mat4(): Matrix4 {
        let m = glam_to_mat3(_.matrix3);
        return Matrix4.new(
            m.get(0, 0), m.get(0, 1), m.get(0, 2), _.translation.x,
            m.get(1, 0), m.get(1, 1), m.get(1, 2), _.translation.y,
            m.get(2, 0), m.get(2, 1), m.get(2, 2), _.translation.z,
            0.0, 0.0, 0.0, 1.0,
        );
    }
}

/// Mint-compatible column-major 2x2 matrix (`mint::ColumnMatrix2<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintColumnMatrix2 {
    /// Column 0.
    pub x: MintVec2;
    /// Column 1.
    pub y: MintVec2;
}

/// Mint-compatible column-major 3x3 matrix (`mint::ColumnMatrix3<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintColumnMatrix3 {
    /// Column 0.
    pub x: MintVec3;
    /// Column 1.
    pub y: MintVec3;
    /// Column 2.
    pub z: MintVec3;
}

/// Mint-compatible column-major 4x4 matrix (`mint::ColumnMatrix4<f64>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintColumnMatrix4 {
    /// Column 0.
    pub x: MintVec4;
    /// Column 1.
    pub y: MintVec4;
    /// Column 2.
    pub z: MintVec4;
    /// Column 3.
    pub w: MintVec4;
}

/// Convert `Matrix2` to `MintColumnMatrix2`.
@cfg(FEATURE_MINT)
pub fn mint_col_mat2_from_mat2(m: Matrix2): MintColumnMatrix2 {
    return MintColumnMatrix2{
        x: MintVec2{ x: m.get(0, 0), y: m.get(1, 0) },
        y: MintVec2{ x: m.get(0, 1), y: m.get(1, 1) },
    };
}

/// Convert `MintColumnMatrix2` to `Matrix2`.
@cfg(FEATURE_MINT)
pub fn mat2_from_mint_col_mat2(m: MintColumnMatrix2): Matrix2 {
    return Matrix2.new(m.x.x, m.y.x, m.x.y, m.y.y);
}

/// Convert `Matrix3` to `MintColumnMatrix3`.
@cfg(FEATURE_MINT)
pub fn mint_col_mat3_from_mat3(m: Matrix3): MintColumnMatrix3 {
    return MintColumnMatrix3{
        x: MintVec3{ x: m.get(0, 0), y: m.get(1, 0), z: m.get(2, 0) },
        y: MintVec3{ x: m.get(0, 1), y: m.get(1, 1), z: m.get(2, 1) },
        z: MintVec3{ x: m.get(0, 2), y: m.get(1, 2), z: m.get(2, 2) },
    };
}

/// Convert `MintColumnMatrix3` to `Matrix3`.
@cfg(FEATURE_MINT)
pub fn mat3_from_mint_col_mat3(m: MintColumnMatrix3): Matrix3 {
    return Matrix3.new(
        m.x.x, m.y.x, m.z.x,
        m.x.y, m.y.y, m.z.y,
        m.x.z, m.y.z, m.z.z,
    );
}

/// Convert `Matrix4` to `MintColumnMatrix4`.
@cfg(FEATURE_MINT)
pub fn mint_col_mat4_from_mat4(m: Matrix4): MintColumnMatrix4 {
    return MintColumnMatrix4{
        x: MintVec4{ x: m.get(0, 0), y: m.get(1, 0), z: m.get(2, 0), w: m.get(3, 0) },
        y: MintVec4{ x: m.get(0, 1), y: m.get(1, 1), z: m.get(2, 1), w: m.get(3, 1) },
        z: MintVec4{ x: m.get(0, 2), y: m.get(1, 2), z: m.get(2, 2), w: m.get(3, 2) },
        w: MintVec4{ x: m.get(0, 3), y: m.get(1, 3), z: m.get(2, 3), w: m.get(3, 3) },
    };
}

/// Convert `MintColumnMatrix4` to `Matrix4`.
@cfg(FEATURE_MINT)
pub fn mat4_from_mint_col_mat4(m: MintColumnMatrix4): Matrix4 {
    return Matrix4.new(
        m.x.x, m.y.x, m.z.x, m.w.x,
        m.x.y, m.y.y, m.z.y, m.w.y,
        m.x.z, m.y.z, m.z.z, m.w.z,
        m.x.w, m.y.w, m.z.w, m.w.w,
    );
}

/// Glam single-precision 2x2, 3x3, 4x4 matrices (`glam::Mat2`, `glam::Mat3`, `glam::Mat4`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamMat2 {
    /// Column-major 4 floats.
    pub cols: [4]f32;
}

/// Glam single-precision 3x3 matrix (`glam::Mat3`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamMat3 {
    /// Column-major 9 floats.
    pub cols: [9]f32;
}

/// Glam single-precision 4x4 matrix (`glam::Mat4`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamMat4 {
    /// Column-major 16 floats.
    pub cols: [16]f32;
}

/// Glam double-precision 2D affine transform (`glam::DAffine2`).
@cfg(FEATURE_GLAM)
@[Copy, Clone, Debug, PartialEq]
pub struct GlamDAffine2 {
    /// Linear 2x2 matrix part.
    pub matrix2: GlamDMat2;
    /// 2D translation part.
    pub translation: GlamDVec2;

    /// Convert to homogeneous `Matrix3`.
    pub fn to_mat3(): Matrix3 {
        let m = glam_to_mat2(_.matrix2);
        return Matrix3.new(
            m.get(0, 0), m.get(0, 1), _.translation.x,
            m.get(1, 0), m.get(1, 1), _.translation.y,
            0.0, 0.0, 1.0,
        );
    }
}

/// Pack a `Vector3` into a 16-byte aligned WGSL `vec3<f32>` padded 4-float array.
@cfg(FEATURE_ENCASE)
pub fn encase_pack_vec3_f32(v: Vector3): [4]f32 {
    let out: [4]f32 = [v.x as f32, v.y as f32, v.z as f32, 0.0 as f32];
    return out;
}

/// Unpack a 4-float WGSL padded array back into `Vector3`.
@cfg(FEATURE_ENCASE)
pub fn encase_unpack_vec3_f32(buf: [4]f32): Vector3 {
    return Vector3.new(buf[0] as f64, buf[1] as f64, buf[2] as f64);
}

/// Pack a `Vector4` into 4 `f32` WGSL uniform entries.
@cfg(FEATURE_ENCASE)
pub fn encase_pack_vec4_f32(v: Vector4): [4]f32 {
    let out: [4]f32 = [v.x as f32, v.y as f32, v.z as f32, v.w as f32];
    return out;
}

/// Unpack 4 `f32` WGSL uniform entries back into `Vector4`.
@cfg(FEATURE_ENCASE)
pub fn encase_unpack_vec4_f32(buf: [4]f32): Vector4 {
    return Vector4.new(buf[0] as f64, buf[1] as f64, buf[2] as f64, buf[3] as f64);
}

/// Mint-compatible single-precision 2D vector (`mint::Vector2<f32>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintVec2f32 {
    /// X coordinate.
    pub x: f32;
    /// Y coordinate.
    pub y: f32;
}

/// Mint-compatible single-precision 3D vector (`mint::Vector3<f32>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintVec3f32 {
    /// X coordinate.
    pub x: f32;
    /// Y coordinate.
    pub y: f32;
    /// Z coordinate.
    pub z: f32;
}

/// Mint-compatible single-precision 4D vector (`mint::Vector4<f32>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintVec4f32 {
    /// X coordinate.
    pub x: f32;
    /// Y coordinate.
    pub y: f32;
    /// Z coordinate.
    pub z: f32;
    /// W coordinate.
    pub w: f32;
}

/// Mint-compatible single-precision quaternion (`mint::Quaternion<f32>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintQuatf32 {
    /// Scalar part.
    pub s: f32;
    /// Imaginary 3D vector part.
    pub v: MintVec3f32;
}

/// Mint-compatible Euler angles (`mint::EulerAngles<f64, IntraXYZ>`).
@cfg(FEATURE_MINT)
@[Copy, Clone, Debug, PartialEq]
pub struct MintEulerAngles {
    /// First angle (a / roll).
    pub a: f64;
    /// Second angle (b / pitch).
    pub b: f64;
    /// Third angle (c / yaw).
    pub c: f64;
}

/// Convert `Vector2` to `MintVec2f32`.
@cfg(FEATURE_MINT)
pub fn mint_f32_from_vec2(v: Vector2): MintVec2f32 { return MintVec2f32{ x: v.x as f32, y: v.y as f32 }; }
/// Convert `MintVec2f32` to `Vector2`.
@cfg(FEATURE_MINT)
pub fn vec2_from_mint_f32(m: MintVec2f32): Vector2 { return Vector2.new(m.x as f64, m.y as f64); }
/// Convert `Vector3` to `MintVec3f32`.
@cfg(FEATURE_MINT)
pub fn mint_f32_from_vec3(v: Vector3): MintVec3f32 {
    return MintVec3f32{ x: v.x as f32, y: v.y as f32, z: v.z as f32 };
}
/// Convert `MintVec3f32` to `Vector3`.
@cfg(FEATURE_MINT)
pub fn vec3_from_mint_f32(m: MintVec3f32): Vector3 { return Vector3.new(m.x as f64, m.y as f64, m.z as f64); }
/// Convert `Vector4` to `MintVec4f32`.
@cfg(FEATURE_MINT)
pub fn mint_f32_from_vec4(v: Vector4): MintVec4f32 {
    return MintVec4f32{ x: v.x as f32, y: v.y as f32, z: v.z as f32, w: v.w as f32 };
}
/// Convert `MintVec4f32` to `Vector4`.
@cfg(FEATURE_MINT)
pub fn vec4_from_mint_f32(m: MintVec4f32): Vector4 {
    return Vector4.new(m.x as f64, m.y as f64, m.z as f64, m.w as f64);
}
/// Convert `Quaternion` to `MintQuatf32`.
@cfg(FEATURE_MINT)
pub fn mint_f32_from_quat(q: Quaternion): MintQuatf32 {
    return MintQuatf32{
        s: q.coords.w as f32,
        v: MintVec3f32{ x: q.coords.x as f32, y: q.coords.y as f32, z: q.coords.z as f32 },
    };
}
/// Convert `MintQuatf32` to `Quaternion`.
@cfg(FEATURE_MINT)
pub fn quat_from_mint_f32(m: MintQuatf32): Quaternion {
    return Quaternion.new(m.s as f64, m.v.x as f64, m.v.y as f64, m.v.z as f64);
}

/// Convert `Vector2` to `GlamVec2` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_vec2(v: Vector2): GlamVec2 { return GlamVec2{ x: v.x as f32, y: v.y as f32 }; }
/// Convert `GlamVec2` to `Vector2`.
@cfg(FEATURE_GLAM)
pub fn vec2_from_glam_f32(g: GlamVec2): Vector2 { return Vector2.new(g.x as f64, g.y as f64); }
/// Convert `Vector3` to `GlamVec3` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_vec3(v: Vector3): GlamVec3 {
    return GlamVec3{ x: v.x as f32, y: v.y as f32, z: v.z as f32 };
}
/// Convert `GlamVec3` to `Vector3`.
@cfg(FEATURE_GLAM)
pub fn vec3_from_glam_f32(g: GlamVec3): Vector3 { return Vector3.new(g.x as f64, g.y as f64, g.z as f64); }
/// Convert `Vector4` to `GlamVec4` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_vec4(v: Vector4): GlamVec4 {
    return GlamVec4{ x: v.x as f32, y: v.y as f32, z: v.z as f32, w: v.w as f32 };
}
/// Convert `GlamVec4` to `Vector4`.
@cfg(FEATURE_GLAM)
pub fn vec4_from_glam_f32(g: GlamVec4): Vector4 {
    return Vector4.new(g.x as f64, g.y as f64, g.z as f64, g.w as f64);
}
/// Convert `UnitQuaternion` to `GlamQuat` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_uquat(q: UnitQuaternion): GlamQuat {
    return GlamQuat{
        x: q.q.coords.x as f32,
        y: q.q.coords.y as f32,
        z: q.q.coords.z as f32,
        w: q.q.coords.w as f32,
    };
}
/// Convert `GlamQuat` to `UnitQuaternion`.
@cfg(FEATURE_GLAM)
pub fn uquat_from_glam_f32(g: GlamQuat): UnitQuaternion {
    return UnitQuaternion.from_quaternion(Quaternion.new(g.w as f64, g.x as f64, g.y as f64, g.z as f64));
}
/// Convert `Matrix2` to `GlamMat2` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_mat2(m: Matrix2): GlamMat2 {
    let d: [4]f32 = [m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32];
    return GlamMat2{ cols: d };
}
/// Convert `Matrix3` to `GlamMat3` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_mat3(m: Matrix3): GlamMat3 {
    let d: [9]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32,
        m.data[3] as f32, m.data[4] as f32, m.data[5] as f32,
        m.data[6] as f32, m.data[7] as f32, m.data[8] as f32,
    ];
    return GlamMat3{ cols: d };
}
/// Convert `Matrix4` to `GlamMat4` (`f32`).
@cfg(FEATURE_GLAM)
pub fn glam_f32_from_mat4(m: Matrix4): GlamMat4 {
    let d: [16]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32,
        m.data[4] as f32, m.data[5] as f32, m.data[6] as f32, m.data[7] as f32,
        m.data[8] as f32, m.data[9] as f32, m.data[10] as f32, m.data[11] as f32,
        m.data[12] as f32, m.data[13] as f32, m.data[14] as f32, m.data[15] as f32,
    ];
    return GlamMat4{ cols: d };
}

/// Static 2x2 diagonal matrix (`InteropDiagMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct InteropDiagMat2 {
    /// Main diagonal entries.
    pub diag: [2]f64;

    /// Identity diagonal 2x2 matrix.
    pub static fn identity(): InteropDiagMat2 {
        let d: [2]f64 = [1.0, 1.0];
        return InteropDiagMat2{ diag: d };
    }

    /// Zero diagonal 2x2 matrix.
    pub static fn zeros(): InteropDiagMat2 {
        let d: [2]f64 = [0.0, 0.0];
        return InteropDiagMat2{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 2) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 2) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: InteropDiagMat2): InteropDiagMat2 {
        let out = InteropDiagMat2.zeros();
        let k: usize = 0;
        while (k < 2) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): InteropDiagMat2? {
        let out = InteropDiagMat2.zeros();
        let k: usize = 0;
        while (k < 2) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[2]f64` vector.
    pub fn mul_vec_buf(v: [2]f64): [2]f64 {
        let out: [2]f64 = [0.0, 0.0];
        let k: usize = 0;
        while (k < 2) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 3x3 diagonal matrix (`InteropDiagMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct InteropDiagMat3 {
    /// Main diagonal entries.
    pub diag: [3]f64;

    /// Identity diagonal 3x3 matrix.
    pub static fn identity(): InteropDiagMat3 {
        let d: [3]f64 = [1.0, 1.0, 1.0];
        return InteropDiagMat3{ diag: d };
    }

    /// Zero diagonal 3x3 matrix.
    pub static fn zeros(): InteropDiagMat3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return InteropDiagMat3{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 3) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: InteropDiagMat3): InteropDiagMat3 {
        let out = InteropDiagMat3.zeros();
        let k: usize = 0;
        while (k < 3) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): InteropDiagMat3? {
        let out = InteropDiagMat3.zeros();
        let k: usize = 0;
        while (k < 3) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[3]f64` vector.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 3) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 4x4 diagonal matrix (`InteropDiagMat4`).
@[Copy, Clone, Debug, PartialEq]
pub struct InteropDiagMat4 {
    /// Main diagonal entries.
    pub diag: [4]f64;

    /// Identity diagonal 4x4 matrix.
    pub static fn identity(): InteropDiagMat4 {
        let d: [4]f64 = [1.0, 1.0, 1.0, 1.0];
        return InteropDiagMat4{ diag: d };
    }

    /// Zero diagonal 4x4 matrix.
    pub static fn zeros(): InteropDiagMat4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return InteropDiagMat4{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 4) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 4) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: InteropDiagMat4): InteropDiagMat4 {
        let out = InteropDiagMat4.zeros();
        let k: usize = 0;
        while (k < 4) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): InteropDiagMat4? {
        let out = InteropDiagMat4.zeros();
        let k: usize = 0;
        while (k < 4) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[4]f64` vector.
    pub fn mul_vec_buf(v: [4]f64): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 4) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}

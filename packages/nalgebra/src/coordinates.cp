// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Coordinate accessors (X, XY, XYZ, XYZW, XYZWA, XYZWAB), vector swizzling,
// and matrix/column/row/parallel iterators ported 1:1 from
// nalgebra::base::{coordinates, swizzle, iter, par_iter}.

import { MatrixShape, MatrixStrides } from "./dimension.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_RAYON: bool = true;
const FEATURE_SERDE: bool = true;

/// 1D coordinate access view (`nalgebra::base::coordinates::X<T>`).
///
/// Migrated from `coords_impl!` and `deref_impl!` macros in `nalgebra::base::coordinates`.
@[Copy, Clone, Debug, PartialEq]
pub struct X {
    /// First Cartesian coordinate.
    pub x: f64;

    /// Construct a 1D coordinate view.
    pub static fn new(x_val: f64): X {
        return X{ x: x_val };
    }

    /// Return coordinate as 1-element array.
    pub fn as_array(): [1]f64 {
        let arr: [1]f64 = [_.x];
        return arr;
    }

    /// Swizzle `xx` returning a 2D coordinate view.
    pub fn xx(): XY {
        return XY{ x: _.x, y: _.x };
    }

    /// Swizzle `xxx` returning a 3D coordinate view.
    pub fn xxx(): XYZ {
        return XYZ{ x: _.x, y: _.x, z: _.x };
    }

    /// Swizzle `xxxx` returning a 4D coordinate view.
    pub fn xxxx(): XYZW {
        return XYZW{ x: _.x, y: _.x, z: _.x, w: _.x };
    }
}

/// 2D coordinate access view (`nalgebra::base::coordinates::XY<T>`).
///
/// Migrated from `coords_impl!` and `deref_impl!` macros in `nalgebra::base::coordinates`.
@[Copy, Clone, Debug, PartialEq]
pub struct XY {
    /// First Cartesian coordinate.
    pub x: f64;
    /// Second Cartesian coordinate.
    pub y: f64;

    /// Construct a 2D coordinate view.
    pub static fn new(x_val: f64, y_val: f64): XY {
        return XY{ x: x_val, y: y_val };
    }

    /// Return coordinates as 2-element array.
    pub fn as_array(): [2]f64 {
        let arr: [2]f64 = [_.x, _.y];
        return arr;
    }

    /// 2-component swizzles (`nalgebra::base::swizzle`).
    pub fn xx(): XY { return XY{ x: _.x, y: _.x }; }
    /// Swizzle `xy`.
    pub fn xy(): XY { return XY{ x: _.x, y: _.y }; }
    /// Swizzle `yx`.
    pub fn yx(): XY { return XY{ x: _.y, y: _.x }; }
    /// Swizzle `yy`.
    pub fn yy(): XY { return XY{ x: _.y, y: _.y }; }

    /// 3-component swizzles from 2D coordinates.
    pub fn xxx(): XYZ { return XYZ{ x: _.x, y: _.x, z: _.x }; }
    /// Swizzle `xxy`.
    pub fn xxy(): XYZ { return XYZ{ x: _.x, y: _.x, z: _.y }; }
    /// Swizzle `xyx`.
    pub fn xyx(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.x }; }
    /// Swizzle `xyy`.
    pub fn xyy(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.y }; }
    /// Swizzle `yxx`.
    pub fn yxx(): XYZ { return XYZ{ x: _.y, y: _.x, z: _.x }; }
    /// Swizzle `yxy`.
    pub fn yxy(): XYZ { return XYZ{ x: _.y, y: _.x, z: _.y }; }
    /// Swizzle `yyx`.
    pub fn yyx(): XYZ { return XYZ{ x: _.y, y: _.y, z: _.x }; }
    /// Swizzle `yyy`.
    pub fn yyy(): XYZ { return XYZ{ x: _.y, y: _.y, z: _.y }; }

    /// 4-component swizzles from 2D coordinates.
    pub fn xyxy(): XYZW { return XYZW{ x: _.x, y: _.y, z: _.x, w: _.y }; }
    /// Swizzle `xyyx`.
    pub fn xyyx(): XYZW { return XYZW{ x: _.x, y: _.y, z: _.y, w: _.x }; }
    /// Swizzle `xxyy`.
    pub fn xxyy(): XYZW { return XYZW{ x: _.x, y: _.x, z: _.y, w: _.y }; }
    /// Swizzle `yxyx`.
    pub fn yxyx(): XYZW { return XYZW{ x: _.y, y: _.x, z: _.y, w: _.x }; }
}

/// 3D coordinate access view (`nalgebra::base::coordinates::XYZ<T>`).
///
/// Migrated from `coords_impl!` and `deref_impl!` macros in `nalgebra::base::coordinates`.
@[Copy, Clone, Debug, PartialEq]
pub struct XYZ {
    /// First Cartesian coordinate.
    pub x: f64;
    /// Second Cartesian coordinate.
    pub y: f64;
    /// Third Cartesian coordinate.
    pub z: f64;

    /// Construct a 3D coordinate view.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64): XYZ {
        return XYZ{ x: x_val, y: y_val, z: z_val };
    }

    /// Return coordinates as 3-element array.
    pub fn as_array(): [3]f64 {
        let arr: [3]f64 = [_.x, _.y, _.z];
        return arr;
    }

    /// Swizzle `xx`.
    pub fn xx(): XY { return XY{ x: _.x, y: _.x }; }
    /// Swizzle `xy`.
    pub fn xy(): XY { return XY{ x: _.x, y: _.y }; }
    /// Swizzle `xz`.
    pub fn xz(): XY { return XY{ x: _.x, y: _.z }; }
    /// Swizzle `yx`.
    pub fn yx(): XY { return XY{ x: _.y, y: _.x }; }
    /// Swizzle `yy`.
    pub fn yy(): XY { return XY{ x: _.y, y: _.y }; }
    /// Swizzle `yz`.
    pub fn yz(): XY { return XY{ x: _.y, y: _.z }; }
    /// Swizzle `zx`.
    pub fn zx(): XY { return XY{ x: _.z, y: _.x }; }
    /// Swizzle `zy`.
    pub fn zy(): XY { return XY{ x: _.z, y: _.y }; }
    /// Swizzle `zz`.
    pub fn zz(): XY { return XY{ x: _.z, y: _.z }; }

    /// Swizzle `xxx`.
    pub fn xxx(): XYZ { return XYZ{ x: _.x, y: _.x, z: _.x }; }
    /// Swizzle `xxy`.
    pub fn xxy(): XYZ { return XYZ{ x: _.x, y: _.x, z: _.y }; }
    /// Swizzle `xxz`.
    pub fn xxz(): XYZ { return XYZ{ x: _.x, y: _.x, z: _.z }; }
    /// Swizzle `xyx`.
    pub fn xyx(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.x }; }
    /// Swizzle `xyy`.
    pub fn xyy(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.y }; }
    /// Swizzle `xyz`.
    pub fn xyz(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.z }; }
    /// Swizzle `xzx`.
    pub fn xzx(): XYZ { return XYZ{ x: _.x, y: _.z, z: _.x }; }
    /// Swizzle `xzy`.
    pub fn xzy(): XYZ { return XYZ{ x: _.x, y: _.z, z: _.y }; }
    /// Swizzle `xzz`.
    pub fn xzz(): XYZ { return XYZ{ x: _.x, y: _.z, z: _.z }; }

    /// Swizzle `yxx`.
    pub fn yxx(): XYZ { return XYZ{ x: _.y, y: _.x, z: _.x }; }
    /// Swizzle `yxy`.
    pub fn yxy(): XYZ { return XYZ{ x: _.y, y: _.x, z: _.y }; }
    /// Swizzle `yxz`.
    pub fn yxz(): XYZ { return XYZ{ x: _.y, y: _.x, z: _.z }; }
    /// Swizzle `yyx`.
    pub fn yyx(): XYZ { return XYZ{ x: _.y, y: _.y, z: _.x }; }
    /// Swizzle `yyy`.
    pub fn yyy(): XYZ { return XYZ{ x: _.y, y: _.y, z: _.y }; }
    /// Swizzle `yyz`.
    pub fn yyz(): XYZ { return XYZ{ x: _.y, y: _.y, z: _.z }; }
    /// Swizzle `yzx`.
    pub fn yzx(): XYZ { return XYZ{ x: _.y, y: _.z, z: _.x }; }
    /// Swizzle `yzy`.
    pub fn yzy(): XYZ { return XYZ{ x: _.y, y: _.z, z: _.y }; }
    /// Swizzle `yzz`.
    pub fn yzz(): XYZ { return XYZ{ x: _.y, y: _.z, z: _.z }; }

    /// Swizzle `zxx`.
    pub fn zxx(): XYZ { return XYZ{ x: _.z, y: _.x, z: _.x }; }
    /// Swizzle `zxy`.
    pub fn zxy(): XYZ { return XYZ{ x: _.z, y: _.x, z: _.y }; }
    /// Swizzle `zxz`.
    pub fn zxz(): XYZ { return XYZ{ x: _.z, y: _.x, z: _.z }; }
    /// Swizzle `zyx`.
    pub fn zyx(): XYZ { return XYZ{ x: _.z, y: _.y, z: _.x }; }
    /// Swizzle `zyy`.
    pub fn zyy(): XYZ { return XYZ{ x: _.z, y: _.y, z: _.y }; }
    /// Swizzle `zyz`.
    pub fn zyz(): XYZ { return XYZ{ x: _.z, y: _.y, z: _.z }; }
    /// Swizzle `zzx`.
    pub fn zzx(): XYZ { return XYZ{ x: _.z, y: _.z, z: _.x }; }
    /// Swizzle `zzy`.
    pub fn zzy(): XYZ { return XYZ{ x: _.z, y: _.z, z: _.y }; }
    /// Swizzle `zzz`.
    pub fn zzz(): XYZ { return XYZ{ x: _.z, y: _.z, z: _.z }; }

    /// Swizzle `xyzx`.
    pub fn xyzx(): XYZW { return XYZW{ x: _.x, y: _.y, z: _.z, w: _.x }; }
    /// Swizzle `xyzy`.
    pub fn xyzy(): XYZW { return XYZW{ x: _.x, y: _.y, z: _.z, w: _.y }; }
    /// Swizzle `xyzz`.
    pub fn xyzz(): XYZW { return XYZW{ x: _.x, y: _.y, z: _.z, w: _.z }; }
}

/// 4D coordinate access view (`nalgebra::base::coordinates::XYZW<T>`).
///
/// Migrated from `coords_impl!` and `deref_impl!` macros in `nalgebra::base::coordinates`.
@[Copy, Clone, Debug, PartialEq]
pub struct XYZW {
    /// First coordinate.
    pub x: f64;
    /// Second coordinate.
    pub y: f64;
    /// Third coordinate.
    pub z: f64;
    /// Fourth coordinate.
    pub w: f64;

    /// Construct a 4D coordinate view.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64, w_val: f64): XYZW {
        return XYZW{ x: x_val, y: y_val, z: z_val, w: w_val };
    }

    /// Return coordinates as 4-element array.
    pub fn as_array(): [4]f64 {
        let arr: [4]f64 = [_.x, _.y, _.z, _.w];
        return arr;
    }

    /// Swizzle `xy`.
    pub fn xy(): XY { return XY{ x: _.x, y: _.y }; }
    /// Swizzle `xz`.
    pub fn xz(): XY { return XY{ x: _.x, y: _.z }; }
    /// Swizzle `xw`.
    pub fn xw(): XY { return XY{ x: _.x, y: _.w }; }
    /// Swizzle `yz`.
    pub fn yz(): XY { return XY{ x: _.y, y: _.z }; }
    /// Swizzle `yw`.
    pub fn yw(): XY { return XY{ x: _.y, y: _.w }; }
    /// Swizzle `zw`.
    pub fn zw(): XY { return XY{ x: _.z, y: _.w }; }
    /// Swizzle `yx`.
    pub fn yx(): XY { return XY{ x: _.y, y: _.x }; }
    /// Swizzle `zx`.
    pub fn zx(): XY { return XY{ x: _.z, y: _.x }; }
    /// Swizzle `zy`.
    pub fn zy(): XY { return XY{ x: _.z, y: _.y }; }
    /// Swizzle `wx`.
    pub fn wx(): XY { return XY{ x: _.w, y: _.x }; }
    /// Swizzle `wy`.
    pub fn wy(): XY { return XY{ x: _.w, y: _.y }; }
    /// Swizzle `wz`.
    pub fn wz(): XY { return XY{ x: _.w, y: _.z }; }

    /// Swizzle `xyz`.
    pub fn xyz(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.z }; }
    /// Swizzle `xyw`.
    pub fn xyw(): XYZ { return XYZ{ x: _.x, y: _.y, z: _.w }; }
    /// Swizzle `xzw`.
    pub fn xzw(): XYZ { return XYZ{ x: _.x, y: _.z, z: _.w }; }
    /// Swizzle `yzw`.
    pub fn yzw(): XYZ { return XYZ{ x: _.y, y: _.z, z: _.w }; }
    /// Swizzle `zyx`.
    pub fn zyx(): XYZ { return XYZ{ x: _.z, y: _.y, z: _.x }; }
    /// Swizzle `wzy`.
    pub fn wzy(): XYZ { return XYZ{ x: _.w, y: _.z, z: _.y }; }
    /// Swizzle `xzy`.
    pub fn xzy(): XYZ { return XYZ{ x: _.x, y: _.z, z: _.y }; }
    /// Swizzle `yxz`.
    pub fn yxz(): XYZ { return XYZ{ x: _.y, y: _.x, z: _.z }; }
    /// Swizzle `yzx`.
    pub fn yzx(): XYZ { return XYZ{ x: _.y, y: _.z, z: _.x }; }
    /// Swizzle `zxy`.
    pub fn zxy(): XYZ { return XYZ{ x: _.z, y: _.x, z: _.y }; }

    /// Swizzle `xyzw`.
    pub fn xyzw(): XYZW { return XYZW{ x: _.x, y: _.y, z: _.z, w: _.w }; }
    /// Swizzle `wxyz`.
    pub fn wxyz(): XYZW { return XYZW{ x: _.w, y: _.x, z: _.y, w: _.z }; }
    /// Swizzle `wzyx`.
    pub fn wzyx(): XYZW { return XYZW{ x: _.w, y: _.z, z: _.y, w: _.x }; }
    /// Swizzle `zwxy`.
    pub fn zwxy(): XYZW { return XYZW{ x: _.z, y: _.w, z: _.x, w: _.y }; }
    /// Swizzle `yxwz`.
    pub fn yxwz(): XYZW { return XYZW{ x: _.y, y: _.x, z: _.w, w: _.z }; }
    /// Swizzle `xzyw`.
    pub fn xzyw(): XYZW { return XYZW{ x: _.x, y: _.z, z: _.y, w: _.w }; }
    /// Swizzle `xxxx`.
    pub fn xxxx(): XYZW { return XYZW{ x: _.x, y: _.x, z: _.x, w: _.x }; }
    /// Swizzle `yyyy`.
    pub fn yyyy(): XYZW { return XYZW{ x: _.y, y: _.y, z: _.y, w: _.y }; }
    /// Swizzle `zzzz`.
    pub fn zzzz(): XYZW { return XYZW{ x: _.z, y: _.z, z: _.z, w: _.z }; }
    /// Swizzle `wwww`.
    pub fn wwww(): XYZW { return XYZW{ x: _.w, y: _.w, z: _.w, w: _.w }; }
}

/// 5D coordinate access view (`nalgebra::base::coordinates::XYZWA<T>`).
@[Copy, Clone, Debug, PartialEq]
pub struct XYZWA {
    /// First coordinate.
    pub x: f64;
    /// Second coordinate.
    pub y: f64;
    /// Third coordinate.
    pub z: f64;
    /// Fourth coordinate.
    pub w: f64;
    /// Fifth coordinate.
    pub a: f64;

    /// Construct a 5D coordinate view.
    pub static fn new(x_v: f64, y_v: f64, z_v: f64, w_v: f64, a_v: f64): XYZWA {
        return XYZWA{ x: x_v, y: y_v, z: z_v, w: w_v, a: a_v };
    }

    /// Return coordinates as 5-element array.
    pub fn as_array(): [5]f64 {
        let arr: [5]f64 = [_.x, _.y, _.z, _.w, _.a];
        return arr;
    }

    /// Truncate to `XYZW`.
    pub fn xyzw(): XYZW {
        return XYZW{ x: _.x, y: _.y, z: _.z, w: _.w };
    }
}

/// 6D coordinate access view (`nalgebra::base::coordinates::XYZWAB<T>`).
@[Copy, Clone, Debug, PartialEq]
pub struct XYZWAB {
    /// First coordinate.
    pub x: f64;
    /// Second coordinate.
    pub y: f64;
    /// Third coordinate.
    pub z: f64;
    /// Fourth coordinate.
    pub w: f64;
    /// Fifth coordinate.
    pub a: f64;
    /// Sixth coordinate.
    pub b: f64;

    /// Construct a 6D coordinate view.
    pub static fn new(x_v: f64, y_v: f64, z_v: f64, w_v: f64, a_v: f64, b_v: f64): XYZWAB {
        return XYZWAB{ x: x_v, y: y_v, z: z_v, w: w_v, a: a_v, b: b_v };
    }

    /// Return coordinates as 6-element array.
    pub fn as_array(): [6]f64 {
        let arr: [6]f64 = [_.x, _.y, _.z, _.w, _.a, _.b];
        return arr;
    }

    /// First 3 coordinates as `XYZ`.
    pub fn head3(): XYZ {
        return XYZ{ x: _.x, y: _.y, z: _.z };
    }

    /// Last 3 coordinates as `XYZ`.
    pub fn tail3(): XYZ {
        return XYZ{ x: _.w, y: _.a, z: _.b };
    }
}

/// 2x2 matrix named entry view (`nalgebra::base::coordinates::M2x2<T>`).
@[Copy, Clone, Debug, PartialEq]
pub struct M2x2 {
    /// Row 1, column 1.
    pub m11: f64;
    /// Row 2, column 1.
    pub m21: f64;
    /// Row 1, column 2.
    pub m12: f64;
    /// Row 2, column 2.
    pub m22: f64;

    /// Construct from column-major 4-element array.
    pub static fn from_col_major(d: [4]f64): M2x2 {
        return M2x2{ m11: d[0], m21: d[1], m12: d[2], m22: d[3] };
    }

    /// Convert back to column-major 4-element array.
    pub fn to_col_major(): [4]f64 {
        let arr: [4]f64 = [_.m11, _.m21, _.m12, _.m22];
        return arr;
    }
}

/// 3x3 matrix named entry view (`nalgebra::base::coordinates::M3x3<T>`).
@[Copy, Clone, Debug, PartialEq]
pub struct M3x3 {
    /// Column 1 entries.
    pub m11: f64;
    /// Row 2, col 1.
    pub m21: f64;
    /// Row 3, col 1.
    pub m31: f64;
    /// Row 1, col 2.
    pub m12: f64;
    /// Row 2, col 2.
    pub m22: f64;
    /// Row 3, col 2.
    pub m32: f64;
    /// Row 1, col 3.
    pub m13: f64;
    /// Row 2, col 3.
    pub m23: f64;
    /// Row 3, col 3.
    pub m33: f64;

    /// Construct from column-major 9-element array.
    pub static fn from_col_major(d: [9]f64): M3x3 {
        return M3x3{
            m11: d[0], m21: d[1], m31: d[2],
            m12: d[3], m22: d[4], m32: d[5],
            m13: d[6], m23: d[7], m33: d[8],
        };
    }

    /// Convert back to column-major 9-element array.
    pub fn to_col_major(): [9]f64 {
        let arr: [9]f64 = [
            _.m11, _.m21, _.m31,
            _.m12, _.m22, _.m32,
            _.m13, _.m23, _.m33,
        ];
        return arr;
    }
}

/// 4x4 matrix named entry view (`nalgebra::base::coordinates::M4x4<T>`).
@[Copy, Clone, Debug, PartialEq]
pub struct M4x4 {
    /// Column 1 entries.
    pub m11: f64;
    /// Row 2, col 1.
    pub m21: f64;
    /// Row 3, col 1.
    pub m31: f64;
    /// Row 4, col 1.
    pub m41: f64;
    /// Column 2 entries.
    pub m12: f64;
    /// Row 2, col 2.
    pub m22: f64;
    /// Row 3, col 2.
    pub m32: f64;
    /// Row 4, col 2.
    pub m42: f64;
    /// Column 3 entries.
    pub m13: f64;
    /// Row 2, col 3.
    pub m23: f64;
    /// Row 3, col 3.
    pub m33: f64;
    /// Row 4, col 3.
    pub m43: f64;
    /// Column 4 entries.
    pub m14: f64;
    /// Row 2, col 4.
    pub m24: f64;
    /// Row 3, col 4.
    pub m34: f64;
    /// Row 4, col 4.
    pub m44: f64;

    /// Construct from column-major 16-element array.
    pub static fn from_col_major(d: [16]f64): M4x4 {
        return M4x4{
            m11: d[0], m21: d[1], m31: d[2], m41: d[3],
            m12: d[4], m22: d[5], m32: d[6], m42: d[7],
            m13: d[8], m23: d[9], m33: d[10], m43: d[11],
            m14: d[12], m24: d[13], m34: d[14], m44: d[15],
        };
    }

    /// Convert back to column-major 16-element array.
    pub fn to_col_major(): [16]f64 {
        let arr: [16]f64 = [
            _.m11, _.m21, _.m31, _.m41,
            _.m12, _.m22, _.m32, _.m42,
            _.m13, _.m23, _.m33, _.m43,
            _.m14, _.m24, _.m34, _.m44,
        ];
        return arr;
    }
}

/// Column-major element iterator over a matrix (`nalgebra::base::iter::MatrixIter`).
///
/// Migrated from the `iterator!` macro in `nalgebra::base::iter`.
@[Clone, Debug]
pub struct MatrixIter {
    /// Backing slice.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;
    /// Matrix strides.
    pub strides: MatrixStrides;
    /// Starting offset.
    pub offset: usize;
    /// Current row cursor.
    pub cur_row: usize;
    /// Current column cursor.
    pub cur_col: usize;

    /// Create a new `MatrixIter` over contiguous column-major data.
    pub static fn new(data: []f64, nr: usize, nc: usize): MatrixIter {
        return MatrixIter{
            data: data,
            shape: MatrixShape.new(nr, nc),
            strides: MatrixStrides.col_major(nr),
            offset: 0,
            cur_row: 0,
            cur_col: 0,
        };
    }

    /// Create a strided `MatrixIter`.
    pub static fn with_strides(
        data: []f64,
        offset: usize,
        shape: MatrixShape,
        strides: MatrixStrides,
    ): MatrixIter {
        return MatrixIter{
            data: data,
            shape: shape,
            strides: strides,
            offset: offset,
            cur_row: 0,
            cur_col: 0,
        };
    }

    /// Return the next element in column-major order, or `null` when exhausted.
    pub fn next(*_): f64? {
        if (_.cur_col >= _.shape.ncols || _.shape.nrows == 0) {
            return null;
        }
        let idx = _.offset + _.strides.linear_index(_.cur_row, _.cur_col);
        _.cur_row = _.cur_row + 1;
        if (_.cur_row >= _.shape.nrows) {
            _.cur_row = 0;
            _.cur_col = _.cur_col + 1;
        }
        if (idx < _.data.len) {
            return _.data[idx];
        }
        return 0.0;
    }

    /// Remaining element count (`ExactSizeIterator::len`).
    pub fn remaining(): usize {
        if (_.cur_col >= _.shape.ncols || _.shape.nrows == 0) {
            return 0;
        }
        let rem_in_col = _.shape.nrows - _.cur_row;
        let rem_cols = _.shape.ncols - _.cur_col - 1;
        return rem_in_col + rem_cols * _.shape.nrows;
    }

    /// Collect all remaining elements into a `[]f64` slice.
    pub fn collect(*_): []f64 {
        let out: []f64 = [];
        while (true) {
            if (v := _.next()) {
                out.push(v);
            } else {
                break;
            }
        }
        return out;
    }
}

/// Mutable element iterator over a matrix (`nalgebra::base::iter::MatrixIterMut`).
@[Clone, Debug]
pub struct MatrixIterMut {
    /// Backing mutable slice.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;
    /// Matrix strides.
    pub strides: MatrixStrides;
    /// Base offset.
    pub offset: usize;
    /// Current row cursor.
    pub cur_row: usize;
    /// Current column cursor.
    pub cur_col: usize;

    /// Create a new `MatrixIterMut`.
    pub static fn new(data: []f64, nr: usize, nc: usize): MatrixIterMut {
        return MatrixIterMut{
            data: data,
            shape: MatrixShape.new(nr, nc),
            strides: MatrixStrides.col_major(nr),
            offset: 0,
            cur_row: 0,
            cur_col: 0,
        };
    }

    /// Return the linear index of the next mutable slot, or `null` when exhausted.
    pub fn next_index(*_): usize? {
        if (_.cur_col >= _.shape.ncols || _.shape.nrows == 0) {
            return null;
        }
        let idx = _.offset + _.strides.linear_index(_.cur_row, _.cur_col);
        _.cur_row = _.cur_row + 1;
        if (_.cur_row >= _.shape.nrows) {
            _.cur_row = 0;
            _.cur_col = _.cur_col + 1;
        }
        return idx;
    }

    /// Apply a scale factor to every remaining element in place.
    pub fn scale_all(*_, factor: f64) {
        while (true) {
            if (idx := _.next_index()) {
                if (idx < _.data.len) {
                    _.data[idx] = _.data[idx] * factor;
                }
            } else {
                break;
            }
        }
    }
}

/// Iterator over columns of a matrix (`nalgebra::base::iter::ColumnIter`).
@[Clone, Debug]
pub struct ColumnIter {
    /// Backing slice.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;
    /// Matrix strides.
    pub strides: MatrixStrides;
    /// Next column index to yield.
    pub col_idx: usize;

    /// Construct a new `ColumnIter`.
    pub static fn new(data: []f64, nr: usize, nc: usize): ColumnIter {
        return ColumnIter{
            data: data,
            shape: MatrixShape.new(nr, nc),
            strides: MatrixStrides.col_major(nr),
            col_idx: 0,
        };
    }

    /// Yield the next column as an owned `[]f64`, or `null` when exhausted.
    pub fn next(*_): ([]f64)? {
        if (_.col_idx >= _.shape.ncols) {
            return null;
        }
        let col: []f64 = [];
        let r: usize = 0;
        while (r < _.shape.nrows) {
            let idx = _.strides.linear_index(r, _.col_idx);
            if (idx < _.data.len) {
                col.push(_.data[idx]);
            } else {
                col.push(0.0);
            }
            r = r + 1;
        }
        _.col_idx = _.col_idx + 1;
        return col;
    }

    /// Number of remaining columns.
    pub fn remaining(): usize {
        if (_.col_idx >= _.shape.ncols) {
            return 0;
        }
        return _.shape.ncols - _.col_idx;
    }
}

/// Iterator over rows of a matrix (`nalgebra::base::iter::RowIter`).
@[Clone, Debug]
pub struct RowIter {
    /// Backing slice.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;
    /// Matrix strides.
    pub strides: MatrixStrides;
    /// Next row index to yield.
    pub row_idx: usize;

    /// Construct a new `RowIter`.
    pub static fn new(data: []f64, nr: usize, nc: usize): RowIter {
        return RowIter{
            data: data,
            shape: MatrixShape.new(nr, nc),
            strides: MatrixStrides.col_major(nr),
            row_idx: 0,
        };
    }

    /// Yield the next row as an owned `[]f64`, or `null` when exhausted.
    pub fn next(*_): ([]f64)? {
        if (_.row_idx >= _.shape.nrows) {
            return null;
        }
        let row: []f64 = [];
        let c: usize = 0;
        while (c < _.shape.ncols) {
            let idx = _.strides.linear_index(_.row_idx, c);
            if (idx < _.data.len) {
                row.push(_.data[idx]);
            } else {
                row.push(0.0);
            }
            c = c + 1;
        }
        _.row_idx = _.row_idx + 1;
        return row;
    }

    /// Number of remaining rows.
    pub fn remaining(): usize {
        if (_.row_idx >= _.shape.nrows) {
            return 0;
        }
        return _.shape.nrows - _.row_idx;
    }
}

/// Parallel column iterator facade (`nalgebra::base::par_iter::ParColumnIter`, rayon feature).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct ParColumnIter {
    /// Backing column-major data.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;

    /// Create a parallel column iterator over `data`.
    pub static fn new(data: []f64, nr: usize, nc: usize): ParColumnIter {
        return ParColumnIter{ data: data, shape: MatrixShape.new(nr, nc) };
    }

    /// Compute the Euclidean norm of each column.
    pub fn column_norms(): []f64 {
        let out: []f64 = [];
        let c: usize = 0;
        while (c < _.shape.ncols) {
            let sum: f64 = 0.0;
            let r: usize = 0;
            while (r < _.shape.nrows) {
                let idx = r + c * _.shape.nrows;
                if (idx < _.data.len) {
                    let v = _.data[idx];
                    sum = sum + v * v;
                }
                r = r + 1;
            }
            // Inline Newton sqrt for standalone purity
            let g: f64 = if (sum >= 1.0) { sum } else { 1.0 };
            if (sum <= 0.0) {
                g = 0.0;
            } else {
                let k: usize = 0;
                while (k < 32) {
                    g = 0.5 * (g + sum / g);
                    k = k + 1;
                }
            }
            out.push(g);
            c = c + 1;
        }
        return out;
    }

    /// Sum each column independently.
    pub fn column_sums(): []f64 {
        let out: []f64 = [];
        let c: usize = 0;
        while (c < _.shape.ncols) {
            let sum: f64 = 0.0;
            let r: usize = 0;
            while (r < _.shape.nrows) {
                let idx = r + c * _.shape.nrows;
                if (idx < _.data.len) {
                    sum = sum + _.data[idx];
                }
                r = r + 1;
            }
            out.push(sum);
            c = c + 1;
        }
        return out;
    }
}

/// Migrated `coords_impl!` macro helper: construct `XY` from slice.
pub fn macro_coords_xy(s: []f64): XY {
    let x_v = if (s.len > 0) { s[0] } else { 0.0 };
    let y_v = if (s.len > 1) { s[1] } else { 0.0 };
    return XY{ x: x_v, y: y_v };
}

/// Migrated `coords_impl!` macro helper: construct `XYZ` from slice.
pub fn macro_coords_xyz(s: []f64): XYZ {
    let x_v = if (s.len > 0) { s[0] } else { 0.0 };
    let y_v = if (s.len > 1) { s[1] } else { 0.0 };
    let z_v = if (s.len > 2) { s[2] } else { 0.0 };
    return XYZ{ x: x_v, y: y_v, z: z_v };
}

/// Migrated `coords_impl!` macro helper: construct `XYZW` from slice.
pub fn macro_coords_xyzw(s: []f64): XYZW {
    let x_v = if (s.len > 0) { s[0] } else { 0.0 };
    let y_v = if (s.len > 1) { s[1] } else { 0.0 };
    let z_v = if (s.len > 2) { s[2] } else { 0.0 };
    let w_v = if (s.len > 3) { s[3] } else { 0.0 };
    return XYZW{ x: x_v, y: y_v, z: z_v, w: w_v };
}

/// Migrated `deref_impl!` macro helper: extract coordinate `idx` from a slice.
pub fn macro_deref_coord(s: []f64, idx: usize): f64 {
    if (idx < s.len) {
        return s[idx];
    }
    return 0.0;
}

/// Migrated `iterator!` macro helper: construct a `MatrixIter` for a buffer.
pub fn macro_matrix_iter(data: []f64, nr: usize, nc: usize): MatrixIter {
    return MatrixIter.new(data, nr, nc);
}
/// Named entry view for 1x2 row matrices (`nalgebra::base::coordinates::M1x2`).
@[Copy, Clone, Debug, PartialEq]
pub struct M1x2 {
    /// Entry (1, 1).
    pub m11: f64;
    /// Entry (1, 2).
    pub m12: f64;

    /// Construct from 2-element array.
    pub static fn from_array(d: [2]f64): M1x2 {
        return M1x2{ m11: d[0], m12: d[1] };
    }
}

/// Named entry view for 1x3 row matrices (`nalgebra::base::coordinates::M1x3`).
@[Copy, Clone, Debug, PartialEq]
pub struct M1x3 {
    /// Entry (1, 1).
    pub m11: f64;
    /// Entry (1, 2).
    pub m12: f64;
    /// Entry (1, 3).
    pub m13: f64;

    /// Construct from 3-element array.
    pub static fn from_array(d: [3]f64): M1x3 {
        return M1x3{ m11: d[0], m12: d[1], m13: d[2] };
    }
}

/// Named entry view for 1x4 row matrices (`nalgebra::base::coordinates::M1x4`).
@[Copy, Clone, Debug, PartialEq]
pub struct M1x4 {
    /// Entry (1, 1).
    pub m11: f64;
    /// Entry (1, 2).
    pub m12: f64;
    /// Entry (1, 3).
    pub m13: f64;
    /// Entry (1, 4).
    pub m14: f64;

    /// Construct from 4-element array.
    pub static fn from_array(d: [4]f64): M1x4 {
        return M1x4{ m11: d[0], m12: d[1], m13: d[2], m14: d[3] };
    }
}

/// Named entry view for 2x3 matrices (`nalgebra::base::coordinates::M2x3`).
@[Copy, Clone, Debug, PartialEq]
pub struct M2x3 {
    /// Row 1, col 1.
    pub m11: f64;
    /// Row 2, col 1.
    pub m21: f64;
    /// Row 1, col 2.
    pub m12: f64;
    /// Row 2, col 2.
    pub m22: f64;
    /// Row 1, col 3.
    pub m13: f64;
    /// Row 2, col 3.
    pub m23: f64;

    /// Construct from column-major 6-element array.
    pub static fn from_col_major(d: [6]f64): M2x3 {
        return M2x3{ m11: d[0], m21: d[1], m12: d[2], m22: d[3], m13: d[4], m23: d[5] };
    }
}

/// Named entry view for 3x2 matrices (`nalgebra::base::coordinates::M3x2`).
@[Copy, Clone, Debug, PartialEq]
pub struct M3x2 {
    /// Row 1, col 1.
    pub m11: f64;
    /// Row 2, col 1.
    pub m21: f64;
    /// Row 3, col 1.
    pub m31: f64;
    /// Row 1, col 2.
    pub m12: f64;
    /// Row 2, col 2.
    pub m22: f64;
    /// Row 3, col 2.
    pub m32: f64;

    /// Construct from column-major 6-element array.
    pub static fn from_col_major(d: [6]f64): M3x2 {
        return M3x2{ m11: d[0], m21: d[1], m31: d[2], m12: d[3], m22: d[4], m32: d[5] };
    }
}

/// Mutable column iterator over a matrix (`nalgebra::base::iter::ColumnIterMut`).
@[Clone, Debug]
pub struct ColumnIterMut {
    /// Backing mutable slice.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;
    /// Matrix strides.
    pub strides: MatrixStrides;
    /// Current column index.
    pub col_idx: usize;

    /// Create a new `ColumnIterMut`.
    pub static fn new(data: []f64, nr: usize, nc: usize): ColumnIterMut {
        return ColumnIterMut{
            data: data,
            shape: MatrixShape.new(nr, nc),
            strides: MatrixStrides.col_major(nr),
            col_idx: 0,
        };
    }

    /// Scale column `_.col_idx` in place by `factor` and advance.
    pub fn scale_next_col(*_, factor: f64): bool {
        if (_.col_idx >= _.shape.ncols) {
            return false;
        }
        let r: usize = 0;
        while (r < _.shape.nrows) {
            let idx = _.strides.linear_index(r, _.col_idx);
            if (idx < _.data.len) {
                _.data[idx] = _.data[idx] * factor;
            }
            r = r + 1;
        }
        _.col_idx = _.col_idx + 1;
        return true;
    }

    /// Fill column `_.col_idx` in place with `val` and advance.
    pub fn fill_next_col(*_, val: f64): bool {
        if (_.col_idx >= _.shape.ncols) {
            return false;
        }
        let r: usize = 0;
        while (r < _.shape.nrows) {
            let idx = _.strides.linear_index(r, _.col_idx);
            if (idx < _.data.len) {
                _.data[idx] = val;
            }
            r = r + 1;
        }
        _.col_idx = _.col_idx + 1;
        return true;
    }
}

/// Mutable row iterator over a matrix (`nalgebra::base::iter::RowIterMut`).
@[Clone, Debug]
pub struct RowIterMut {
    /// Backing mutable slice.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;
    /// Matrix strides.
    pub strides: MatrixStrides;
    /// Current row index.
    pub row_idx: usize;

    /// Create a new `RowIterMut`.
    pub static fn new(data: []f64, nr: usize, nc: usize): RowIterMut {
        return RowIterMut{
            data: data,
            shape: MatrixShape.new(nr, nc),
            strides: MatrixStrides.col_major(nr),
            row_idx: 0,
        };
    }

    /// Scale row `_.row_idx` in place by `factor` and advance.
    pub fn scale_next_row(*_, factor: f64): bool {
        if (_.row_idx >= _.shape.nrows) {
            return false;
        }
        let c: usize = 0;
        while (c < _.shape.ncols) {
            let idx = _.strides.linear_index(_.row_idx, c);
            if (idx < _.data.len) {
                _.data[idx] = _.data[idx] * factor;
            }
            c = c + 1;
        }
        _.row_idx = _.row_idx + 1;
        return true;
    }

    /// Fill row `_.row_idx` in place with `val` and advance.
    pub fn fill_next_row(*_, val: f64): bool {
        if (_.row_idx >= _.shape.nrows) {
            return false;
        }
        let c: usize = 0;
        while (c < _.shape.ncols) {
            let idx = _.strides.linear_index(_.row_idx, c);
            if (idx < _.data.len) {
                _.data[idx] = val;
            }
            c = c + 1;
        }
        _.row_idx = _.row_idx + 1;
        return true;
    }
}

/// Parallel row iterator facade (`nalgebra::base::par_iter::ParRowIter`, rayon feature).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct ParRowIter {
    /// Backing column-major data.
    pub data: []f64;
    /// Matrix shape.
    pub shape: MatrixShape;

    /// Construct a `ParRowIter`.
    pub static fn new(data: []f64, nr: usize, nc: usize): ParRowIter {
        return ParRowIter{ data: data, shape: MatrixShape.new(nr, nc) };
    }

    /// Sum each row independently.
    pub fn row_sums(): []f64 {
        let out: []f64 = [];
        let r: usize = 0;
        while (r < _.shape.nrows) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < _.shape.ncols) {
                let idx = r + c * _.shape.nrows;
                if (idx < _.data.len) {
                    acc = acc + _.data[idx];
                }
                c = c + 1;
            }
            out.push(acc);
            r = r + 1;
        }
        return out;
    }
}

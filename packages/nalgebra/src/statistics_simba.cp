// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Matrix & vector statistics (row/column sum, mean, variance, covariance, std_dev),
// conversion helpers, SIMD matrix wrappers, and rkyv serialization wrappers ported
// 1:1 from nalgebra::base::{statistics, conversion, helper, matrix_simba, rkyv_wrappers}.

import { NA_EPSILON, SimdF64x4, na_abs, na_sqrt } from "./scalar.cp";
import { DVector, Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";
import { DMatrix } from "./matrix_dynamic.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SIMD: bool = true;
const FEATURE_RKYV: bool = true;

/// Sum of all rows of `m` returning a column vector of length `m.nrows()` (`row_sum_tr`).
pub fn stats_column_sum(m: DMatrix): DVector {
    let out = DVector.zeros(m.nrows_val);
    let c: usize = 0;
    while (c < m.ncols_val) {
        let r: usize = 0;
        while (r < m.nrows_val) {
            out.data[r] = out.data[r] + m.get(r, c);
            r = r + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Sum of each column of `m` returning a vector of length `m.ncols()` (`row_sum`).
pub fn stats_row_sum(m: DMatrix): DVector {
    let out = DVector.zeros(m.ncols_val);
    let c: usize = 0;
    while (c < m.ncols_val) {
        let acc: f64 = 0.0;
        let r: usize = 0;
        while (r < m.nrows_val) {
            acc = acc + m.get(r, c);
            r = r + 1;
        }
        out.data[c] = acc;
        c = c + 1;
    }
    return out;
}

/// Mean across columns of `m` returning a vector of length `m.nrows()` (`column_mean`).
pub fn stats_column_mean(m: DMatrix): DVector {
    if (m.ncols_val == 0) {
        return DVector.zeros(m.nrows_val);
    }
    return stats_column_sum(m).scale(1.0 / (m.ncols_val as f64));
}

/// Mean across rows of `m` returning a vector of length `m.ncols()` (`row_mean`).
pub fn stats_row_mean(m: DMatrix): DVector {
    if (m.nrows_val == 0) {
        return DVector.zeros(m.ncols_val);
    }
    return stats_row_sum(m).scale(1.0 / (m.nrows_val as f64));
}

/// Variance of all entries of `m` (`DMatrix::variance`).
pub fn stats_matrix_variance(m: DMatrix): f64 {
    if (m.data.len == 0) {
        return 0.0;
    }
    let mu = m.mean();
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < m.data.len) {
        let d = m.data[idx] - mu;
        acc = acc + d * d;
        idx = idx + 1;
    }
    return acc / (m.data.len as f64);
}

/// Variance of a `DVector`.
pub fn stats_vector_variance(v: DVector): f64 {
    if (v.data.len == 0) {
        return 0.0;
    }
    let mu = v.mean();
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < v.data.len) {
        let d = v.data[idx] - mu;
        acc = acc + d * d;
        idx = idx + 1;
    }
    return acc / (v.data.len as f64);
}

/// Standard deviation of a `DVector`.
pub fn stats_vector_std_dev(v: DVector): f64 {
    return na_sqrt(stats_vector_variance(v));
}

/// Variance across columns for each row (`column_variance`).
pub fn stats_column_variance(m: DMatrix): DVector {
    let out = DVector.zeros(m.nrows_val);
    if (m.ncols_val == 0) {
        return out;
    }
    let mu = stats_column_mean(m);
    let c: usize = 0;
    while (c < m.ncols_val) {
        let r: usize = 0;
        while (r < m.nrows_val) {
            let d = m.get(r, c) - mu.at(r);
            out.data[r] = out.data[r] + d * d;
            r = r + 1;
        }
        c = c + 1;
    }
    return out.scale(1.0 / (m.ncols_val as f64));
}

/// Variance across rows for each column (`row_variance`).
pub fn stats_row_variance(m: DMatrix): DVector {
    let out = DVector.zeros(m.ncols_val);
    if (m.nrows_val == 0) {
        return out;
    }
    let mu = stats_row_mean(m);
    let c: usize = 0;
    while (c < m.ncols_val) {
        let acc: f64 = 0.0;
        let r: usize = 0;
        while (r < m.nrows_val) {
            let d = m.get(r, c) - mu.at(c);
            acc = acc + d * d;
            r = r + 1;
        }
        out.data[c] = acc / (m.nrows_val as f64);
        c = c + 1;
    }
    return out;
}

/// Sample covariance matrix between rows (observations in columns) (`column_cov`).
pub fn stats_column_cov(m: DMatrix): DMatrix {
    let nr = m.nrows_val;
    let nc = m.ncols_val;
    let out = DMatrix.zeros(nr, nr);
    if (nc <= 1) {
        return out;
    }
    let mu = stats_column_mean(m);
    let inv = 1.0 / ((nc - 1) as f64);
    let c: usize = 0;
    while (c < nc) {
        let i_row: usize = 0;
        while (i_row < nr) {
            let di = m.get(i_row, c) - mu.at(i_row);
            let j_row: usize = 0;
            while (j_row < nr) {
                let dj = m.get(j_row, c) - mu.at(j_row);
                out.set(i_row, j_row, out.get(i_row, j_row) + di * dj * inv);
                j_row = j_row + 1;
            }
            i_row = i_row + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Sample covariance matrix between columns (observations in rows) (`row_cov`).
pub fn stats_row_cov(m: DMatrix): DMatrix {
    return stats_column_cov(m.transpose());
}

/// Reject `v` onto the subspace orthogonal to `axis` (`helper::reject_from`).
pub fn helper_reject_from(v: Vector3, axis: Vector3): Vector3 {
    let n2 = axis.norm_squared();
    if (n2 <= NA_EPSILON) {
        return v;
    }
    return v.sub(axis.scale(v.dot(axis) / n2));
}

/// Project `v` onto `axis` (`helper::project_onto`).
pub fn helper_project_onto(v: Vector3, axis: Vector3): Vector3 {
    let n2 = axis.norm_squared();
    if (n2 <= NA_EPSILON) {
        return Vector3.zeros();
    }
    return axis.scale(v.dot(axis) / n2);
}

/// Convert `Matrix2` into `DMatrix`.
pub fn convert_mat2_to_dmatrix(m: Matrix2): DMatrix {
    let buf: []f64 = [];
    let idx: usize = 0;
    while (idx < 4) {
        buf.push(m.data[idx]);
        idx = idx + 1;
    }
    return DMatrix.from_vec(2, 2, buf);
}

/// Convert `Matrix3` into `DMatrix`.
pub fn convert_mat3_to_dmatrix(m: Matrix3): DMatrix {
    let buf: []f64 = [];
    let idx: usize = 0;
    while (idx < 9) {
        buf.push(m.data[idx]);
        idx = idx + 1;
    }
    return DMatrix.from_vec(3, 3, buf);
}

/// Convert `Matrix4` into `DMatrix`.
pub fn convert_mat4_to_dmatrix(m: Matrix4): DMatrix {
    let buf: []f64 = [];
    let idx: usize = 0;
    while (idx < 16) {
        buf.push(m.data[idx]);
        idx = idx + 1;
    }
    return DMatrix.from_vec(4, 4, buf);
}

/// Try to convert a `DMatrix` into `Matrix3` (`try_convert`).
pub fn try_convert_dmatrix_to_mat3(m: DMatrix): Matrix3? {
    if (m.nrows_val != 3 || m.ncols_val != 3) {
        return null;
    }
    return Matrix3.new(
        m.get(0, 0), m.get(0, 1), m.get(0, 2),
        m.get(1, 0), m.get(1, 1), m.get(1, 2),
        m.get(2, 0), m.get(2, 1), m.get(2, 2),
    );
}

/// Try to convert a `DMatrix` into `Matrix4` (`try_convert`).
pub fn try_convert_dmatrix_to_mat4(m: DMatrix): Matrix4? {
    if (m.nrows_val != 4 || m.ncols_val != 4) {
        return null;
    }
    return Matrix4.new(
        m.get(0, 0), m.get(0, 1), m.get(0, 2), m.get(0, 3),
        m.get(1, 0), m.get(1, 1), m.get(1, 2), m.get(1, 3),
        m.get(2, 0), m.get(2, 1), m.get(2, 2), m.get(2, 3),
        m.get(3, 0), m.get(3, 1), m.get(3, 2), m.get(3, 3),
    );
}

/// 4-wide SIMD 3D vector (`nalgebra::base::matrix_simba::Vector3<f64x4>`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdVector3 {
    /// X lanes.
    pub x: SimdF64x4;
    /// Y lanes.
    pub y: SimdF64x4;
    /// Z lanes.
    pub z: SimdF64x4;

    /// Broadcast a single `Vector3` across all 4 SIMD lanes.
    pub static fn splat(v: Vector3): SimdVector3 {
        return SimdVector3{
            x: SimdF64x4.splat(v.x),
            y: SimdF64x4.splat(v.y),
            z: SimdF64x4.splat(v.z),
        };
    }

    /// Pack four `Vector3`s into one `SimdVector3`.
    pub static fn from_lanes(v0: Vector3, v1: Vector3, v2: Vector3, v3: Vector3): SimdVector3 {
        return SimdVector3{
            x: SimdF64x4.new(v0.x, v1.x, v2.x, v3.x),
            y: SimdF64x4.new(v0.y, v1.y, v2.y, v3.y),
            z: SimdF64x4.new(v0.z, v1.z, v2.z, v3.z),
        };
    }

    /// Extract lane `lane_idx` (`0..4`) as a scalar `Vector3`.
    pub fn extract(lane_idx: usize): Vector3 {
        if (lane_idx < 4) {
            return Vector3.new(
                _.x.lanes_data[lane_idx],
                _.y.lanes_data[lane_idx],
                _.z.lanes_data[lane_idx],
            );
        }
        return Vector3.zeros();
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdVector3): SimdVector3 {
        return SimdVector3{ x: _.x.add(rhs.x), y: _.y.add(rhs.y), z: _.z.add(rhs.z) };
    }

    /// Lane-wise dot product returning 4 dot products in `SimdF64x4`.
    pub fn dot(rhs: SimdVector3): SimdF64x4 {
        return _.x.mul(rhs.x).add(_.y.mul(rhs.y)).add(_.z.mul(rhs.z));
    }

    /// Lane-wise cross product.
    pub fn cross(rhs: SimdVector3): SimdVector3 {
        return SimdVector3{
            x: _.y.mul(rhs.z).sub(_.z.mul(rhs.y)),
            y: _.z.mul(rhs.x).sub(_.x.mul(rhs.z)),
            z: _.x.mul(rhs.y).sub(_.y.mul(rhs.x)),
        };
    }
}

/// Zero-copy rkyv archive header wrapper (`nalgebra::base::rkyv_wrappers`).
@cfg(FEATURE_RKYV)
@[Clone, Debug, PartialEq]
pub struct RkyvArchivedMatrix {
    /// Archived row count.
    pub nrows_val: usize;
    /// Archived column count.
    pub ncols_val: usize;
    /// Archived flat column-major payload.
    pub payload: []f64;

    /// Serialize a `DMatrix` into an `RkyvArchivedMatrix`.
    pub static fn archive(m: DMatrix): RkyvArchivedMatrix {
        return RkyvArchivedMatrix{
            nrows_val: m.nrows_val,
            ncols_val: m.ncols_val,
            payload: m.clone_mat().data,
        };
    }

    /// Deserialize back into a `DMatrix`.
    pub fn deserialize(): DMatrix {
        return DMatrix.from_column_slice(_.nrows_val, _.ncols_val, _.payload);
    }
}
/// Row standard deviations across columns (`column_std_dev`).
pub fn stats_column_std_dev(m: DMatrix): DVector {
    let v = stats_column_variance(m);
    let idx: usize = 0;
    while (idx < v.data.len) {
        v.data[idx] = na_sqrt(v.data[idx]);
        idx = idx + 1;
    }
    return v;
}

/// Column standard deviations across rows (`row_std_dev`).
pub fn stats_row_std_dev(m: DMatrix): DVector {
    let v = stats_row_variance(m);
    let idx: usize = 0;
    while (idx < v.data.len) {
        v.data[idx] = na_sqrt(v.data[idx]);
        idx = idx + 1;
    }
    return v;
}

/// Center each row by subtracting its mean across columns (`center_columns`).
pub fn stats_center_columns(m: DMatrix): DMatrix {
    let mu = stats_column_mean(m);
    let out = m.clone_mat();
    let c: usize = 0;
    while (c < out.ncols_val) {
        let r: usize = 0;
        while (r < out.nrows_val) {
            out.set(r, c, out.get(r, c) - mu.at(r));
            r = r + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Center each column by subtracting its mean across rows (`center_rows`).
pub fn stats_center_rows(m: DMatrix): DMatrix {
    let mu = stats_row_mean(m);
    let out = m.clone_mat();
    let c: usize = 0;
    while (c < out.ncols_val) {
        let r: usize = 0;
        while (r < out.nrows_val) {
            out.set(r, c, out.get(r, c) - mu.at(c));
            r = r + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Z-score standardize each column to zero mean and unit variance.
pub fn stats_zscore_rows(m: DMatrix): DMatrix {
    let mu = stats_row_mean(m);
    let sd = stats_row_std_dev(m);
    let out = m.clone_mat();
    let c: usize = 0;
    while (c < out.ncols_val) {
        let s = sd.at(c);
        let inv_s = if (s > NA_EPSILON) { 1.0 / s } else { 0.0 };
        let r: usize = 0;
        while (r < out.nrows_val) {
            out.set(r, c, (out.get(r, c) - mu.at(c)) * inv_s);
            r = r + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Pearson correlation matrix between rows of `m` (`column_corr`).
pub fn stats_column_corr(m: DMatrix): DMatrix {
    let cov = stats_column_cov(m);
    let n = cov.nrows_val;
    let out = DMatrix.zeros(n, n);
    let r: usize = 0;
    while (r < n) {
        let sr = na_sqrt(cov.get(r, r));
        let c: usize = 0;
        while (c < n) {
            let sc = na_sqrt(cov.get(c, c));
            let denom = sr * sc;
            if (denom > NA_EPSILON) {
                out.set(r, c, cov.get(r, c) / denom);
            } else if (r == c) {
                out.set(r, c, 1.0);
            }
            c = c + 1;
        }
        r = r + 1;
    }
    return out;
}

/// Weighted mean of a `DVector` with non-negative `weights`.
pub fn stats_weighted_mean(values: DVector, weights: DVector): f64 {
    let n = if (values.len() < weights.len()) { values.len() } else { weights.len() };
    let num: f64 = 0.0;
    let den: f64 = 0.0;
    let idx: usize = 0;
    while (idx < n) {
        num = num + values.at(idx) * weights.at(idx);
        den = den + weights.at(idx);
        idx = idx + 1;
    }
    if (na_abs(den) <= NA_EPSILON) {
        return 0.0;
    }
    return num / den;
}

/// Minimum value in each column returning a `DVector` of length `ncols`.
pub fn stats_col_min(m: DMatrix): DVector {
    let out = DVector.zeros(m.ncols_val);
    let c: usize = 0;
    while (c < m.ncols_val) {
        if (m.nrows_val > 0) {
            let best = m.get(0, c);
            let r: usize = 1;
            while (r < m.nrows_val) {
                let v = m.get(r, c);
                if (v < best) { best = v; }
                r = r + 1;
            }
            out.data[c] = best;
        }
        c = c + 1;
    }
    return out;
}

/// Maximum value in each column returning a `DVector` of length `ncols`.
pub fn stats_col_max(m: DMatrix): DVector {
    let out = DVector.zeros(m.ncols_val);
    let c: usize = 0;
    while (c < m.ncols_val) {
        if (m.nrows_val > 0) {
            let best = m.get(0, c);
            let r: usize = 1;
            while (r < m.nrows_val) {
                let v = m.get(r, c);
                if (v > best) { best = v; }
                r = r + 1;
            }
            out.data[c] = best;
        }
        c = c + 1;
    }
    return out;
}

/// 4-wide SIMD 2D vector (`nalgebra::base::matrix_simba::Vector2<f64x4>`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdVector2 {
    /// X lanes.
    pub x: SimdF64x4;
    /// Y lanes.
    pub y: SimdF64x4;

    /// Broadcast a `Vector2` across 4 SIMD lanes.
    pub static fn splat(v: Vector2): SimdVector2 {
        return SimdVector2{ x: SimdF64x4.splat(v.x), y: SimdF64x4.splat(v.y) };
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdVector2): SimdVector2 {
        return SimdVector2{ x: _.x.add(rhs.x), y: _.y.add(rhs.y) };
    }

    /// Lane-wise subtraction.
    pub fn sub(rhs: SimdVector2): SimdVector2 {
        return SimdVector2{ x: _.x.sub(rhs.x), y: _.y.sub(rhs.y) };
    }

    /// Lane-wise dot product.
    pub fn dot(rhs: SimdVector2): SimdF64x4 {
        return _.x.mul(rhs.x).add(_.y.mul(rhs.y));
    }

    /// Lane-wise Euclidean norm.
    pub fn norm(): SimdF64x4 {
        return _.dot(_).sqrt();
    }
}

/// 4-wide SIMD 4D vector (`nalgebra::base::matrix_simba::Vector4<f64x4>`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdVector4 {
    /// X lanes.
    pub x: SimdF64x4;
    /// Y lanes.
    pub y: SimdF64x4;
    /// Z lanes.
    pub z: SimdF64x4;
    /// W lanes.
    pub w: SimdF64x4;

    /// Broadcast a `Vector4` across 4 SIMD lanes.
    pub static fn splat(v: Vector4): SimdVector4 {
        return SimdVector4{
            x: SimdF64x4.splat(v.x),
            y: SimdF64x4.splat(v.y),
            z: SimdF64x4.splat(v.z),
            w: SimdF64x4.splat(v.w),
        };
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdVector4): SimdVector4 {
        return SimdVector4{
            x: _.x.add(rhs.x),
            y: _.y.add(rhs.y),
            z: _.z.add(rhs.z),
            w: _.w.add(rhs.w),
        };
    }

    /// Lane-wise dot product.
    pub fn dot(rhs: SimdVector4): SimdF64x4 {
        return _.x.mul(rhs.x).add(_.y.mul(rhs.y)).add(_.z.mul(rhs.z)).add(_.w.mul(rhs.w));
    }

    /// Lane-wise Euclidean norm.
    pub fn norm(): SimdF64x4 {
        return _.dot(_).sqrt();
    }
}

/// Zero-copy rkyv archived vector (`nalgebra::base::rkyv_wrappers`).
@cfg(FEATURE_RKYV)
@[Clone, Debug, PartialEq]
pub struct RkyvArchivedVector {
    /// Archived length.
    pub len_val: usize;
    /// Archived payload.
    pub payload: []f64;

    /// Archive a `DVector`.
    pub static fn archive(v: DVector): RkyvArchivedVector {
        return RkyvArchivedVector{ len_val: v.len(), payload: v.clone_vec().data };
    }

    /// Deserialize back into a `DVector`.
    pub fn deserialize(): DVector {
        return DVector.from_column_slice(_.payload);
    }
}

/// 4-wide SIMD 2x2 matrix (`nalgebra::base::matrix_simba::Matrix2<f64x4>`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdMatrix2 {
    /// 4 column-major `SimdF64x4` lanes.
    pub data: [4]SimdF64x4;

    /// Zero SIMD 2x2 matrix.
    pub static fn zeros(): SimdMatrix2 {
        let d: [4]SimdF64x4 = [SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0)];
        return SimdMatrix2{ data: d };
    }

    /// Broadcast scalar `Matrix2` across all 4 SIMD lanes.
    pub static fn splat(m: Matrix2): SimdMatrix2 {
        let out = SimdMatrix2.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = SimdF64x4.splat(m.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Read SIMD entry at `(r, c)`.
    pub fn get(r: usize, c: usize): SimdF64x4 {
        if (r < 2 && c < 2) { return _.data[r + c * 2]; }
        return SimdF64x4.splat(0.0);
    }

    /// Write SIMD entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: SimdF64x4) {
        if (r < 2 && c < 2) { _.data[r + c * 2] = val; }
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdMatrix2): SimdMatrix2 {
        let out = SimdMatrix2.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Lane-wise subtraction.
    pub fn sub(rhs: SimdMatrix2): SimdMatrix2 {
        let out = SimdMatrix2.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Lane-wise matrix multiplication.
    pub fn mul(rhs: SimdMatrix2): SimdMatrix2 {
        let out = SimdMatrix2.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                let acc = SimdF64x4.splat(0.0);
                let k: usize = 0;
                while (k < 2) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Lane-wise trace.
    pub fn trace(): SimdF64x4 {
        let acc = SimdF64x4.splat(0.0);
        let k: usize = 0;
        while (k < 2) { acc = acc.add(_.get(k, k)); k = k + 1; }
        return acc;
    }
}


/// 4-wide SIMD 3x3 matrix (`nalgebra::base::matrix_simba::Matrix3<f64x4>`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdMatrix3 {
    /// 9 column-major `SimdF64x4` lanes.
    pub data: [9]SimdF64x4;

    /// Zero SIMD 3x3 matrix.
    pub static fn zeros(): SimdMatrix3 {
        let d: [9]SimdF64x4 = [SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0)];
        return SimdMatrix3{ data: d };
    }

    /// Broadcast scalar `Matrix3` across all 4 SIMD lanes.
    pub static fn splat(m: Matrix3): SimdMatrix3 {
        let out = SimdMatrix3.zeros();
        let idx: usize = 0;
        while (idx < 9) { out.data[idx] = SimdF64x4.splat(m.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Read SIMD entry at `(r, c)`.
    pub fn get(r: usize, c: usize): SimdF64x4 {
        if (r < 3 && c < 3) { return _.data[r + c * 3]; }
        return SimdF64x4.splat(0.0);
    }

    /// Write SIMD entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: SimdF64x4) {
        if (r < 3 && c < 3) { _.data[r + c * 3] = val; }
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdMatrix3): SimdMatrix3 {
        let out = SimdMatrix3.zeros();
        let idx: usize = 0;
        while (idx < 9) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Lane-wise subtraction.
    pub fn sub(rhs: SimdMatrix3): SimdMatrix3 {
        let out = SimdMatrix3.zeros();
        let idx: usize = 0;
        while (idx < 9) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Lane-wise matrix multiplication.
    pub fn mul(rhs: SimdMatrix3): SimdMatrix3 {
        let out = SimdMatrix3.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                let acc = SimdF64x4.splat(0.0);
                let k: usize = 0;
                while (k < 3) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Lane-wise trace.
    pub fn trace(): SimdF64x4 {
        let acc = SimdF64x4.splat(0.0);
        let k: usize = 0;
        while (k < 3) { acc = acc.add(_.get(k, k)); k = k + 1; }
        return acc;
    }
}


/// 4-wide SIMD 4x4 matrix (`nalgebra::base::matrix_simba::Matrix4<f64x4>`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdMatrix4 {
    /// 16 column-major `SimdF64x4` lanes.
    pub data: [16]SimdF64x4;

    /// Zero SIMD 4x4 matrix.
    pub static fn zeros(): SimdMatrix4 {
        let d: [16]SimdF64x4 = [SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0), SimdF64x4.splat(0.0)];
        return SimdMatrix4{ data: d };
    }

    /// Broadcast scalar `Matrix4` across all 4 SIMD lanes.
    pub static fn splat(m: Matrix4): SimdMatrix4 {
        let out = SimdMatrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) { out.data[idx] = SimdF64x4.splat(m.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Read SIMD entry at `(r, c)`.
    pub fn get(r: usize, c: usize): SimdF64x4 {
        if (r < 4 && c < 4) { return _.data[r + c * 4]; }
        return SimdF64x4.splat(0.0);
    }

    /// Write SIMD entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: SimdF64x4) {
        if (r < 4 && c < 4) { _.data[r + c * 4] = val; }
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdMatrix4): SimdMatrix4 {
        let out = SimdMatrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Lane-wise subtraction.
    pub fn sub(rhs: SimdMatrix4): SimdMatrix4 {
        let out = SimdMatrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Lane-wise matrix multiplication.
    pub fn mul(rhs: SimdMatrix4): SimdMatrix4 {
        let out = SimdMatrix4.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                let acc = SimdF64x4.splat(0.0);
                let k: usize = 0;
                while (k < 4) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Lane-wise trace.
    pub fn trace(): SimdF64x4 {
        let acc = SimdF64x4.splat(0.0);
        let k: usize = 0;
        while (k < 4) { acc = acc.add(_.get(k, k)); k = k + 1; }
        return acc;
    }
}


/// Root-mean-square (RMS) value of a `DVector`.
pub fn stats_rms(v: DVector): f64 {
    if (v.len() == 0) { return 0.0; }
    return na_sqrt(v.norm_squared() / (v.len() as f64));
}

/// Cosine similarity `dot(a, b) / (||a|| * ||b||)` between two `DVector`s.
pub fn stats_cosine_similarity(a: DVector, b: DVector): f64 {
    let denom = a.norm() * b.norm();
    if (denom <= NA_EPSILON) { return 0.0; }
    return a.dot(b) / denom;
}

/// Pairwise Euclidean distance matrix between columns of `m` (`ncols x ncols`).
pub fn stats_pairwise_col_distances(m: DMatrix): DMatrix {
    let nc = m.ncols_val;
    let out = DMatrix.zeros(nc, nc);
    let c1: usize = 0;
    while (c1 < nc) {
        let v1 = m.column(c1);
        let c2 = c1 + 1;
        while (c2 < nc) {
            let d = v1.sub(m.column(c2)).norm();
            out.set(c1, c2, d);
            out.set(c2, c1, d);
            c2 = c2 + 1;
        }
        c1 = c1 + 1;
    }
    return out;
}

/// Sample skewness of a `DVector`.
pub fn stats_skewness(v: DVector): f64 {
    let n = v.len();
    if (n < 3) { return 0.0; }
    let mu = v.mean();
    let sd = stats_vector_std_dev(v);
    if (sd <= NA_EPSILON) { return 0.0; }
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < n) {
        let z = (v.at(idx) - mu) / sd;
        acc = acc + z * z * z;
        idx = idx + 1;
    }
    return acc / (n as f64);
}

/// Excess kurtosis of a `DVector`.
pub fn stats_kurtosis(v: DVector): f64 {
    let n = v.len();
    if (n < 4) { return 0.0; }
    let mu = v.mean();
    let sd = stats_vector_std_dev(v);
    if (sd <= NA_EPSILON) { return 0.0; }
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < n) {
        let z = (v.at(idx) - mu) / sd;
        let z2 = z * z;
        acc = acc + z2 * z2;
        idx = idx + 1;
    }
    return acc / (n as f64) - 3.0;
}

/// Static 2x2 diagonal matrix (`CovDiagMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct CovDiagMat2 {
    /// Main diagonal entries.
    pub diag: [2]f64;

    /// Identity diagonal 2x2 matrix.
    pub static fn identity(): CovDiagMat2 {
        let d: [2]f64 = [1.0, 1.0];
        return CovDiagMat2{ diag: d };
    }

    /// Zero diagonal 2x2 matrix.
    pub static fn zeros(): CovDiagMat2 {
        let d: [2]f64 = [0.0, 0.0];
        return CovDiagMat2{ diag: d };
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
    pub fn mul(rhs: CovDiagMat2): CovDiagMat2 {
        let out = CovDiagMat2.zeros();
        let k: usize = 0;
        while (k < 2) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): CovDiagMat2? {
        let out = CovDiagMat2.zeros();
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


/// Static 3x3 diagonal matrix (`CovDiagMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct CovDiagMat3 {
    /// Main diagonal entries.
    pub diag: [3]f64;

    /// Identity diagonal 3x3 matrix.
    pub static fn identity(): CovDiagMat3 {
        let d: [3]f64 = [1.0, 1.0, 1.0];
        return CovDiagMat3{ diag: d };
    }

    /// Zero diagonal 3x3 matrix.
    pub static fn zeros(): CovDiagMat3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return CovDiagMat3{ diag: d };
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
    pub fn mul(rhs: CovDiagMat3): CovDiagMat3 {
        let out = CovDiagMat3.zeros();
        let k: usize = 0;
        while (k < 3) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): CovDiagMat3? {
        let out = CovDiagMat3.zeros();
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


/// Static 4x4 diagonal matrix (`CovDiagMat4`).
@[Copy, Clone, Debug, PartialEq]
pub struct CovDiagMat4 {
    /// Main diagonal entries.
    pub diag: [4]f64;

    /// Identity diagonal 4x4 matrix.
    pub static fn identity(): CovDiagMat4 {
        let d: [4]f64 = [1.0, 1.0, 1.0, 1.0];
        return CovDiagMat4{ diag: d };
    }

    /// Zero diagonal 4x4 matrix.
    pub static fn zeros(): CovDiagMat4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return CovDiagMat4{ diag: d };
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
    pub fn mul(rhs: CovDiagMat4): CovDiagMat4 {
        let out = CovDiagMat4.zeros();
        let k: usize = 0;
        while (k < 4) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): CovDiagMat4? {
        let out = CovDiagMat4.zeros();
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

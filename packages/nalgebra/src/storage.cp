// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Matrix storage traits, ArrayStorage, VecStorage, ViewStorage/SliceStorage, and
// MatrixIndex/DimRange ported 1:1 from nalgebra::base::{storage, array_storage,
// vec_storage, matrix_view, alias_view, alias_slice, construction_view, indexing}.

import { MatrixShape, MatrixStrides } from "./dimension.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Low-level read-only matrix storage trait (`nalgebra::base::storage::RawStorage`).
pub trait RawStorage {
    /// Return the shape `(nrows, ncols)` of this storage.
    fn shape(): MatrixShape;
    /// Return the strides `(rstride, cstride)` of this storage.
    fn strides(): MatrixStrides;
    /// Read element at `(row, col)` without bounds panic (returns `0.0` if out of bounds).
    fn get_unchecked_val(row: usize, col: usize): f64;
    /// Read element at `(row, col)` with bounds checking.
    fn get_val(row: usize, col: usize): f64?;
    /// Number of rows in this storage.
    fn nrows(): usize;
    /// Number of columns in this storage.
    fn ncols(): usize;
    /// Total element count `nrows * ncols`.
    fn len(): usize;
    /// Returns `true` if `len() == 0`.
    fn is_empty(): bool;
    /// Returns `true` if the underlying elements are stored contiguously in column-major order.
    fn is_contiguous_storage(): bool;
}

/// Owned or borrowed read-only storage trait (`nalgebra::base::storage::Storage`).
pub trait Storage {
    /// Copy all elements into a contiguous column-major slice `[]f64`.
    fn into_owned_data(): []f64;
    /// Clone the storage contents as a new contiguous slice.
    fn clone_owned_data(): []f64;
}

/// Low-level mutable matrix storage trait (`nalgebra::base::storage::RawStorageMut`).
pub trait RawStorageMut {
    /// Write `val` at `(row, col)` if in bounds.
    fn set_val(*_, row: usize, col: usize, val: f64): bool;
    /// Fill all elements in the storage with `val`.
    fn fill_val(*_, val: f64);
    /// Swap two elements `(r1, c1)` and `(r2, c2)`.
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize);
}

/// Mutable storage trait (`nalgebra::base::storage::StorageMut`).
pub trait StorageMut {
    /// Scale all elements in place by `factor`.
    fn scale_storage_mut(*_, factor: f64);
    /// Add `other` elementwise into `self` (assuming matching shape).
    fn add_assign_slice(*_, other: []f64);
}

/// Marker trait for storages with contiguous column-major layout
/// (`nalgebra::base::storage::IsContiguous`).
pub trait IsContiguous {
    /// Return the underlying contiguous data slice.
    fn as_contiguous_slice(): []f64;
}

/// Trait for storages that can be reshaped without reallocating
/// (`nalgebra::base::storage::ReshapableStorage`).
pub trait ReshapableStorage {
    /// Attempt to reshape storage to `(new_nrows, new_ncols)` if `new_nrows * new_ncols == len()`.
    fn reshape_storage(new_nrows: usize, new_ncols: usize): VecStorage64?;
}

/// Range descriptor for matrix row/column slicing (`nalgebra::base::matrix_view::DimRange`).
pub trait DimRange {
    /// Lower bound index (inclusive).
    fn lower_bound(dim: usize): usize;
    /// Upper bound index (exclusive).
    fn upper_bound(dim: usize): usize;
    /// Number of elements selected by this range.
    fn range_len(dim: usize): usize;
}

/// Legacy alias trait for `DimRange` (`nalgebra::base::matrix_view::SliceRange`).
pub trait SliceRange {
    /// Lower bound index (inclusive).
    fn slice_begin(dim: usize): usize;
    /// Upper bound index (exclusive).
    fn slice_end(dim: usize): usize;
    /// Number of elements selected.
    fn slice_len(dim: usize): usize;
}

/// Inclusive/exclusive index range `start..end` implementing `DimRange` and `SliceRange`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct IndexRange {
    /// Start index (inclusive).
    pub start: usize;
    /// End index (exclusive). `0xffffffffffffffff` means full dimension.
    pub end: usize;

    /// Construct a half-open range `start..end`.
    pub static fn new(start: usize, end: usize): IndexRange {
        return IndexRange{ start: start, end: end };
    }

    /// Construct a full range `..`.
    pub static fn full(): IndexRange {
        return IndexRange{ start: 0, end: 0xffffffffffffffff };
    }

    /// Construct a range `start..`.
    pub static fn from_start(start: usize): IndexRange {
        return IndexRange{ start: start, end: 0xffffffffffffffff };
    }

    /// Construct a range `..end`.
    pub static fn to_end(end: usize): IndexRange {
        return IndexRange{ start: 0, end: end };
    }

    /// Construct a single-index range `idx..idx+1`.
    pub static fn single(idx: usize): IndexRange {
        return IndexRange{ start: idx, end: idx + 1 };
    }
}

impl DimRange for IndexRange {
    fn lower_bound(dim: usize): usize {
        if (_.start > dim) {
            return dim;
        }
        return _.start;
    }

    fn upper_bound(dim: usize): usize {
        if (_.end > dim) {
            return dim;
        }
        return _.end;
    }

    fn range_len(dim: usize): usize {
        let lo = _.lower_bound(dim);
        let hi = _.upper_bound(dim);
        if (hi <= lo) {
            return 0;
        }
        return hi - lo;
    }
}

impl SliceRange for IndexRange {
    fn slice_begin(dim: usize): usize {
        return _.lower_bound(dim);
    }
    fn slice_end(dim: usize): usize {
        return _.upper_bound(dim);
    }
    fn slice_len(dim: usize): usize {
        return _.range_len(dim);
    }
}

/// Trait for immutable matrix indexing (`nalgebra::base::indexing::MatrixIndex`).
pub trait MatrixIndex {
    /// Extract indexed sub-matrix values from column-major `data` with shape `(nrows, ncols)`.
    fn index_matrix(data: []f64, nrows: usize, ncols: usize): VecStorage64?;
    /// Check whether this index is in bounds for `(nrows, ncols)`.
    fn is_in_bounds(nrows: usize, ncols: usize): bool;
}

/// Trait for mutable matrix indexing (`nalgebra::base::indexing::MatrixIndexMut`).
pub trait MatrixIndexMut {
    /// Write `values` into the indexed region of `data` with shape `(nrows, ncols)`.
    fn index_matrix_mut(data: []f64, nrows: usize, ncols: usize, values: []f64): bool;
}

/// Pair of `(row_range, col_range)` implementing `MatrixIndex` and `MatrixIndexMut`.
///
/// Migrated from `impl_index_pair!` and `impl_index_pairs!` macros in `nalgebra::base::indexing`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RangeIndexPair {
    /// Row range.
    pub rows: IndexRange;
    /// Column range.
    pub cols: IndexRange;

    /// Construct a new `RangeIndexPair`.
    pub static fn new(rows: IndexRange, cols: IndexRange): RangeIndexPair {
        return RangeIndexPair{ rows: rows, cols: cols };
    }
}

impl MatrixIndex for RangeIndexPair {
    fn is_in_bounds(nrows: usize, ncols: usize): bool {
        let r0 = _.rows.lower_bound(nrows);
        let r1 = _.rows.upper_bound(nrows);
        let c0 = _.cols.lower_bound(ncols);
        let c1 = _.cols.upper_bound(ncols);
        return r0 <= r1 && c0 <= c1 && r1 <= nrows && c1 <= ncols;
    }

    fn index_matrix(data: []f64, nrows: usize, ncols: usize): VecStorage64? {
        if (!_.is_in_bounds(nrows, ncols)) {
            return null;
        }
        let r0 = _.rows.lower_bound(nrows);
        let r1 = _.rows.upper_bound(nrows);
        let c0 = _.cols.lower_bound(ncols);
        let c1 = _.cols.upper_bound(ncols);
        let out_r = r1 - r0;
        let out_c = c1 - c0;
        let out: []f64 = [];
        let c = c0;
        while (c < c1) {
            let r = r0;
            while (r < r1) {
                let idx = r + c * nrows;
                if (idx < data.len) {
                    out.push(data[idx]);
                } else {
                    out.push(0.0);
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return VecStorage64.new(out_r, out_c, out);
    }
}

impl MatrixIndexMut for RangeIndexPair {
    fn index_matrix_mut(data: []f64, nrows: usize, ncols: usize, values: []f64): bool {
        if (!_.is_in_bounds(nrows, ncols)) {
            return false;
        }
        let r0 = _.rows.lower_bound(nrows);
        let r1 = _.rows.upper_bound(nrows);
        let c0 = _.cols.lower_bound(ncols);
        let c1 = _.cols.upper_bound(ncols);
        let k: usize = 0;
        let c = c0;
        while (c < c1) {
            let r = r0;
            while (r < r1) {
                let idx = r + c * nrows;
                if (idx < data.len && k < values.len) {
                    data[idx] = values[k];
                }
                k = k + 1;
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }
}

/// Heap-allocated column-major matrix storage for `f64` (`nalgebra::VecStorage<f64, R, C>`).
@[Clone, Debug, PartialEq]
pub struct VecStorage64 {
    /// Column-major contiguous data buffer.
    pub data: []f64;
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;

    /// Construct a `VecStorage64` from dimensions and column-major data.
    pub static fn new(nr: usize, nc: usize, data: []f64): VecStorage64 {
        return VecStorage64{ data: data, nrows_val: nr, ncols_val: nc };
    }

    /// Construct a zero-filled `VecStorage64`.
    pub static fn zeros(nr: usize, nc: usize): VecStorage64 {
        let buf: []f64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            buf.push(0.0);
            idx = idx + 1;
        }
        return VecStorage64{ data: buf, nrows_val: nr, ncols_val: nc };
    }

    /// Construct a `VecStorage64` filled with `val`.
    pub static fn from_element(nr: usize, nc: usize, val: f64): VecStorage64 {
        let buf: []f64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            buf.push(val);
            idx = idx + 1;
        }
        return VecStorage64{ data: buf, nrows_val: nr, ncols_val: nc };
    }

    /// Resize storage to `(new_nrows, new_ncols)`, filling new cells with `val`.
    pub fn resize(*_, new_nrows: usize, new_ncols: usize, val: f64) {
        let out: []f64 = [];
        let total = new_nrows * new_ncols;
        let i: usize = 0;
        while (i < total) {
            out.push(val);
            i = i + 1;
        }
        let copy_r = if (_.nrows_val < new_nrows) { _.nrows_val } else { new_nrows };
        let copy_c = if (_.ncols_val < new_ncols) { _.ncols_val } else { new_ncols };
        let c: usize = 0;
        while (c < copy_c) {
            let r: usize = 0;
            while (r < copy_r) {
                let src_idx = r + c * _.nrows_val;
                if (src_idx < _.data.len) {
                    out[r + c * new_nrows] = _.data[src_idx];
                }
                r = r + 1;
            }
            c = c + 1;
        }
        _.data = out;
        _.nrows_val = new_nrows;
        _.ncols_val = new_ncols;
    }

    /// Return a deep clone of this storage.
    pub fn clone_storage(): VecStorage64 {
        let out: []f64 = [];
        let i: usize = 0;
        while (i < _.data.len) {
            out.push(_.data[i]);
            i = i + 1;
        }
        return VecStorage64{ data: out, nrows_val: _.nrows_val, ncols_val: _.ncols_val };
    }
}

impl RawStorage for VecStorage64 {
    fn shape(): MatrixShape {
        return MatrixShape.new(_.nrows_val, _.ncols_val);
    }
    fn strides(): MatrixStrides {
        return MatrixStrides.col_major(_.nrows_val);
    }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        let idx = row + col * _.nrows_val;
        if (idx < _.data.len) {
            return _.data[idx];
        }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= _.nrows_val || col >= _.ncols_val) {
            return null;
        }
        let idx = row + col * _.nrows_val;
        if (idx >= _.data.len) {
            return null;
        }
        return _.data[idx];
    }
    fn nrows(): usize {
        return _.nrows_val;
    }
    fn ncols(): usize {
        return _.ncols_val;
    }
    fn len(): usize {
        return _.nrows_val * _.ncols_val;
    }
    fn is_empty(): bool {
        return _.nrows_val == 0 || _.ncols_val == 0;
    }
    fn is_contiguous_storage(): bool {
        return true;
    }
}

impl Storage for VecStorage64 {
    fn into_owned_data(): []f64 {
        return _.data;
    }
    fn clone_owned_data(): []f64 {
        let out: []f64 = [];
        let i: usize = 0;
        while (i < _.data.len) {
            out.push(_.data[i]);
            i = i + 1;
        }
        return out;
    }
}

impl RawStorageMut for VecStorage64 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= _.nrows_val || col >= _.ncols_val) {
            return false;
        }
        let idx = row + col * _.nrows_val;
        if (idx >= _.data.len) {
            return false;
        }
        _.data[idx] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let i: usize = 0;
        while (i < _.data.len) {
            _.data[i] = val;
            i = i + 1;
        }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= _.nrows_val || c1 >= _.ncols_val || r2 >= _.nrows_val || c2 >= _.ncols_val) {
            return;
        }
        let idx1 = r1 + c1 * _.nrows_val;
        let idx2 = r2 + c2 * _.nrows_val;
        if (idx1 < _.data.len && idx2 < _.data.len) {
            let tmp = _.data[idx1];
            _.data[idx1] = _.data[idx2];
            _.data[idx2] = tmp;
        }
    }
}

impl StorageMut for VecStorage64 {
    fn scale_storage_mut(*_, factor: f64) {
        let i: usize = 0;
        while (i < _.data.len) {
            _.data[i] = _.data[i] * factor;
            i = i + 1;
        }
    }
    fn add_assign_slice(*_, other: []f64) {
        let n = if (_.data.len < other.len) { _.data.len } else { other.len };
        let i: usize = 0;
        while (i < n) {
            _.data[i] = _.data[i] + other[i];
            i = i + 1;
        }
    }
}

impl IsContiguous for VecStorage64 {
    fn as_contiguous_slice(): []f64 {
        return _.data;
    }
}

impl ReshapableStorage for VecStorage64 {
    fn reshape_storage(new_nrows: usize, new_ncols: usize): VecStorage64? {
        if (new_nrows * new_ncols != _.nrows_val * _.ncols_val) {
            return null;
        }
        return VecStorage64.new(new_nrows, new_ncols, _.clone_owned_data());
    }
}

/// Generic heap-allocated column-major matrix storage (`nalgebra::VecStorage<T, R, C>`).
@[Clone, Debug, PartialEq]
pub struct VecStorage<T> {
    /// Column-major contiguous data buffer.
    pub data: []T;
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;

    /// Construct a generic `VecStorage<T>`.
    pub static fn new(nrows: usize, ncols: usize, data: []T): VecStorage<T> {
        return VecStorage<T>{ data: data, nrows_val: nrows, ncols_val: ncols };
    }

    /// Return matrix shape.
    pub fn shape(): MatrixShape {
        return MatrixShape.new(_.nrows_val, _.ncols_val);
    }

    /// Return total number of elements.
    pub fn len(): usize {
        return _.nrows_val * _.ncols_val;
    }

    /// Read element at `(row, col)`.
    pub fn get(row: usize, col: usize): T? {
        if (row >= _.nrows_val || col >= _.ncols_val) {
            return null;
        }
        let idx = row + col * _.nrows_val;
        if (idx >= _.data.len) {
            return null;
        }
        return _.data[idx];
    }

    /// Write element at `(row, col)`.
    pub fn set(*_, row: usize, col: usize, val: T): bool {
        if (row >= _.nrows_val || col >= _.ncols_val) {
            return false;
        }
        let idx = row + col * _.nrows_val;
        if (idx >= _.data.len) {
            return false;
        }
        _.data[idx] = val;
        return true;
    }
}

/// Fixed-size stack-allocated column-major storage for 2x2 matrices (`ArrayStorage<f64, 2, 2>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage2x2 {
    /// 4 elements stored in column-major order `[m00, m10, m01, m11]`.
    pub data: [4]f64;

    /// Construct from column-major 4-element array.
    pub static fn new(data: [4]f64): ArrayStorage2x2 {
        return ArrayStorage2x2{ data: data };
    }

    /// Zero-initialized 2x2 array storage.
    pub static fn zeros(): ArrayStorage2x2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return ArrayStorage2x2{ data: d };
    }
}

impl RawStorage for ArrayStorage2x2 {
    fn shape(): MatrixShape {
        return MatrixShape.new(2, 2);
    }
    fn strides(): MatrixStrides {
        return MatrixStrides.col_major(2);
    }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        let idx = row + col * 2;
        if (idx < 4) {
            return _.data[idx];
        }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 2 || col >= 2) {
            return null;
        }
        return _.data[row + col * 2];
    }
    fn nrows(): usize {
        return 2;
    }
    fn ncols(): usize {
        return 2;
    }
    fn len(): usize {
        return 4;
    }
    fn is_empty(): bool {
        return false;
    }
    fn is_contiguous_storage(): bool {
        return true;
    }
}

impl RawStorageMut for ArrayStorage2x2 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 2 || col >= 2) {
            return false;
        }
        _.data[row + col * 2] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        _.data[0] = val;
        _.data[1] = val;
        _.data[2] = val;
        _.data[3] = val;
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 2 || c1 >= 2 || r2 >= 2 || c2 >= 2) {
            return;
        }
        let idx1 = r1 + c1 * 2;
        let idx2 = r2 + c2 * 2;
        let tmp = _.data[idx1];
        _.data[idx1] = _.data[idx2];
        _.data[idx2] = tmp;
    }
}

/// Fixed-size stack-allocated column-major storage for 3x3 matrices (`ArrayStorage<f64, 3, 3>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage3x3 {
    /// 9 elements stored in column-major order.
    pub data: [9]f64;

    /// Construct from 9-element column-major array.
    pub static fn new(data: [9]f64): ArrayStorage3x3 {
        return ArrayStorage3x3{ data: data };
    }

    /// Zero-initialized 3x3 array storage.
    pub static fn zeros(): ArrayStorage3x3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return ArrayStorage3x3{ data: d };
    }
}

impl RawStorage for ArrayStorage3x3 {
    fn shape(): MatrixShape {
        return MatrixShape.new(3, 3);
    }
    fn strides(): MatrixStrides {
        return MatrixStrides.col_major(3);
    }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        let idx = row + col * 3;
        if (idx < 9) {
            return _.data[idx];
        }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 3 || col >= 3) {
            return null;
        }
        return _.data[row + col * 3];
    }
    fn nrows(): usize {
        return 3;
    }
    fn ncols(): usize {
        return 3;
    }
    fn len(): usize {
        return 9;
    }
    fn is_empty(): bool {
        return false;
    }
    fn is_contiguous_storage(): bool {
        return true;
    }
}

impl RawStorageMut for ArrayStorage3x3 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 3 || col >= 3) {
            return false;
        }
        _.data[row + col * 3] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let i: usize = 0;
        while (i < 9) {
            _.data[i] = val;
            i = i + 1;
        }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 3 || c1 >= 3 || r2 >= 3 || c2 >= 3) {
            return;
        }
        let idx1 = r1 + c1 * 3;
        let idx2 = r2 + c2 * 3;
        let tmp = _.data[idx1];
        _.data[idx1] = _.data[idx2];
        _.data[idx2] = tmp;
    }
}

/// Fixed-size stack-allocated column-major storage for 4x4 matrices (`ArrayStorage<f64, 4, 4>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage4x4 {
    /// 16 elements stored in column-major order.
    pub data: [16]f64;

    /// Construct from 16-element column-major array.
    pub static fn new(data: [16]f64): ArrayStorage4x4 {
        return ArrayStorage4x4{ data: data };
    }

    /// Zero-initialized 4x4 array storage.
    pub static fn zeros(): ArrayStorage4x4 {
        let d: [16]f64 = [
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
        ];
        return ArrayStorage4x4{ data: d };
    }
}

impl RawStorage for ArrayStorage4x4 {
    fn shape(): MatrixShape {
        return MatrixShape.new(4, 4);
    }
    fn strides(): MatrixStrides {
        return MatrixStrides.col_major(4);
    }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        let idx = row + col * 4;
        if (idx < 16) {
            return _.data[idx];
        }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 4 || col >= 4) {
            return null;
        }
        return _.data[row + col * 4];
    }
    fn nrows(): usize {
        return 4;
    }
    fn ncols(): usize {
        return 4;
    }
    fn len(): usize {
        return 16;
    }
    fn is_empty(): bool {
        return false;
    }
    fn is_contiguous_storage(): bool {
        return true;
    }
}

impl RawStorageMut for ArrayStorage4x4 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 4 || col >= 4) {
            return false;
        }
        _.data[row + col * 4] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let i: usize = 0;
        while (i < 16) {
            _.data[i] = val;
            i = i + 1;
        }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 4 || c1 >= 4 || r2 >= 4 || c2 >= 4) {
            return;
        }
        let idx1 = r1 + c1 * 4;
        let idx2 = r2 + c2 * 4;
        let tmp = _.data[idx1];
        _.data[idx1] = _.data[idx2];
        _.data[idx2] = tmp;
    }
}

/// Non-owning strided view over a matrix buffer (`nalgebra::ViewStorage` / `SliceStorage`).
///
/// Migrated from `view_storage_impl!`, `storage_impl!`, `impl_constructors!` (view),
/// and `impl_constructors_mut!` macros in `nalgebra::base::{matrix_view, construction_view}`.
@[Clone, Debug, PartialEq]
pub struct ViewStorage {
    /// Backing slice reference.
    pub backing: []f64;
    /// Starting element offset in `backing`.
    pub offset: usize;
    /// View shape `(nrows, ncols)`.
    pub view_shape: MatrixShape;
    /// View strides `(rstride, cstride)`.
    pub view_strides: MatrixStrides;

    /// Construct a strided `ViewStorage` (`from_slice_with_strides`).
    pub static fn from_slice_with_strides(
        backing: []f64,
        offset: usize,
        nr: usize,
        nc: usize,
        rstride: usize,
        cstride: usize,
    ): ViewStorage {
        return ViewStorage{
            backing: backing,
            offset: offset,
            view_shape: MatrixShape.new(nr, nc),
            view_strides: MatrixStrides.new(rstride, cstride),
        };
    }

    /// Construct a contiguous column-major `ViewStorage` (`from_slice`).
    pub static fn from_slice(backing: []f64, nr: usize, nc: usize): ViewStorage {
        return ViewStorage.from_slice_with_strides(backing, 0, nr, nc, 1, nr);
    }

    /// Extract a sub-view starting at `(start_r, start_c)` with shape `(sub_r, sub_c)`.
    pub fn sub_view(start_r: usize, start_c: usize, sub_r: usize, sub_c: usize): ViewStorage {
        let new_off = _.offset + _.view_strides.linear_index(start_r, start_c);
        return ViewStorage{
            backing: _.backing,
            offset: new_off,
            view_shape: MatrixShape.new(sub_r, sub_c),
            view_strides: _.view_strides,
        };
    }

    /// Extract a sub-view with additional step strides `(rstep, cstep)`.
    pub fn sub_view_with_steps(
        start_r: usize,
        start_c: usize,
        sub_r: usize,
        sub_c: usize,
        rstep: usize,
        cstep: usize,
    ): ViewStorage {
        let new_off = _.offset + _.view_strides.linear_index(start_r, start_c);
        let rs = _.view_strides.rstride * (rstep + 1);
        let cs = _.view_strides.cstride * (cstep + 1);
        return ViewStorage{
            backing: _.backing,
            offset: new_off,
            view_shape: MatrixShape.new(sub_r, sub_c),
            view_strides: MatrixStrides.new(rs, cs),
        };
    }

    /// Materialize this view into an owned `VecStorage64`.
    pub fn into_owned(): VecStorage64 {
        let out: []f64 = [];
        let c: usize = 0;
        while (c < _.view_shape.ncols) {
            let r: usize = 0;
            while (r < _.view_shape.nrows) {
                out.push(_.get_unchecked_val(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return VecStorage64.new(_.view_shape.nrows, _.view_shape.ncols, out);
    }
}

impl RawStorage for ViewStorage {
    fn shape(): MatrixShape {
        return _.view_shape;
    }
    fn strides(): MatrixStrides {
        return _.view_strides;
    }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        let idx = _.offset + _.view_strides.linear_index(row, col);
        if (idx < _.backing.len) {
            return _.backing[idx];
        }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= _.view_shape.nrows || col >= _.view_shape.ncols) {
            return null;
        }
        let idx = _.offset + _.view_strides.linear_index(row, col);
        if (idx >= _.backing.len) {
            return null;
        }
        return _.backing[idx];
    }
    fn nrows(): usize {
        return _.view_shape.nrows;
    }
    fn ncols(): usize {
        return _.view_shape.ncols;
    }
    fn len(): usize {
        return _.view_shape.len();
    }
    fn is_empty(): bool {
        return _.view_shape.is_empty();
    }
    fn is_contiguous_storage(): bool {
        return _.view_strides.is_contiguous(_.view_shape.nrows);
    }
}

impl Storage for ViewStorage {
    fn into_owned_data(): []f64 {
        return _.into_owned().data;
    }
    fn clone_owned_data(): []f64 {
        return _.into_owned().data;
    }
}

/// Mutable strided view over a matrix buffer (`nalgebra::ViewStorageMut` / `SliceStorageMut`).
@[Clone, Debug, PartialEq]
pub struct ViewStorageMut {
    /// Backing mutable slice.
    pub backing: []f64;
    /// Starting element offset in `backing`.
    pub offset: usize;
    /// View shape `(nrows, ncols)`.
    pub view_shape: MatrixShape;
    /// View strides `(rstride, cstride)`.
    pub view_strides: MatrixStrides;

    /// Construct a mutable strided view (`from_slice_with_strides_mut`).
    pub static fn from_slice_with_strides_mut(
        backing: []f64,
        offset: usize,
        nr: usize,
        nc: usize,
        rstride: usize,
        cstride: usize,
    ): ViewStorageMut {
        return ViewStorageMut{
            backing: backing,
            offset: offset,
            view_shape: MatrixShape.new(nr, nc),
            view_strides: MatrixStrides.new(rstride, cstride),
        };
    }

    /// Construct a contiguous mutable view (`from_slice_mut`).
    pub static fn from_slice_mut(backing: []f64, nr: usize, nc: usize): ViewStorageMut {
        return ViewStorageMut.from_slice_with_strides_mut(backing, 0, nr, nc, 1, nr);
    }

    /// Convert to an immutable `ViewStorage`.
    pub fn as_view(): ViewStorage {
        return ViewStorage{
            backing: _.backing,
            offset: _.offset,
            view_shape: _.view_shape,
            view_strides: _.view_strides,
        };
    }
}

impl RawStorage for ViewStorageMut {
    fn shape(): MatrixShape {
        return _.view_shape;
    }
    fn strides(): MatrixStrides {
        return _.view_strides;
    }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        let idx = _.offset + _.view_strides.linear_index(row, col);
        if (idx < _.backing.len) {
            return _.backing[idx];
        }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= _.view_shape.nrows || col >= _.view_shape.ncols) {
            return null;
        }
        let idx = _.offset + _.view_strides.linear_index(row, col);
        if (idx >= _.backing.len) {
            return null;
        }
        return _.backing[idx];
    }
    fn nrows(): usize {
        return _.view_shape.nrows;
    }
    fn ncols(): usize {
        return _.view_shape.ncols;
    }
    fn len(): usize {
        return _.view_shape.len();
    }
    fn is_empty(): bool {
        return _.view_shape.is_empty();
    }
    fn is_contiguous_storage(): bool {
        return _.view_strides.is_contiguous(_.view_shape.nrows);
    }
}

impl RawStorageMut for ViewStorageMut {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= _.view_shape.nrows || col >= _.view_shape.ncols) {
            return false;
        }
        let idx = _.offset + _.view_strides.linear_index(row, col);
        if (idx >= _.backing.len) {
            return false;
        }
        _.backing[idx] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let c: usize = 0;
        while (c < _.view_shape.ncols) {
            let r: usize = 0;
            while (r < _.view_shape.nrows) {
                let idx = _.offset + _.view_strides.linear_index(r, c);
                if (idx < _.backing.len) {
                    _.backing[idx] = val;
                }
                r = r + 1;
            }
            c = c + 1;
        }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= _.view_shape.nrows || c1 >= _.view_shape.ncols) {
            return;
        }
        if (r2 >= _.view_shape.nrows || c2 >= _.view_shape.ncols) {
            return;
        }
        let idx1 = _.offset + _.view_strides.linear_index(r1, c1);
        let idx2 = _.offset + _.view_strides.linear_index(r2, c2);
        if (idx1 < _.backing.len && idx2 < _.backing.len) {
            let tmp = _.backing[idx1];
            _.backing[idx1] = _.backing[idx2];
            _.backing[idx2] = tmp;
        }
    }
}

impl StorageMut for ViewStorageMut {
    fn scale_storage_mut(*_, factor: f64) {
        let c: usize = 0;
        while (c < _.view_shape.ncols) {
            let r: usize = 0;
            while (r < _.view_shape.nrows) {
                let idx = _.offset + _.view_strides.linear_index(r, c);
                if (idx < _.backing.len) {
                    _.backing[idx] = _.backing[idx] * factor;
                }
                r = r + 1;
            }
            c = c + 1;
        }
    }
    fn add_assign_slice(*_, other: []f64) {
        let k: usize = 0;
        let c: usize = 0;
        while (c < _.view_shape.ncols) {
            let r: usize = 0;
            while (r < _.view_shape.nrows) {
                let idx = _.offset + _.view_strides.linear_index(r, c);
                if (idx < _.backing.len && k < other.len) {
                    _.backing[idx] = _.backing[idx] + other[k];
                }
                k = k + 1;
                r = r + 1;
            }
            c = c + 1;
        }
    }
}

/// Legacy type alias matching `nalgebra::SliceStorage`.
pub type SliceStorage = ViewStorage;
/// Legacy type alias matching `nalgebra::SliceStorageMut`.
pub type SliceStorageMut = ViewStorageMut;
/// Legacy type alias matching `nalgebra::DMatrixView`.
pub type DMatrixView = ViewStorage;
/// Legacy type alias matching `nalgebra::DMatrixViewMut`.
pub type DMatrixViewMut = ViewStorageMut;
/// Legacy type alias matching `nalgebra::DVectorView`.
pub type DVectorView = ViewStorage;
/// Legacy type alias matching `nalgebra::DVectorViewMut`.
pub type DVectorViewMut = ViewStorageMut;

/// Migrated `view_storage_impl!` / `storage_impl!` macro helper: construct a `ViewStorage`.
pub fn macro_view_storage_from_buf(
    buf: []f64,
    nrows: usize,
    ncols: usize,
    rstride: usize,
    cstride: usize,
): ViewStorage {
    return ViewStorage.from_slice_with_strides(buf, 0, nrows, ncols, rstride, cstride);
}

/// Migrated `impl_constructors!` (view) macro helper: create immutable view from contiguous slice.
pub fn macro_view_from_slice(buf: []f64, nrows: usize, ncols: usize): ViewStorage {
    return ViewStorage.from_slice(buf, nrows, ncols);
}

/// Migrated `impl_constructors_mut!` (view) macro helper: create mutable view from contiguous slice.
pub fn macro_view_from_slice_mut(buf: []f64, nrows: usize, ncols: usize): ViewStorageMut {
    return ViewStorageMut.from_slice_mut(buf, nrows, ncols);
}

/// Migrated `impl_index_pair!` / `impl_index_pairs!` macro helper: slice a matrix by row/col ranges.
pub fn macro_index_pair_slice(
    data: []f64,
    nrows: usize,
    ncols: usize,
    r_start: usize,
    r_end: usize,
    c_start: usize,
    c_end: usize,
): VecStorage64? {
    let pair = RangeIndexPair.new(IndexRange.new(r_start, r_end), IndexRange.new(c_start, c_end));
    return pair.index_matrix(data, nrows, ncols);
}

/// Fixed-size stack-allocated 1D vector storage (`ArrayStorage<f64, 1, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage1 {
    /// 1 contiguous `f64` elements.
    pub data: [1]f64;

    /// Construct from `[1]f64` array.
    pub static fn new(d: [1]f64): ArrayStorage1 { return ArrayStorage1{ data: d }; }
    /// Zero-initialized 1D storage.
    pub static fn zeros(): ArrayStorage1 {
        let d: [1]f64 = [0.0];
        return ArrayStorage1{ data: d };
    }
}

impl RawStorage for ArrayStorage1 {
    fn shape(): MatrixShape { return MatrixShape.new(1, 1); }
    fn strides(): MatrixStrides { return MatrixStrides.col_major(1); }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        if (row < 1 && col == 0) { return _.data[row]; }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 1 || col != 0) { return null; }
        return _.data[row];
    }
    fn nrows(): usize { return 1; }
    fn ncols(): usize { return 1; }
    fn len(): usize { return 1; }
    fn is_empty(): bool { return false; }
    fn is_contiguous_storage(): bool { return true; }
}

impl RawStorageMut for ArrayStorage1 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 1 || col != 0) { return false; }
        _.data[row] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let idx: usize = 0;
        while (idx < 1) { _.data[idx] = val; idx = idx + 1; }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 1 || r2 >= 1 || c1 != 0 || c2 != 0) { return; }
        let tmp = _.data[r1];
        _.data[r1] = _.data[r2];
        _.data[r2] = tmp;
    }
}


/// Fixed-size stack-allocated 2D vector storage (`ArrayStorage<f64, 2, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage2 {
    /// 2 contiguous `f64` elements.
    pub data: [2]f64;

    /// Construct from `[2]f64` array.
    pub static fn new(d: [2]f64): ArrayStorage2 { return ArrayStorage2{ data: d }; }
    /// Zero-initialized 2D storage.
    pub static fn zeros(): ArrayStorage2 {
        let d: [2]f64 = [0.0, 0.0];
        return ArrayStorage2{ data: d };
    }
}

impl RawStorage for ArrayStorage2 {
    fn shape(): MatrixShape { return MatrixShape.new(2, 1); }
    fn strides(): MatrixStrides { return MatrixStrides.col_major(2); }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        if (row < 2 && col == 0) { return _.data[row]; }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 2 || col != 0) { return null; }
        return _.data[row];
    }
    fn nrows(): usize { return 2; }
    fn ncols(): usize { return 1; }
    fn len(): usize { return 2; }
    fn is_empty(): bool { return false; }
    fn is_contiguous_storage(): bool { return true; }
}

impl RawStorageMut for ArrayStorage2 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 2 || col != 0) { return false; }
        _.data[row] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let idx: usize = 0;
        while (idx < 2) { _.data[idx] = val; idx = idx + 1; }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 2 || r2 >= 2 || c1 != 0 || c2 != 0) { return; }
        let tmp = _.data[r1];
        _.data[r1] = _.data[r2];
        _.data[r2] = tmp;
    }
}


/// Fixed-size stack-allocated 3D vector storage (`ArrayStorage<f64, 3, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage3 {
    /// 3 contiguous `f64` elements.
    pub data: [3]f64;

    /// Construct from `[3]f64` array.
    pub static fn new(d: [3]f64): ArrayStorage3 { return ArrayStorage3{ data: d }; }
    /// Zero-initialized 3D storage.
    pub static fn zeros(): ArrayStorage3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return ArrayStorage3{ data: d };
    }
}

impl RawStorage for ArrayStorage3 {
    fn shape(): MatrixShape { return MatrixShape.new(3, 1); }
    fn strides(): MatrixStrides { return MatrixStrides.col_major(3); }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        if (row < 3 && col == 0) { return _.data[row]; }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 3 || col != 0) { return null; }
        return _.data[row];
    }
    fn nrows(): usize { return 3; }
    fn ncols(): usize { return 1; }
    fn len(): usize { return 3; }
    fn is_empty(): bool { return false; }
    fn is_contiguous_storage(): bool { return true; }
}

impl RawStorageMut for ArrayStorage3 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 3 || col != 0) { return false; }
        _.data[row] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let idx: usize = 0;
        while (idx < 3) { _.data[idx] = val; idx = idx + 1; }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 3 || r2 >= 3 || c1 != 0 || c2 != 0) { return; }
        let tmp = _.data[r1];
        _.data[r1] = _.data[r2];
        _.data[r2] = tmp;
    }
}


/// Fixed-size stack-allocated 4D vector storage (`ArrayStorage<f64, 4, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage4 {
    /// 4 contiguous `f64` elements.
    pub data: [4]f64;

    /// Construct from `[4]f64` array.
    pub static fn new(d: [4]f64): ArrayStorage4 { return ArrayStorage4{ data: d }; }
    /// Zero-initialized 4D storage.
    pub static fn zeros(): ArrayStorage4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return ArrayStorage4{ data: d };
    }
}

impl RawStorage for ArrayStorage4 {
    fn shape(): MatrixShape { return MatrixShape.new(4, 1); }
    fn strides(): MatrixStrides { return MatrixStrides.col_major(4); }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        if (row < 4 && col == 0) { return _.data[row]; }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 4 || col != 0) { return null; }
        return _.data[row];
    }
    fn nrows(): usize { return 4; }
    fn ncols(): usize { return 1; }
    fn len(): usize { return 4; }
    fn is_empty(): bool { return false; }
    fn is_contiguous_storage(): bool { return true; }
}

impl RawStorageMut for ArrayStorage4 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 4 || col != 0) { return false; }
        _.data[row] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let idx: usize = 0;
        while (idx < 4) { _.data[idx] = val; idx = idx + 1; }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 4 || r2 >= 4 || c1 != 0 || c2 != 0) { return; }
        let tmp = _.data[r1];
        _.data[r1] = _.data[r2];
        _.data[r2] = tmp;
    }
}


/// Fixed-size stack-allocated 5D vector storage (`ArrayStorage<f64, 5, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage5 {
    /// 5 contiguous `f64` elements.
    pub data: [5]f64;

    /// Construct from `[5]f64` array.
    pub static fn new(d: [5]f64): ArrayStorage5 { return ArrayStorage5{ data: d }; }
    /// Zero-initialized 5D storage.
    pub static fn zeros(): ArrayStorage5 {
        let d: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return ArrayStorage5{ data: d };
    }
}

impl RawStorage for ArrayStorage5 {
    fn shape(): MatrixShape { return MatrixShape.new(5, 1); }
    fn strides(): MatrixStrides { return MatrixStrides.col_major(5); }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        if (row < 5 && col == 0) { return _.data[row]; }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 5 || col != 0) { return null; }
        return _.data[row];
    }
    fn nrows(): usize { return 5; }
    fn ncols(): usize { return 1; }
    fn len(): usize { return 5; }
    fn is_empty(): bool { return false; }
    fn is_contiguous_storage(): bool { return true; }
}

impl RawStorageMut for ArrayStorage5 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 5 || col != 0) { return false; }
        _.data[row] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let idx: usize = 0;
        while (idx < 5) { _.data[idx] = val; idx = idx + 1; }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 5 || r2 >= 5 || c1 != 0 || c2 != 0) { return; }
        let tmp = _.data[r1];
        _.data[r1] = _.data[r2];
        _.data[r2] = tmp;
    }
}


/// Fixed-size stack-allocated 6D vector storage (`ArrayStorage<f64, 6, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct ArrayStorage6 {
    /// 6 contiguous `f64` elements.
    pub data: [6]f64;

    /// Construct from `[6]f64` array.
    pub static fn new(d: [6]f64): ArrayStorage6 { return ArrayStorage6{ data: d }; }
    /// Zero-initialized 6D storage.
    pub static fn zeros(): ArrayStorage6 {
        let d: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return ArrayStorage6{ data: d };
    }
}

impl RawStorage for ArrayStorage6 {
    fn shape(): MatrixShape { return MatrixShape.new(6, 1); }
    fn strides(): MatrixStrides { return MatrixStrides.col_major(6); }
    fn get_unchecked_val(row: usize, col: usize): f64 {
        if (row < 6 && col == 0) { return _.data[row]; }
        return 0.0;
    }
    fn get_val(row: usize, col: usize): f64? {
        if (row >= 6 || col != 0) { return null; }
        return _.data[row];
    }
    fn nrows(): usize { return 6; }
    fn ncols(): usize { return 1; }
    fn len(): usize { return 6; }
    fn is_empty(): bool { return false; }
    fn is_contiguous_storage(): bool { return true; }
}

impl RawStorageMut for ArrayStorage6 {
    fn set_val(*_, row: usize, col: usize, val: f64): bool {
        if (row >= 6 || col != 0) { return false; }
        _.data[row] = val;
        return true;
    }
    fn fill_val(*_, val: f64) {
        let idx: usize = 0;
        while (idx < 6) { _.data[idx] = val; idx = idx + 1; }
    }
    fn swap_elements(*_, r1: usize, c1: usize, r2: usize, c2: usize) {
        if (r1 >= 6 || r2 >= 6 || c1 != 0 || c2 != 0) { return; }
        let tmp = _.data[r1];
        _.data[r1] = _.data[r2];
        _.data[r2] = tmp;
    }
}

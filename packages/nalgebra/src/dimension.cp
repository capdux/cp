// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Dimensions, shape constraints, and matrix buffer allocators ported 1:1 from
// nalgebra::base::{dimension, constraint, allocator, default_allocator} and lib.rs macros.

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Trait implemented by any dimension type (`Const<N>` or `Dyn`) (`nalgebra::base::dimension::Dim`).
///
/// Dimensions describe the number of rows or columns of a matrix or vector,
/// either statically at compile time (`Const`) or dynamically at runtime (`Dyn`).
pub trait Dim {
    /// Returns the runtime value of this dimension.
    fn value(): usize;
    /// Returns `true` if this dimension is known only at runtime (`Dyn`).
    fn is_dynamic(): bool;
    /// Try to construct this dimension from a runtime `usize`.
    fn try_to_usize(): usize?;
}

/// Trait implemented by statically-known dimensions (`nalgebra::base::dimension::DimName`).
pub trait DimName {
    /// Static compile-time dimension value.
    fn dim_static(): usize;
    /// Construct the dimension descriptor.
    fn name_value(): usize;
}

/// Marker trait implemented by dynamic dimensions (`nalgebra::base::dimension::IsDynamic`).
pub trait IsDynamic {
    /// Returns `true` for dynamic dimensions (`Dyn`).
    fn is_dyn_marker(): bool;
}

/// Marker trait implemented by dimensions that are not statically equal to 1
/// (`nalgebra::base::dimension::IsNotStaticOne`).
pub trait IsNotStaticOne {
    /// Returns `true` if the dimension is not `Const<1>`.
    fn is_not_static_one(): bool;
}

/// Conversion trait from typenum-style dimension markers to `ConstDim`
/// (`nalgebra::base::dimension::ToConst`).
pub trait ToConst {
    /// Convert this dimension marker into a `ConstDim`.
    fn to_const_dim(): ConstDim;
}

/// Conversion trait from `ConstDim` to typenum-style dimension tags
/// (`nalgebra::base::dimension::ToTypenum`).
pub trait ToTypenum {
    /// Return the integer typenum tag (`U0`, `U1`, `U2`, ...).
    fn to_typenum_id(): usize;
}

/// A statically-known matrix dimension (`nalgebra::Const<R>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct ConstDim {
    /// Compile-time / fixed dimension value.
    pub n: usize;

    /// Construct a new static dimension `Const<N>`.
    pub static fn new(n: usize): ConstDim {
        return ConstDim{ n: n };
    }

    /// Return the dimension value.
    pub fn dim(): usize {
        return _.n;
    }

    /// Add two dimensions (`dim_ops` migrated macro helper).
    pub fn add_dim(other: ConstDim): ConstDim {
        return ConstDim{ n: _.n + other.n };
    }

    /// Subtract `other` from `self`, saturating at 0 (`dim_ops` migrated macro helper).
    pub fn sub_dim(other: ConstDim): ConstDim {
        if (_.n >= other.n) {
            return ConstDim{ n: _.n - other.n };
        }
        return ConstDim{ n: 0 };
    }

    /// Multiply two dimensions (`dim_ops` migrated macro helper).
    pub fn mul_dim(other: ConstDim): ConstDim {
        return ConstDim{ n: _.n * other.n };
    }

    /// Divide two dimensions (`dim_ops` migrated macro helper).
    pub fn div_dim(other: ConstDim): ConstDim {
        if (other.n == 0) {
            return ConstDim{ n: 0 };
        }
        return ConstDim{ n: _.n / other.n };
    }

    /// Minimum of two dimensions (`DimMin`).
    pub fn min_dim(other: ConstDim): ConstDim {
        if (_.n <= other.n) {
            return ConstDim{ n: _.n };
        }
        return ConstDim{ n: other.n };
    }

    /// Maximum of two dimensions (`DimMax`).
    pub fn max_dim(other: ConstDim): ConstDim {
        if (_.n >= other.n) {
            return ConstDim{ n: _.n };
        }
        return ConstDim{ n: other.n };
    }

    /// Check equality with another `ConstDim`.
    pub fn eq_dim(other: ConstDim): bool {
        return _.n == other.n;
    }
}

impl Dim for ConstDim {
    fn value(): usize {
        return _.n;
    }
    fn is_dynamic(): bool {
        return false;
    }
    fn try_to_usize(): usize? {
        return _.n;
    }
}

impl DimName for ConstDim {
    fn dim_static(): usize {
        return _.n;
    }
    fn name_value(): usize {
        return _.n;
    }
}

impl IsNotStaticOne for ConstDim {
    fn is_not_static_one(): bool {
        return _.n != 1;
    }
}

impl ToConst for ConstDim {
    fn to_const_dim(): ConstDim {
        return ConstDim{ n: _.n };
    }
}

impl ToTypenum for ConstDim {
    fn to_typenum_id(): usize {
        return _.n;
    }
}

/// A dynamically-sized matrix dimension (`nalgebra::Dyn`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Dyn {
    /// Runtime dimension size.
    pub val: usize;

    /// Construct a new dynamic dimension `Dyn(val)`.
    pub static fn new(val: usize): Dyn {
        return Dyn{ val: val };
    }

    /// Return the runtime value.
    pub fn dim(): usize {
        return _.val;
    }

    /// Add two dynamic dimensions.
    pub fn add_dim(other: Dyn): Dyn {
        return Dyn{ val: _.val + other.val };
    }

    /// Subtract two dynamic dimensions (saturating).
    pub fn sub_dim(other: Dyn): Dyn {
        if (_.val >= other.val) {
            return Dyn{ val: _.val - other.val };
        }
        return Dyn{ val: 0 };
    }

    /// Multiply two dynamic dimensions.
    pub fn mul_dim(other: Dyn): Dyn {
        return Dyn{ val: _.val * other.val };
    }

    /// Divide two dynamic dimensions.
    pub fn div_dim(other: Dyn): Dyn {
        if (other.val == 0) {
            return Dyn{ val: 0 };
        }
        return Dyn{ val: _.val / other.val };
    }

    /// Minimum of two dynamic dimensions.
    pub fn min_dim(other: Dyn): Dyn {
        if (_.val <= other.val) {
            return Dyn{ val: _.val };
        }
        return Dyn{ val: other.val };
    }

    /// Maximum of two dynamic dimensions.
    pub fn max_dim(other: Dyn): Dyn {
        if (_.val >= other.val) {
            return Dyn{ val: _.val };
        }
        return Dyn{ val: other.val };
    }
}

impl Dim for Dyn {
    fn value(): usize {
        return _.val;
    }
    fn is_dynamic(): bool {
        return true;
    }
    fn try_to_usize(): usize? {
        return _.val;
    }
}

impl IsDynamic for Dyn {
    fn is_dyn_marker(): bool {
        return true;
    }
}

impl IsNotStaticOne for Dyn {
    fn is_not_static_one(): bool {
        return true;
    }
}

/// Type alias matching legacy `nalgebra::Dynamic`.
pub type Dynamic = Dyn;

/// Unified dimension value representing either a static `ConstDim` or runtime `Dyn`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct DimValue {
    /// Numeric extent.
    pub extent: usize;
    /// Whether this extent is dynamic (`Dyn`) or static (`Const`).
    pub dynamic: bool;

    /// Create a static dimension value.
    pub static fn from_const(n: usize): DimValue {
        return DimValue{ extent: n, dynamic: false };
    }

    /// Create a dynamic dimension value.
    pub static fn from_dyn(n: usize): DimValue {
        return DimValue{ extent: n, dynamic: true };
    }

    /// Return the dimension size.
    pub fn value(): usize {
        return _.extent;
    }

    /// Return `true` if dynamic.
    pub fn is_dynamic(): bool {
        return _.dynamic;
    }
}

/// Static dimension constants `U0` through `U16` (migrated from `from_to_typenum` macro).
pub const U0: ConstDim = ConstDim{ n: 0 };
/// Static dimension 1 (`nalgebra::U1`).
pub const U1: ConstDim = ConstDim{ n: 1 };
/// Static dimension 2 (`nalgebra::U2`).
pub const U2: ConstDim = ConstDim{ n: 2 };
/// Static dimension 3 (`nalgebra::U3`).
pub const U3: ConstDim = ConstDim{ n: 3 };
/// Static dimension 4 (`nalgebra::U4`).
pub const U4: ConstDim = ConstDim{ n: 4 };
/// Static dimension 5 (`nalgebra::U5`).
pub const U5: ConstDim = ConstDim{ n: 5 };
/// Static dimension 6 (`nalgebra::U6`).
pub const U6: ConstDim = ConstDim{ n: 6 };
/// Static dimension 7 (`nalgebra::U7`).
pub const U7: ConstDim = ConstDim{ n: 7 };
/// Static dimension 8 (`nalgebra::U8`).
pub const U8: ConstDim = ConstDim{ n: 8 };
/// Static dimension 9 (`nalgebra::U9`).
pub const U9: ConstDim = ConstDim{ n: 9 };
/// Static dimension 10 (`nalgebra::U10`).
pub const U10: ConstDim = ConstDim{ n: 10 };
/// Static dimension 12 (`nalgebra::U12`).
pub const U12: ConstDim = ConstDim{ n: 12 };
/// Static dimension 16 (`nalgebra::U16`).
pub const U16: ConstDim = ConstDim{ n: 16 };

/// Migrated `dim_ops!` macro helper: compute sum of two `DimValue`s.
pub fn macro_dim_ops_add(a: DimValue, b: DimValue): DimValue {
    return DimValue{ extent: a.extent + b.extent, dynamic: a.dynamic || b.dynamic };
}

/// Migrated `dim_ops!` macro helper: compute difference of two `DimValue`s.
pub fn macro_dim_ops_sub(a: DimValue, b: DimValue): DimValue {
    let ext = if (a.extent >= b.extent) { a.extent - b.extent } else { 0 };
    return DimValue{ extent: ext, dynamic: a.dynamic || b.dynamic };
}

/// Migrated `dim_ops!` macro helper: compute product of two `DimValue`s.
pub fn macro_dim_ops_mul(a: DimValue, b: DimValue): DimValue {
    return DimValue{ extent: a.extent * b.extent, dynamic: a.dynamic || b.dynamic };
}

/// Migrated `dim_ops!` macro helper: compute quotient of two `DimValue`s.
pub fn macro_dim_ops_div(a: DimValue, b: DimValue): DimValue {
    let ext = if (b.extent == 0) { 0 } else { a.extent / b.extent };
    return DimValue{ extent: ext, dynamic: a.dynamic || b.dynamic };
}

/// Migrated `dim_ops!` macro helper: compute minimum of two `DimValue`s.
pub fn macro_dim_ops_min(a: DimValue, b: DimValue): DimValue {
    let ext = if (a.extent <= b.extent) { a.extent } else { b.extent };
    return DimValue{ extent: ext, dynamic: a.dynamic && b.dynamic };
}

/// Migrated `dim_ops!` macro helper: compute maximum of two `DimValue`s.
pub fn macro_dim_ops_max(a: DimValue, b: DimValue): DimValue {
    let ext = if (a.extent >= b.extent) { a.extent } else { b.extent };
    return DimValue{ extent: ext, dynamic: a.dynamic || b.dynamic };
}

/// Migrated `from_to_typenum!` macro helper: convert a typenum id to `ConstDim`.
pub fn macro_from_to_typenum_to_const(id: usize): ConstDim {
    return ConstDim.new(id);
}

/// Migrated `from_to_typenum!` macro helper: convert a `ConstDim` to typenum id.
pub fn macro_from_to_typenum_to_id(d: ConstDim): usize {
    return d.n;
}

/// Migrated `slice_deprecation_note!` macro helper from `nalgebra::lib`.
pub fn macro_slice_deprecation_note(replacement: string): string {
    return replacement;
}

/// Shape `(nrows, ncols)` pair for matrices and views.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct MatrixShape {
    /// Number of rows.
    pub nrows: usize;
    /// Number of columns.
    pub ncols: usize;

    /// Construct a new `MatrixShape`.
    pub static fn new(nrows: usize, ncols: usize): MatrixShape {
        return MatrixShape{ nrows: nrows, ncols: ncols };
    }

    /// Total number of elements `nrows * ncols`.
    pub fn len(): usize {
        return _.nrows * _.ncols;
    }

    /// Returns `true` if `nrows == ncols`.
    pub fn is_square(): bool {
        return _.nrows == _.ncols;
    }

    /// Returns `true` if `nrows == 0 || ncols == 0`.
    pub fn is_empty(): bool {
        return _.nrows == 0 || _.ncols == 0;
    }

    /// Transposed shape `(ncols, nrows)`.
    pub fn transpose(): MatrixShape {
        return MatrixShape{ nrows: _.ncols, ncols: _.nrows };
    }
}

/// Trait proving two dimensions are compatible / equal (`nalgebra::base::constraint::DimEq`).
pub trait DimEq {
    /// Check whether dimensions `d1` and `d2` are equal.
    fn dim_eq(d1: usize, d2: usize): bool;
    /// Representative dimension when `d1 == d2`.
    fn representative(d1: usize, d2: usize): usize?;
}

/// Trait proving two matrix shapes have the same dimensions (`nalgebra::base::constraint::SameDimension`).
pub trait SameDimension {
    /// Check whether two shapes match.
    fn same_shape(a: MatrixShape, b: MatrixShape): bool;
}

/// Trait proving two matrices `(r1 x c1)` and `(r2 x c2)` can be multiplied (`c1 == r2`)
/// (`nalgebra::base::constraint::AreMultipliable`).
pub trait AreMultipliable {
    /// Check whether left shape `a` can multiply right shape `b`.
    fn are_multipliable(a: MatrixShape, b: MatrixShape): bool;
    /// Resulting product shape `(a.nrows, b.ncols)` if multipliable.
    fn product_shape(a: MatrixShape, b: MatrixShape): MatrixShape?;
}

/// Constraint marker struct implementing `DimEq`, `SameDimension`, and `AreMultipliable`
/// (`nalgebra::base::constraint::ShapeConstraint`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ShapeConstraint {
    /// Phantom marker byte.
    pub _marker: u8 = 0;

    /// Construct a `ShapeConstraint`.
    pub static fn new(): ShapeConstraint {
        return ShapeConstraint{ _marker: 0 };
    }
}

impl DimEq for ShapeConstraint {
    fn dim_eq(d1: usize, d2: usize): bool {
        return d1 == d2;
    }
    fn representative(d1: usize, d2: usize): usize? {
        if (d1 == d2) {
            return d1;
        }
        return null;
    }
}

impl SameDimension for ShapeConstraint {
    fn same_shape(a: MatrixShape, b: MatrixShape): bool {
        return a.nrows == b.nrows && a.ncols == b.ncols;
    }
}

impl AreMultipliable for ShapeConstraint {
    fn are_multipliable(a: MatrixShape, b: MatrixShape): bool {
        return a.ncols == b.nrows;
    }
    fn product_shape(a: MatrixShape, b: MatrixShape): MatrixShape? {
        if (a.ncols != b.nrows) {
            return null;
        }
        return MatrixShape{ nrows: a.nrows, ncols: b.ncols };
    }
}

/// Migrated `equality_trait_decl!` macro helper (`nalgebra::base::constraint`).
pub fn macro_equality_trait_check(a: MatrixShape, b: MatrixShape): bool {
    return a.nrows == b.nrows && a.ncols == b.ncols;
}

/// Trait implemented by matrix buffer allocators (`nalgebra::base::allocator::Allocator`).
pub trait Allocator {
    /// Allocate a zero-initialized `f64` buffer for shape `(nrows, ncols)`.
    fn allocate_zeros(nrows: usize, ncols: usize): []f64;
    /// Allocate a buffer filled with `val` for shape `(nrows, ncols)`.
    fn allocate_from_element(nrows: usize, ncols: usize, val: f64): []f64;
    /// Allocate a buffer copying elements from `src` (padding with `0.0` if shorter).
    fn allocate_from_slice(nrows: usize, ncols: usize, src: []f64): []f64;
}

/// Trait implemented by allocators that can reallocate a buffer to a new shape
/// (`nalgebra::base::allocator::Reallocator`).
pub trait Reallocator {
    /// Reallocate column-major buffer `buf` from `(old_r, old_c)` to `(new_r, new_c)`.
    fn reallocate_copy(
        old_r: usize,
        old_c: usize,
        new_r: usize,
        new_c: usize,
        buf: []f64,
    ): []f64;
}

/// Trait alias for allocators preserving matrix shape (`nalgebra::base::allocator::SameShapeAllocator`).
pub trait SameShapeAllocator {
    /// Allocate a buffer with the same shape as `shape`.
    fn allocate_same_shape(shape: MatrixShape): []f64;
}

/// Trait alias for allocators preserving vector length (`nalgebra::base::allocator::SameShapeVectorAllocator`).
pub trait SameShapeVectorAllocator {
    /// Allocate a column-vector buffer of length `len`.
    fn allocate_same_vector(len: usize): []f64;
}

/// The default allocator for all `nalgebra` matrices and vectors
/// (`nalgebra::base::default_allocator::DefaultAllocator`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DefaultAllocator {
    /// Phantom marker byte.
    pub _marker: u8 = 0;

    /// Create a `DefaultAllocator` instance.
    pub static fn new(): DefaultAllocator {
        return DefaultAllocator{ _marker: 0 };
    }

    /// Allocate an identity matrix buffer of size `n x n` in column-major order.
    pub static fn allocate_identity(n: usize): []f64 {
        let out: []f64 = [];
        let total = n * n;
        let i: usize = 0;
        while (i < total) {
            out.push(0.0);
            i = i + 1;
        }
        let d: usize = 0;
        while (d < n) {
            out[d + d * n] = 1.0;
            d = d + 1;
        }
        return out;
    }

    /// Allocate a column-major buffer from row-major input slice.
    pub static fn allocate_from_row_slice(nrows: usize, ncols: usize, row_major: []f64): []f64 {
        let out: []f64 = [];
        let total = nrows * ncols;
        let i: usize = 0;
        while (i < total) {
            out.push(0.0);
            i = i + 1;
        }
        let r: usize = 0;
        while (r < nrows) {
            let c: usize = 0;
            while (c < ncols) {
                let src_idx = r * ncols + c;
                if (src_idx < row_major.len) {
                    out[r + c * nrows] = row_major[src_idx];
                }
                c = c + 1;
            }
            r = r + 1;
        }
        return out;
    }
}

impl Allocator for DefaultAllocator {
    fn allocate_zeros(nrows: usize, ncols: usize): []f64 {
        let out: []f64 = [];
        let total = nrows * ncols;
        let i: usize = 0;
        while (i < total) {
            out.push(0.0);
            i = i + 1;
        }
        return out;
    }

    fn allocate_from_element(nrows: usize, ncols: usize, val: f64): []f64 {
        let out: []f64 = [];
        let total = nrows * ncols;
        let i: usize = 0;
        while (i < total) {
            out.push(val);
            i = i + 1;
        }
        return out;
    }

    fn allocate_from_slice(nrows: usize, ncols: usize, src: []f64): []f64 {
        let out: []f64 = [];
        let total = nrows * ncols;
        let i: usize = 0;
        while (i < total) {
            if (i < src.len) {
                out.push(src[i]);
            } else {
                out.push(0.0);
            }
            i = i + 1;
        }
        return out;
    }
}

impl Reallocator for DefaultAllocator {
    fn reallocate_copy(
        old_r: usize,
        old_c: usize,
        new_r: usize,
        new_c: usize,
        buf: []f64,
    ): []f64 {
        let out: []f64 = [];
        let total = new_r * new_c;
        let i: usize = 0;
        while (i < total) {
            out.push(0.0);
            i = i + 1;
        }
        let copy_r = if (old_r < new_r) { old_r } else { new_r };
        let copy_c = if (old_c < new_c) { old_c } else { new_c };
        let c: usize = 0;
        while (c < copy_c) {
            let r: usize = 0;
            while (r < copy_r) {
                let src_idx = r + c * old_r;
                if (src_idx < buf.len) {
                    out[r + c * new_r] = buf[src_idx];
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}

impl SameShapeAllocator for DefaultAllocator {
    fn allocate_same_shape(shape: MatrixShape): []f64 {
        return _.allocate_zeros(shape.nrows, shape.ncols);
    }
}

impl SameShapeVectorAllocator for DefaultAllocator {
    fn allocate_same_vector(len: usize): []f64 {
        return _.allocate_zeros(len, 1);
    }
}

/// Stride pair `(rstride, cstride)` for column-major and view storages.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct MatrixStrides {
    /// Row stride (distance in elements between consecutive rows).
    pub rstride: usize;
    /// Column stride (distance in elements between consecutive columns).
    pub cstride: usize;

    /// Construct a new `MatrixStrides`.
    pub static fn new(rstride: usize, cstride: usize): MatrixStrides {
        return MatrixStrides{ rstride: rstride, cstride: cstride };
    }

    /// Standard contiguous column-major strides `(1, nrows)`.
    pub static fn col_major(nrows: usize): MatrixStrides {
        return MatrixStrides{ rstride: 1, cstride: nrows };
    }

    /// Compute linear offset for `(row, col)`.
    pub fn linear_index(row: usize, col: usize): usize {
        return row * _.rstride + col * _.cstride;
    }

    /// Returns `true` if storage with these strides is contiguous for `nrows`.
    pub fn is_contiguous(nrows: usize): bool {
        return _.rstride == 1 && _.cstride == nrows;
    }
}
/// Static dimension arithmetic table helpers migrated from `dim_ops!` (`nalgebra::base::dimension`).
pub fn dim_add_usize(a: usize, b: usize): usize { return a + b; }
/// Saturating static dimension subtraction.
pub fn dim_sub_usize(a: usize, b: usize): usize { if (a >= b) { return a - b; } return 0; }
/// Static dimension multiplication.
pub fn dim_mul_usize(a: usize, b: usize): usize { return a * b; }
/// Static dimension division (safe for zero divisor).
pub fn dim_div_usize(a: usize, b: usize): usize { if (b == 0) { return 0; } return a / b; }
/// Minimum of two dimensions (`DimMin`).
pub fn dim_min_usize(a: usize, b: usize): usize { if (a <= b) { return a; } return b; }
/// Maximum of two dimensions (`DimMax`).
pub fn dim_max_usize(a: usize, b: usize): usize { if (a >= b) { return a; } return b; }

/// Validate that a slice has at least `shape.len()` elements.
pub fn validate_shape_buffer(shape: MatrixShape, buf_len: usize): bool {
    return buf_len >= shape.nrows * shape.ncols;
}

/// Validate that two shapes can be added/subtracted elementwise (`SameDimension`).
pub fn validate_same_shape(a: MatrixShape, b: MatrixShape): bool {
    return a.nrows == b.nrows && a.ncols == b.ncols;
}

/// Validate that `a * b` is a legal matrix multiplication (`AreMultipliable`).
pub fn validate_mul_shapes(a: MatrixShape, b: MatrixShape): MatrixShape? {
    if (a.ncols != b.nrows) {
        return null;
    }
    return MatrixShape.new(a.nrows, b.ncols);
}

/// Validate that `a^T * b` is a legal matrix multiplication.
pub fn validate_tr_mul_shapes(a: MatrixShape, b: MatrixShape): MatrixShape? {
    if (a.nrows != b.nrows) {
        return null;
    }
    return MatrixShape.new(a.ncols, b.ncols);
}

/// Validate that `a * b^T` is a legal matrix multiplication.
pub fn validate_mul_tr_shapes(a: MatrixShape, b: MatrixShape): MatrixShape? {
    if (a.ncols != b.ncols) {
        return null;
    }
    return MatrixShape.new(a.nrows, b.nrows);
}

/// Validate Kronecker product output shape `(a.nrows * b.nrows, a.ncols * b.ncols)`.
pub fn kronecker_shape(a: MatrixShape, b: MatrixShape): MatrixShape {
    return MatrixShape.new(a.nrows * b.nrows, a.ncols * b.ncols);
}

/// Validate submatrix view bounds inside `parent`.
pub fn validate_subview_bounds(
    parent: MatrixShape,
    start_r: usize,
    start_c: usize,
    sub_r: usize,
    sub_c: usize,
): bool {
    return start_r + sub_r <= parent.nrows && start_c + sub_c <= parent.ncols;
}

/// Typed `f32` matrix buffer allocator (`DefaultAllocator` specialization for `f32`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DefaultAllocatorF32 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Allocate zero-initialized `f32` column-major buffer.
    pub static fn allocate_zeros(nr: usize, nc: usize): []f32 {
        let out: []f32 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(0.0 as f32);
            idx = idx + 1;
        }
        return out;
    }

    /// Allocate `f32` column-major buffer filled with `val`.
    pub static fn allocate_from_element(nr: usize, nc: usize, val: f32): []f32 {
        let out: []f32 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(val);
            idx = idx + 1;
        }
        return out;
    }

    /// Allocate `n x n` `f32` identity buffer.
    pub static fn allocate_identity(n: usize): []f32 {
        let out = DefaultAllocatorF32.allocate_zeros(n, n);
        let d: usize = 0;
        while (d < n) {
            out[d + d * n] = 1.0 as f32;
            d = d + 1;
        }
        return out;
    }

    /// Reallocate `f32` column-major buffer preserving overlapping entries.
    pub static fn reallocate_copy(
        old_r: usize,
        old_c: usize,
        new_r: usize,
        new_c: usize,
        buf: []f32,
    ): []f32 {
        let out = DefaultAllocatorF32.allocate_zeros(new_r, new_c);
        let cr = dim_min_usize(old_r, new_r);
        let cc = dim_min_usize(old_c, new_c);
        let c: usize = 0;
        while (c < cc) {
            let r: usize = 0;
            while (r < cr) {
                let sidx = r + c * old_r;
                if (sidx < buf.len) {
                    out[r + c * new_r] = buf[sidx];
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}

/// Typed `i64` matrix buffer allocator (`DefaultAllocator` specialization for `i64`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DefaultAllocatorI64 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Allocate zero-initialized `i64` column-major buffer.
    pub static fn allocate_zeros(nr: usize, nc: usize): []i64 {
        let out: []i64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(0);
            idx = idx + 1;
        }
        return out;
    }

    /// Allocate `i64` buffer filled with `val`.
    pub static fn allocate_from_element(nr: usize, nc: usize, val: i64): []i64 {
        let out: []i64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(val);
            idx = idx + 1;
        }
        return out;
    }

    /// Allocate `n x n` `i64` identity buffer.
    pub static fn allocate_identity(n: usize): []i64 {
        let out = DefaultAllocatorI64.allocate_zeros(n, n);
        let d: usize = 0;
        while (d < n) {
            out[d + d * n] = 1;
            d = d + 1;
        }
        return out;
    }
}

/// Descriptor for a blocked / tiled matrix partition (`BlockPartition`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct BlockPartition {
    /// Total dimension length.
    pub total: usize;
    /// Nominal block size.
    pub block_size: usize;

    /// Construct a `BlockPartition`.
    pub static fn new(total: usize, block_size: usize): BlockPartition {
        let bs = if (block_size == 0) { 1 } else { block_size };
        return BlockPartition{ total: total, block_size: bs };
    }

    /// Number of blocks covering `total`.
    pub fn num_blocks(): usize {
        return (_.total + _.block_size - 1) / _.block_size;
    }

    /// Start offset of block `b`.
    pub fn block_start(b: usize): usize {
        let s = b * _.block_size;
        if (s > _.total) {
            return _.total;
        }
        return s;
    }

    /// Length of block `b`.
    pub fn block_len(b: usize): usize {
        let s = _.block_start(b);
        let rem = _.total - s;
        if (rem < _.block_size) {
            return rem;
        }
        return _.block_size;
    }
}

/// Static shape descriptor for `2x2` matrices (`Shape2x2`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape2x2 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape2x2`.
    pub static fn new(): Shape2x2 { return Shape2x2{ _marker: 0 }; }
    /// Row count `2`.
    pub fn nrows(): usize { return 2; }
    /// Column count `2`.
    pub fn ncols(): usize { return 2; }
    /// Total element count `4`.
    pub fn len(): usize { return 4; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(2, 2); }
    /// Column-major strides `(1, 2)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(2); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 2; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 2 && c < 2; }
}


/// Static shape descriptor for `3x3` matrices (`Shape3x3`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape3x3 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape3x3`.
    pub static fn new(): Shape3x3 { return Shape3x3{ _marker: 0 }; }
    /// Row count `3`.
    pub fn nrows(): usize { return 3; }
    /// Column count `3`.
    pub fn ncols(): usize { return 3; }
    /// Total element count `9`.
    pub fn len(): usize { return 9; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(3, 3); }
    /// Column-major strides `(1, 3)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(3); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 3; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 3 && c < 3; }
}


/// Static shape descriptor for `4x4` matrices (`Shape4x4`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape4x4 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape4x4`.
    pub static fn new(): Shape4x4 { return Shape4x4{ _marker: 0 }; }
    /// Row count `4`.
    pub fn nrows(): usize { return 4; }
    /// Column count `4`.
    pub fn ncols(): usize { return 4; }
    /// Total element count `16`.
    pub fn len(): usize { return 16; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(4, 4); }
    /// Column-major strides `(1, 4)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(4); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 4; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 4 && c < 4; }
}


/// Static shape descriptor for `2x3` matrices (`Shape2x3`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape2x3 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape2x3`.
    pub static fn new(): Shape2x3 { return Shape2x3{ _marker: 0 }; }
    /// Row count `2`.
    pub fn nrows(): usize { return 2; }
    /// Column count `3`.
    pub fn ncols(): usize { return 3; }
    /// Total element count `6`.
    pub fn len(): usize { return 6; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(2, 3); }
    /// Column-major strides `(1, 2)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(2); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 2; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 2 && c < 3; }
}


/// Static shape descriptor for `3x2` matrices (`Shape3x2`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape3x2 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape3x2`.
    pub static fn new(): Shape3x2 { return Shape3x2{ _marker: 0 }; }
    /// Row count `3`.
    pub fn nrows(): usize { return 3; }
    /// Column count `2`.
    pub fn ncols(): usize { return 2; }
    /// Total element count `6`.
    pub fn len(): usize { return 6; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(3, 2); }
    /// Column-major strides `(1, 3)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(3); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 3; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 3 && c < 2; }
}


/// Static shape descriptor for `3x4` matrices (`Shape3x4`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape3x4 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape3x4`.
    pub static fn new(): Shape3x4 { return Shape3x4{ _marker: 0 }; }
    /// Row count `3`.
    pub fn nrows(): usize { return 3; }
    /// Column count `4`.
    pub fn ncols(): usize { return 4; }
    /// Total element count `12`.
    pub fn len(): usize { return 12; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(3, 4); }
    /// Column-major strides `(1, 3)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(3); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 3; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 3 && c < 4; }
}


/// Static shape descriptor for `4x3` matrices (`Shape4x3`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape4x3 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape4x3`.
    pub static fn new(): Shape4x3 { return Shape4x3{ _marker: 0 }; }
    /// Row count `4`.
    pub fn nrows(): usize { return 4; }
    /// Column count `3`.
    pub fn ncols(): usize { return 3; }
    /// Total element count `12`.
    pub fn len(): usize { return 12; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(4, 3); }
    /// Column-major strides `(1, 4)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(4); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 4; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 4 && c < 3; }
}


/// Static shape descriptor for `5x5` matrices (`Shape5x5`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape5x5 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape5x5`.
    pub static fn new(): Shape5x5 { return Shape5x5{ _marker: 0 }; }
    /// Row count `5`.
    pub fn nrows(): usize { return 5; }
    /// Column count `5`.
    pub fn ncols(): usize { return 5; }
    /// Total element count `25`.
    pub fn len(): usize { return 25; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(5, 5); }
    /// Column-major strides `(1, 5)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(5); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 5; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 5 && c < 5; }
}


/// Static shape descriptor for `6x6` matrices (`Shape6x6`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Shape6x6 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Construct a `Shape6x6`.
    pub static fn new(): Shape6x6 { return Shape6x6{ _marker: 0 }; }
    /// Row count `6`.
    pub fn nrows(): usize { return 6; }
    /// Column count `6`.
    pub fn ncols(): usize { return 6; }
    /// Total element count `36`.
    pub fn len(): usize { return 36; }
    /// Convert to dynamic `MatrixShape`.
    pub fn to_shape(): MatrixShape { return MatrixShape.new(6, 6); }
    /// Column-major strides `(1, 6)`.
    pub fn strides(): MatrixStrides { return MatrixStrides.col_major(6); }
    /// Linear index in column-major layout.
    pub fn linear_index(r: usize, c: usize): usize { return r + c * 6; }
    /// Bounds check for `(r, c)`.
    pub fn in_bounds(r: usize, c: usize): bool { return r < 6 && c < 6; }
}


/// Typed `i32` matrix buffer allocator (`DefaultAllocatorI32`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DefaultAllocatorI32 {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Allocate zero-initialized `i32` buffer.
    pub static fn allocate_zeros(nr: usize, nc: usize): []i32 {
        let out: []i32 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) { out.push(0); idx = idx + 1; }
        return out;
    }

    /// Allocate `i32` buffer filled with `val`.
    pub static fn allocate_from_element(nr: usize, nc: usize, val: i32): []i32 {
        let out: []i32 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) { out.push(val); idx = idx + 1; }
        return out;
    }

    /// Allocate `n x n` `i32` identity buffer.
    pub static fn allocate_identity(n: usize): []i32 {
        let out = DefaultAllocatorI32.allocate_zeros(n, n);
        let d: usize = 0;
        while (d < n) { out[d + d * n] = 1; d = d + 1; }
        return out;
    }
}

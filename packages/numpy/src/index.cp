// Source: crates.io/numpy@0.30.0 (https://github.com/PyO3/rust-numpy, BSD-2-Clause) | Upstream LOC: 7663 -> CP LOC: 6332 (82.6%)
//
// Pure CP 1:1 port of crates.io/numpy@0.30.0 (NumPy ABI, DType, Borrow Checker, Datetime64/Timedelta64, FixedString/Unicode, NdArray, Sum Products/Einsum, Decompositions, .npy I/O & BitGenerator Random Engine)

export {
    NPY_ABI_VERSION, NPY_2_0_ABI_VERSION, NPY_1_7_API_VERSION, NPY_1_19_API_VERSION, NPY_2_0_API_VERSION,
    NPY_MAXDIMS, NPY_MAXDIMS_LEGACY_ITERS, NPY_MAXARGS, NPY_NTYPES_LEGACY, NPY_NTYPES_ABI_COMPATIBLE,
    NPY_ARRAY_C_CONTIGUOUS, NPY_ARRAY_F_CONTIGUOUS, NPY_ARRAY_OWNDATA, NPY_ARRAY_FORCECAST,
    NPY_ARRAY_ENSURECOPY, NPY_ARRAY_ENSUREARRAY, NPY_ARRAY_ELEMENTSTRIDES, NPY_ARRAY_ALIGNED,
    NPY_ARRAY_NOTSWAPPED, NPY_ARRAY_WRITEABLE, NPY_ARRAY_WRITEBACKIFCOPY,
    NPY_ARRAY_BEHAVED, NPY_ARRAY_BEHAVED_NS, NPY_ARRAY_CARRAY, NPY_ARRAY_CARRAY_RO,
    NPY_ARRAY_FARRAY, NPY_ARRAY_FARRAY_RO, NPY_ARRAY_DEFAULT,
    NpyIntp, NpyUintp, NpyBool, NpyByte, NpyUbyte, NpyShort, NpyUshort, NpyInt, NpyUint,
    NpyLongLong, NpyULongLong, NpyHalf, NpyFloat16, NpyFloat32, NpyFloat64, NpyDatetime, NpyTimedelta,
    NpyOrder, NpyScalarKind, NpySortKind, NPY_NSORTS, NpySearchSide, NpyDatetimeUnit, NpyTypes,
    NpySelectKind, NpyCasting, NpyClipMode, NpyTypeChar, NpyTypeKindChar, NpyByteOrderChar,
    NpyArrayMethodFlags, NpyComplex64, NpyComplex128, NpyDatetimeStruct, NpyTimedeltaStruct,
    NpyStrideSortItem, PyArrayFlags, PyArrayDescr, PyArrayObjectHeader,
    npyTypeItemSize, npyTypeAlignment, npyTypeKind, npyTypeChar, npyDefaultByteorder, npyTypeName,
    npyIsSignedInt, npyIsUnsignedInt, npyIsInteger, npyIsFloating, npyIsComplex, npyIsNumeric,
    npyCanCastSafe, npyCanCast, npyPromoteTypes, npyIsValidAbiVersion, npyStrideSortCompare, npySortStridesDesc,
} from "./npyffi.cp";

export {
    ByteOrder, DTypeKind, DType, kindFromChar, parseTimeUnitStr, parseDType,
    MAX_STRUCT_FIELDS, FieldDescr, StructuredDType,
} from "./dtype.cp";

export {
    NumpyErrorKind, BorrowErrorKind, BorrowError, NotContiguousError,
    FromVecError, ShapeError, NumpyError, NumpyErr,
} from "./error.cp";

export {
    MAX_BORROW_SLOTS, MAX_BORROW_DIMS, BorrowKey, usizeGcd,
    BorrowMode, BorrowEntry, BorrowGuard, AcquireResult, SharedBorrowTable,
} from "./borrow.cp";

export {
    NAT_VALUE, TimeUnit, timeUnitToNpy, timeUnitStr, timeUnitNanos,
    isLeapYear, daysInMonth, daysFromCivil, civilFromDays,
    Timedelta64, Datetime64, FIXED_STR_CAP, FixedString, FIXED_UNI_CAP, FixedUnicode,
} from "./datetime.cp";

export {
    MAX_NDIM, Shape, Strides, SliceSpec, ResolvedSlice, NdIndexIter, resolveReshape,
} from "./shape_strides.cp";

export {
    UntypedArray, decodeScalarAsF64, encodeF64ToScalar, decodeScalarAsI64, encodeI64ToScalar,
} from "./untyped_array.cp";

export {
    NdArrayF64,
} from "./array_f64.cp";

export {
    NdArrayBool, NdArrayI64,
} from "./array_i64.cp";

export {
    NdArrayF32, NdArrayComplex128,
} from "./array_f32_complex.cp";

export {
    dot1D, inner1D, outer1D, matvec2D, vecmat2D, matmul2D, kron2D, trace2D,
    einsum, det2x2, det3x3, inv2x2, solveLinear, cholesky2D,
    normL1, normL2, normInf, cosineSimilarity, cross3D, convolve1DFull,
} from "./sum_products.cp";

export {
    BitGeneratorKind, rotl64, rotr64, SplitMix64, PCG64_MULTIPLIER, PCG64_DXSM_MUL,
    Pcg64, Sfc64, BitGenerator, RandomGenerator,
} from "./random.cp";

export {
    NPY_MAGIC, HistogramResult, histogram1D, covariance1D, corrcoef1D,
    zscore1D, minMaxNormalize1D, movingAverage1D,
    polyval, polyder, polyint, polymul, LinearFit, polyfitLinear,
    trapz1D, interp1D, serializeNpyF64, deserializeNpyF64,
} from "./stats_poly_io.cp";

export {
    LuResult, luDecompose, QrResult, qrDecompose, invNxN, matrixPower,
    EigenSymResult, eighSymmetric, vander, hilbert, toeplitz,
    matrixRank, outerProductSum, frobeniusNorm, isSymmetric, isOrthogonal,
    traceProduct, isPositiveDefinite, conditionNumberEstimate, spectralRadius,
    gramMatrix, traceOfSquare, diagDominant, nuclearNormEstimate,
} from "./linalg_decomp.cp";

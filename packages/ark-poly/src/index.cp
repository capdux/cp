// Source: crates.io/ark-poly@0.6.0 (https://github.com/arkworks-rs/algebra, MIT OR Apache-2.0) | Upstream LOC: 7449 -> CP LOC: 5986 (80.4%)
//
// Pure CP polynomial arithmetic & FFT library ported from `crates.io/ark-poly@0.6.0`:
// - `domain_radix2.cp`:        Radix2EvaluationDomain, DIT/DIF FFT/IFFT, coset FFT, Lagrange basis, vanishing poly
// - `domain_mixed_general.cp`: MixedRadixEvaluationDomain (2^a * 3^b) & GeneralEvaluationDomain dispatcher
// - `domain_fft_ext.cp`:       FftPlan twiddle cache, Low-Degree Extension (LDE), coset vanishing division
// - `fft_radix4_coset.cp`:     Radix-4 FFT, Bluestein Chirp-Z Transform, square-free, resultant, discriminant, roots
// - `univariate_dense.cp`:     DensePolynomial (add, sub, mul naive/FFT, divRem, vanishing div, derivative, GCD, compose, Lagrange)
// - `univariate_sparse.cp`:    SparsePolynomial & Evaluations over Radix2EvaluationDomain
// - `polynomial_algorithms.cp`:DenseOrSparsePolynomial, extendedGcd, polyModInverse, barycentric, FRI fold, KZG quotient, subproduct eval
// - `kzg_fri_poly.cp`:         Single/Multi KZG opening witnesses, FRI evaluation folding, PLONK grand-product & gate constraints
// - `matrix_poly.cp`:          Newton divided differences, Berlekamp-Massey LFSR, Reed-Solomon encode/erasure recovery, Vandermonde
// - `multivariate.cp`:         SparseTermMV & SparsePolynomialMV (eval, add, sub, mul, partial derivative)
// - `multilinear.cp`:          DenseMultilinearExtension & SparseMultilinearExtension over {0, 1}^n
// - `sumcheck_mle.cp`:         SumcheckQuadPoly, sumcheckProductRound, MLE inner/Hadamard/tensor products, MV variable fixing
// - `poly_ntt_coset.cp`:       64-bit Goldilocks & 31-bit BabyBear fast NTT/INTT & coset LDE
// - `poly_multivar_ext.cp`:    BivariatePoly, homogeneous decomposition, line restriction, batch MLE eval

export {
    U256,
    FpConfig,
    Fp,
    FieldError,
    batchInversion,
} from "ark-ec";

export {
    PolyError,
    nextPowerOfTwo,
    log2Exact,
    bitreverse,
    derange,
    computePowersSerial,
    distributePowers,
    distributePowersAndMulByConst,
    getRootOfUnity2Adic,
    Radix2EvaluationDomain,
} from "./domain_radix2.cp";

export {
    MixedRadixSizeInfo,
    bestMixedRadixSize,
    MixedRadixEvaluationDomain,
    divU256BySmall,
    GeneralDomainKind,
    GeneralEvaluationDomain,
} from "./domain_mixed_general.cp";

export {
    FftPlan,
    lowDegreeExtend,
    divideByVanishingOnCoset,
    mulEvaluationsExtended,
    batchLinearCombinationEvals,
    checkLowDegree,
    shiftCosetEvaluations,
} from "./domain_fft_ext.cp";

export {
    digitReverse4,
    radix4FftInPlace,
    radix4IfftInPlace,
    chirpZTransform,
    isSquareFree,
    squareFreePart,
    polyResultant,
    polyDiscriminant,
    findRootsInDomain,
    xPowModPoly,
    evaluateOnRange,
    nthDerivative,
    polyDivides,
} from "./fft_radix4_coset.cp";

export {
    DivRemResult,
    ExtendedGcdResult,
    DensePolynomial,
} from "./univariate_dense.cp";

export {
    SparseTerm,
    SparsePolynomial,
    Evaluations,
} from "./univariate_sparse.cp";

export {
    PolyReprKind,
    DenseOrSparsePolynomial,
    extendedGcd,
    polyModInverse,
    polyPowMod,
    BarycentricWeights,
    EvenOddSplit,
    splitEvenOdd,
    foldEvenOdd,
    taylorShift,
    reciprocalPoly,
    kzgQuotientPoly,
    multiPointEvalSubproduct,
} from "./polynomial_algorithms.cp";

export {
    SingleOpeningProofPoly,
    openSinglePoint,
    MultiOpeningProofPoly,
    openMultiPoints,
    batchOpenSamePoint,
    friFoldEvaluations,
    friFoldPolyMultiRound,
    plonkGrandProductEvals,
    shiftPolyByGenerator,
    verifyMultiplicativeRelationOnDomain,
    evalPlonkGateConstraint,
    computeQuotientPolyOnCoset,
} from "./kzg_fri_poly.cp";

export {
    NewtonPoly,
    berlekampMassey,
    reedSolomonEncode,
    reedSolomonIsValidCodeword,
    reedSolomonRecoverFromErasures,
    vandermondeMulVec,
    vandermondeTransposeMulVec,
    powerSums,
    polyDotProduct,
} from "./matrix_poly.cp";

export {
    VarPower,
    SparseTermMV,
    MVTerm,
    SparsePolynomialMV,
} from "./multivariate.cp";

export {
    DenseMultilinearExtension,
    SparseMleEntry,
    SparseMultilinearExtension,
} from "./multilinear.cp";

export {
    SumcheckQuadPoly,
    sumcheckProductRound,
    mleInnerProduct,
    mleHadamardProduct,
    mleTensorProduct,
    denseMleToSparse,
    mvFixVariable,
    mvFromUnivariate,
    mvDegreeInVar,
} from "./sumcheck_mle.cp";

export {
    GOLDILOCKS_MODULUS,
    GOLDILOCKS_GENERATOR,
    GOLDILOCKS_TWO_ADICITY,
    GOLDILOCKS_TWO_ADIC_ROOT,
    Goldilocks,
    derangeGoldilocks,
    goldilocksNttInPlace,
    goldilocksInttInPlace,
    goldilocksPolyMul,
    goldilocksCosetLde,
    BABYBEAR_MODULUS,
    BABYBEAR_GENERATOR,
    BABYBEAR_TWO_ADICITY,
    BABYBEAR_TWO_ADIC_ROOT,
    BabyBear,
    babyBearNttInPlace,
    babyBearInttInPlace,
} from "./poly_ntt_coset.cp";

export {
    BivariatePoly,
    mvHomogeneousPart,
    mvRestrictToLine,
    batchEvaluateMles,
    mleFixLastVariable,
    mlePadVariables,
    combineDensePolys,
} from "./poly_multivar_ext.cp";

export {
    polyTruncate,
    polyMulTrunc,
    seriesInverse,
    seriesLog,
    seriesExp,
    seriesSqrt,
    hermiteInterpolate,
    polyMulByXPow,
    polyDivByXPow,
    polySubstituteXPow,
    chebyshevPoly,
    lagrangeBasisPoly,
    seriesPow,
} from "./interpolation_ext.cp";

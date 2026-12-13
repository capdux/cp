// Type definitions for CP

export { U256, FpConfig, Fp, FieldError, batchInversion } from "ark-ec";
export error PolyError { DomainTooLarge, InvalidDomainSize, DivisionByZero, IncompatibleDomains, InvalidNumVars, InvalidPointLength, IndexOutOfBounds, FieldFailure, OutOfMemory }

export fn nextPowerOfTwo(n: usize): usize;
export fn log2Exact(n: usize): u32;
export fn bitreverse(n: usize, log_n: u32): usize;
export fn derange(a: []Fp, log_len: u32);
export fn computePowersSerial(alloc: std.mem.Allocator, size: usize, base: Fp): []Fp ! PolyError;
export fn distributePowers(a: []Fp, g: Fp);
export fn distributePowersAndMulByConst(a: []Fp, g: Fp, c: Fp);
export fn getRootOfUnity2Adic(fp: &FpConfig, log_size: u32): Fp ! PolyError;
export class Radix2EvaluationDomain {
    fp: &FpConfig,
    size: u64,
    log_size_of_group: u32,
    size_as_field_element: Fp,
    size_inv: Fp,
    group_gen: Fp,
    group_gen_inv: Fp,
    offset: Fp,
    offset_inv: Fp,
    offset_pow_size: Fp,
    fn new(fp: &FpConfig, num_coeffs: usize): Radix2EvaluationDomain ! PolyError;
    fn newCoset(fp: &FpConfig, num_coeffs: usize, offset: Fp): Radix2EvaluationDomain ! PolyError;
    fn getCoset(offset: Fp): Radix2EvaluationDomain ! PolyError;
    fn domainSize(): usize;
    fn logSize(): u32;
    fn element(i: usize): Fp;
    fn elements(alloc: std.mem.Allocator): []Fp ! PolyError;
    fn radix2FftHelper(a: []Fp, omega: Fp);
    fn radix2DifHelper(a: []Fp, omega: Fp);
    fn fft(alloc: std.mem.Allocator, coeffs: &[]Fp): []Fp ! PolyError;
    fn fftInPlace(buf: []Fp): void ! PolyError;
    fn ifft(alloc: std.mem.Allocator, evals: &[]Fp): []Fp ! PolyError;
    fn ifftInPlace(buf: []Fp): void ! PolyError;
    fn evaluateVanishingPolynomial(tau: Fp): Fp;
    fn evaluateAllLagrangeCoefficients(alloc: std.mem.Allocator, tau: Fp): []Fp ! PolyError;
    fn reindexBySubdomain(other_size: usize, index: usize): usize;
}

export class MixedRadixSizeInfo {
    size: usize,
    power_of_two: u32,
    power_of_three: u32,
}

export fn bestMixedRadixSize(num_coeffs: usize, max_two_adicity: u32, max_three_adicity: u32): MixedRadixSizeInfo ! PolyError;
export class MixedRadixEvaluationDomain {
    fp: &FpConfig,
    size: u64,
    power_of_two: u32,
    power_of_three: u32,
    size_as_field_element: Fp,
    size_inv: Fp,
    group_gen: Fp,
    group_gen_inv: Fp,
    offset: Fp,
    offset_inv: Fp,
    offset_pow_size: Fp,
    fn fromRoot(fp: &FpConfig, size: usize, power_of_two: u32, power_of_three: u32, group_gen: Fp, offset: Fp): MixedRadixEvaluationDomain ! PolyError;
    fn new(fp: &FpConfig, num_coeffs: usize, max_three_adicity: u32): MixedRadixEvaluationDomain ! PolyError;
    fn domainSize(): usize;
    fn element(i: usize): Fp;
    fn elements(alloc: std.mem.Allocator): []Fp ! PolyError;
    fn mixedRadixDftRecursive(alloc: std.mem.Allocator, a: &[]Fp, omega: Fp): []Fp ! PolyError;
    fn fft(alloc: std.mem.Allocator, coeffs: &[]Fp): []Fp ! PolyError;
    fn ifft(alloc: std.mem.Allocator, evals: &[]Fp): []Fp ! PolyError;
    fn evaluateVanishingPolynomial(tau: Fp): Fp;
    fn evaluateAllLagrangeCoefficients(alloc: std.mem.Allocator, tau: Fp): []Fp ! PolyError;
}

export fn divU256BySmall(val: U256, d: u64): U256 ! PolyError;
export enum GeneralDomainKind {
    Radix2,
    MixedRadix
}

export class GeneralEvaluationDomain {
    kind: GeneralDomainKind,
    radix2: Radix2EvaluationDomain,
    mixed: MixedRadixEvaluationDomain,
    fn new(fp: &FpConfig, num_coeffs: usize): GeneralEvaluationDomain ! PolyError;
    fn domainSize(): usize;
    fn element(i: usize): Fp;
    fn fft(alloc: std.mem.Allocator, coeffs: &[]Fp): []Fp ! PolyError;
    fn ifft(alloc: std.mem.Allocator, evals: &[]Fp): []Fp ! PolyError;
    fn evaluateVanishingPolynomial(tau: Fp): Fp;
    fn evaluateAllLagrangeCoefficients(alloc: std.mem.Allocator, tau: Fp): []Fp ! PolyError;
}

export class FftPlan {
    domain: Radix2EvaluationDomain,
    twiddles_fwd: []Fp,
    twiddles_inv: []Fp,
    fn init(alloc: std.mem.Allocator, domain: Radix2EvaluationDomain): FftPlan ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn executeWithTwiddles(a: []Fp, twiddles: &[]Fp);
    fn fftInPlace(buf: []Fp): void ! PolyError;
    fn ifftInPlace(buf: []Fp): void ! PolyError;
}

export fn lowDegreeExtend(alloc: std.mem.Allocator, src_evals: &[]Fp, src_domain: Radix2EvaluationDomain, dst_domain: Radix2EvaluationDomain): []Fp ! PolyError;
export fn divideByVanishingOnCoset(alloc: std.mem.Allocator, poly_evals_on_coset: &[]Fp, sub_domain: Radix2EvaluationDomain, coset_domain: Radix2EvaluationDomain): []Fp ! PolyError;
export fn mulEvaluationsExtended(alloc: std.mem.Allocator, a_evals: &[]Fp, b_evals: &[]Fp, domain: Radix2EvaluationDomain): DensePolynomial ! PolyError;
export fn batchLinearCombinationEvals(alloc: std.mem.Allocator, eval_slices: &[]&[]Fp, alpha: Fp): []Fp ! PolyError;
export fn checkLowDegree(alloc: std.mem.Allocator, evals: &[]Fp, domain: Radix2EvaluationDomain, max_degree: usize): bool ! PolyError;
export fn shiftCosetEvaluations(alloc: std.mem.Allocator, coset_evals: &[]Fp, coset_domain: Radix2EvaluationDomain, target_domain: Radix2EvaluationDomain): []Fp ! PolyError;
export fn digitReverse4(x: usize, num_digits: u32): usize;
export fn radix4FftInPlace(a: []Fp, omega: Fp): void ! PolyError;
export fn radix4IfftInPlace(a: []Fp, omega: Fp): void ! PolyError;
export fn chirpZTransform(alloc: std.mem.Allocator, fp: &FpConfig, coeffs: &[]Fp, m: usize, offset: Fp, ratio: Fp): []Fp ! PolyError;
export fn isSquareFree(alloc: std.mem.Allocator, f: DensePolynomial): bool ! PolyError;
export fn squareFreePart(alloc: std.mem.Allocator, f: DensePolynomial): DensePolynomial ! PolyError;
export fn polyResultant(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial): Fp ! PolyError;
export fn polyDiscriminant(alloc: std.mem.Allocator, f: DensePolynomial): Fp ! PolyError;
export fn findRootsInDomain(alloc: std.mem.Allocator, f: DensePolynomial, domain: Radix2EvaluationDomain): []Fp ! PolyError;
export fn xPowModPoly(alloc: std.mem.Allocator, fp: &FpConfig, k: u64, mod_poly: DensePolynomial): DensePolynomial ! PolyError;
export fn evaluateOnRange(alloc: std.mem.Allocator, f: DensePolynomial, count: usize): []Fp ! PolyError;
export fn nthDerivative(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): DensePolynomial ! PolyError;
export fn polyDivides(alloc: std.mem.Allocator, dividend: DensePolynomial, divisor: DensePolynomial): bool ! PolyError;
export class DivRemResult {
    quotient: DensePolynomial,
    remainder: DensePolynomial,
    fn deinit(alloc: std.mem.Allocator);
}

export class ExtendedGcdResult {
    gcd: DensePolynomial,
    s: DensePolynomial,
    t: DensePolynomial,
    fn deinit(alloc: std.mem.Allocator);
}

export class DensePolynomial {
    fp: &FpConfig,
    coeffs: []Fp,
    fn zero(alloc: std.mem.Allocator, fp: &FpConfig): DensePolynomial ! PolyError;
    fn constant(alloc: std.mem.Allocator, c: Fp): DensePolynomial ! PolyError;
    fn fromCoefficientsSlice(alloc: std.mem.Allocator, fp: &FpConfig, coeffs: &[]Fp): DensePolynomial ! PolyError;
    fn linear(alloc: std.mem.Allocator, root: Fp): DensePolynomial ! PolyError;
    fn vanishing(alloc: std.mem.Allocator, fp: &FpConfig, n: usize, c: Fp): DensePolynomial ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn isZero(): bool;
    fn degree(): usize;
    fn leadingCoeff(): Fp;
    fn coeffAt(idx: usize): Fp;
    fn eq(other: DensePolynomial): bool;
    fn evaluate(point: Fp): Fp;
    fn evaluateBatch(alloc: std.mem.Allocator, points: &[]Fp): []Fp ! PolyError;
    fn neg(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn scale(alloc: std.mem.Allocator, s: Fp): DensePolynomial ! PolyError;
    fn add(alloc: std.mem.Allocator, other: DensePolynomial): DensePolynomial ! PolyError;
    fn sub(alloc: std.mem.Allocator, other: DensePolynomial): DensePolynomial ! PolyError;
    fn mulNaive(alloc: std.mem.Allocator, other: DensePolynomial): DensePolynomial ! PolyError;
    fn mulFft(alloc: std.mem.Allocator, other: DensePolynomial): DensePolynomial ! PolyError;
    fn mul(alloc: std.mem.Allocator, other: DensePolynomial): DensePolynomial ! PolyError;
    fn divRem(alloc: std.mem.Allocator, divisor: DensePolynomial): DivRemResult ! PolyError;
    fn divByVanishingPoly(alloc: std.mem.Allocator, domain_size: usize, offset_pow_n: Fp): DivRemResult ! PolyError;
    fn derivative(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn integral(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn makeMonic(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn gcd(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial): DensePolynomial ! PolyError;
    fn compose(alloc: std.mem.Allocator, g: DensePolynomial): DensePolynomial ! PolyError;
    fn shiftByScalar(alloc: std.mem.Allocator, c: Fp): DensePolynomial ! PolyError;
    fn fromRoots(alloc: std.mem.Allocator, fp: &FpConfig, roots: &[]Fp): DensePolynomial ! PolyError;
    fn lagrangeInterpolate(alloc: std.mem.Allocator, fp: &FpConfig, xs: &[]Fp, ys: &[]Fp): DensePolynomial ! PolyError;
}

export class SparseTerm {
    degree: usize,
    coeff: Fp,
}

export class SparsePolynomial {
    fp: &FpConfig,
    terms: []SparseTerm,
    fn zero(alloc: std.mem.Allocator, fp: &FpConfig): SparsePolynomial ! PolyError;
    fn fromCoefficientsSlice(alloc: std.mem.Allocator, fp: &FpConfig, raw: &[]SparseTerm): SparsePolynomial ! PolyError;
    fn fromDense(alloc: std.mem.Allocator, dense: DensePolynomial): SparsePolynomial ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn isZero(): bool;
    fn degree(): usize;
    fn eq(other: SparsePolynomial): bool;
    fn evaluate(point: Fp): Fp;
    fn toDense(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn neg(alloc: std.mem.Allocator): SparsePolynomial ! PolyError;
    fn scale(alloc: std.mem.Allocator, s: Fp): SparsePolynomial ! PolyError;
    fn add(alloc: std.mem.Allocator, other: SparsePolynomial): SparsePolynomial ! PolyError;
    fn sub(alloc: std.mem.Allocator, other: SparsePolynomial): SparsePolynomial ! PolyError;
    fn mul(alloc: std.mem.Allocator, other: SparsePolynomial): SparsePolynomial ! PolyError;
    fn derivative(alloc: std.mem.Allocator): SparsePolynomial ! PolyError;
}

export class Evaluations {
    domain: Radix2EvaluationDomain,
    evals: []Fp,
    fn fromSliceAndDomain(alloc: std.mem.Allocator, evals: &[]Fp, domain: Radix2EvaluationDomain): Evaluations ! PolyError;
    fn fromPolynomial(alloc: std.mem.Allocator, poly: DensePolynomial, domain: Radix2EvaluationDomain): Evaluations ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn interpolate(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn evaluateAt(alloc: std.mem.Allocator, tau: Fp): Fp ! PolyError;
    fn add(alloc: std.mem.Allocator, other: Evaluations): Evaluations ! PolyError;
    fn sub(alloc: std.mem.Allocator, other: Evaluations): Evaluations ! PolyError;
    fn mul(alloc: std.mem.Allocator, other: Evaluations): Evaluations ! PolyError;
    fn scale(alloc: std.mem.Allocator, s: Fp): Evaluations ! PolyError;
}

export enum PolyReprKind {
    Dense,
    Sparse
}

export class DenseOrSparsePolynomial {
    kind: PolyReprKind,
    dense: DensePolynomial,
    sparse: SparsePolynomial,
    fn fromDense(alloc: std.mem.Allocator, d: DensePolynomial): DenseOrSparsePolynomial ! PolyError;
    fn fromSparse(alloc: std.mem.Allocator, s: SparsePolynomial): DenseOrSparsePolynomial ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn isZero(): bool;
    fn degree(): usize;
    fn evaluate(point: Fp): Fp;
    fn toDense(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
    fn divideWithQAndR(alloc: std.mem.Allocator, divisor: DenseOrSparsePolynomial): DivRemResult ! PolyError;
}

export fn extendedGcd(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial): ExtendedGcdResult ! PolyError;
export fn polyModInverse(alloc: std.mem.Allocator, a: DensePolynomial, mod_poly: DensePolynomial): DensePolynomial ! PolyError;
export fn polyPowMod(alloc: std.mem.Allocator, base: DensePolynomial, exp: u64, mod_poly: DensePolynomial): DensePolynomial ! PolyError;
export class BarycentricWeights {
    fp: &FpConfig,
    xs: []Fp,
    weights: []Fp,
    fn init(alloc: std.mem.Allocator, fp: &FpConfig, xs: &[]Fp): BarycentricWeights ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn evaluate(alloc: std.mem.Allocator, ys: &[]Fp, tau: Fp): Fp ! PolyError;
}

export class EvenOddSplit {
    even: DensePolynomial,
    odd: DensePolynomial,
    fn deinit(alloc: std.mem.Allocator);
}

export fn splitEvenOdd(alloc: std.mem.Allocator, f: DensePolynomial): EvenOddSplit ! PolyError;
export fn foldEvenOdd(alloc: std.mem.Allocator, f: DensePolynomial, alpha: Fp): DensePolynomial ! PolyError;
export fn taylorShift(alloc: std.mem.Allocator, f: DensePolynomial, c: Fp): DensePolynomial ! PolyError;
export fn reciprocalPoly(alloc: std.mem.Allocator, f: DensePolynomial): DensePolynomial ! PolyError;
export fn kzgQuotientPoly(alloc: std.mem.Allocator, f: DensePolynomial, z: Fp): DensePolynomial ! PolyError;
export fn multiPointEvalSubproduct(alloc: std.mem.Allocator, f: DensePolynomial, points: &[]Fp): []Fp ! PolyError;
export class SingleOpeningProofPoly {
    point: Fp,
    evaluation: Fp,
    quotient: DensePolynomial,
    fn deinit(alloc: std.mem.Allocator);
    fn verifyAtChallenge(f: DensePolynomial, tau: Fp): bool;
}

export fn openSinglePoint(alloc: std.mem.Allocator, f: DensePolynomial, z: Fp): SingleOpeningProofPoly ! PolyError;
export class MultiOpeningProofPoly {
    remainder: DensePolynomial,
    quotient: DensePolynomial,
    vanishing: DensePolynomial,
    fn deinit(alloc: std.mem.Allocator);
    fn verifyAtChallenge(f: DensePolynomial, tau: Fp): bool;
}

export fn openMultiPoints(alloc: std.mem.Allocator, f: DensePolynomial, points: &[]Fp): MultiOpeningProofPoly ! PolyError;
export fn batchOpenSamePoint(alloc: std.mem.Allocator, polys: &[]DensePolynomial, gamma: Fp, z: Fp): SingleOpeningProofPoly ! PolyError;
export fn friFoldEvaluations(alloc: std.mem.Allocator, evals: &[]Fp, domain: Radix2EvaluationDomain, alpha: Fp): []Fp ! PolyError;
export fn friFoldPolyMultiRound(alloc: std.mem.Allocator, f: DensePolynomial, alphas: &[]Fp): DensePolynomial ! PolyError;
export fn plonkGrandProductEvals(alloc: std.mem.Allocator, fp: &FpConfig, num: &[]Fp, den: &[]Fp): []Fp ! PolyError;
export fn shiftPolyByGenerator(alloc: std.mem.Allocator, f: DensePolynomial, omega: Fp): DensePolynomial ! PolyError;
export fn verifyMultiplicativeRelationOnDomain(alloc: std.mem.Allocator, a_evals: &[]Fp, b_evals: &[]Fp, c_evals: &[]Fp, domain: Radix2EvaluationDomain): bool ! PolyError;
export fn evalPlonkGateConstraint(alloc: std.mem.Allocator, q_m: &[]Fp, q_l: &[]Fp, q_r: &[]Fp, q_o: &[]Fp, q_c: &[]Fp, a: &[]Fp, b: &[]Fp, c: &[]Fp): []Fp ! PolyError;
export fn computeQuotientPolyOnCoset(alloc: std.mem.Allocator, gate_evals_on_coset: &[]Fp, sub_domain: Radix2EvaluationDomain, coset_domain: Radix2EvaluationDomain): DensePolynomial ! PolyError;
export class NewtonPoly {
    fp: &FpConfig,
    xs: []Fp,
    coeffs: []Fp,
    fn interpolate(alloc: std.mem.Allocator, fp: &FpConfig, xs: &[]Fp, ys: &[]Fp): NewtonPoly ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn evaluate(tau: Fp): Fp;
    fn toDense(alloc: std.mem.Allocator): DensePolynomial ! PolyError;
}

export fn berlekampMassey(alloc: std.mem.Allocator, fp: &FpConfig, seq: &[]Fp): DensePolynomial ! PolyError;
export fn reedSolomonEncode(alloc: std.mem.Allocator, message: &[]Fp, domain: Radix2EvaluationDomain): []Fp ! PolyError;
export fn reedSolomonIsValidCodeword(alloc: std.mem.Allocator, codeword: &[]Fp, domain: Radix2EvaluationDomain, msg_len: usize): bool ! PolyError;
export fn reedSolomonRecoverFromErasures(alloc: std.mem.Allocator, domain: Radix2EvaluationDomain, known_indices: &[]usize, known_values: &[]Fp): DensePolynomial ! PolyError;
export fn vandermondeMulVec(alloc: std.mem.Allocator, fp: &FpConfig, points: &[]Fp, coeffs: &[]Fp): []Fp ! PolyError;
export fn vandermondeTransposeMulVec(alloc: std.mem.Allocator, fp: &FpConfig, points: &[]Fp, ws: &[]Fp, degree_bound: usize): []Fp ! PolyError;
export fn powerSums(alloc: std.mem.Allocator, fp: &FpConfig, values: &[]Fp, count: usize): []Fp ! PolyError;
export fn polyDotProduct(fp: &FpConfig, a: DensePolynomial, b: DensePolynomial): Fp;
export class VarPower {
    var_idx: usize,
    power: usize,
}

export class SparseTermMV {
    vars: []VarPower,
    fn constant(alloc: std.mem.Allocator): SparseTermMV ! PolyError;
    fn fromSlice(alloc: std.mem.Allocator, raw: &[]VarPower): SparseTermMV ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): SparseTermMV ! PolyError;
    fn isConstant(): bool;
    fn degree(): usize;
    fn eq(other: SparseTermMV): bool;
    fn cmp(other: SparseTermMV): i8;
    fn evaluate(fp: &FpConfig, point: &[]Fp): Fp ! PolyError;
    fn mul(alloc: std.mem.Allocator, other: SparseTermMV): SparseTermMV ! PolyError;
}

export class MVTerm {
    coeff: Fp,
    term: SparseTermMV,
}

export class SparsePolynomialMV {
    fp: &FpConfig,
    num_vars: usize,
    terms: []MVTerm,
    fn zero(alloc: std.mem.Allocator, fp: &FpConfig, num_vars: usize): SparsePolynomialMV ! PolyError;
    fn fromTermsSlice(alloc: std.mem.Allocator, fp: &FpConfig, num_vars: usize, raw: &[]MVTerm): SparsePolynomialMV ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn isZero(): bool;
    fn degree(): usize;
    fn evaluate(point: &[]Fp): Fp ! PolyError;
    fn neg(alloc: std.mem.Allocator): SparsePolynomialMV ! PolyError;
    fn scale(alloc: std.mem.Allocator, s: Fp): SparsePolynomialMV ! PolyError;
    fn add(alloc: std.mem.Allocator, other: SparsePolynomialMV): SparsePolynomialMV ! PolyError;
    fn sub(alloc: std.mem.Allocator, other: SparsePolynomialMV): SparsePolynomialMV ! PolyError;
    fn mul(alloc: std.mem.Allocator, other: SparsePolynomialMV): SparsePolynomialMV ! PolyError;
    fn partialDerivative(alloc: std.mem.Allocator, var_idx: usize): SparsePolynomialMV ! PolyError;
}

export class DenseMultilinearExtension {
    fp: &FpConfig,
    num_vars: usize,
    evaluations: []Fp,
    fn zero(alloc: std.mem.Allocator, fp: &FpConfig, num_vars: usize): DenseMultilinearExtension ! PolyError;
    fn fromEvaluationsSlice(alloc: std.mem.Allocator, fp: &FpConfig, num_vars: usize, evals: &[]Fp): DenseMultilinearExtension ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): DenseMultilinearExtension ! PolyError;
    fn isZero(): bool;
    fn eq(other: DenseMultilinearExtension): bool;
    fn fixVariables(alloc: std.mem.Allocator, partial_point: &[]Fp): DenseMultilinearExtension ! PolyError;
    fn evaluate(alloc: std.mem.Allocator, point: &[]Fp): Fp ! PolyError;
    fn eqPolyEvals(alloc: std.mem.Allocator, fp: &FpConfig, r: &[]Fp): DenseMultilinearExtension ! PolyError;
    fn add(alloc: std.mem.Allocator, other: DenseMultilinearExtension): DenseMultilinearExtension ! PolyError;
    fn sub(alloc: std.mem.Allocator, other: DenseMultilinearExtension): DenseMultilinearExtension ! PolyError;
    fn neg(alloc: std.mem.Allocator): DenseMultilinearExtension ! PolyError;
    fn scale(alloc: std.mem.Allocator, s: Fp): DenseMultilinearExtension ! PolyError;
    fn relabel(alloc: std.mem.Allocator, a: usize, b: usize, k: usize): DenseMultilinearExtension ! PolyError;
    fn sumOverHypercube(): Fp;
}

export class SparseMleEntry {
    index: usize,
    value: Fp,
}

export class SparseMultilinearExtension {
    fp: &FpConfig,
    num_vars: usize,
    entries: []SparseMleEntry,
    fn zero(alloc: std.mem.Allocator, fp: &FpConfig, num_vars: usize): SparseMultilinearExtension ! PolyError;
    fn fromEvaluations(alloc: std.mem.Allocator, fp: &FpConfig, num_vars: usize, raw: &[]SparseMleEntry): SparseMultilinearExtension ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn isZero(): bool;
    fn evaluate(point: &[]Fp): Fp ! PolyError;
    fn toDense(alloc: std.mem.Allocator): DenseMultilinearExtension ! PolyError;
    fn add(alloc: std.mem.Allocator, other: SparseMultilinearExtension): SparseMultilinearExtension ! PolyError;
    fn fixVariables(alloc: std.mem.Allocator, partial_point: &[]Fp): SparseMultilinearExtension ! PolyError;
}

export class SumcheckQuadPoly {
    c0: Fp,
    c1: Fp,
    c2: Fp,
    fn fromEvals012(e0: Fp, e1: Fp, e2: Fp): SumcheckQuadPoly ! PolyError;
    fn evaluate(x: Fp): Fp;
    fn sum01(): Fp;
}

export fn sumcheckProductRound(f: DenseMultilinearExtension, h: DenseMultilinearExtension): SumcheckQuadPoly ! PolyError;
export fn mleInnerProduct(f: DenseMultilinearExtension, h: DenseMultilinearExtension): Fp ! PolyError;
export fn mleHadamardProduct(alloc: std.mem.Allocator, f: DenseMultilinearExtension, h: DenseMultilinearExtension): DenseMultilinearExtension ! PolyError;
export fn mleTensorProduct(alloc: std.mem.Allocator, f: DenseMultilinearExtension, h: DenseMultilinearExtension): DenseMultilinearExtension ! PolyError;
export fn denseMleToSparse(alloc: std.mem.Allocator, dense: DenseMultilinearExtension): SparseMultilinearExtension ! PolyError;
export fn mvFixVariable(alloc: std.mem.Allocator, poly: SparsePolynomialMV, var_idx: usize, val: Fp): SparsePolynomialMV ! PolyError;
export fn mvFromUnivariate(alloc: std.mem.Allocator, uni: DensePolynomial, num_vars: usize, var_idx: usize): SparsePolynomialMV ! PolyError;
export fn mvDegreeInVar(poly: SparsePolynomialMV, var_idx: usize): usize;
export class Goldilocks {
    val: u64,
    fn zero(): Goldilocks;
    fn one(): Goldilocks;
    fn fromU64(v: u64): Goldilocks;
    fn isZero(): bool;
    fn isOne(): bool;
    fn eq(other: Goldilocks): bool;
    fn add(other: Goldilocks): Goldilocks;
    fn sub(other: Goldilocks): Goldilocks;
    fn neg(): Goldilocks;
    fn double(): Goldilocks;
    fn mul(other: Goldilocks): Goldilocks;
    fn square(): Goldilocks;
    fn pow(exp: u64): Goldilocks;
    fn inverse(): Goldilocks ! PolyError;
    fn twoAdicRootOfUnity(log_n: u32): Goldilocks ! PolyError;
}

export fn derangeGoldilocks(a: []Goldilocks, log_n: u32);
export fn goldilocksNttInPlace(a: []Goldilocks, omega: Goldilocks);
export fn goldilocksInttInPlace(a: []Goldilocks, omega: Goldilocks): void ! PolyError;
export fn goldilocksPolyMul(alloc: std.mem.Allocator, a: &[]Goldilocks, b: &[]Goldilocks): []Goldilocks ! PolyError;
export fn goldilocksCosetLde(alloc: std.mem.Allocator, evals: &[]Goldilocks, blowup: usize, coset_shift: Goldilocks): []Goldilocks ! PolyError;
export class BabyBear {
    val: u32,
    fn zero(): BabyBear;
    fn one(): BabyBear;
    fn fromU32(v: u32): BabyBear;
    fn isZero(): bool;
    fn isOne(): bool;
    fn eq(other: BabyBear): bool;
    fn add(other: BabyBear): BabyBear;
    fn sub(other: BabyBear): BabyBear;
    fn neg(): BabyBear;
    fn mul(other: BabyBear): BabyBear;
    fn square(): BabyBear;
    fn pow(exp: u64): BabyBear;
    fn inverse(): BabyBear ! PolyError;
    fn twoAdicRootOfUnity(log_n: u32): BabyBear ! PolyError;
}

export fn babyBearNttInPlace(a: []BabyBear, omega: BabyBear);
export fn babyBearInttInPlace(a: []BabyBear, omega: BabyBear): void ! PolyError;
export class BivariatePoly {
    fp: &FpConfig,
    nx: usize,
    ny: usize,
    coeffs: []Fp,
    fn zero(alloc: std.mem.Allocator, fp: &FpConfig, nx: usize, ny: usize): BivariatePoly ! PolyError;
    fn deinit(alloc: std.mem.Allocator);
    fn get(ix: usize, iy: usize): Fp;
    fn set(_: auto, ix: usize, iy: usize, v: Fp): void ! PolyError;
    fn evaluate(x: Fp, y: Fp): Fp;
    fn fixX(alloc: std.mem.Allocator, x0: Fp): DensePolynomial ! PolyError;
    fn fixY(alloc: std.mem.Allocator, y0: Fp): DensePolynomial ! PolyError;
    fn add(alloc: std.mem.Allocator, other: BivariatePoly): BivariatePoly ! PolyError;
}

export fn mvHomogeneousPart(alloc: std.mem.Allocator, poly: SparsePolynomialMV, target_deg: usize): SparsePolynomialMV ! PolyError;
export fn mvRestrictToLine(alloc: std.mem.Allocator, poly: SparsePolynomialMV, a: &[]Fp, b: &[]Fp): DensePolynomial ! PolyError;
export fn batchEvaluateMles(alloc: std.mem.Allocator, mles: &[]DenseMultilinearExtension, point: &[]Fp): []Fp ! PolyError;
export fn mleFixLastVariable(alloc: std.mem.Allocator, mle: DenseMultilinearExtension, r: Fp): DenseMultilinearExtension ! PolyError;
export fn mlePadVariables(alloc: std.mem.Allocator, mle: DenseMultilinearExtension, target_vars: usize): DenseMultilinearExtension ! PolyError;
export fn combineDensePolys(alloc: std.mem.Allocator, fp: &FpConfig, polys: &[]DensePolynomial, alpha: Fp): DensePolynomial ! PolyError;
export fn polyTruncate(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): DensePolynomial ! PolyError;
export fn polyMulTrunc(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial, n: usize): DensePolynomial ! PolyError;
export fn seriesInverse(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): DensePolynomial ! PolyError;
export fn seriesLog(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): DensePolynomial ! PolyError;
export fn seriesExp(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): DensePolynomial ! PolyError;
export fn seriesSqrt(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): DensePolynomial ! PolyError;
export fn hermiteInterpolate(alloc: std.mem.Allocator, fp: &FpConfig, xs: &[]Fp, ys: &[]Fp, dys: &[]Fp): DensePolynomial ! PolyError;
export fn polyMulByXPow(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): DensePolynomial ! PolyError;
export fn polyDivByXPow(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): DensePolynomial ! PolyError;
export fn polySubstituteXPow(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): DensePolynomial ! PolyError;
export fn chebyshevPoly(alloc: std.mem.Allocator, fp: &FpConfig, n: usize): DensePolynomial ! PolyError;
export fn lagrangeBasisPoly(alloc: std.mem.Allocator, fp: &FpConfig, xs: &[]Fp, target_idx: usize): DensePolynomial ! PolyError;
export fn seriesPow(alloc: std.mem.Allocator, f: DensePolynomial, exp: u64, n: usize): DensePolynomial ! PolyError;

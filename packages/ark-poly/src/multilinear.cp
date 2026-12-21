// packages/ark-poly/src/multilinear.cp
// Ported from ark-poly@0.6.0 `src/evaluations/multivariate/multilinear/{dense,sparse,mod}.rs`
// Dense and Sparse Multilinear Extensions (MLEs) over the Boolean hypercube {0, 1}^n:
// - `DenseMultilinearExtension`: hypercube evaluations, O(2^n) evaluation, partial variable fixing,
//   relabeling, equality polynomial eq(x, r), sumcheck round polynomial extraction, arithmetic
// - `SparseMultilinearExtension`: sparse (index, value) pairs, evaluation, variable fixing, toDense

import { FpConfig, Fp } from "ark-ec";
import { PolyError } from "./domain_radix2.cp";

/// Dense multilinear extension over {0, 1}^{num_vars}, storing 2^{num_vars} evaluations.
/// Index bit `j` corresponds to variable `x_j` (little-endian convention matching `ark-poly`).
pub struct DenseMultilinearExtension {
    fp: *const FpConfig;
    num_vars: usize;
    evaluations: []Fp;

    pub static fn zero(alloc: std.mem.Allocator, fp: *const FpConfig, num_vars: usize): PolyError!DenseMultilinearExtension {
        if (num_vars > 24) return PolyError.InvalidNumVars;
        let len: usize = @as(usize, 1) << @intCast(num_vars);
        let evals = unsafe { alloc.alloc(Fp, len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < len) {
            evals[i] = Fp.zero(fp);
            i += 1;
        }
        return DenseMultilinearExtension { fp: fp, num_vars: num_vars, evaluations: evals };
    }

    pub static fn fromEvaluationsSlice(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        num_vars: usize,
        evals: []const Fp,
    ): PolyError!DenseMultilinearExtension {
        if (num_vars > 24) return PolyError.InvalidNumVars;
        let expected: usize = @as(usize, 1) << @intCast(num_vars);
        if (evals.len > expected) return PolyError.InvalidPointLength;
        let buf = unsafe { alloc.alloc(Fp, expected) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < expected) {
            buf[i] = if (i < evals.len) evals[i] else Fp.zero(fp);
            i += 1;
        }
        return DenseMultilinearExtension { fp: fp, num_vars: num_vars, evaluations: buf };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.evaluations); }
    }

    pub fn clone(alloc: std.mem.Allocator): PolyError!DenseMultilinearExtension {
        return try DenseMultilinearExtension.fromEvaluationsSlice(alloc, _.fp, _.num_vars, _.evaluations);
    }

    pub fn isZero(): bool {
        let i: usize = 0;
        while (i < _.evaluations.len) {
            if (!_.evaluations[i].isZero()) return false;
            i += 1;
        }
        return true;
    }

    pub fn eq(other: DenseMultilinearExtension): bool {
        if (_.num_vars != other.num_vars || _.evaluations.len != other.evaluations.len) return false;
        let i: usize = 0;
        while (i < _.evaluations.len) {
            if (!_.evaluations[i].eq(other.evaluations[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Fix the first `partial_point.len` variables (x_0 = r_0, x_1 = r_1, ...),
    /// returning a new MLE with `num_vars - partial_point.len` variables.
    pub fn fixVariables(alloc: std.mem.Allocator, partial_point: []const Fp): PolyError!DenseMultilinearExtension {
        if (partial_point.len > _.num_vars) return PolyError.InvalidPointLength;
        let cur_len = _.evaluations.len;
        let work = unsafe { alloc.alloc(Fp, cur_len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < cur_len) {
            work[i] = _.evaluations[i];
            i += 1;
        }

        let k: usize = 0;
        while (k < partial_point.len) {
            let r = partial_point[k];
            let half = cur_len >> 1;
            let b: usize = 0;
            while (b < half) {
                let left = work[2 * b];
                let right = work[2 * b + 1];
                // left + r * (right - left)
                work[b] = left.add(r.mul(right.sub(left)));
                b += 1;
            }
            cur_len = half;
            k += 1;
        }

        let out = unsafe { alloc.alloc(Fp, cur_len) } catch {
            unsafe { alloc.free(work); }
            return PolyError.OutOfMemory;
        };
        i = 0;
        while (i < cur_len) {
            out[i] = work[i];
            i += 1;
        }
        unsafe { alloc.free(work); }
        return DenseMultilinearExtension {
            fp: _.fp,
            num_vars: _.num_vars - partial_point.len,
            evaluations: out,
        };
    }

    /// Evaluate the multilinear extension at `point` of length `num_vars`.
    pub fn evaluate(alloc: std.mem.Allocator, point: []const Fp): PolyError!Fp {
        if (point.len != _.num_vars) return PolyError.InvalidPointLength;
        let fixed = try _.fixVariables(alloc, point);
        defer fixed.deinit(alloc);
        return fixed.evaluations[0];
    }

    /// Compute the equality polynomial evaluations eq(b, r) for all b in {0, 1}^n in O(2^n) time.
    pub static fn eqPolyEvals(alloc: std.mem.Allocator, fp: *const FpConfig, r: []const Fp): PolyError!DenseMultilinearExtension {
        let n = r.len;
        if (n > 24) return PolyError.InvalidNumVars;
        let size: usize = @as(usize, 1) << @intCast(n);
        let evals = unsafe { alloc.alloc(Fp, size) } catch return PolyError.OutOfMemory;
        let one = Fp.one(fp);
        evals[0] = one;
        let cur_len: usize = 1;
        let i: usize = 0;
        while (i < n) {
            let ri = r[i];
            let one_minus_ri = one.sub(ri);
            let j: usize = cur_len;
            while (j > 0) {
                j -= 1;
                let prev = evals[j];
                evals[2 * j] = prev.mul(one_minus_ri);
                evals[2 * j + 1] = prev.mul(ri);
            }
            cur_len <<= 1;
            i += 1;
        }
        return DenseMultilinearExtension { fp: fp, num_vars: n, evaluations: evals };
    }

    pub fn add(alloc: std.mem.Allocator, other: DenseMultilinearExtension): PolyError!DenseMultilinearExtension {
        if (_.num_vars != other.num_vars) return PolyError.InvalidNumVars;
        let out = unsafe { alloc.alloc(Fp, _.evaluations.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evaluations.len) {
            out[i] = _.evaluations[i].add(other.evaluations[i]);
            i += 1;
        }
        return DenseMultilinearExtension { fp: _.fp, num_vars: _.num_vars, evaluations: out };
    }

    pub fn sub(alloc: std.mem.Allocator, other: DenseMultilinearExtension): PolyError!DenseMultilinearExtension {
        if (_.num_vars != other.num_vars) return PolyError.InvalidNumVars;
        let out = unsafe { alloc.alloc(Fp, _.evaluations.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evaluations.len) {
            out[i] = _.evaluations[i].sub(other.evaluations[i]);
            i += 1;
        }
        return DenseMultilinearExtension { fp: _.fp, num_vars: _.num_vars, evaluations: out };
    }

    pub fn neg(alloc: std.mem.Allocator): PolyError!DenseMultilinearExtension {
        let out = unsafe { alloc.alloc(Fp, _.evaluations.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evaluations.len) {
            out[i] = _.evaluations[i].neg();
            i += 1;
        }
        return DenseMultilinearExtension { fp: _.fp, num_vars: _.num_vars, evaluations: out };
    }

    pub fn scale(alloc: std.mem.Allocator, s: Fp): PolyError!DenseMultilinearExtension {
        let out = unsafe { alloc.alloc(Fp, _.evaluations.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evaluations.len) {
            out[i] = _.evaluations[i].mul(s);
            i += 1;
        }
        return DenseMultilinearExtension { fp: _.fp, num_vars: _.num_vars, evaluations: out };
    }

    /// Relabel variables by swapping slices [a..a+k) and [b..b+k) in the hypercube bit representation.
    pub fn relabel(alloc: std.mem.Allocator, a: usize, b: usize, k: usize): PolyError!DenseMultilinearExtension {
        if (a + k > _.num_vars || b + k > _.num_vars) return PolyError.IndexOutOfBounds;
        let out = unsafe { alloc.alloc(Fp, _.evaluations.len) } catch return PolyError.OutOfMemory;
        let mask: usize = (@as(usize, 1) << @intCast(k)) - 1;
        let idx: usize = 0;
        while (idx < _.evaluations.len) {
            let bits_a = (idx >> @intCast(a)) & mask;
            let bits_b = (idx >> @intCast(b)) & mask;
            let cleared = idx & (~(mask << @intCast(a))) & (~(mask << @intCast(b)));
            let swapped = cleared | (bits_b << @intCast(a)) | (bits_a << @intCast(b));
            out[swapped] = _.evaluations[idx];
            idx += 1;
        }
        return DenseMultilinearExtension { fp: _.fp, num_vars: _.num_vars, evaluations: out };
    }

    /// Sum over the entire Boolean hypercube {0, 1}^n (used in Sumcheck protocol).
    pub fn sumOverHypercube(): Fp {
        let acc = Fp.zero(_.fp);
        let i: usize = 0;
        while (i < _.evaluations.len) {
            acc = acc.add(_.evaluations[i]);
            i += 1;
        }
        return acc;
    }
}

// ============================================================================
// Sparse Multilinear Extension (`src/evaluations/multivariate/multilinear/sparse.rs`)
// ============================================================================

pub struct SparseMleEntry {
    index: usize;
    value: Fp;
}

/// Sparse multilinear extension storing only non-zero hypercube evaluations sorted by `index`.
pub struct SparseMultilinearExtension {
    fp: *const FpConfig;
    num_vars: usize;
    entries: []SparseMleEntry;

    pub static fn zero(alloc: std.mem.Allocator, fp: *const FpConfig, num_vars: usize): PolyError!SparseMultilinearExtension {
        let empty = unsafe { alloc.alloc(SparseMleEntry, 0) } catch return PolyError.OutOfMemory;
        return SparseMultilinearExtension { fp: fp, num_vars: num_vars, entries: empty };
    }

    pub static fn fromEvaluations(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        num_vars: usize,
        raw: []const SparseMleEntry,
    ): PolyError!SparseMultilinearExtension {
        if (raw.len == 0) return try SparseMultilinearExtension.zero(alloc, fp, num_vars);
        let copy = unsafe { alloc.alloc(SparseMleEntry, raw.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(copy); } }
        let i: usize = 0;
        while (i < raw.len) {
            copy[i] = raw[i];
            i += 1;
        }
        // Sort by index ascending
        i = 1;
        while (i < copy.len) {
            let key = copy[i];
            let j = i;
            while (j > 0 && copy[j - 1].index > key.index) {
                copy[j] = copy[j - 1];
                j -= 1;
            }
            copy[j] = key;
            i += 1;
        }
        // Merge duplicate indices and drop zeros
        let merged = unsafe { alloc.alloc(SparseMleEntry, copy.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(merged); } }
        let count: usize = 0;
        i = 0;
        while (i < copy.len) {
            let idx = copy[i].index;
            let acc = copy[i].value;
            i += 1;
            while (i < copy.len && copy[i].index == idx) {
                acc = acc.add(copy[i].value);
                i += 1;
            }
            if (!acc.isZero()) {
                merged[count] = SparseMleEntry { index: idx, value: acc };
                count += 1;
            }
        }
        let out = unsafe { alloc.alloc(SparseMleEntry, count) } catch return PolyError.OutOfMemory;
        i = 0;
        while (i < count) {
            out[i] = merged[i];
            i += 1;
        }
        return SparseMultilinearExtension { fp: fp, num_vars: num_vars, entries: out };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.entries); }
    }

    pub fn isZero(): bool {
        return _.entries.len == 0;
    }

    /// Evaluate sparse MLE directly at `point` in O(nnz * num_vars) time without materializing 2^n entries.
    pub fn evaluate(point: []const Fp): PolyError!Fp {
        if (point.len != _.num_vars) return PolyError.InvalidPointLength;
        let one = Fp.one(_.fp);
        let total = Fp.zero(_.fp);
        let i: usize = 0;
        while (i < _.entries.len) {
            let idx = _.entries[i].index;
            let basis = one;
            let b: usize = 0;
            while (b < _.num_vars) {
                if (((idx >> @intCast(b)) & 1) == 1) {
                    basis = basis.mul(point[b]);
                } else {
                    basis = basis.mul(one.sub(point[b]));
                }
                b += 1;
            }
            total = total.add(_.entries[i].value.mul(basis));
            i += 1;
        }
        return total;
    }

    /// Convert to dense multilinear extension.
    pub fn toDense(alloc: std.mem.Allocator): PolyError!DenseMultilinearExtension {
        let dense = try DenseMultilinearExtension.zero(alloc, _.fp, _.num_vars);
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries[i].index < dense.evaluations.len) {
                dense.evaluations[_.entries[i].index] = _.entries[i].value;
            }
            i += 1;
        }
        return dense;
    }

    pub fn add(alloc: std.mem.Allocator, other: SparseMultilinearExtension): PolyError!SparseMultilinearExtension {
        if (_.num_vars != other.num_vars) return PolyError.InvalidNumVars;
        let combined = unsafe { alloc.alloc(SparseMleEntry, _.entries.len + other.entries.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(combined); } }
        let i: usize = 0;
        while (i < _.entries.len) {
            combined[i] = _.entries[i];
            i += 1;
        }
        let j: usize = 0;
        while (j < other.entries.len) {
            combined[_.entries.len + j] = other.entries[j];
            j += 1;
        }
        return try SparseMultilinearExtension.fromEvaluations(alloc, _.fp, _.num_vars, combined);
    }

    /// Fix the first `partial_point.len` variables on the sparse MLE.
    pub fn fixVariables(alloc: std.mem.Allocator, partial_point: []const Fp): PolyError!SparseMultilinearExtension {
        if (partial_point.len > _.num_vars) return PolyError.InvalidPointLength;
        let k = partial_point.len;
        if (k == 0) {
            return try SparseMultilinearExtension.fromEvaluations(alloc, _.fp, _.num_vars, _.entries);
        }
        let one = Fp.one(_.fp);
        let raw = unsafe { alloc.alloc(SparseMleEntry, _.entries.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        let i: usize = 0;
        while (i < _.entries.len) {
            let idx = _.entries[i].index;
            let weight = one;
            let b: usize = 0;
            while (b < k) {
                if (((idx >> @intCast(b)) & 1) == 1) {
                    weight = weight.mul(partial_point[b]);
                } else {
                    weight = weight.mul(one.sub(partial_point[b]));
                }
                b += 1;
            }
            raw[i] = SparseMleEntry {
                index: idx >> @intCast(k),
                value: _.entries[i].value.mul(weight),
            };
            i += 1;
        }
        return try SparseMultilinearExtension.fromEvaluations(alloc, _.fp, _.num_vars - k, raw);
    }
}

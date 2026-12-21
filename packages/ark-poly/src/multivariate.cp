// packages/ark-poly/src/multivariate.cp
// Ported from ark-poly@0.6.0 `src/polynomial/multivariate/{sparse,mod}.rs`
// Sparse multivariate polynomials over prime fields Fp:
// - `VarPower` (var_idx, power), `SparseTermMV` (canonical sorted monomial)
// - `MVTerm` (coeff, term), `SparsePolynomialMV` (evaluation, add, sub, neg, scale, mul,
//   partial derivative, variable substitution, degree, numVars)

import { FpConfig, Fp } from "ark-ec";
import { PolyError } from "./domain_radix2.cp";

pub struct VarPower {
    var_idx: usize;
    power: usize;
}

/// Canonical multivariate monomial: sorted ascending by `var_idx`, all `power > 0`.
pub struct SparseTermMV {
    vars: []VarPower;

    pub static fn constant(alloc: std.mem.Allocator): PolyError!SparseTermMV {
        let empty = unsafe { alloc.alloc(VarPower, 0) } catch return PolyError.OutOfMemory;
        return SparseTermMV { vars: empty };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, raw: []const VarPower): PolyError!SparseTermMV {
        if (raw.len == 0) return try SparseTermMV.constant(alloc);
        let copy = unsafe { alloc.alloc(VarPower, raw.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(copy); } }
        let i: usize = 0;
        while (i < raw.len) {
            copy[i] = raw[i];
            i += 1;
        }
        // Sort by var_idx ascending
        i = 1;
        while (i < copy.len) {
            let key = copy[i];
            let j = i;
            while (j > 0 && copy[j - 1].var_idx > key.var_idx) {
                copy[j] = copy[j - 1];
                j -= 1;
            }
            copy[j] = key;
            i += 1;
        }
        // Merge duplicate var_idx and drop zero powers
        let merged = unsafe { alloc.alloc(VarPower, copy.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(merged); } }
        let count: usize = 0;
        i = 0;
        while (i < copy.len) {
            let v_idx = copy[i].var_idx;
            let p_sum = copy[i].power;
            i += 1;
            while (i < copy.len && copy[i].var_idx == v_idx) {
                p_sum += copy[i].power;
                i += 1;
            }
            if (p_sum > 0) {
                merged[count] = VarPower { var_idx: v_idx, power: p_sum };
                count += 1;
            }
        }
        let out = unsafe { alloc.alloc(VarPower, count) } catch return PolyError.OutOfMemory;
        i = 0;
        while (i < count) {
            out[i] = merged[i];
            i += 1;
        }
        return SparseTermMV { vars: out };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.vars); }
    }

    pub fn clone(alloc: std.mem.Allocator): PolyError!SparseTermMV {
        let out = unsafe { alloc.alloc(VarPower, _.vars.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.vars.len) {
            out[i] = _.vars[i];
            i += 1;
        }
        return SparseTermMV { vars: out };
    }

    pub fn isConstant(): bool {
        return _.vars.len == 0;
    }

    pub fn degree(): usize {
        let sum: usize = 0;
        let i: usize = 0;
        while (i < _.vars.len) {
            sum += _.vars[i].power;
            i += 1;
        }
        return sum;
    }

    pub fn eq(other: SparseTermMV): bool {
        if (_.vars.len != other.vars.len) return false;
        let i: usize = 0;
        while (i < _.vars.len) {
            if (_.vars[i].var_idx != other.vars[i].var_idx || _.vars[i].power != other.vars[i].power) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Lexicographical comparison for canonical term ordering.
    pub fn cmp(other: SparseTermMV): i8 {
        let min_len = _.vars.len;
        if (other.vars.len < min_len) min_len = other.vars.len;
        let i: usize = 0;
        while (i < min_len) {
            if (_.vars[i].var_idx < other.vars[i].var_idx) return -1;
            if (_.vars[i].var_idx > other.vars[i].var_idx) return 1;
            if (_.vars[i].power < other.vars[i].power) return -1;
            if (_.vars[i].power > other.vars[i].power) return 1;
            i += 1;
        }
        if (_.vars.len < other.vars.len) return -1;
        if (_.vars.len > other.vars.len) return 1;
        return 0;
    }

    pub fn evaluate(fp: *const FpConfig, point: []const Fp): PolyError!Fp {
        let acc = Fp.one(fp);
        let i: usize = 0;
        while (i < _.vars.len) {
            let v_idx = _.vars[i].var_idx;
            if (v_idx >= point.len) return PolyError.InvalidPointLength;
            let p_val = point[v_idx].powU64(@intCast(_.vars[i].power));
            acc = acc.mul(p_val);
            i += 1;
        }
        return acc;
    }

    pub fn mul(alloc: std.mem.Allocator, other: SparseTermMV): PolyError!SparseTermMV {
        let combined = unsafe { alloc.alloc(VarPower, _.vars.len + other.vars.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(combined); } }
        let i: usize = 0;
        while (i < _.vars.len) {
            combined[i] = _.vars[i];
            i += 1;
        }
        let j: usize = 0;
        while (j < other.vars.len) {
            combined[_.vars.len + j] = other.vars[j];
            j += 1;
        }
        return try SparseTermMV.fromSlice(alloc, combined);
    }
}

pub struct MVTerm {
    coeff: Fp;
    term: SparseTermMV;
}

/// Sparse multivariate polynomial over F_p in `num_vars` variables.
pub struct SparsePolynomialMV {
    fp: *const FpConfig;
    num_vars: usize;
    terms: []MVTerm;

    pub static fn zero(alloc: std.mem.Allocator, fp: *const FpConfig, num_vars: usize): PolyError!SparsePolynomialMV {
        let empty = unsafe { alloc.alloc(MVTerm, 0) } catch return PolyError.OutOfMemory;
        return SparsePolynomialMV { fp: fp, num_vars: num_vars, terms: empty };
    }

    /// Build a canonical sorted, deduplicated multivariate polynomial (cloning all terms).
    pub static fn fromTermsSlice(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        num_vars: usize,
        raw: []const MVTerm,
    ): PolyError!SparsePolynomialMV {
        if (raw.len == 0) return try SparsePolynomialMV.zero(alloc, fp, num_vars);
        let copy = unsafe { alloc.alloc(MVTerm, raw.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < raw.len) {
            copy[i] = MVTerm {
                coeff: raw[i].coeff,
                term: raw[i].term.clone(alloc) catch {
                    let k: usize = 0;
                    while (k < i) {
                        copy[k].term.deinit(alloc);
                        k += 1;
                    }
                    unsafe { alloc.free(copy); }
                    return PolyError.OutOfMemory;
                },
            };
            i += 1;
        }

        // Insertion sort by term cmp
        i = 1;
        while (i < copy.len) {
            let key = copy[i];
            let j = i;
            while (j > 0 && copy[j - 1].term.cmp(key.term) > 0) {
                copy[j] = copy[j - 1];
                j -= 1;
            }
            copy[j] = key;
            i += 1;
        }

        // Merge equal monomials
        let merged = unsafe { alloc.alloc(MVTerm, copy.len) } catch {
            let k: usize = 0;
            while (k < copy.len) {
                copy[k].term.deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(copy); }
            return PolyError.OutOfMemory;
        };
        let count: usize = 0;
        i = 0;
        while (i < copy.len) {
            let base_term = copy[i].term;
            let acc = copy[i].coeff;
            i += 1;
            while (i < copy.len && copy[i].term.eq(base_term)) {
                acc = acc.add(copy[i].coeff);
                copy[i].term.deinit(alloc);
                i += 1;
            }
            if (!acc.isZero()) {
                merged[count] = MVTerm { coeff: acc, term: base_term };
                count += 1;
            } else {
                base_term.deinit(alloc);
            }
        }
        unsafe { alloc.free(copy); }

        let out = unsafe { alloc.alloc(MVTerm, count) } catch {
            let k: usize = 0;
            while (k < count) {
                merged[k].term.deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(merged); }
            return PolyError.OutOfMemory;
        };
        i = 0;
        while (i < count) {
            out[i] = merged[i];
            i += 1;
        }
        unsafe { alloc.free(merged); }
        return SparsePolynomialMV { fp: fp, num_vars: num_vars, terms: out };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.terms.len) {
            _.terms[i].term.deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.terms); }
    }

    pub fn isZero(): bool {
        return _.terms.len == 0;
    }

    pub fn degree(): usize {
        let max_d: usize = 0;
        let i: usize = 0;
        while (i < _.terms.len) {
            let d = _.terms[i].term.degree();
            if (d > max_d) max_d = d;
            i += 1;
        }
        return max_d;
    }

    pub fn evaluate(point: []const Fp): PolyError!Fp {
        if (point.len < _.num_vars) return PolyError.InvalidPointLength;
        let total = Fp.zero(_.fp);
        let i: usize = 0;
        while (i < _.terms.len) {
            let tv = try _.terms[i].term.evaluate(_.fp, point);
            total = total.add(_.terms[i].coeff.mul(tv));
            i += 1;
        }
        return total;
    }

    pub fn neg(alloc: std.mem.Allocator): PolyError!SparsePolynomialMV {
        let out = unsafe { alloc.alloc(MVTerm, _.terms.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.terms.len) {
            out[i] = MVTerm {
                coeff: _.terms[i].coeff.neg(),
                term: _.terms[i].term.clone(alloc) catch {
                    let k: usize = 0;
                    while (k < i) {
                        out[k].term.deinit(alloc);
                        k += 1;
                    }
                    unsafe { alloc.free(out); }
                    return PolyError.OutOfMemory;
                },
            };
            i += 1;
        }
        return SparsePolynomialMV { fp: _.fp, num_vars: _.num_vars, terms: out };
    }

    pub fn scale(alloc: std.mem.Allocator, s: Fp): PolyError!SparsePolynomialMV {
        if (s.isZero() || _.isZero()) return try SparsePolynomialMV.zero(alloc, _.fp, _.num_vars);
        let out = unsafe { alloc.alloc(MVTerm, _.terms.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.terms.len) {
            out[i] = MVTerm {
                coeff: _.terms[i].coeff.mul(s),
                term: _.terms[i].term.clone(alloc) catch {
                    let k: usize = 0;
                    while (k < i) {
                        out[k].term.deinit(alloc);
                        k += 1;
                    }
                    unsafe { alloc.free(out); }
                    return PolyError.OutOfMemory;
                },
            };
            i += 1;
        }
        return SparsePolynomialMV { fp: _.fp, num_vars: _.num_vars, terms: out };
    }

    pub fn add(alloc: std.mem.Allocator, other: SparsePolynomialMV): PolyError!SparsePolynomialMV {
        let nv = _.num_vars;
        if (other.num_vars > nv) nv = other.num_vars;
        let combined = unsafe { alloc.alloc(MVTerm, _.terms.len + other.terms.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(combined); } }
        let i: usize = 0;
        while (i < _.terms.len) {
            combined[i] = _.terms[i];
            i += 1;
        }
        let j: usize = 0;
        while (j < other.terms.len) {
            combined[_.terms.len + j] = other.terms[j];
            j += 1;
        }
        return try SparsePolynomialMV.fromTermsSlice(alloc, _.fp, nv, combined);
    }

    pub fn sub(alloc: std.mem.Allocator, other: SparsePolynomialMV): PolyError!SparsePolynomialMV {
        let neg_other = try other.neg(alloc);
        defer neg_other.deinit(alloc);
        return try _.add(alloc, neg_other);
    }

    pub fn mul(alloc: std.mem.Allocator, other: SparsePolynomialMV): PolyError!SparsePolynomialMV {
        let nv = _.num_vars;
        if (other.num_vars > nv) nv = other.num_vars;
        if (_.isZero() || other.isZero()) return try SparsePolynomialMV.zero(alloc, _.fp, nv);

        let total = _.terms.len * other.terms.len;
        let raw = unsafe { alloc.alloc(MVTerm, total) } catch return PolyError.OutOfMemory;
        let built: usize = 0;
        let i: usize = 0;
        while (i < _.terms.len) {
            let j: usize = 0;
            while (j < other.terms.len) {
                let prod_term = _.terms[i].term.mul(alloc, other.terms[j].term) catch {
                    let k: usize = 0;
                    while (k < built) {
                        raw[k].term.deinit(alloc);
                        k += 1;
                    }
                    unsafe { alloc.free(raw); }
                    return PolyError.OutOfMemory;
                };
                raw[built] = MVTerm {
                    coeff: _.terms[i].coeff.mul(other.terms[j].coeff),
                    term: prod_term,
                };
                built += 1;
                j += 1;
            }
            i += 1;
        }
        let res = SparsePolynomialMV.fromTermsSlice(alloc, _.fp, nv, raw) catch {
            let k: usize = 0;
            while (k < built) {
                raw[k].term.deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(raw); }
            return PolyError.OutOfMemory;
        };
        let k: usize = 0;
        while (k < built) {
            raw[k].term.deinit(alloc);
            k += 1;
        }
        unsafe { alloc.free(raw); }
        return res;
    }

    /// Formal partial derivative d/dx_{var_idx}.
    pub fn partialDerivative(alloc: std.mem.Allocator, var_idx: usize): PolyError!SparsePolynomialMV {
        if (_.isZero()) return try SparsePolynomialMV.zero(alloc, _.fp, _.num_vars);
        let raw = unsafe { alloc.alloc(MVTerm, _.terms.len) } catch return PolyError.OutOfMemory;
        let built: usize = 0;
        let i: usize = 0;
        while (i < _.terms.len) {
            let t = _.terms[i].term;
            let found_power: usize = 0;
            let k: usize = 0;
            while (k < t.vars.len) {
                if (t.vars[k].var_idx == var_idx) {
                    found_power = t.vars[k].power;
                    break;
                }
                k += 1;
            }
            if (found_power > 0) {
                let vp_buf = unsafe { alloc.alloc(VarPower, t.vars.len) } catch {
                    let c: usize = 0;
                    while (c < built) {
                        raw[c].term.deinit(alloc);
                        c += 1;
                    }
                    unsafe { alloc.free(raw); }
                    return PolyError.OutOfMemory;
                };
                let m: usize = 0;
                while (m < t.vars.len) {
                    if (t.vars[m].var_idx == var_idx) {
                        vp_buf[m] = VarPower { var_idx: var_idx, power: found_power - 1 };
                    } else {
                        vp_buf[m] = t.vars[m];
                    }
                    m += 1;
                }
                let new_term = SparseTermMV.fromSlice(alloc, vp_buf) catch {
                    unsafe { alloc.free(vp_buf); }
                    let c: usize = 0;
                    while (c < built) {
                        raw[c].term.deinit(alloc);
                        c += 1;
                    }
                    unsafe { alloc.free(raw); }
                    return PolyError.OutOfMemory;
                };
                unsafe { alloc.free(vp_buf); }
                raw[built] = MVTerm {
                    coeff: _.terms[i].coeff.mul(Fp.fromU64(_.fp, @intCast(found_power))),
                    term: new_term,
                };
                built += 1;
            }
            i += 1;
        }
        let res = SparsePolynomialMV.fromTermsSlice(alloc, _.fp, _.num_vars, raw[0..built]) catch {
            let c: usize = 0;
            while (c < built) {
                raw[c].term.deinit(alloc);
                c += 1;
            }
            unsafe { alloc.free(raw); }
            return PolyError.OutOfMemory;
        };
        let c: usize = 0;
        while (c < built) {
            raw[c].term.deinit(alloc);
            c += 1;
        }
        unsafe { alloc.free(raw); }
        return res;
    }
}

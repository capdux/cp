// packages/numpy/src/sum_products.cp — Sum Products, Dot, Inner, Outer, Matmul, Einsum, Decompositions & Norms

const std = @import("std");
import { NumpyErr } from "./error.cp";
import { Shape } from "./shape_strides.cp";
import { NdArrayF64 } from "./array_f64.cp";

pub fn dot1D(a: NdArrayF64, b: NdArrayF64): !f64 {
    if (a.shape.ndim != 1 || b.shape.ndim != 1 || a.data.len != b.data.len) {
        return NumpyErr.ShapeMismatch;
    }
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < a.data.len) {
        acc = acc + a.data[i] * b.data[i];
        i = i + 1;
    }
    return acc;
}

pub fn inner1D(a: NdArrayF64, b: NdArrayF64): !f64 {
    return dot1D(a, b);
}

pub fn outer1D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64 {
    if (a.shape.ndim != 1 || b.shape.ndim != 1) {
        return NumpyErr.DimensionMismatch;
    }
    const m = a.data.len;
    const n = b.data.len;
    let out = try NdArrayF64.zeros(allocator, Shape.d2(m, n));
    let i: usize = 0;
    while (i < m) {
        let j: usize = 0;
        while (j < n) {
            out.data[i * n + j] = a.data[i] * b.data[j];
            j = j + 1;
        }
        i = i + 1;
    }
    return out;
}

pub fn matvec2D(allocator: std.mem.Allocator, mat: NdArrayF64, vec: NdArrayF64): !NdArrayF64 {
    if (mat.shape.ndim != 2 || vec.shape.ndim != 1 || mat.shape.dims[1] != vec.shape.dims[0]) {
        return NumpyErr.ShapeMismatch;
    }
    const rows = mat.shape.dims[0];
    const cols = mat.shape.dims[1];
    let out = try NdArrayF64.zeros(allocator, Shape.d1(rows));
    let r: usize = 0;
    while (r < rows) {
        let acc: f64 = 0.0;
        let c: usize = 0;
        while (c < cols) {
            acc = acc + mat.data[r * cols + c] * vec.data[c];
            c = c + 1;
        }
        out.data[r] = acc;
        r = r + 1;
    }
    return out;
}

pub fn vecmat2D(allocator: std.mem.Allocator, vec: NdArrayF64, mat: NdArrayF64): !NdArrayF64 {
    if (vec.shape.ndim != 1 || mat.shape.ndim != 2 || vec.shape.dims[0] != mat.shape.dims[0]) {
        return NumpyErr.ShapeMismatch;
    }
    const rows = mat.shape.dims[0];
    const cols = mat.shape.dims[1];
    let out = try NdArrayF64.zeros(allocator, Shape.d1(cols));
    let c: usize = 0;
    while (c < cols) {
        let acc: f64 = 0.0;
        let r: usize = 0;
        while (r < rows) {
            acc = acc + vec.data[r] * mat.data[r * cols + c];
            r = r + 1;
        }
        out.data[c] = acc;
        c = c + 1;
    }
    return out;
}

pub fn matmul2D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64 {
    if (a.shape.ndim != 2 || b.shape.ndim != 2 || a.shape.dims[1] != b.shape.dims[0]) {
        return NumpyErr.ShapeMismatch;
    }
    const m = a.shape.dims[0];
    const k = a.shape.dims[1];
    const n = b.shape.dims[1];
    let out = try NdArrayF64.zeros(allocator, Shape.d2(m, n));
    let i: usize = 0;
    while (i < m) {
        let p: usize = 0;
        while (p < k) {
            const aik = a.data[i * k + p];
            let j: usize = 0;
            while (j < n) {
                out.data[i * n + j] = out.data[i * n + j] + aik * b.data[p * n + j];
                j = j + 1;
            }
            p = p + 1;
        }
        i = i + 1;
    }
    return out;
}

pub fn kron2D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64 {
    if (a.shape.ndim != 2 || b.shape.ndim != 2) {
        return NumpyErr.DimensionMismatch;
    }
    const am = a.shape.dims[0];
    const an = a.shape.dims[1];
    const bm = b.shape.dims[0];
    const bn = b.shape.dims[1];
    const om = am * bm;
    const on = an * bn;
    let out = try NdArrayF64.zeros(allocator, Shape.d2(om, on));
    let ia: usize = 0;
    while (ia < am) {
        let ja: usize = 0;
        while (ja < an) {
            const av = a.data[ia * an + ja];
            let ib: usize = 0;
            while (ib < bm) {
                let jb: usize = 0;
                while (jb < bn) {
                    out.data[(ia * bm + ib) * on + (ja * bn + jb)] = av * b.data[ib * bn + jb];
                    jb = jb + 1;
                }
                ib = ib + 1;
            }
            ja = ja + 1;
        }
        ia = ia + 1;
    }
    return out;
}

pub fn trace2D(a: NdArrayF64): !f64 {
    if (a.shape.ndim != 2) {
        return NumpyErr.DimensionMismatch;
    }
    const n = if (a.shape.dims[0] < a.shape.dims[1]) a.shape.dims[0] else a.shape.dims[1];
    const cols = a.shape.dims[1];
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        acc = acc + a.data[i * cols + i];
        i = i + 1;
    }
    return acc;
}

pub fn einsum(allocator: std.mem.Allocator, subscripts: []const u8, a: NdArrayF64, b_opt: (NdArrayF64)?): !NdArrayF64 {
    if (std.mem.eql(u8, subscripts, "ij->ji")) {
        return a.transpose2D(allocator);
    }
    if (std.mem.eql(u8, subscripts, "ii->")) {
        const tr = try trace2D(a);
        return NdArrayF64.full(allocator, Shape.scalar(), tr);
    }
    if (std.mem.eql(u8, subscripts, "ii->i")) {
        return a.extractDiag(allocator, 0);
    }
    if (std.mem.eql(u8, subscripts, "ij->i")) {
        return a.sumAxis1(allocator);
    }
    if (std.mem.eql(u8, subscripts, "ij->j")) {
        return a.sumAxis0(allocator);
    }
    if (b := b_opt) {
        if (std.mem.eql(u8, subscripts, "ij,jk->ik")) {
            return matmul2D(allocator, a, b);
        }
        if (std.mem.eql(u8, subscripts, "ij,kj->ik")) {
            let bt = try b.transpose2D(allocator);
            defer bt.deinit();
            return matmul2D(allocator, a, bt);
        }
        if (std.mem.eql(u8, subscripts, "ij,ij->ij")) {
            return a.mul(allocator, b);
        }
        if (std.mem.eql(u8, subscripts, "ij,ij->")) {
            if (!a.shape.equals(b.shape)) { return NumpyErr.ShapeMismatch; }
            let acc: f64 = 0.0;
            let i: usize = 0;
            while (i < a.data.len) {
                acc = acc + a.data[i] * b.data[i];
                i = i + 1;
            }
            return NdArrayF64.full(allocator, Shape.scalar(), acc);
        }
        if (std.mem.eql(u8, subscripts, "i,i->")) {
            const d = try dot1D(a, b);
            return NdArrayF64.full(allocator, Shape.scalar(), d);
        }
        if (std.mem.eql(u8, subscripts, "i,j->ij")) {
            return outer1D(allocator, a, b);
        }
        if (std.mem.eql(u8, subscripts, "ij,j->i")) {
            return matvec2D(allocator, a, b);
        }
    }
    return NumpyErr.InvalidEinsumSubscripts;
}

pub fn det2x2(a: NdArrayF64): !f64 {
    if (a.shape.ndim != 2 || a.shape.dims[0] != 2 || a.shape.dims[1] != 2) {
        return NumpyErr.ShapeMismatch;
    }
    return a.data[0] * a.data[3] - a.data[1] * a.data[2];
}

pub fn det3x3(a: NdArrayF64): !f64 {
    if (a.shape.ndim != 2 || a.shape.dims[0] != 3 || a.shape.dims[1] != 3) {
        return NumpyErr.ShapeMismatch;
    }
    const d = a.data;
    return d[0] * (d[4] * d[8] - d[5] * d[7])
        - d[1] * (d[3] * d[8] - d[5] * d[6])
        + d[2] * (d[3] * d[7] - d[4] * d[6]);
}

pub fn inv2x2(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64 {
    const det = try det2x2(a);
    if (@abs(det) < 1e-15) {
        return NumpyErr.SingularMatrix;
    }
    const inv_d = 1.0 / det;
    let out = try NdArrayF64.zeros(allocator, Shape.d2(2, 2));
    out.data[0] = a.data[3] * inv_d;
    out.data[1] = -a.data[1] * inv_d;
    out.data[2] = -a.data[2] * inv_d;
    out.data[3] = a.data[0] * inv_d;
    return out;
}

pub fn solveLinear(allocator: std.mem.Allocator, a_in: NdArrayF64, b_in: NdArrayF64): !NdArrayF64 {
    if (a_in.shape.ndim != 2 || a_in.shape.dims[0] != a_in.shape.dims[1]) {
        return NumpyErr.ShapeMismatch;
    }
    const n = a_in.shape.dims[0];
    if (b_in.shape.ndim != 1 || b_in.shape.dims[0] != n) {
        return NumpyErr.ShapeMismatch;
    }
    let a = try a_in.clone(allocator);
    defer a.deinit();
    let x = try b_in.clone(allocator);
    // Gaussian elimination with partial pivoting
    let col: usize = 0;
    while (col < n) {
        let piv = col;
        let max_v = @abs(a.data[col * n + col]);
        let r: usize = col + 1;
        while (r < n) {
            const v = @abs(a.data[r * n + col]);
            if (v > max_v) {
                max_v = v;
                piv = r;
            }
            r = r + 1;
        }
        if (max_v < 1e-15) {
            x.deinit();
            return NumpyErr.SingularMatrix;
        }
        if (piv != col) {
            let k: usize = col;
            while (k < n) {
                const tmp = a.data[col * n + k];
                a.data[col * n + k] = a.data[piv * n + k];
                a.data[piv * n + k] = tmp;
                k = k + 1;
            }
            const tb = x.data[col];
            x.data[col] = x.data[piv];
            x.data[piv] = tb;
        }
        const diag = a.data[col * n + col];
        r = col + 1;
        while (r < n) {
            const factor = a.data[r * n + col] / diag;
            let k: usize = col;
            while (k < n) {
                a.data[r * n + k] = a.data[r * n + k] - factor * a.data[col * n + k];
                k = k + 1;
            }
            x.data[r] = x.data[r] - factor * x.data[col];
            r = r + 1;
        }
        col = col + 1;
    }
    // Back substitution
    let i: usize = n;
    while (i > 0) {
        i = i - 1;
        let acc = x.data[i];
        let j: usize = i + 1;
        while (j < n) {
            acc = acc - a.data[i * n + j] * x.data[j];
            j = j + 1;
        }
        x.data[i] = acc / a.data[i * n + i];
    }
    return x;
}

pub fn cholesky2D(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64 {
    if (a.shape.ndim != 2 || a.shape.dims[0] != a.shape.dims[1]) {
        return NumpyErr.ShapeMismatch;
    }
    const n = a.shape.dims[0];
    let l = try NdArrayF64.zeros(allocator, Shape.d2(n, n));
    let i: usize = 0;
    while (i < n) {
        let j: usize = 0;
        while (j <= i) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < j) {
                acc = acc + l.data[i * n + k] * l.data[j * n + k];
                k = k + 1;
            }
            if (i == j) {
                const diff = a.data[i * n + i] - acc;
                if (diff <= 0.0) {
                    l.deinit();
                    return NumpyErr.InvalidValue;
                }
                l.data[i * n + j] = @sqrt(diff);
            } else {
                l.data[i * n + j] = (a.data[i * n + j] - acc) / l.data[j * n + j];
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return l;
}

pub fn normL1(a: NdArrayF64): f64 {
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < a.data.len) {
        acc = acc + @abs(a.data[i]);
        i = i + 1;
    }
    return acc;
}

pub fn normL2(a: NdArrayF64): f64 {
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < a.data.len) {
        acc = acc + a.data[i] * a.data[i];
        i = i + 1;
    }
    return @sqrt(acc);
}

pub fn normInf(a: NdArrayF64): f64 {
    let best: f64 = 0.0;
    let i: usize = 0;
    while (i < a.data.len) {
        const v = @abs(a.data[i]);
        if (v > best) { best = v; }
        i = i + 1;
    }
    return best;
}

pub fn cosineSimilarity(a: NdArrayF64, b: NdArrayF64): !f64 {
    const d = try dot1D(a, b);
    const na = normL2(a);
    const nb = normL2(b);
    if (na == 0.0 || nb == 0.0) {
        return 0.0;
    }
    return d / (na * nb);
}

pub fn cross3D(allocator: std.mem.Allocator, a: NdArrayF64, b: NdArrayF64): !NdArrayF64 {
    if (a.shape.ndim != 1 || b.shape.ndim != 1 || a.data.len != 3 || b.data.len != 3) {
        return NumpyErr.ShapeMismatch;
    }
    let out = try NdArrayF64.zeros(allocator, Shape.d1(3));
    out.data[0] = a.data[1] * b.data[2] - a.data[2] * b.data[1];
    out.data[1] = a.data[2] * b.data[0] - a.data[0] * b.data[2];
    out.data[2] = a.data[0] * b.data[1] - a.data[1] * b.data[0];
    return out;
}

pub fn convolve1DFull(allocator: std.mem.Allocator, a: NdArrayF64, v: NdArrayF64): !NdArrayF64 {
    if (a.shape.ndim != 1 || v.shape.ndim != 1 || a.data.len == 0 || v.data.len == 0) {
        return NumpyErr.ShapeMismatch;
    }
    const out_len = a.data.len + v.data.len - 1;
    let out = try NdArrayF64.zeros(allocator, Shape.d1(out_len));
    let i: usize = 0;
    while (i < a.data.len) {
        let j: usize = 0;
        while (j < v.data.len) {
            out.data[i + j] = out.data[i + j] + a.data[i] * v.data[j];
            j = j + 1;
        }
        i = i + 1;
    }
    return out;
}

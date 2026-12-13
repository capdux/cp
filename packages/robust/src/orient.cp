// Pure CP port of robust::orient2d & robust::orient3d (crates.io/robust@1.2.0)

const std = @import("std");
import {
    Coord, Coord3D,
    RESULTERRBOUND, CCWERRBOUND_B, CCWERRBOUND_C,
    O3DERRBOUND_A, O3DERRBOUND_B, O3DERRBOUND_C,
    ICCERRBOUND_A, ICCERRBOUND_B, ICCERRBOUND_C,
    ISPERRBOUND_A, ISPERRBOUND_B, ISPERRBOUND_C,
    absF64, twoProduct, twoTwoDiff, twoOneDiff, twoDiffTail, twoDiff,
    twoSum, twoOneSum, twoTwoSum, twoOneProduct, square,
    estimate, scaleExpansionZeroelim, fastExpansionSumZeroelim,
} from "./expansion.cp";

pub fn orient2d(pa: Coord, pb: Coord, pc: Coord): f64 {
    const detleft = (pa.x - pc.x) * (pb.y - pc.y);
    const detright = (pa.y - pc.y) * (pb.x - pc.x);
    const det = detleft - detright;
    // The errbound calculation was changed to require only one branch on the likely execution path.
    // This improves performance on modern processors as discussed by Ozaki et al in
    // https://doi.org/10.1007/s10543-015-0574-9
    // The underflow guard "+ u_N" was omitted because orient2dadapt(...) would not guarantee
    // correct results in cases of underflow, the derivation of THETA is given in the reference.
    const detsum = absF64(detleft + detright);
    const THETA: f64 = 3.3306690621773722e-16;
    const errbound = THETA * detsum;
    if (det >= errbound  or  -det >= errbound) {
        return det;
    } else {
        return orient2dadapt(pa, pb, pc, detsum);
    }
}

fn orient2dadapt(pa: Coord, pb: Coord, pc: Coord, detsum: f64): f64 {
    const acx = pa.x - pc.x;
    const bcx = pb.x - pc.x;
    const acy = pa.y - pc.y;
    const bcy = pb.y - pc.y;
    const _t1 = twoProduct(acx, bcy);
    const detleft = _t1.a;
    const detlefttail = _t1.b;
    const _t2 = twoProduct(acy, bcx);
    const detright = _t2.a;
    const detrighttail = _t2.b;
    const _t3 = twoTwoDiff(detleft, detlefttail, detright, detrighttail);
    const B3 = _t3.a;
    const B2 = _t3.b;
    const B1 = _t3.c;
    const B0 = _t3.d;
    let B: [4]f64 = undefined;
    B[0] = B0;
    B[1] = B1;
    B[2] = B2;
    B[3] = B3;
    let det = estimate(B[0..]);
    const errbound = CCWERRBOUND_B * detsum;
    if (det >= errbound  or  (-det >= errbound)) {
        return det;
    }
    const acxtail = twoDiffTail(pa.x, pc.x, acx);
    const bcxtail = twoDiffTail(pb.x, pc.x, bcx);
    const acytail = twoDiffTail(pa.y, pc.y, acy);
    const bcytail = twoDiffTail(pb.y, pc.y, bcy);
    if (acxtail == 0.0  and  acytail == 0.0  and  bcxtail == 0.0  and  bcytail == 0.0) {
        return det;
    }
    const errbound_2 = CCWERRBOUND_C * detsum + RESULTERRBOUND * absF64(det);
    det += (acx * bcytail + bcy * acxtail) - (acy * bcxtail + bcx * acytail);
    if (det >= errbound_2  or  -det >= errbound_2) {
        return det;
    }
    const _t4 = twoProduct(acxtail, bcy);
    const s1 = _t4.a;
    const s0 = _t4.b;
    const _t5 = twoProduct(acytail, bcx);
    const t1 = _t5.a;
    const t0 = _t5.b;
    const _t6 = twoTwoDiff(s1, s0, t1, t0);
    const v_u3 = _t6.a;
    const v_u2 = _t6.b;
    const v_u1 = _t6.c;
    const v_u0 = _t6.d;
    let U: [4]f64 = undefined;
    U[0] = v_u0;
    U[1] = v_u1;
    U[2] = v_u2;
    U[3] = v_u3;
    let C1: [8]f64 = std.mem.zeroes([8]f64);
    const c1length = fastExpansionSumZeroelim(B[0..], U[0..], C1[0..]);
    const _t7 = twoProduct(acx, bcytail);
    const s1_2 = _t7.a;
    const s0_2 = _t7.b;
    const _t8 = twoProduct(acy, bcxtail);
    const t1_2 = _t8.a;
    const t0_2 = _t8.b;
    const _t9 = twoTwoDiff(s1_2, s0_2, t1_2, t0_2);
    const v_u3_2 = _t9.a;
    const v_u2_2 = _t9.b;
    const v_u1_2 = _t9.c;
    const v_u0_2 = _t9.d;
    let U_2: [4]f64 = undefined;
    U_2[0] = v_u0_2;
    U_2[1] = v_u1_2;
    U_2[2] = v_u2_2;
    U_2[3] = v_u3_2;
    let C2: [12]f64 = std.mem.zeroes([12]f64);
    const c2length = fastExpansionSumZeroelim(C1[0..c1length], U_2[0..], C2[0..]);
    const _t10 = twoProduct(acxtail, bcytail);
    const s1_3 = _t10.a;
    const s0_3 = _t10.b;
    const _t11 = twoProduct(acytail, bcxtail);
    const t1_3 = _t11.a;
    const t0_3 = _t11.b;
    const _t12 = twoTwoDiff(s1_3, s0_3, t1_3, t0_3);
    const v_u3_3 = _t12.a;
    const v_u2_3 = _t12.b;
    const v_u1_3 = _t12.c;
    const v_u0_3 = _t12.d;
    let U_3: [4]f64 = undefined;
    U_3[0] = v_u0_3;
    U_3[1] = v_u1_3;
    U_3[2] = v_u2_3;
    U_3[3] = v_u3_3;
    let D: [16]f64 = std.mem.zeroes([16]f64);
    const dlength = fastExpansionSumZeroelim(C2[0..c2length], U_3[0..], D[0..]);
    return D[dlength - 1];
}

pub fn orient3d(pa: Coord3D, pb: Coord3D, pc: Coord3D, pd: Coord3D): f64 {
    const adx = pa.x - pd.x;
    const bdx = pb.x - pd.x;
    const cdx = pc.x - pd.x;
    const ady = pa.y - pd.y;
    const bdy = pb.y - pd.y;
    const cdy = pc.y - pd.y;
    const adz = pa.z - pd.z;
    const bdz = pb.z - pd.z;
    const cdz = pc.z - pd.z;
    const bdxcdy = bdx * cdy;
    const cdxbdy = cdx * bdy;
    const cdxady = cdx * ady;
    const adxcdy = adx * cdy;
    const adxbdy = adx * bdy;
    const bdxady = bdx * ady;
    const det = adz * (bdxcdy - cdxbdy) + bdz * (cdxady - adxcdy) + cdz * (adxbdy - bdxady);
    const permanent = (absF64(bdxcdy) + absF64(cdxbdy)) * absF64(adz) + (absF64(cdxady) + absF64(adxcdy)) * absF64(bdz) + (absF64(adxbdy) + absF64(bdxady)) * absF64(cdz);
    const errbound = O3DERRBOUND_A * permanent;
    if (det > errbound  or  -det > errbound) {
        return det;
    }
    return orient3dadapt(pa, pb, pc, pd, permanent);
}

fn orient3dadapt(pa: Coord3D, pb: Coord3D, pc: Coord3D, pd: Coord3D, permanent: f64): f64 {
    const adx = pa.x - pd.x;
    const bdx = pb.x - pd.x;
    const cdx = pc.x - pd.x;
    const ady = pa.y - pd.y;
    const bdy = pb.y - pd.y;
    const cdy = pc.y - pd.y;
    const adz = pa.z - pd.z;
    const bdz = pb.z - pd.z;
    const cdz = pc.z - pd.z;
    const _t1 = twoProduct(bdx, cdy);
    const bdxcdy1 = _t1.a;
    const bdxcdy0 = _t1.b;
    const _t2 = twoProduct(cdx, bdy);
    const cdxbdy1 = _t2.a;
    const cdxbdy0 = _t2.b;
    const _t3 = twoTwoDiff(bdxcdy1, bdxcdy0, cdxbdy1, cdxbdy0);
    const bc3 = _t3.a;
    const bc2 = _t3.b;
    const bc1 = _t3.c;
    const bc0 = _t3.d;
    let bc: [4]f64 = undefined;
    bc[0] = bc0;
    bc[1] = bc1;
    bc[2] = bc2;
    bc[3] = bc3;
    let adet: [8]f64 = std.mem.zeroes([8]f64);
    const alen = scaleExpansionZeroelim(bc[0..4], adz, adet[0..]);
    const _t4 = twoProduct(cdx, ady);
    const cdxady1 = _t4.a;
    const cdxady0 = _t4.b;
    const _t5 = twoProduct(adx, cdy);
    const adxcdy1 = _t5.a;
    const adxcdy0 = _t5.b;
    const _t6 = twoTwoDiff(cdxady1, cdxady0, adxcdy1, adxcdy0);
    const ca3 = _t6.a;
    const ca2 = _t6.b;
    const ca1 = _t6.c;
    const ca0 = _t6.d;
    let ca: [4]f64 = undefined;
    ca[0] = ca0;
    ca[1] = ca1;
    ca[2] = ca2;
    ca[3] = ca3;
    let bdet: [8]f64 = std.mem.zeroes([8]f64);
    const blen = scaleExpansionZeroelim(ca[0..4], bdz, bdet[0..]);
    const _t7 = twoProduct(adx, bdy);
    const adxbdy1 = _t7.a;
    const adxbdy0 = _t7.b;
    const _t8 = twoProduct(bdx, ady);
    const bdxady1 = _t8.a;
    const bdxady0 = _t8.b;
    const _t9 = twoTwoDiff(adxbdy1, adxbdy0, bdxady1, bdxady0);
    const ab3 = _t9.a;
    const ab2 = _t9.b;
    const ab1 = _t9.c;
    const ab0 = _t9.d;
    let ab: [4]f64 = undefined;
    ab[0] = ab0;
    ab[1] = ab1;
    ab[2] = ab2;
    ab[3] = ab3;
    let cdet: [8]f64 = std.mem.zeroes([8]f64);
    const clen = scaleExpansionZeroelim(ab[0..4], cdz, cdet[0..]);
    let abdet: [16]f64 = std.mem.zeroes([16]f64);
    const ablen = fastExpansionSumZeroelim(adet[0..alen], bdet[0..blen], abdet[0..]);
    let fin1: [192]f64 = std.mem.zeroes([192]f64);
    const finlength = fastExpansionSumZeroelim(abdet[0..ablen], cdet[0..clen], fin1[0..]);
    let det = estimate(fin1[0..finlength]);
    let errbound = O3DERRBOUND_B * permanent;
    if (det >= errbound  or  -det >= errbound) {
        return det;
    }
    const adxtail = twoDiffTail(pa.x, pd.x, adx);
    const bdxtail = twoDiffTail(pb.x, pd.x, bdx);
    const cdxtail = twoDiffTail(pc.x, pd.x, cdx);
    const adytail = twoDiffTail(pa.y, pd.y, ady);
    const bdytail = twoDiffTail(pb.y, pd.y, bdy);
    const cdytail = twoDiffTail(pc.y, pd.y, cdy);
    const adztail = twoDiffTail(pa.z, pd.z, adz);
    const bdztail = twoDiffTail(pb.z, pd.z, bdz);
    const cdztail = twoDiffTail(pc.z, pd.z, cdz);
    if ((adxtail == 0.0)  and  (bdxtail == 0.0)  and  (cdxtail == 0.0)  and  (adytail == 0.0)  and  (bdytail == 0.0)  and  (cdytail == 0.0)  and  (adztail == 0.0)  and  (bdztail == 0.0)  and  (cdztail == 0.0)) {
        return det;
    }
    errbound = O3DERRBOUND_C * permanent + RESULTERRBOUND * absF64(det);
    det += (adz * ((bdx * cdytail + cdy * bdxtail) - (bdy * cdxtail + cdx * bdytail)) + adztail * (bdx * cdy - bdy * cdx)) + (bdz * ((cdx * adytail + ady * cdxtail) - (cdy * adxtail + adx * cdytail)) + bdztail * (cdx * ady - cdy * adx)) + (cdz * ((adx * bdytail + bdy * adxtail) - (ady * bdxtail + bdx * adytail)) + cdztail * (adx * bdy - ady * bdx));
    if (det >= errbound  or  -det >= errbound) {
        return det;
    }
    let finnow = fin1;
    let finother: [192]f64 = std.mem.zeroes([192]f64);
    let at_b: [4]f64 = std.mem.zeroes([4]f64);
    let at_c: [4]f64 = std.mem.zeroes([4]f64);
    let bt_c: [4]f64 = std.mem.zeroes([4]f64);
    let bt_a: [4]f64 = std.mem.zeroes([4]f64);
    let ct_a: [4]f64 = std.mem.zeroes([4]f64);
    let ct_b: [4]f64 = std.mem.zeroes([4]f64);
    let at_blen: usize = 0;
    let at_clen: usize = 0;
    let bt_clen: usize = 0;
    let bt_alen: usize = 0;
    let ct_alen: usize = 0;
    let ct_blen: usize = 0;
    if (adxtail == 0.0) {
        if (adytail == 0.0) {
            at_b[0] = 0.0;
            at_blen = 1;
            at_c[0] = 0.0;
            at_clen = 1;
        } else {
            const negate = -adytail;
            const _t10 = twoProduct(negate, bdx);
            at_b[1] = _t10.a;
            at_b[0] = _t10.b;
            at_blen = 2;
            const _t11 = twoProduct(adytail, cdx);
            at_c[1] = _t11.a;
            at_c[0] = _t11.b;
            at_clen = 2;
        }
    } else if (adytail == 0.0) {
        const _t12 = twoProduct(adxtail, bdy);
        at_b[1] = _t12.a;
        at_b[0] = _t12.b;
        at_blen = 2;
        const negate_2 = -adxtail;
        const _t13 = twoProduct(negate_2, cdy);
        at_c[1] = _t13.a;
        at_c[0] = _t13.b;
        at_clen = 2;
    } else {
        const _t14 = twoProduct(adxtail, bdy);
        const adxt_bdy1 = _t14.a;
        const adxt_bdy0 = _t14.b;
        const _t15 = twoProduct(adytail, bdx);
        const adyt_bdx1 = _t15.a;
        const adyt_bdx0 = _t15.b;
        const _t16 = twoTwoDiff(adxt_bdy1, adxt_bdy0, adyt_bdx1, adyt_bdx0);
        at_b[3] = _t16.a;
        at_b[2] = _t16.b;
        at_b[1] = _t16.c;
        at_b[0] = _t16.d;
        at_blen = 4;
        const _t17 = twoProduct(adytail, cdx);
        const adyt_cdx1 = _t17.a;
        const adyt_cdx0 = _t17.b;
        const _t18 = twoProduct(adxtail, cdy);
        const adxt_cdy1 = _t18.a;
        const adxt_cdy0 = _t18.b;
        const _t19 = twoTwoDiff(adyt_cdx1, adyt_cdx0, adxt_cdy1, adxt_cdy0);
        at_c[3] = _t19.a;
        at_c[2] = _t19.b;
        at_c[1] = _t19.c;
        at_c[0] = _t19.d;
        at_clen = 4;
    }
    if (bdxtail == 0.0) {
        if (bdytail == 0.0) {
            bt_c[0] = 0.0;
            bt_clen = 1;
            bt_a[0] = 0.0;
            bt_alen = 1;
        } else {
            const negate_3 = -bdytail;
            const _t20 = twoProduct(negate_3, cdx);
            bt_c[1] = _t20.a;
            bt_c[0] = _t20.b;
            bt_clen = 2;
            const _t21 = twoProduct(bdytail, adx);
            bt_a[1] = _t21.a;
            bt_a[0] = _t21.b;
            bt_alen = 2;
        }
    } else if (bdytail == 0.0) {
        const _t22 = twoProduct(bdxtail, cdy);
        bt_c[1] = _t22.a;
        bt_c[0] = _t22.b;
        bt_clen = 2;
        const negate_4 = -bdxtail;
        const _t23 = twoProduct(negate_4, ady);
        bt_a[1] = _t23.a;
        bt_a[0] = _t23.b;
        bt_alen = 2;
    } else {
        const _t24 = twoProduct(bdxtail, cdy);
        const bdxt_cdy1 = _t24.a;
        const bdxt_cdy0 = _t24.b;
        const _t25 = twoProduct(bdytail, cdx);
        const bdyt_cdx1 = _t25.a;
        const bdyt_cdx0 = _t25.b;
        const _t26 = twoTwoDiff(bdxt_cdy1, bdxt_cdy0, bdyt_cdx1, bdyt_cdx0);
        bt_c[3] = _t26.a;
        bt_c[2] = _t26.b;
        bt_c[1] = _t26.c;
        bt_c[0] = _t26.d;
        bt_clen = 4;
        const _t27 = twoProduct(bdytail, adx);
        const bdyt_adx1 = _t27.a;
        const bdyt_adx0 = _t27.b;
        const _t28 = twoProduct(bdxtail, ady);
        const bdxt_ady1 = _t28.a;
        const bdxt_ady0 = _t28.b;
        const _t29 = twoTwoDiff(bdyt_adx1, bdyt_adx0, bdxt_ady1, bdxt_ady0);
        bt_a[3] = _t29.a;
        bt_a[2] = _t29.b;
        bt_a[1] = _t29.c;
        bt_a[0] = _t29.d;
        bt_alen = 4;
    }
    if (cdxtail == 0.0) {
        if (cdytail == 0.0) {
            ct_a[0] = 0.0;
            ct_alen = 1;
            ct_b[0] = 0.0;
            ct_blen = 1;
        } else {
            const negate_5 = -cdytail;
            const _t30 = twoProduct(negate_5, adx);
            ct_a[1] = _t30.a;
            ct_a[0] = _t30.b;
            ct_alen = 2;
            const _t31 = twoProduct(cdytail, bdx);
            ct_b[1] = _t31.a;
            ct_b[0] = _t31.b;
            ct_blen = 2;
        }
    } else if (cdytail == 0.0) {
        const _t32 = twoProduct(cdxtail, ady);
        ct_a[1] = _t32.a;
        ct_a[0] = _t32.b;
        ct_alen = 2;
        const negate_6 = -cdxtail;
        const _t33 = twoProduct(negate_6, bdy);
        ct_b[1] = _t33.a;
        ct_b[0] = _t33.b;
        ct_blen = 2;
    } else {
        const _t34 = twoProduct(cdxtail, ady);
        const cdxt_ady1 = _t34.a;
        const cdxt_ady0 = _t34.b;
        const _t35 = twoProduct(cdytail, adx);
        const cdyt_adx1 = _t35.a;
        const cdyt_adx0 = _t35.b;
        const _t36 = twoTwoDiff(cdxt_ady1, cdxt_ady0, cdyt_adx1, cdyt_adx0);
        ct_a[3] = _t36.a;
        ct_a[2] = _t36.b;
        ct_a[1] = _t36.c;
        ct_a[0] = _t36.d;
        ct_alen = 4;
        const _t37 = twoProduct(cdytail, bdx);
        const cdyt_bdx1 = _t37.a;
        const cdyt_bdx0 = _t37.b;
        const _t38 = twoProduct(cdxtail, bdy);
        const cdxt_bdy1 = _t38.a;
        const cdxt_bdy0 = _t38.b;
        const _t39 = twoTwoDiff(cdyt_bdx1, cdyt_bdx0, cdxt_bdy1, cdxt_bdy0);
        ct_b[3] = _t39.a;
        ct_b[2] = _t39.b;
        ct_b[1] = _t39.c;
        ct_b[0] = _t39.d;
        ct_blen = 4;
    }
    let bct: [8]f64 = std.mem.zeroes([8]f64);
    let cat: [8]f64 = std.mem.zeroes([8]f64);
    let abt: [8]f64 = std.mem.zeroes([8]f64);
    let u: [4]f64 = std.mem.zeroes([4]f64);
    let v: [12]f64 = std.mem.zeroes([12]f64);
    let w: [16]f64 = std.mem.zeroes([16]f64);
    let vlength: usize = 0;
    let wlength: usize = 0;
    const bctlen = fastExpansionSumZeroelim(bt_c[0..bt_clen], ct_b[0..ct_blen], bct[0..]);
    wlength = scaleExpansionZeroelim(bct[0..bctlen], adz, w[0..]);
    let finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength], w[0..wlength], finother[0..]);
    const _sw40 = finnow;
    finnow = finother;
    finother = _sw40;
    const catlen = fastExpansionSumZeroelim(ct_a[0..ct_alen], at_c[0..at_clen], cat[0..]);
    wlength = scaleExpansionZeroelim(cat[0..catlen], bdz, w[0..]);
    finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], w[0..wlength], finother[0..]);
    const _sw41 = finnow;
    finnow = finother;
    finother = _sw41;
    const abtlen = fastExpansionSumZeroelim(at_b[0..at_blen], bt_a[0..bt_alen], abt[0..]);
    wlength = scaleExpansionZeroelim(abt[0..abtlen], cdz, w[0..]);
    finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], w[0..wlength], finother[0..]);
    const _sw42 = finnow;
    finnow = finother;
    finother = _sw42;
    if (adztail != 0.0) {
        vlength = scaleExpansionZeroelim(bc[0..4], adztail, v[0..]);
        finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], v[0..vlength], finother[0..]);
        const _sw43 = finnow;
        finnow = finother;
        finother = _sw43;
    }
    if (bdztail != 0.0) {
        vlength = scaleExpansionZeroelim(ca[0..4], bdztail, v[0..]);
        finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], v[0..vlength], finother[0..]);
        const _sw44 = finnow;
        finnow = finother;
        finother = _sw44;
    }
    if (cdztail != 0.0) {
        vlength = scaleExpansionZeroelim(ab[0..4], cdztail, v[0..]);
        finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], v[0..vlength], finother[0..]);
        const _sw45 = finnow;
        finnow = finother;
        finother = _sw45;
    }
    if (adxtail != 0.0) {
        if (bdytail != 0.0) {
            const _t46 = twoProduct(adxtail, bdytail);
            const adxt_bdyt1 = _t46.a;
            const adxt_bdyt0 = _t46.b;
            const _t47 = twoOneProduct(adxt_bdyt1, adxt_bdyt0, cdz);
            u[3] = _t47.a;
            u[2] = _t47.b;
            u[1] = _t47.c;
            u[0] = _t47.d;
            finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
            const _sw48 = finnow;
            finnow = finother;
            finother = _sw48;
            if (cdztail != 0.0) {
                const _t49 = twoOneProduct(adxt_bdyt1, adxt_bdyt0, cdztail);
                u[3] = _t49.a;
                u[2] = _t49.b;
                u[1] = _t49.c;
                u[0] = _t49.d;
                finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
                const _sw50 = finnow;
                finnow = finother;
                finother = _sw50;
            }
        }
        if (cdytail != 0.0) {
            const negate_7 = -adxtail;
            const _t51 = twoProduct(negate_7, cdytail);
            const adxt_cdyt1 = _t51.a;
            const adxt_cdyt0 = _t51.b;
            const _t52 = twoOneProduct(adxt_cdyt1, adxt_cdyt0, bdz);
            u[3] = _t52.a;
            u[2] = _t52.b;
            u[1] = _t52.c;
            u[0] = _t52.d;
            finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
            const _sw53 = finnow;
            finnow = finother;
            finother = _sw53;
            if (bdztail != 0.0) {
                const _t54 = twoOneProduct(adxt_cdyt1, adxt_cdyt0, bdztail);
                u[3] = _t54.a;
                u[2] = _t54.b;
                u[1] = _t54.c;
                u[0] = _t54.d;
                finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
                const _sw55 = finnow;
                finnow = finother;
                finother = _sw55;
            }
        }
    }
    if (bdxtail != 0.0) {
        if (cdytail != 0.0) {
            const _t56 = twoProduct(bdxtail, cdytail);
            const bdxt_cdyt1 = _t56.a;
            const bdxt_cdyt0 = _t56.b;
            const _t57 = twoOneProduct(bdxt_cdyt1, bdxt_cdyt0, adz);
            u[3] = _t57.a;
            u[2] = _t57.b;
            u[1] = _t57.c;
            u[0] = _t57.d;
            finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
            const _sw58 = finnow;
            finnow = finother;
            finother = _sw58;
            if (adztail != 0.0) {
                const _t59 = twoOneProduct(bdxt_cdyt1, bdxt_cdyt0, adztail);
                u[3] = _t59.a;
                u[2] = _t59.b;
                u[1] = _t59.c;
                u[0] = _t59.d;
                finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
                const _sw60 = finnow;
                finnow = finother;
                finother = _sw60;
            }
        }
        if (adytail != 0.0) {
            const negate_8 = -bdxtail;
            const _t61 = twoProduct(negate_8, adytail);
            const bdxt_adyt1 = _t61.a;
            const bdxt_adyt0 = _t61.b;
            const _t62 = twoOneProduct(bdxt_adyt1, bdxt_adyt0, cdz);
            u[3] = _t62.a;
            u[2] = _t62.b;
            u[1] = _t62.c;
            u[0] = _t62.d;
            finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
            const _sw63 = finnow;
            finnow = finother;
            finother = _sw63;
            if (cdztail != 0.0) {
                const _t64 = twoOneProduct(bdxt_adyt1, bdxt_adyt0, cdztail);
                u[3] = _t64.a;
                u[2] = _t64.b;
                u[1] = _t64.c;
                u[0] = _t64.d;
                finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
                const _sw65 = finnow;
                finnow = finother;
                finother = _sw65;
            }
        }
    }
    if (cdxtail != 0.0) {
        if (adytail != 0.0) {
            const _t66 = twoProduct(cdxtail, adytail);
            const cdxt_adyt1 = _t66.a;
            const cdxt_adyt0 = _t66.b;
            const _t67 = twoOneProduct(cdxt_adyt1, cdxt_adyt0, bdz);
            u[3] = _t67.a;
            u[2] = _t67.b;
            u[1] = _t67.c;
            u[0] = _t67.d;
            finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
            const _sw68 = finnow;
            finnow = finother;
            finother = _sw68;
            if (bdztail != 0.0) {
                const _t69 = twoOneProduct(cdxt_adyt1, cdxt_adyt0, bdztail);
                u[3] = _t69.a;
                u[2] = _t69.b;
                u[1] = _t69.c;
                u[0] = _t69.d;
                finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
                const _sw70 = finnow;
                finnow = finother;
                finother = _sw70;
            }
        }
        if (bdytail != 0.0) {
            const negate_9 = -cdxtail;
            const _t71 = twoProduct(negate_9, bdytail);
            const cdxt_bdyt1 = _t71.a;
            const cdxt_bdyt0 = _t71.b;
            const _t72 = twoOneProduct(cdxt_bdyt1, cdxt_bdyt0, adz);
            u[3] = _t72.a;
            u[2] = _t72.b;
            u[1] = _t72.c;
            u[0] = _t72.d;
            finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
            const _sw73 = finnow;
            finnow = finother;
            finother = _sw73;
            if (adztail != 0.0) {
                const _t74 = twoOneProduct(cdxt_bdyt1, cdxt_bdyt0, adztail);
                u[3] = _t74.a;
                u[2] = _t74.b;
                u[1] = _t74.c;
                u[0] = _t74.d;
                finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], u[0..4], finother[0..]);
                const _sw75 = finnow;
                finnow = finother;
                finother = _sw75;
            }
        }
    }
    if (adztail != 0.0) {
        wlength = scaleExpansionZeroelim(bct[0..bctlen], adztail, w[0..]);
        finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], w[0..wlength], finother[0..]);
        const _sw76 = finnow;
        finnow = finother;
        finother = _sw76;
    }
    if (bdztail != 0.0) {
        wlength = scaleExpansionZeroelim(cat[0..catlen], bdztail, w[0..]);
        finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], w[0..wlength], finother[0..]);
        const _sw77 = finnow;
        finnow = finother;
        finother = _sw77;
    }
    if (cdztail != 0.0) {
        wlength = scaleExpansionZeroelim(abt[0..abtlen], cdztail, w[0..]);
        finlength_2 = fastExpansionSumZeroelim(finnow[0..finlength_2], w[0..wlength], finother[0..]);
        const _sw78 = finnow;
        finnow = finother;
        finother = _sw78;
    }
    return finnow[finlength_2 - 1];
}

// Pure CP port of robust::incircle (crates.io/robust@1.2.0)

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

pub fn incircle(pa: Coord, pb: Coord, pc: Coord, pd: Coord): f64 {
    const adx = pa.x - pd.x;
    const bdx = pb.x - pd.x;
    const cdx = pc.x - pd.x;
    const ady = pa.y - pd.y;
    const bdy = pb.y - pd.y;
    const cdy = pc.y - pd.y;
    const bdxcdy = bdx * cdy;
    const cdxbdy = cdx * bdy;
    const alift = adx * adx + ady * ady;
    const cdxady = cdx * ady;
    const adxcdy = adx * cdy;
    const blift = bdx * bdx + bdy * bdy;
    const adxbdy = adx * bdy;
    const bdxady = bdx * ady;
    const clift = cdx * cdx + cdy * cdy;
    const det = alift * (bdxcdy - cdxbdy) + blift * (cdxady - adxcdy) + clift * (adxbdy - bdxady);
    const permanent = (absF64(bdxcdy) + absF64(cdxbdy)) * alift + (absF64(cdxady) + absF64(adxcdy)) * blift + (absF64(adxbdy) + absF64(bdxady)) * clift;
    const errbound = ICCERRBOUND_A * permanent;
    if (det > errbound  or  -det > errbound) {
        return det;
    }
    return incircleadapt(pa, pb, pc, pd, permanent);
}

fn incircleadapt(pa: Coord, pb: Coord, pc: Coord, pd: Coord, permanent: f64): f64 {
    let temp8: [8]f64 = std.mem.zeroes([8]f64);
    let temp16a: [16]f64 = std.mem.zeroes([16]f64);
    let temp16b: [16]f64 = std.mem.zeroes([16]f64);
    let temp16c: [16]f64 = std.mem.zeroes([16]f64);
    let temp32a: [32]f64 = std.mem.zeroes([32]f64);
    let temp32b: [32]f64 = std.mem.zeroes([32]f64);
    let temp48: [48]f64 = std.mem.zeroes([48]f64);
    let temp64: [64]f64 = std.mem.zeroes([64]f64);
    const adx = pa.x - pd.x;
    const bdx = pb.x - pd.x;
    const cdx = pc.x - pd.x;
    const ady = pa.y - pd.y;
    const bdy = pb.y - pd.y;
    const cdy = pc.y - pd.y;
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
    let axbc: [8]f64 = std.mem.zeroes([8]f64);
    const axbclen = scaleExpansionZeroelim(bc[0..], adx, axbc[0..]);
    let axxbc: [16]f64 = std.mem.zeroes([16]f64);
    const axxbclen = scaleExpansionZeroelim(axbc[0..axbclen], adx, axxbc[0..]);
    let aybc: [8]f64 = std.mem.zeroes([8]f64);
    const aybclen = scaleExpansionZeroelim(bc[0..], ady, aybc[0..]);
    let ayybc: [16]f64 = std.mem.zeroes([16]f64);
    const ayybclen = scaleExpansionZeroelim(aybc[0..aybclen], ady, ayybc[0..]);
    let adet: [32]f64 = std.mem.zeroes([32]f64);
    const alen = fastExpansionSumZeroelim(axxbc[0..][0..axxbclen], ayybc[0..][0..ayybclen], adet[0..]);
    const _t4 = twoProduct(cdx, ady);
    const cdxady1 = _t4.a;
    const cdxady0 = _t4.b;
    const _t5 = twoProduct(adx, cdy);
    const adxcdy1 = _t5.a;
    const adxcdy0 = _t5.b;
    const _t6 = twoTwoDiff(cdxady1, cdxady0, adxcdy1, adxcdy0);
    const c3 = _t6.a;
    const c2 = _t6.b;
    const c1 = _t6.c;
    const c0 = _t6.d;
    let ca: [4]f64 = undefined;
    ca[0] = c0;
    ca[1] = c1;
    ca[2] = c2;
    ca[3] = c3;
    let bxca: [8]f64 = std.mem.zeroes([8]f64);
    const bxcalen = scaleExpansionZeroelim(ca[0..], bdx, bxca[0..]);
    let bxxca: [16]f64 = std.mem.zeroes([16]f64);
    const bxxcalen = scaleExpansionZeroelim(bxca[0..bxcalen], bdx, bxxca[0..]);
    let byca: [8]f64 = std.mem.zeroes([8]f64);
    const bycalen = scaleExpansionZeroelim(ca[0..], bdy, byca[0..]);
    let byyca: [16]f64 = std.mem.zeroes([16]f64);
    const byycalen = scaleExpansionZeroelim(byca[0..bycalen], bdy, byyca[0..]);
    let bdet: [32]f64 = std.mem.zeroes([32]f64);
    const blen = fastExpansionSumZeroelim(bxxca[0..bxxcalen], byyca[0..][0..byycalen], bdet[0..]);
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
    let cxab: [8]f64 = std.mem.zeroes([8]f64);
    const cxablen = scaleExpansionZeroelim(ab[0..], cdx, cxab[0..]);
    let cxxab: [16]f64 = std.mem.zeroes([16]f64);
    const cxxablen = scaleExpansionZeroelim(cxab[0..cxablen], cdx, cxxab[0..]);
    let cyab: [8]f64 = std.mem.zeroes([8]f64);
    const cyablen = scaleExpansionZeroelim(ab[0..], cdy, cyab[0..]);
    let cyyab: [16]f64 = std.mem.zeroes([16]f64);
    const cyyablen = scaleExpansionZeroelim(cyab[0..cyablen], cdy, cyyab[0..]);
    let cdet: [32]f64 = std.mem.zeroes([32]f64);
    const clen = fastExpansionSumZeroelim(cxxab[0..cxxablen], cyyab[0..cyyablen], cdet[0..]);
    let abdet: [64]f64 = std.mem.zeroes([64]f64);
    const ablen = fastExpansionSumZeroelim(adet[0..alen], bdet[0..blen], abdet[0..]);
    let fin1: [1152]f64 = std.mem.zeroes([1152]f64);
    let finlength = fastExpansionSumZeroelim(abdet[0..ablen], cdet[0..clen], fin1[0..]);
    let det = estimate(fin1[0..finlength]);
    const errbound = ICCERRBOUND_B * permanent;
    if (det >= errbound  or  -det >= errbound) {
        return det;
    }
    const adxtail = twoDiffTail(pa.x, pd.x, adx);
    const adytail = twoDiffTail(pa.y, pd.y, ady);
    const bdxtail = twoDiffTail(pb.x, pd.x, bdx);
    const bdytail = twoDiffTail(pb.y, pd.y, bdy);
    const cdxtail = twoDiffTail(pc.x, pd.x, cdx);
    const cdytail = twoDiffTail(pc.y, pd.y, cdy);
    if (adxtail == 0.0  and  bdxtail == 0.0  and  cdxtail == 0.0  and  adytail == 0.0  and  bdytail == 0.0  and  cdytail == 0.0) {
        return det;
    }
    const errbound_2 = ICCERRBOUND_C * permanent + RESULTERRBOUND * absF64(det);
    det += ((adx * adx + ady * ady) * ((bdx * cdytail + cdy * bdxtail) - (bdy * cdxtail + cdx * bdytail)) + 2.0 * (adx * adxtail + ady * adytail) * (bdx * cdy - bdy * cdx)) + ((bdx * bdx + bdy * bdy) * ((cdx * adytail + ady * cdxtail) - (cdy * adxtail + adx * cdytail)) + 2.0 * (bdx * bdxtail + bdy * bdytail) * (cdx * ady - cdy * adx)) + ((cdx * cdx + cdy * cdy) * ((adx * bdytail + bdy * adxtail) - (ady * bdxtail + bdx * adytail)) + 2.0 * (cdx * cdxtail + cdy * cdytail) * (adx * bdy - ady * bdx));
    if (det >= errbound_2  or  -det >= errbound_2) {
        return det;
    }
    let fin2: [1152]f64 = std.mem.zeroes([1152]f64);
    let aa: [4]f64 = std.mem.zeroes([4]f64);
    if (bdxtail != 0.0  or  bdytail != 0.0  or  cdxtail != 0.0  or  cdytail != 0.0) {
        const _t10 = square(adx);
        const adxadx1 = _t10.a;
        const adxadx0 = _t10.b;
        const _t11 = square(ady);
        const adyady1 = _t11.a;
        const adyady0 = _t11.b;
        const _t12 = twoTwoSum(adxadx1, adxadx0, adyady1, adyady0);
        const aa3 = _t12.a;
        const aa2 = _t12.b;
        const aa1 = _t12.c;
        const aa0 = _t12.d;
        aa[0] = aa0;
        aa[1] = aa1;
        aa[2] = aa2;
        aa[3] = aa3;
    }
    let bb: [4]f64 = std.mem.zeroes([4]f64);
    if (cdxtail != 0.0  or  cdytail != 0.0  or  adxtail != 0.0  or  adytail != 0.0) {
        const _t13 = square(bdx);
        const bdxbdx1 = _t13.a;
        const bdxbdx0 = _t13.b;
        const _t14 = square(bdy);
        const bdybdy1 = _t14.a;
        const bdybdy0 = _t14.b;
        const _t15 = twoTwoSum(bdxbdx1, bdxbdx0, bdybdy1, bdybdy0);
        const bb3 = _t15.a;
        const bb2 = _t15.b;
        const bb1 = _t15.c;
        const bb0 = _t15.d;
        bb[0] = bb0;
        bb[1] = bb1;
        bb[2] = bb2;
        bb[3] = bb3;
    }
    let cc: [4]f64 = std.mem.zeroes([4]f64);
    if (adxtail != 0.0  or  adytail != 0.0  or  bdxtail != 0.0  or  bdytail != 0.0) {
        const _t16 = square(cdx);
        const cdxcdx1 = _t16.a;
        const cdxcdx0 = _t16.b;
        const _t17 = square(cdy);
        const cdycdy1 = _t17.a;
        const cdycdy0 = _t17.b;
        const _t18 = twoTwoSum(cdxcdx1, cdxcdx0, cdycdy1, cdycdy0);
        const cc3 = _t18.a;
        const cc2 = _t18.b;
        const cc1 = _t18.c;
        const cc0 = _t18.d;
        cc[0] = cc0;
        cc[1] = cc1;
        cc[2] = cc2;
        cc[3] = cc3;
    }
    let axtbclen: usize = 9;
    let axtbc: [8]f64 = std.mem.zeroes([8]f64);
    if (adxtail != 0.0) {
        axtbclen = scaleExpansionZeroelim(bc[0..], adxtail, axtbc[0..]);
        let temp16a_2: [16]f64 = std.mem.zeroes([16]f64);
        const temp16alen = scaleExpansionZeroelim(axtbc[0..axtbclen], 2.0 * adx, temp16a_2[0..]);
        let axtcc: [8]f64 = std.mem.zeroes([8]f64);
        const axtcclen = scaleExpansionZeroelim(cc[0..], adxtail, axtcc[0..]);
        let temp16b_2: [16]f64 = std.mem.zeroes([16]f64);
        const temp16blen = scaleExpansionZeroelim(axtcc[0..axtcclen], bdy, temp16b_2[0..]);
        let axtbb: [8]f64 = std.mem.zeroes([8]f64);
        const axtbblen = scaleExpansionZeroelim(bb[0..], adxtail, axtbb[0..]);
        let temp16c_2: [16]f64 = std.mem.zeroes([16]f64);
        const temp16clen = scaleExpansionZeroelim(axtbb[0..axtbblen], -cdy, temp16c_2[0..]);
        let temp32a_2: [32]f64 = std.mem.zeroes([32]f64);
        const temp32alen = fastExpansionSumZeroelim( temp16a_2[0..temp16alen], temp16b_2[0..temp16blen], temp32a_2[0..], );
        let temp48_2: [48]f64 = std.mem.zeroes([48]f64);
        const temp48len = fastExpansionSumZeroelim( temp16c_2[0..temp16clen], temp32a_2[0..temp32alen], temp48_2[0..], );
        finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48_2[0..temp48len], fin2[0..]);
        const _sw19 = fin1;
        fin1 = fin2;
        fin2 = _sw19;
    }
    let aytbclen: usize = 9;
    let aytbc: [8]f64 = std.mem.zeroes([8]f64);
    if (adytail != 0.0) {
        aytbclen = scaleExpansionZeroelim(bc[0..], adytail, aytbc[0..]);
        const temp16alen_2 = scaleExpansionZeroelim(aytbc[0..aytbclen], 2.0 * ady, temp16a[0..]);
        let aytbb: [8]f64 = std.mem.zeroes([8]f64);
        const aytbblen = scaleExpansionZeroelim(bb[0..], adytail, aytbb[0..]);
        const temp16blen_2 = scaleExpansionZeroelim(aytbb[0..aytbblen], cdx, temp16b[0..]);
        let aytcc: [8]f64 = std.mem.zeroes([8]f64);
        const aytcclen = scaleExpansionZeroelim(cc[0..], adytail, aytcc[0..]);
        const temp16clen_2 = scaleExpansionZeroelim(aytcc[0..aytcclen], -bdx, temp16c[0..]);
        const temp32alen_2 = fastExpansionSumZeroelim( temp16a[0..temp16alen_2], temp16b[0..temp16blen_2], temp32a[0..], );
        const temp48len_2 = fastExpansionSumZeroelim( temp16c[0..temp16clen_2], temp32a[0..temp32alen_2], temp48[0..], );
        finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_2], fin2[0..]);
        const _sw20 = fin1;
        fin1 = fin2;
        fin2 = _sw20;
    }
    let bxtcalen: usize = 9;
    let bxtca: [8]f64 = std.mem.zeroes([8]f64);
    if (bdxtail != 0.0) {
        bxtcalen = scaleExpansionZeroelim(ca[0..], bdxtail, bxtca[0..]);
        const temp16alen_3 = scaleExpansionZeroelim(bxtca[0..bxtcalen], 2.0 * bdx, temp16a[0..]);
        let bxtaa: [8]f64 = std.mem.zeroes([8]f64);
        const bxtaalen = scaleExpansionZeroelim(aa[0..], bdxtail, bxtaa[0..]);
        const temp16blen_3 = scaleExpansionZeroelim(bxtaa[0..bxtaalen], cdy, temp16b[0..]);
        let bxtcc: [8]f64 = std.mem.zeroes([8]f64);
        const bxtcclen = scaleExpansionZeroelim(cc[0..], bdxtail, bxtcc[0..]);
        const temp16clen_3 = scaleExpansionZeroelim(bxtcc[0..bxtcclen], -ady, temp16c[0..]);
        const temp32alen_3 = fastExpansionSumZeroelim( temp16a[0..temp16alen_3], temp16b[0..temp16blen_3], temp32a[0..], );
        const temp48len_3 = fastExpansionSumZeroelim( temp16c[0..temp16clen_3], temp32a[0..temp32alen_3], temp48[0..], );
        finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_3], fin2[0..]);
        const _sw21 = fin1;
        fin1 = fin2;
        fin2 = _sw21;
    }
    let bytcalen: usize = 9;
    let bytca: [8]f64 = std.mem.zeroes([8]f64);
    if (bdytail != 0.0) {
        bytcalen = scaleExpansionZeroelim(ca[0..], bdytail, bytca[0..]);
        const temp16alen_4 = scaleExpansionZeroelim(bytca[0..bytcalen], 2.0 * bdy, temp16a[0..]);
        let bytcc: [8]f64 = std.mem.zeroes([8]f64);
        const bytcclen = scaleExpansionZeroelim(cc[0..], bdytail, bytcc[0..]);
        const temp16blen_4 = scaleExpansionZeroelim(bytcc[0..bytcclen], adx, temp16b[0..]);
        let bytaa: [8]f64 = std.mem.zeroes([8]f64);
        const bytaalen = scaleExpansionZeroelim(aa[0..], bdytail, bytaa[0..]);
        const temp16clen_4 = scaleExpansionZeroelim(bytaa[0..bytaalen], -cdx, temp16c[0..]);
        const temp32alen_4 = fastExpansionSumZeroelim( temp16a[0..temp16alen_4], temp16b[0..temp16blen_4], temp32a[0..], );
        const temp48len_4 = fastExpansionSumZeroelim( temp16c[0..temp16clen_4], temp32a[0..temp32alen_4], temp48[0..], );
        finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_4], fin2[0..]);
        const _sw22 = fin1;
        fin1 = fin2;
        fin2 = _sw22;
    }
    let cxtab: [8]f64 = std.mem.zeroes([8]f64);
    let cxtablen: usize = 9;
    if (cdxtail != 0.0) {
        cxtablen = scaleExpansionZeroelim(ab[0..], cdxtail, cxtab[0..]);
        const temp16alen_5 = scaleExpansionZeroelim(cxtab[0..cxtablen], 2.0 * cdx, temp16a[0..]);
        let cxtbb: [8]f64 = std.mem.zeroes([8]f64);
        const cxtbblen = scaleExpansionZeroelim(bb[0..], cdxtail, cxtbb[0..]);
        const temp16blen_5 = scaleExpansionZeroelim(cxtbb[0..cxtbblen], ady, temp16b[0..]);
        let cxtaa: [8]f64 = std.mem.zeroes([8]f64);
        const cxtaalen = scaleExpansionZeroelim(aa[0..], cdxtail, cxtaa[0..]);
        const temp16clen_5 = scaleExpansionZeroelim(cxtaa[0..cxtaalen], -bdy, temp16c[0..]);
        const temp32alen_5 = fastExpansionSumZeroelim( temp16a[0..temp16alen_5], temp16b[0..temp16blen_5], temp32a[0..], );
        const temp48len_5 = fastExpansionSumZeroelim( temp16c[0..temp16clen_5], temp32a[0..temp32alen_5], temp48[0..], );
        finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_5], fin2[0..]);
        const _sw23 = fin1;
        fin1 = fin2;
        fin2 = _sw23;
    }
    let cytab: [8]f64 = std.mem.zeroes([8]f64);
    let cytablen: usize = 9;
    if (cdytail != 0.0) {
        cytablen = scaleExpansionZeroelim(ab[0..], cdytail, cytab[0..]);
        const temp16alen_6 = scaleExpansionZeroelim(cytab[0..cytablen], 2.0 * cdy, temp16a[0..]);
        let cytaa: [8]f64 = std.mem.zeroes([8]f64);
        const cytaalen = scaleExpansionZeroelim(aa[0..], cdytail, cytaa[0..]);
        const temp16blen_6 = scaleExpansionZeroelim(cytaa[0..cytaalen], bdx, temp16b[0..]);
        let cytbb: [8]f64 = std.mem.zeroes([8]f64);
        const cytbblen = scaleExpansionZeroelim(bb[0..], cdytail, cytbb[0..]);
        const temp16clen_6 = scaleExpansionZeroelim(cytbb[0..cytbblen], -adx, temp16c[0..]);
        const temp32alen_6 = fastExpansionSumZeroelim( temp16a[0..temp16alen_6], temp16b[0..temp16blen_6], temp32a[0..], );
        const temp48len_6 = fastExpansionSumZeroelim( temp16c[0..temp16clen_6], temp32a[0..temp32alen_6], temp48[0..], );
        finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_6], fin2[0..]);
        const _sw24 = fin1;
        fin1 = fin2;
        fin2 = _sw24;
    }
    if (adxtail != 0.0  or  adytail != 0.0) {
        let bctt: [4]f64 = std.mem.zeroes([4]f64);
        let bct: [8]f64 = std.mem.zeroes([8]f64);
        let bcttlen: usize = 0;
        let bctlen: usize = 0;
        if (bdxtail != 0.0  or  bdytail != 0.0  or  cdxtail != 0.0  or  cdytail != 0.0) {
            const _t25 = twoProduct(bdxtail, cdy);
            const ti1 = _t25.a;
            const ti0 = _t25.b;
            const _t26 = twoProduct(bdx, cdytail);
            const tj1 = _t26.a;
            const tj0 = _t26.b;
            const _t27 = twoTwoSum(ti1, ti0, tj1, tj0);
            const v_u3 = _t27.a;
            const v_u2 = _t27.b;
            const v_u1 = _t27.c;
            const v_u0 = _t27.d;
            let u: [4]f64 = undefined;
            u[0] = v_u0;
            u[1] = v_u1;
            u[2] = v_u2;
            u[3] = v_u3;
            const negate = -bdy;
            const _t28 = twoProduct(cdxtail, negate);
            const ti1_2 = _t28.a;
            const ti0_2 = _t28.b;
            const negate_2 = -bdytail;
            const _t29 = twoProduct(cdx, negate_2);
            const tj1_2 = _t29.a;
            const tj0_2 = _t29.b;
            const _t30 = twoTwoSum(ti1_2, ti0_2, tj1_2, tj0_2);
            const v3 = _t30.a;
            const v2 = _t30.b;
            const v1 = _t30.c;
            const v0 = _t30.d;
            let v: [4]f64 = undefined;
            v[0] = v0;
            v[1] = v1;
            v[2] = v2;
            v[3] = v3;
            bctlen = fastExpansionSumZeroelim(u[0..], v[0..], bct[0..]);
            const _t31 = twoProduct(bdxtail, cdytail);
            const ti1_3 = _t31.a;
            const ti0_3 = _t31.b;
            const _t32 = twoProduct(cdxtail, bdytail);
            const tj1_3 = _t32.a;
            const tj0_3 = _t32.b;
            const _t33 = twoTwoDiff(ti1_3, ti0_3, tj1_3, tj0_3);
            const bctt3 = _t33.a;
            const bctt2 = _t33.b;
            const bctt1 = _t33.c;
            const bctt0 = _t33.d;
            bctt[0] = bctt0;
            bctt[1] = bctt1;
            bctt[2] = bctt2;
            bctt[3] = bctt3;
            bcttlen = 4;
        } else {
            bct[0] = 0.0;
            bctlen = 1;
            bctt[0] = 0.0;
            bcttlen = 1;
        }
        if (adxtail != 0.0) {
            const temp16alen_7 = scaleExpansionZeroelim(axtbc[0..axtbclen], adxtail, temp16a[0..]);
            let axtbct: [16]f64 = std.mem.zeroes([16]f64);
            const axtbctlen = scaleExpansionZeroelim(bct[0..bctlen], adxtail, axtbct[0..]);
            const temp32alen_7 = scaleExpansionZeroelim(axtbct[0..axtbctlen], 2.0 * adx, temp32a[0..]);
            const temp48len_7 = fastExpansionSumZeroelim( temp16a[0..temp16alen_7], temp32a[0..temp32alen_7], temp48[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_7], fin2[0..]);
            const _sw34 = fin1;
            fin1 = fin2;
            fin2 = _sw34;
            if (bdytail != 0.0) {
                const temp8len = scaleExpansionZeroelim(cc[0..], adxtail, temp8[0..]);
                const temp16alen_8 = scaleExpansionZeroelim(temp8[0..temp8len], bdytail, temp16a[0..]);
                finlength = fastExpansionSumZeroelim( fin1[0..finlength], temp16a[0..temp16alen_8], fin2[0..], );
                const _sw35 = fin1;
                fin1 = fin2;
                fin2 = _sw35;
            }
            if (cdytail != 0.0) {
                const temp8len_2 = scaleExpansionZeroelim(bb[0..], -adxtail, temp8[0..]);
                const temp16alen_9 = scaleExpansionZeroelim(temp8[0..temp8len_2], cdytail, temp16a[0..]);
                finlength = fastExpansionSumZeroelim( fin1[0..finlength], temp16a[0..temp16alen_9], fin2[0..], );
                const _sw36 = fin1;
                fin1 = fin2;
                fin2 = _sw36;
            }
            const temp32alen_8 = scaleExpansionZeroelim(axtbct[0..axtbctlen], adxtail, temp32a[0..]);
            let axtbctt: [8]f64 = std.mem.zeroes([8]f64);
            const axtbcttlen = scaleExpansionZeroelim(bctt[0..bcttlen], adxtail, axtbctt[0..]);
            const temp16alen_10 = scaleExpansionZeroelim(axtbctt[0..axtbcttlen], 2.0 * adx, temp16a[0..]);
            const temp16blen_7 = scaleExpansionZeroelim(axtbctt[0..axtbcttlen], adxtail, temp16b[0..]);
            const temp32blen = fastExpansionSumZeroelim( temp16a[0..temp16alen_10], temp16b[0..temp16blen_7], temp32b[0..], );
            const temp64len = fastExpansionSumZeroelim( temp32a[0..temp32alen_8], temp32b[0..temp32blen], temp64[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp64[0..temp64len], fin2[0..]);
            const _sw37 = fin1;
            fin1 = fin2;
            fin2 = _sw37;
        }
        if (adytail != 0.0) {
            const temp16alen_11 = scaleExpansionZeroelim(aytbc[0..aytbclen], adytail, temp16a[0..]);
            let aytbct: [16]f64 = std.mem.zeroes([16]f64);
            const aytbctlen = scaleExpansionZeroelim(bct[0..bctlen], adytail, aytbct[0..]);
            const temp32alen_9 = scaleExpansionZeroelim(aytbct[0..aytbctlen], 2.0 * ady, temp32a[0..]);
            const temp48len_8 = fastExpansionSumZeroelim( temp16a[0..temp16alen_11], temp32a[0..temp32alen_9], temp48[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_8], fin2[0..]);
            const _sw38 = fin1;
            fin1 = fin2;
            fin2 = _sw38;
            const temp32alen_10 = scaleExpansionZeroelim(aytbct[0..aytbctlen], adytail, temp32a[0..]);
            let aytbctt: [8]f64 = std.mem.zeroes([8]f64);
            const aytbcttlen = scaleExpansionZeroelim(bctt[0..bcttlen], adytail, aytbctt[0..]);
            const temp16alen_12 = scaleExpansionZeroelim(aytbctt[0..aytbcttlen], 2.0 * ady, temp16a[0..]);
            const temp16blen_8 = scaleExpansionZeroelim(aytbctt[0..aytbcttlen], adytail, temp16b[0..]);
            const temp32blen_2 = fastExpansionSumZeroelim( temp16a[0..temp16alen_12], temp16b[0..temp16blen_8], temp32b[0..], );
            const temp64len_2 = fastExpansionSumZeroelim( temp32a[0..temp32alen_10], temp32b[0..temp32blen_2], temp64[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp64[0..temp64len_2], fin2[0..]);
            const _sw39 = fin1;
            fin1 = fin2;
            fin2 = _sw39;
        }
    }
    if (bdxtail != 0.0  or  bdytail != 0.0) {
        let catt: [4]f64 = std.mem.zeroes([4]f64);
        let cat: [8]f64 = std.mem.zeroes([8]f64);
        let cattlen: usize = 0;
        let catlen: usize = 0;
        if (cdxtail != 0.0  or  cdytail != 0.0  or  adxtail != 0.0  or  adytail != 0.0) {
            const _t40 = twoProduct(cdxtail, ady);
            const ti1_4 = _t40.a;
            const ti0_4 = _t40.b;
            const _t41 = twoProduct(cdx, adytail);
            const tj1_4 = _t41.a;
            const tj0_4 = _t41.b;
            const _t42 = twoTwoSum(ti1_4, ti0_4, tj1_4, tj0_4);
            const v_u3_2 = _t42.a;
            const v_u2_2 = _t42.b;
            const v_u1_2 = _t42.c;
            const v_u0_2 = _t42.d;
            let u_2: [4]f64 = undefined;
            u_2[0] = v_u0_2;
            u_2[1] = v_u1_2;
            u_2[2] = v_u2_2;
            u_2[3] = v_u3_2;
            const negate_3 = -cdy;
            const _t43 = twoProduct(adxtail, negate_3);
            const ti1_5 = _t43.a;
            const ti0_5 = _t43.b;
            const negate_4 = -cdytail;
            const _t44 = twoProduct(adx, negate_4);
            const tj1_5 = _t44.a;
            const tj0_5 = _t44.b;
            const _t45 = twoTwoSum(ti1_5, ti0_5, tj1_5, tj0_5);
            const v3_2 = _t45.a;
            const v2_2 = _t45.b;
            const v1_2 = _t45.c;
            const v0_2 = _t45.d;
            let v_2: [4]f64 = undefined;
            v_2[0] = v0_2;
            v_2[1] = v1_2;
            v_2[2] = v2_2;
            v_2[3] = v3_2;
            catlen = fastExpansionSumZeroelim(u_2[0..], v_2[0..], cat[0..]);
            const _t46 = twoProduct(cdxtail, adytail);
            const ti1_6 = _t46.a;
            const ti0_6 = _t46.b;
            const _t47 = twoProduct(adxtail, cdytail);
            const tj1_6 = _t47.a;
            const tj0_6 = _t47.b;
            const _t48 = twoTwoDiff(ti1_6, ti0_6, tj1_6, tj0_6);
            const catt3 = _t48.a;
            const catt2 = _t48.b;
            const catt1 = _t48.c;
            const catt0 = _t48.d;
            catt[0] = catt0;
            catt[1] = catt1;
            catt[2] = catt2;
            catt[3] = catt3;
            cattlen = 4;
        } else {
            cat[0] = 0.0;
            catlen = 1;
            catt[0] = 0.0;
            cattlen = 1;
        }
        if (bdxtail != 0.0) {
            const temp16alen_13 = scaleExpansionZeroelim(bxtca[0..bxtcalen], bdxtail, temp16a[0..]);
            let bxtcat: [16]f64 = std.mem.zeroes([16]f64);
            const bxtcatlen = scaleExpansionZeroelim(cat[0..catlen], bdxtail, bxtcat[0..]);
            const temp32alen_11 = scaleExpansionZeroelim(bxtcat[0..bxtcatlen], 2.0 * bdx, temp32a[0..]);
            const temp48len_9 = fastExpansionSumZeroelim( temp16a[0..temp16alen_13], temp32a[0..temp32alen_11], temp48[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_9], fin2[0..]);
            const _sw49 = fin1;
            fin1 = fin2;
            fin2 = _sw49;
            if (cdytail != 0.0) {
                const temp8len_3 = scaleExpansionZeroelim(aa[0..], bdxtail, temp8[0..]);
                const temp16alen_14 = scaleExpansionZeroelim(temp8[0..temp8len_3], cdytail, temp16a[0..]);
                finlength = fastExpansionSumZeroelim( fin1[0..finlength], temp16a[0..temp16alen_14], fin2[0..], );
                const _sw50 = fin1;
                fin1 = fin2;
                fin2 = _sw50;
            }
            if (adytail != 0.0) {
                const temp8len_4 = scaleExpansionZeroelim(cc[0..], -bdxtail, temp8[0..]);
                const temp16alen_15 = scaleExpansionZeroelim(temp8[0..temp8len_4], adytail, temp16a[0..]);
                finlength = fastExpansionSumZeroelim( fin1[0..finlength], temp16a[0..temp16alen_15], fin2[0..], );
                const _sw51 = fin1;
                fin1 = fin2;
                fin2 = _sw51;
            }
            const temp32alen_12 = scaleExpansionZeroelim(bxtcat[0..bxtcatlen], bdxtail, temp32a[0..]);
            let bxtcatt: [8]f64 = std.mem.zeroes([8]f64);
            const bxtcattlen = scaleExpansionZeroelim(catt[0..cattlen], bdxtail, bxtcatt[0..]);
            const temp16alen_16 = scaleExpansionZeroelim(bxtcatt[0..bxtcattlen], 2.0 * bdx, temp16a[0..]);
            const temp16blen_9 = scaleExpansionZeroelim(bxtcatt[0..bxtcattlen], bdxtail, temp16b[0..]);
            const temp32blen_3 = fastExpansionSumZeroelim( temp16a[0..temp16alen_16], temp16b[0..temp16blen_9], temp32b[0..], );
            const temp64len_3 = fastExpansionSumZeroelim( temp32a[0..temp32alen_12], temp32b[0..temp32blen_3], temp64[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp64[0..temp64len_3], fin2[0..]);
            const _sw52 = fin1;
            fin1 = fin2;
            fin2 = _sw52;
        }
        if (bdytail != 0.0) {
            const temp16alen_17 = scaleExpansionZeroelim(bytca[0..bytcalen], bdytail, temp16a[0..]);
            let bytcat: [16]f64 = std.mem.zeroes([16]f64);
            const bytcatlen = scaleExpansionZeroelim(cat[0..catlen], bdytail, bytcat[0..]);
            const temp32alen_13 = scaleExpansionZeroelim(bytcat[0..bytcatlen], 2.0 * bdy, temp32a[0..]);
            const temp48len_10 = fastExpansionSumZeroelim( temp16a[0..temp16alen_17], temp32a[0..temp32alen_13], temp48[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_10], fin2[0..]);
            const _sw53 = fin1;
            fin1 = fin2;
            fin2 = _sw53;
            const temp32alen_14 = scaleExpansionZeroelim(bytcat[0..bytcatlen], bdytail, temp32a[0..]);
            let bytcatt: [8]f64 = std.mem.zeroes([8]f64);
            const bytcattlen = scaleExpansionZeroelim(catt[0..cattlen], bdytail, bytcatt[0..]);
            const temp16alen_18 = scaleExpansionZeroelim(bytcatt[0..bytcattlen], 2.0 * bdy, temp16a[0..]);
            const temp16blen_10 = scaleExpansionZeroelim(bytcatt[0..bytcattlen], bdytail, temp16b[0..]);
            const temp32blen_4 = fastExpansionSumZeroelim( temp16a[0..temp16alen_18], temp16b[0..temp16blen_10], temp32b[0..], );
            const temp64len_4 = fastExpansionSumZeroelim( temp32a[0..temp32alen_14], temp32b[0..temp32blen_4], temp64[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp64[0..temp64len_4], fin2[0..]);
            const _sw54 = fin1;
            fin1 = fin2;
            fin2 = _sw54;
        }
    }
    if (cdxtail != 0.0  or  cdytail != 0.0) {
        let abtt: [4]f64 = std.mem.zeroes([4]f64);
        let abt: [8]f64 = std.mem.zeroes([8]f64);
        let abttlen: usize = 0;
        let abtlen: usize = 0;
        if (adxtail != 0.0  or  adytail != 0.0  or  bdxtail != 0.0  or  bdytail != 0.0) {
            const _t55 = twoProduct(adxtail, bdy);
            const ti1_7 = _t55.a;
            const ti0_7 = _t55.b;
            const _t56 = twoProduct(adx, bdytail);
            const tj1_7 = _t56.a;
            const tj0_7 = _t56.b;
            const _t57 = twoTwoSum(ti1_7, ti0_7, tj1_7, tj0_7);
            const v_u3_3 = _t57.a;
            const v_u2_3 = _t57.b;
            const v_u1_3 = _t57.c;
            const v_u0_3 = _t57.d;
            let u_3: [4]f64 = undefined;
            u_3[0] = v_u0_3;
            u_3[1] = v_u1_3;
            u_3[2] = v_u2_3;
            u_3[3] = v_u3_3;
            const negate_5 = -ady;
            const _t58 = twoProduct(bdxtail, negate_5);
            const ti1_8 = _t58.a;
            const ti0_8 = _t58.b;
            const negate_6 = -adytail;
            const _t59 = twoProduct(bdx, negate_6);
            const tj1_8 = _t59.a;
            const tj0_8 = _t59.b;
            const _t60 = twoTwoSum(ti1_8, ti0_8, tj1_8, tj0_8);
            const v3_3 = _t60.a;
            const v2_3 = _t60.b;
            const v1_3 = _t60.c;
            const v0_3 = _t60.d;
            let v_3: [4]f64 = undefined;
            v_3[0] = v0_3;
            v_3[1] = v1_3;
            v_3[2] = v2_3;
            v_3[3] = v3_3;
            abtlen = fastExpansionSumZeroelim(u_3[0..], v_3[0..], abt[0..]);
            const _t61 = twoProduct(adxtail, bdytail);
            const ti1_9 = _t61.a;
            const ti0_9 = _t61.b;
            const _t62 = twoProduct(bdxtail, adytail);
            const tj1_9 = _t62.a;
            const tj0_9 = _t62.b;
            const _t63 = twoTwoDiff(ti1_9, ti0_9, tj1_9, tj0_9);
            const abtt3 = _t63.a;
            const abtt2 = _t63.b;
            const abtt1 = _t63.c;
            const abtt0 = _t63.d;
            abtt[0] = abtt0;
            abtt[1] = abtt1;
            abtt[2] = abtt2;
            abtt[3] = abtt3;
            abttlen = 4;
        } else {
            abt[0] = 0.0;
            abtlen = 1;
            abtt[0] = 0.0;
            abttlen = 1;
        }
        if (cdxtail != 0.0) {
            const temp16alen_19 = scaleExpansionZeroelim(cxtab[0..cxtablen], cdxtail, temp16a[0..]);
            let cxtabt: [16]f64 = std.mem.zeroes([16]f64);
            const cxtabtlen = scaleExpansionZeroelim(abt[0..abtlen], cdxtail, cxtabt[0..]);
            const temp32alen_15 = scaleExpansionZeroelim(cxtabt[0..cxtabtlen], 2.0 * cdx, temp32a[0..]);
            const temp48len_11 = fastExpansionSumZeroelim( temp16a[0..temp16alen_19], temp32a[0..temp32alen_15], temp48[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_11], fin2[0..]);
            const _sw64 = fin1;
            fin1 = fin2;
            fin2 = _sw64;
            if (adytail != 0.0) {
                const temp8len_5 = scaleExpansionZeroelim(bb[0..], cdxtail, temp8[0..]);
                const temp16alen_20 = scaleExpansionZeroelim(temp8[0..temp8len_5], adytail, temp16a[0..]);
                finlength = fastExpansionSumZeroelim( fin1[0..finlength], temp16a[0..temp16alen_20], fin2[0..], );
                const _sw65 = fin1;
                fin1 = fin2;
                fin2 = _sw65;
            }
            if (bdytail != 0.0) {
                const temp8len_6 = scaleExpansionZeroelim(aa[0..], -cdxtail, temp8[0..]);
                const temp16alen_21 = scaleExpansionZeroelim(temp8[0..temp8len_6], bdytail, temp16a[0..]);
                finlength = fastExpansionSumZeroelim( fin1[0..finlength], temp16a[0..temp16alen_21], fin2[0..], );
                const _sw66 = fin1;
                fin1 = fin2;
                fin2 = _sw66;
            }
            const temp32alen_16 = scaleExpansionZeroelim(cxtabt[0..cxtabtlen], cdxtail, temp32a[0..]);
            let cxtabtt: [8]f64 = std.mem.zeroes([8]f64);
            const cxtabttlen = scaleExpansionZeroelim(abtt[0..abttlen], cdxtail, cxtabtt[0..]);
            const temp16alen_22 = scaleExpansionZeroelim(cxtabtt[0..cxtabttlen], 2.0 * cdx, temp16a[0..]);
            const temp16blen_11 = scaleExpansionZeroelim(cxtabtt[0..cxtabttlen], cdxtail, temp16b[0..]);
            const temp32blen_5 = fastExpansionSumZeroelim( temp16a[0..temp16alen_22], temp16b[0..temp16blen_11], temp32b[0..], );
            const temp64len_5 = fastExpansionSumZeroelim( temp32a[0..temp32alen_16], temp32b[0..temp32blen_5], temp64[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp64[0..temp64len_5], fin2[0..]);
            const _sw67 = fin1;
            fin1 = fin2;
            fin2 = _sw67;
        }
        if (cdytail != 0.0) {
            const temp16alen_23 = scaleExpansionZeroelim(cytab[0..cytablen], cdytail, temp16a[0..]);
            let cytabt: [16]f64 = std.mem.zeroes([16]f64);
            const cytabtlen = scaleExpansionZeroelim(abt[0..abtlen], cdytail, cytabt[0..]);
            const temp32alen_17 = scaleExpansionZeroelim(cytabt[0..cytabtlen], 2.0 * cdy, temp32a[0..]);
            const temp48len_12 = fastExpansionSumZeroelim( temp16a[0..temp16alen_23], temp32a[0..temp32alen_17], temp48[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp48[0..temp48len_12], fin2[0..]);
            const _sw68 = fin1;
            fin1 = fin2;
            fin2 = _sw68;
            const temp32alen_18 = scaleExpansionZeroelim(cytabt[0..cytabtlen], cdytail, temp32a[0..]);
            let cytabtt: [8]f64 = std.mem.zeroes([8]f64);
            const cytabttlen = scaleExpansionZeroelim(abtt[0..abttlen], cdytail, cytabtt[0..]);
            const temp16alen_24 = scaleExpansionZeroelim(cytabtt[0..cytabttlen], 2.0 * cdy, temp16a[0..]);
            const temp16blen_12 = scaleExpansionZeroelim(cytabtt[0..cytabttlen], cdytail, temp16b[0..]);
            const temp32blen_6 = fastExpansionSumZeroelim( temp16a[0..temp16alen_24], temp16b[0..temp16blen_12], temp32b[0..], );
            const temp64len_6 = fastExpansionSumZeroelim( temp32a[0..temp32alen_18], temp32b[0..temp32blen_6], temp64[0..], );
            finlength = fastExpansionSumZeroelim(fin1[0..finlength], temp64[0..temp64len_6], fin2[0..]);
            const _sw69 = fin1;
            fin1 = fin2;
            fin2 = _sw69;
        }
    }
    return fin1[finlength - 1];
}

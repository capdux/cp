// packages/compiler-builtins/src/int_div_algorithms.cp — Specialized Binary Long & Trifecta Division Algorithms + Bit LUTs

const std = @import("std");
import { udivmoddi4, divmoddi4, udivmodti4, divmodti4, ashlti3, lshrti3, ashrti3, multi3, muloti4, clzti2, ctzti2, popcountti2 } from "./int_ops.cp";
import { U256, wideningMulU128 } from "./wide_int_div.cp";

pub fn binaryLongDivU32(n: u32, d: u32): u32 {
    if (d == 0 || n < d) { return 0; }
    let q: u32 = 0;
    let r: u32 = 0;
    let s: i32 = 31;
    while (s >= 0) {
        r = (r << 1) | ((n >> @as(u5, @intCast(s))) & 1);
        if (r >= d) { r -= d; q |= (@as(u32, 1) << @as(u5, @intCast(s))); }
        s -= 1;
    }
    return q;
}

pub fn binaryLongRemU32(n: u32, d: u32): u32 {
    if (d == 0) { return 0; }
    return n - binaryLongDivU32(n, d) * d;
}

pub fn gcdU64(a_in: u64, b_in: u64): u64 {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        let r = udivmoddi4(a, b).rem;
        a = b;
        b = r;
    }
    return a;
}

pub fn gcdU128(a_in: u128, b_in: u128): u128 {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        let r = udivmodti4(a, b).rem;
        a = b;
        b = r;
    }
    return a;
}

pub fn verifyDivIdentityU64(n: u64, d: u64): bool {
    if (d == 0) { return true; }
    let dr = udivmoddi4(n, d);
    return (dr.quot * d + dr.rem == n) && (dr.rem < d);
}

pub fn verifyDivIdentityU128(n: u128, d: u128): bool {
    if (d == 0) { return true; }
    let dr = udivmodti4(n, d);
    return (dr.quot * d + dr.rem == n) && (dr.rem < d);
}

pub fn verifyDivIdentityI128(n: i128, d: i128): bool {
    if (d == 0) { return true; }
    let dr = divmodti4(n, d);
    return (dr.quot * d + dr.rem == n);
}

pub struct DivTestVector {
    pub dividend: u128;
    pub divisor: u128;
    pub expected_quot: u128;
    pub expected_rem: u128;
}

pub fn divVector1(): DivTestVector {
    return DivTestVector { dividend: 1180591620717411303424, divisor: 7, expected_quot: 168655945816773043346, expected_rem: 2 };
}

pub fn checkDivVector1(): bool {
    let v = divVector1();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector2(): DivTestVector {
    return DivTestVector { dividend: 1180591620717411403415, divisor: 10, expected_quot: 118059162071741140341, expected_rem: 5 };
}

pub fn checkDivVector2(): bool {
    let v = divVector2();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector3(): DivTestVector {
    return DivTestVector { dividend: 1180591620717411503406, divisor: 13, expected_quot: 90814740055185500262, expected_rem: 0 };
}

pub fn checkDivVector3(): bool {
    let v = divVector3();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector4(): DivTestVector {
    return DivTestVector { dividend: 1180591620717411603397, divisor: 16, expected_quot: 73786976294838225212, expected_rem: 5 };
}

pub fn checkDivVector4(): bool {
    let v = divVector4();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector5(): DivTestVector {
    return DivTestVector { dividend: 1180591620717411703388, divisor: 19, expected_quot: 62136401090390089652, expected_rem: 0 };
}

pub fn checkDivVector5(): bool {
    let v = divVector5();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector6(): DivTestVector {
    return DivTestVector { dividend: 1180591620717412303427, divisor: 11, expected_quot: 107326510974310209402, expected_rem: 5 };
}

pub fn checkDivVector6(): bool {
    let v = divVector6();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector7(): DivTestVector {
    return DivTestVector { dividend: 1180591620717412403418, divisor: 16, expected_quot: 73786976294838275213, expected_rem: 10 };
}

pub fn checkDivVector7(): bool {
    let v = divVector7();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector8(): DivTestVector {
    return DivTestVector { dividend: 1180591620717412503409, divisor: 21, expected_quot: 56218648605591071590, expected_rem: 19 };
}

pub fn checkDivVector8(): bool {
    let v = divVector8();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector9(): DivTestVector {
    return DivTestVector { dividend: 1180591620717412603400, divisor: 26, expected_quot: 45407370027592792438, expected_rem: 12 };
}

pub fn checkDivVector9(): bool {
    let v = divVector9();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector10(): DivTestVector {
    return DivTestVector { dividend: 1180591620717412703391, divisor: 31, expected_quot: 38083600668303635593, expected_rem: 8 };
}

pub fn checkDivVector10(): bool {
    let v = divVector10();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector11(): DivTestVector {
    return DivTestVector { dividend: 1180591620717413303430, divisor: 15, expected_quot: 78706108047827553562, expected_rem: 0 };
}

pub fn checkDivVector11(): bool {
    let v = divVector11();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector12(): DivTestVector {
    return DivTestVector { dividend: 1180591620717413403421, divisor: 22, expected_quot: 53663255487155154700, expected_rem: 21 };
}

pub fn checkDivVector12(): bool {
    let v = divVector12();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector13(): DivTestVector {
    return DivTestVector { dividend: 1180591620717413503412, divisor: 29, expected_quot: 40710055886807362186, expected_rem: 18 };
}

pub fn checkDivVector13(): bool {
    let v = divVector13();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector14(): DivTestVector {
    return DivTestVector { dividend: 1180591620717413603403, divisor: 36, expected_quot: 32794211686594822316, expected_rem: 27 };
}

pub fn checkDivVector14(): bool {
    let v = divVector14();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector15(): DivTestVector {
    return DivTestVector { dividend: 1180591620717413703394, divisor: 43, expected_quot: 27455619086451481474, expected_rem: 12 };
}

pub fn checkDivVector15(): bool {
    let v = divVector15();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector16(): DivTestVector {
    return DivTestVector { dividend: 1180591620717414303433, divisor: 23, expected_quot: 51330070465974534931, expected_rem: 20 };
}

pub fn checkDivVector16(): bool {
    let v = divVector16();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector17(): DivTestVector {
    return DivTestVector { dividend: 1180591620717414403424, divisor: 34, expected_quot: 34723282962276894218, expected_rem: 12 };
}

pub fn checkDivVector17(): bool {
    let v = divVector17();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector18(): DivTestVector {
    return DivTestVector { dividend: 1180591620717414503415, divisor: 45, expected_quot: 26235369349275877853, expected_rem: 30 };
}

pub fn checkDivVector18(): bool {
    let v = divVector18();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector19(): DivTestVector {
    return DivTestVector { dividend: 1180591620717414603406, divisor: 56, expected_quot: 21081993227096689346, expected_rem: 30 };
}

pub fn checkDivVector19(): bool {
    let v = divVector19();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector20(): DivTestVector {
    return DivTestVector { dividend: 1180591620717414703397, divisor: 67, expected_quot: 17620770458468876170, expected_rem: 7 };
}

pub fn checkDivVector20(): bool {
    let v = divVector20();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector21(): DivTestVector {
    return DivTestVector { dividend: 1180591620717415303436, divisor: 27, expected_quot: 43725615582126492719, expected_rem: 23 };
}

pub fn checkDivVector21(): bool {
    let v = divVector21();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector22(): DivTestVector {
    return DivTestVector { dividend: 1180591620717415403427, divisor: 40, expected_quot: 29514790517935385085, expected_rem: 27 };
}

pub fn checkDivVector22(): bool {
    let v = divVector22();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector23(): DivTestVector {
    return DivTestVector { dividend: 1180591620717415503418, divisor: 53, expected_quot: 22275313598441801951, expected_rem: 15 };
}

pub fn checkDivVector23(): bool {
    let v = divVector23();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector24(): DivTestVector {
    return DivTestVector { dividend: 1180591620717415603409, divisor: 66, expected_quot: 17887751829051751566, expected_rem: 53 };
}

pub fn checkDivVector24(): bool {
    let v = divVector24();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector25(): DivTestVector {
    return DivTestVector { dividend: 1180591620717415703400, divisor: 79, expected_quot: 14944197730600198777, expected_rem: 17 };
}

pub fn checkDivVector25(): bool {
    let v = divVector25();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector26(): DivTestVector {
    return DivTestVector { dividend: 1180591620717416303439, divisor: 35, expected_quot: 33731189163354751526, expected_rem: 29 };
}

pub fn checkDivVector26(): bool {
    let v = divVector26();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector27(): DivTestVector {
    return DivTestVector { dividend: 1180591620717416403430, divisor: 52, expected_quot: 22703685013796469296, expected_rem: 38 };
}

pub fn checkDivVector27(): bool {
    let v = divVector27();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector28(): DivTestVector {
    return DivTestVector { dividend: 1180591620717416503421, divisor: 69, expected_quot: 17110023488658210194, expected_rem: 35 };
}

pub fn checkDivVector28(): bool {
    let v = divVector28();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector29(): DivTestVector {
    return DivTestVector { dividend: 1180591620717416603412, divisor: 86, expected_quot: 13727809543225774458, expected_rem: 24 };
}

pub fn checkDivVector29(): bool {
    let v = divVector29();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector30(): DivTestVector {
    return DivTestVector { dividend: 1180591620717416703403, divisor: 103, expected_quot: 11462054570072006829, expected_rem: 16 };
}

pub fn checkDivVector30(): bool {
    let v = divVector30();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector31(): DivTestVector {
    return DivTestVector { dividend: 1180591620717417303442, divisor: 39, expected_quot: 30271580018395315472, expected_rem: 34 };
}

pub fn checkDivVector31(): bool {
    let v = divVector31();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector32(): DivTestVector {
    return DivTestVector { dividend: 1180591620717417403433, divisor: 58, expected_quot: 20355027943403748335, expected_rem: 3 };
}

pub fn checkDivVector32(): bool {
    let v = divVector32();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector33(): DivTestVector {
    return DivTestVector { dividend: 1180591620717417503424, divisor: 77, expected_quot: 15332358710615811732, expected_rem: 60 };
}

pub fn checkDivVector33(): bool {
    let v = divVector33();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector34(): DivTestVector {
    return DivTestVector { dividend: 1180591620717417603415, divisor: 96, expected_quot: 12297829382473100035, expected_rem: 55 };
}

pub fn checkDivVector34(): bool {
    let v = divVector34();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector35(): DivTestVector {
    return DivTestVector { dividend: 1180591620717417703406, divisor: 115, expected_quot: 10266014093194936551, expected_rem: 41 };
}

pub fn checkDivVector35(): bool {
    let v = divVector35();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector36(): DivTestVector {
    return DivTestVector { dividend: 1180591620717418303445, divisor: 47, expected_quot: 25118970653562091562, expected_rem: 31 };
}

pub fn checkDivVector36(): bool {
    let v = divVector36();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector37(): DivTestVector {
    return DivTestVector { dividend: 1180591620717418403436, divisor: 70, expected_quot: 16865594581677405763, expected_rem: 26 };
}

pub fn checkDivVector37(): bool {
    let v = divVector37();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector38(): DivTestVector {
    return DivTestVector { dividend: 1180591620717418503427, divisor: 93, expected_quot: 12694533556101274230, expected_rem: 37 };
}

pub fn checkDivVector38(): bool {
    let v = divVector38();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector39(): DivTestVector {
    return DivTestVector { dividend: 1180591620717418603418, divisor: 116, expected_quot: 10177513971701884512, expected_rem: 26 };
}

pub fn checkDivVector39(): bool {
    let v = divVector39();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector40(): DivTestVector {
    return DivTestVector { dividend: 1180591620717418703409, divisor: 139, expected_quot: 8493464897247616571, expected_rem: 40 };
}

pub fn checkDivVector40(): bool {
    let v = divVector40();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector41(): DivTestVector {
    return DivTestVector { dividend: 1180591620717419303448, divisor: 59, expected_quot: 20010027469786767855, expected_rem: 3 };
}

pub fn checkDivVector41(): bool {
    let v = divVector41();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector42(): DivTestVector {
    return DivTestVector { dividend: 1180591620717419403439, divisor: 88, expected_quot: 13415813871788856857, expected_rem: 23 };
}

pub fn checkDivVector42(): bool {
    let v = divVector42();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector43(): DivTestVector {
    return DivTestVector { dividend: 1180591620717419503430, divisor: 117, expected_quot: 10090526672798457294, expected_rem: 32 };
}

pub fn checkDivVector43(): bool {
    let v = divVector43();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector44(): DivTestVector {
    return DivTestVector { dividend: 1180591620717419603421, divisor: 146, expected_quot: 8086243977516572626, expected_rem: 25 };
}

pub fn checkDivVector44(): bool {
    let v = divVector44();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector45(): DivTestVector {
    return DivTestVector { dividend: 1180591620717419703412, divisor: 175, expected_quot: 6746237832670969733, expected_rem: 137 };
}

pub fn checkDivVector45(): bool {
    let v = divVector45();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector46(): DivTestVector {
    return DivTestVector { dividend: 1180591620717420303451, divisor: 63, expected_quot: 18739549535197147673, expected_rem: 52 };
}

pub fn checkDivVector46(): bool {
    let v = divVector46();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector47(): DivTestVector {
    return DivTestVector { dividend: 1180591620717420403442, divisor: 94, expected_quot: 12559485326781068121, expected_rem: 68 };
}

pub fn checkDivVector47(): bool {
    let v = divVector47();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector48(): DivTestVector {
    return DivTestVector { dividend: 1180591620717420503433, divisor: 125, expected_quot: 9444732965739364027, expected_rem: 58 };
}

pub fn checkDivVector48(): bool {
    let v = divVector48();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector49(): DivTestVector {
    return DivTestVector { dividend: 1180591620717420603424, divisor: 156, expected_quot: 7567895004598850021, expected_rem: 148 };
}

pub fn checkDivVector49(): bool {
    let v = divVector49();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector50(): DivTestVector {
    return DivTestVector { dividend: 1180591620717420703415, divisor: 187, expected_quot: 6313324174959469002, expected_rem: 41 };
}

pub fn checkDivVector50(): bool {
    let v = divVector50();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector51(): DivTestVector {
    return DivTestVector { dividend: 1180591620717421303454, divisor: 75, expected_quot: 15741221609565617379, expected_rem: 29 };
}

pub fn checkDivVector51(): bool {
    let v = divVector51();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector52(): DivTestVector {
    return DivTestVector { dividend: 1180591620717421403445, divisor: 112, expected_quot: 10540996613548405387, expected_rem: 101 };
}

pub fn checkDivVector52(): bool {
    let v = divVector52();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector53(): DivTestVector {
    return DivTestVector { dividend: 1180591620717421503436, divisor: 149, expected_quot: 7923433696090077204, expected_rem: 40 };
}

pub fn checkDivVector53(): bool {
    let v = divVector53();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector54(): DivTestVector {
    return DivTestVector { dividend: 1180591620717421603427, divisor: 186, expected_quot: 6347266778050653781, expected_rem: 161 };
}

pub fn checkDivVector54(): bool {
    let v = divVector54();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector55(): DivTestVector {
    return DivTestVector { dividend: 1180591620717421703418, divisor: 223, expected_quot: 5294132828329245306, expected_rem: 180 };
}

pub fn checkDivVector55(): bool {
    let v = divVector55();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector56(): DivTestVector {
    return DivTestVector { dividend: 1180591620717422303457, divisor: 83, expected_quot: 14223995430330389198, expected_rem: 23 };
}

pub fn checkDivVector56(): bool {
    let v = divVector56();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector57(): DivTestVector {
    return DivTestVector { dividend: 1180591620717422403448, divisor: 124, expected_quot: 9520900167075987124, expected_rem: 72 };
}

pub fn checkDivVector57(): bool {
    let v = divVector57();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector58(): DivTestVector {
    return DivTestVector { dividend: 1180591620717422503439, divisor: 165, expected_quot: 7155100731620742445, expected_rem: 14 };
}

pub fn checkDivVector58(): bool {
    let v = divVector58();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector59(): DivTestVector {
    return DivTestVector { dividend: 1180591620717422603430, divisor: 206, expected_quot: 5731027285036032055, expected_rem: 100 };
}

pub fn checkDivVector59(): bool {
    let v = divVector59();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector60(): DivTestVector {
    return DivTestVector { dividend: 1180591620717422703421, divisor: 247, expected_quot: 4779723160799282200, expected_rem: 21 };
}

pub fn checkDivVector60(): bool {
    let v = divVector60();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector61(): DivTestVector {
    return DivTestVector { dividend: 1180591620717423303460, divisor: 87, expected_quot: 13570018628935900039, expected_rem: 67 };
}

pub fn checkDivVector61(): bool {
    let v = divVector61();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector62(): DivTestVector {
    return DivTestVector { dividend: 1180591620717423403451, divisor: 130, expected_quot: 9081474005518641565, expected_rem: 1 };
}

pub fn checkDivVector62(): bool {
    let v = divVector62();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector63(): DivTestVector {
    return DivTestVector { dividend: 1180591620717423503442, divisor: 173, expected_quot: 6824229021487997129, expected_rem: 125 };
}

pub fn checkDivVector63(): bool {
    let v = divVector63();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector64(): DivTestVector {
    return DivTestVector { dividend: 1180591620717423603433, divisor: 216, expected_quot: 5465701947765850015, expected_rem: 193 };
}

pub fn checkDivVector64(): bool {
    let v = divVector64();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector65(): DivTestVector {
    return DivTestVector { dividend: 1180591620717423703424, divisor: 259, expected_quot: 4558268805858778777, expected_rem: 181 };
}

pub fn checkDivVector65(): bool {
    let v = divVector65();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector66(): DivTestVector {
    return DivTestVector { dividend: 1180591620717424303463, divisor: 95, expected_quot: 12427280218078150562, expected_rem: 73 };
}

pub fn checkDivVector66(): bool {
    let v = divVector66();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector67(): DivTestVector {
    return DivTestVector { dividend: 1180591620717424403454, divisor: 142, expected_quot: 8314025498010031010, expected_rem: 34 };
}

pub fn checkDivVector67(): bool {
    let v = divVector67();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector68(): DivTestVector {
    return DivTestVector { dividend: 1180591620717424503445, divisor: 189, expected_quot: 6246516511732404780, expected_rem: 25 };
}

pub fn checkDivVector68(): bool {
    let v = divVector68();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector69(): DivTestVector {
    return DivTestVector { dividend: 1180591620717424603436, divisor: 236, expected_quot: 5002506867446714421, expected_rem: 80 };
}

pub fn checkDivVector69(): bool {
    let v = divVector69();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector70(): DivTestVector {
    return DivTestVector { dividend: 1180591620717424703427, divisor: 283, expected_quot: 4171701839990900012, expected_rem: 31 };
}

pub fn checkDivVector70(): bool {
    let v = divVector70();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector71(): DivTestVector {
    return DivTestVector { dividend: 1180591620717425303466, divisor: 107, expected_quot: 11033566548760984144, expected_rem: 58 };
}

pub fn checkDivVector71(): bool {
    let v = divVector71();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector72(): DivTestVector {
    return DivTestVector { dividend: 1180591620717425403457, divisor: 160, expected_quot: 7378697629483908771, expected_rem: 97 };
}

pub fn checkDivVector72(): bool {
    let v = divVector72();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector73(): DivTestVector {
    return DivTestVector { dividend: 1180591620717425503448, divisor: 213, expected_quot: 5542683665340025837, expected_rem: 167 };
}

pub fn checkDivVector73(): bool {
    let v = divVector73();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector74(): DivTestVector {
    return DivTestVector { dividend: 1180591620717425603439, divisor: 266, expected_quot: 4438314363599344373, expected_rem: 221 };
}

pub fn checkDivVector74(): bool {
    let v = divVector74();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector75(): DivTestVector {
    return DivTestVector { dividend: 1180591620717425703430, divisor: 319, expected_quot: 3700914171527980261, expected_rem: 171 };
}

pub fn checkDivVector75(): bool {
    let v = divVector75();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector76(): DivTestVector {
    return DivTestVector { dividend: 1180591620717426303469, divisor: 119, expected_quot: 9920937989222069777, expected_rem: 6 };
}

pub fn checkDivVector76(): bool {
    let v = divVector76();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector77(): DivTestVector {
    return DivTestVector { dividend: 1180591620717426403460, divisor: 178, expected_quot: 6632537195041721367, expected_rem: 134 };
}

pub fn checkDivVector77(): bool {
    let v = divVector77();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector78(): DivTestVector {
    return DivTestVector { dividend: 1180591620717426503451, divisor: 237, expected_quot: 4981399243533445162, expected_rem: 57 };
}

pub fn checkDivVector78(): bool {
    let v = divVector78();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector79(): DivTestVector {
    return DivTestVector { dividend: 1180591620717426603442, divisor: 296, expected_quot: 3988485205126441227, expected_rem: 250 };
}

pub fn checkDivVector79(): bool {
    let v = divVector79();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector80(): DivTestVector {
    return DivTestVector { dividend: 1180591620717426703433, divisor: 355, expected_quot: 3325610199204018882, expected_rem: 323 };
}

pub fn checkDivVector80(): bool {
    let v = divVector80();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector81(): DivTestVector {
    return DivTestVector { dividend: 1180591620717427303472, divisor: 123, expected_quot: 9598305859491278890, expected_rem: 2 };
}

pub fn checkDivVector81(): bool {
    let v = divVector81();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector82(): DivTestVector {
    return DivTestVector { dividend: 1180591620717427403463, divisor: 184, expected_quot: 6416258808246888062, expected_rem: 55 };
}

pub fn checkDivVector82(): bool {
    let v = divVector82();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector83(): DivTestVector {
    return DivTestVector { dividend: 1180591620717427503454, divisor: 245, expected_quot: 4818741309050724503, expected_rem: 219 };
}

pub fn checkDivVector83(): bool {
    let v = divVector83();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector84(): DivTestVector {
    return DivTestVector { dividend: 1180591620717427603445, divisor: 306, expected_quot: 3858142551364142494, expected_rem: 281 };
}

pub fn checkDivVector84(): bool {
    let v = divVector84();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector85(): DivTestVector {
    return DivTestVector { dividend: 1180591620717427703436, divisor: 367, expected_quot: 3216870901137405186, expected_rem: 174 };
}

pub fn checkDivVector85(): bool {
    let v = divVector85();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector86(): DivTestVector {
    return DivTestVector { dividend: 1180591620717428303475, divisor: 135, expected_quot: 8745123116425394840, expected_rem: 75 };
}

pub fn checkDivVector86(): bool {
    let v = divVector86();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector87(): DivTestVector {
    return DivTestVector { dividend: 1180591620717428403466, divisor: 202, expected_quot: 5844512973848655462, expected_rem: 142 };
}

pub fn checkDivVector87(): bool {
    let v = divVector87();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector88(): DivTestVector {
    return DivTestVector { dividend: 1180591620717428503457, divisor: 269, expected_quot: 4388816433893786258, expected_rem: 55 };
}

pub fn checkDivVector88(): bool {
    let v = divVector88();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector89(): DivTestVector {
    return DivTestVector { dividend: 1180591620717428603448, divisor: 336, expected_quot: 3513665537849489891, expected_rem: 72 };
}

pub fn checkDivVector89(): bool {
    let v = divVector89();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector90(): DivTestVector {
    return DivTestVector { dividend: 1180591620717428703439, divisor: 403, expected_quot: 2929507743715703978, expected_rem: 305 };
}

pub fn checkDivVector90(): bool {
    let v = divVector90();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector91(): DivTestVector {
    return DivTestVector { dividend: 1180591620717429303478, divisor: 143, expected_quot: 8255885459562442681, expected_rem: 95 };
}

pub fn checkDivVector91(): bool {
    let v = divVector91();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector92(): DivTestVector {
    return DivTestVector { dividend: 1180591620717429403469, divisor: 214, expected_quot: 5516783274380511231, expected_rem: 35 };
}

pub fn checkDivVector92(): bool {
    let v = divVector92();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector93(): DivTestVector {
    return DivTestVector { dividend: 1180591620717429503460, divisor: 285, expected_quot: 4142426739359401766, expected_rem: 150 };
}

pub fn checkDivVector93(): bool {
    let v = divVector93();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector94(): DivTestVector {
    return DivTestVector { dividend: 1180591620717429603451, divisor: 356, expected_quot: 3316268597520869672, expected_rem: 219 };
}

pub fn checkDivVector94(): bool {
    let v = divVector94();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector95(): DivTestVector {
    return DivTestVector { dividend: 1180591620717429703442, divisor: 427, expected_quot: 2764851570766814293, expected_rem: 331 };
}

pub fn checkDivVector95(): bool {
    let v = divVector95();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector96(): DivTestVector {
    return DivTestVector { dividend: 1180591620717430303481, divisor: 147, expected_quot: 8031235515084559887, expected_rem: 92 };
}

pub fn checkDivVector96(): bool {
    let v = divVector96();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector97(): DivTestVector {
    return DivTestVector { dividend: 1180591620717430403472, divisor: 220, expected_quot: 5366325548715592743, expected_rem: 12 };
}

pub fn checkDivVector97(): bool {
    let v = divVector97();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector98(): DivTestVector {
    return DivTestVector { dividend: 1180591620717430503463, divisor: 293, expected_quot: 4029322937602151888, expected_rem: 279 };
}

pub fn checkDivVector98(): bool {
    let v = divVector98();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector99(): DivTestVector {
    return DivTestVector { dividend: 1180591620717430603454, divisor: 366, expected_quot: 3225660165894619135, expected_rem: 44 };
}

pub fn checkDivVector99(): bool {
    let v = divVector99();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector100(): DivTestVector {
    return DivTestVector { dividend: 1180591620717430703445, divisor: 439, expected_quot: 2689274762454284062, expected_rem: 227 };
}

pub fn checkDivVector100(): bool {
    let v = divVector100();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector101(): DivTestVector {
    return DivTestVector { dividend: 1180591620717431303484, divisor: 159, expected_quot: 7425104532814033355, expected_rem: 39 };
}

pub fn checkDivVector101(): bool {
    let v = divVector101();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector102(): DivTestVector {
    return DivTestVector { dividend: 1180591620717431403475, divisor: 238, expected_quot: 4960468994611056317, expected_rem: 29 };
}

pub fn checkDivVector102(): bool {
    let v = divVector102();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector103(): DivTestVector {
    return DivTestVector { dividend: 1180591620717431503466, divisor: 317, expected_quot: 3724263787752149853, expected_rem: 65 };
}

pub fn checkDivVector103(): bool {
    let v = divVector103();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector104(): DivTestVector {
    return DivTestVector { dividend: 1180591620717431603457, divisor: 396, expected_quot: 2981291971508665665, expected_rem: 117 };
}

pub fn checkDivVector104(): bool {
    let v = divVector104();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector105(): DivTestVector {
    return DivTestVector { dividend: 1180591620717431703448, divisor: 475, expected_quot: 2485456043615645691, expected_rem: 223 };
}

pub fn checkDivVector105(): bool {
    let v = divVector105();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector106(): DivTestVector {
    return DivTestVector { dividend: 1180591620717432303487, divisor: 167, expected_quot: 7069410902499594631, expected_rem: 110 };
}

pub fn checkDivVector106(): bool {
    let v = divVector106();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector107(): DivTestVector {
    return DivTestVector { dividend: 1180591620717432403478, divisor: 250, expected_quot: 4722366482869729613, expected_rem: 228 };
}

pub fn checkDivVector107(): bool {
    let v = divVector107();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector108(): DivTestVector {
    return DivTestVector { dividend: 1180591620717432503469, divisor: 333, expected_quot: 3545320182334632142, expected_rem: 183 };
}

pub fn checkDivVector108(): bool {
    let v = divVector108();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector109(): DivTestVector {
    return DivTestVector { dividend: 1180591620717432603460, divisor: 416, expected_quot: 2837960626724597604, expected_rem: 196 };
}

pub fn checkDivVector109(): bool {
    let v = divVector109();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector110(): DivTestVector {
    return DivTestVector { dividend: 1180591620717432703451, divisor: 499, expected_quot: 2365915071578021449, expected_rem: 400 };
}

pub fn checkDivVector110(): bool {
    let v = divVector110();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector111(): DivTestVector {
    return DivTestVector { dividend: 1180591620717433303490, divisor: 179, expected_quot: 6595483914622532421, expected_rem: 131 };
}

pub fn checkDivVector111(): bool {
    let v = divVector111();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector112(): DivTestVector {
    return DivTestVector { dividend: 1180591620717433403481, divisor: 268, expected_quot: 4405192614617288818, expected_rem: 257 };
}

pub fn checkDivVector112(): bool {
    let v = divVector112();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector113(): DivTestVector {
    return DivTestVector { dividend: 1180591620717433503472, divisor: 357, expected_quot: 3306979329740710093, expected_rem: 271 };
}

pub fn checkDivVector113(): bool {
    let v = divVector113();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector114(): DivTestVector {
    return DivTestVector { dividend: 1180591620717433603463, divisor: 446, expected_quot: 2647066414164649335, expected_rem: 53 };
}

pub fn checkDivVector114(): bool {
    let v = divVector114();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector115(): DivTestVector {
    return DivTestVector { dividend: 1180591620717433703454, divisor: 535, expected_quot: 2206713309752212529, expected_rem: 439 };
}

pub fn checkDivVector115(): bool {
    let v = divVector115();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector116(): DivTestVector {
    return DivTestVector { dividend: 1180591620717434303493, divisor: 195, expected_quot: 6054316003679150274, expected_rem: 63 };
}

pub fn checkDivVector116(): bool {
    let v = divVector116();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector117(): DivTestVector {
    return DivTestVector { dividend: 1180591620717434403484, divisor: 292, expected_quot: 4043121988758336998, expected_rem: 68 };
}

pub fn checkDivVector117(): bool {
    let v = divVector117();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector118(): DivTestVector {
    return DivTestVector { dividend: 1180591620717434503475, divisor: 389, expected_quot: 3034939899016541140, expected_rem: 15 };
}

pub fn checkDivVector118(): bool {
    let v = divVector118();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector119(): DivTestVector {
    return DivTestVector { dividend: 1180591620717434603466, divisor: 486, expected_quot: 2429200865673733751, expected_rem: 480 };
}

pub fn checkDivVector119(): bool {
    let v = divVector119();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector120(): DivTestVector {
    return DivTestVector { dividend: 1180591620717434703457, divisor: 583, expected_quot: 2025028508949287656, expected_rem: 9 };
}

pub fn checkDivVector120(): bool {
    let v = divVector120();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector121(): DivTestVector {
    return DivTestVector { dividend: 1180591620717435303496, divisor: 203, expected_quot: 5815722269544016273, expected_rem: 77 };
}

pub fn checkDivVector121(): bool {
    let v = divVector121();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector122(): DivTestVector {
    return DivTestVector { dividend: 1180591620717435403487, divisor: 304, expected_quot: 3883525068149458564, expected_rem: 31 };
}

pub fn checkDivVector122(): bool {
    let v = divVector122();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector123(): DivTestVector {
    return DivTestVector { dividend: 1180591620717435503478, divisor: 405, expected_quot: 2915041038808482724, expected_rem: 258 };
}

pub fn checkDivVector123(): bool {
    let v = divVector123();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector124(): DivTestVector {
    return DivTestVector { dividend: 1180591620717435603469, divisor: 506, expected_quot: 2333185021180702773, expected_rem: 331 };
}

pub fn checkDivVector124(): bool {
    let v = divVector124();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector125(): DivTestVector {
    return DivTestVector { dividend: 1180591620717435703460, divisor: 607, expected_quot: 1944961483883749099, expected_rem: 367 };
}

pub fn checkDivVector125(): bool {
    let v = divVector125();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector126(): DivTestVector {
    return DivTestVector { dividend: 1180591620717436303499, divisor: 207, expected_quot: 5703341162886165717, expected_rem: 80 };
}

pub fn checkDivVector126(): bool {
    let v = divVector126();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector127(): DivTestVector {
    return DivTestVector { dividend: 1180591620717436403490, divisor: 310, expected_quot: 3808360066830440011, expected_rem: 80 };
}

pub fn checkDivVector127(): bool {
    let v = divVector127();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector128(): DivTestVector {
    return DivTestVector { dividend: 1180591620717436503481, divisor: 413, expected_quot: 2858575352826722768, expected_rem: 297 };
}

pub fn checkDivVector128(): bool {
    let v = divVector128();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector129(): DivTestVector {
    return DivTestVector { dividend: 1180591620717436603472, divisor: 516, expected_quot: 2287968257204334502, expected_rem: 440 };
}

pub fn checkDivVector129(): bool {
    let v = divVector129();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector130(): DivTestVector {
    return DivTestVector { dividend: 1180591620717436703463, divisor: 619, expected_quot: 1907256253178411475, expected_rem: 438 };
}

pub fn checkDivVector130(): bool {
    let v = divVector130();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector131(): DivTestVector {
    return DivTestVector { dividend: 1180591620717437303502, divisor: 215, expected_quot: 5491123817290406062, expected_rem: 172 };
}

pub fn checkDivVector131(): bool {
    let v = divVector131();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector132(): DivTestVector {
    return DivTestVector { dividend: 1180591620717437403493, divisor: 322, expected_quot: 3666433604712538520, expected_rem: 53 };
}

pub fn checkDivVector132(): bool {
    let v = divVector132();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector133(): DivTestVector {
    return DivTestVector { dividend: 1180591620717437503484, divisor: 429, expected_quot: 2751961819854166674, expected_rem: 338 };
}

pub fn checkDivVector133(): bool {
    let v = divVector133();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector134(): DivTestVector {
    return DivTestVector { dividend: 1180591620717437603475, divisor: 536, expected_quot: 2202596307308652245, expected_rem: 155 };
}

pub fn checkDivVector134(): bool {
    let v = divVector134();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector135(): DivTestVector {
    return DivTestVector { dividend: 1180591620717437703466, divisor: 643, expected_quot: 1836067839373931109, expected_rem: 379 };
}

pub fn checkDivVector135(): bool {
    let v = divVector135();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector136(): DivTestVector {
    return DivTestVector { dividend: 1180591620717438303505, divisor: 219, expected_quot: 5390829318344467139, expected_rem: 64 };
}

pub fn checkDivVector136(): bool {
    let v = divVector136();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector137(): DivTestVector {
    return DivTestVector { dividend: 1180591620717438403496, divisor: 328, expected_quot: 3599364697309263425, expected_rem: 96 };
}

pub fn checkDivVector137(): bool {
    let v = divVector137();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector138(): DivTestVector {
    return DivTestVector { dividend: 1180591620717438503487, divisor: 437, expected_quot: 2701582656103978268, expected_rem: 371 };
}

pub fn checkDivVector138(): bool {
    let v = divVector138();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector139(): DivTestVector {
    return DivTestVector { dividend: 1180591620717438603478, divisor: 546, expected_quot: 2162255715599704401, expected_rem: 532 };
}

pub fn checkDivVector139(): bool {
    let v = divVector139();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector140(): DivTestVector {
    return DivTestVector { dividend: 1180591620717438703469, divisor: 655, expected_quot: 1802429955293799547, expected_rem: 184 };
}

pub fn checkDivVector140(): bool {
    let v = divVector140();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector141(): DivTestVector {
    return DivTestVector { dividend: 1180591620717439303508, divisor: 227, expected_quot: 5200844144129688561, expected_rem: 161 };
}

pub fn checkDivVector141(): bool {
    let v = divVector141();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector142(): DivTestVector {
    return DivTestVector { dividend: 1180591620717439403499, divisor: 340, expected_quot: 3472328296227762951, expected_rem: 159 };
}

pub fn checkDivVector142(): bool {
    let v = divVector142();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector143(): DivTestVector {
    return DivTestVector { dividend: 1180591620717439503490, divisor: 453, expected_quot: 2606162518140043054, expected_rem: 28 };
}

pub fn checkDivVector143(): bool {
    let v = divVector143();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector144(): DivTestVector {
    return DivTestVector { dividend: 1180591620717439603481, divisor: 566, expected_quot: 2085850919995476331, expected_rem: 135 };
}

pub fn checkDivVector144(): bool {
    let v = divVector144();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector145(): DivTestVector {
    return DivTestVector { dividend: 1180591620717439703472, divisor: 679, expected_quot: 1738721090894609283, expected_rem: 315 };
}

pub fn checkDivVector145(): bool {
    let v = divVector145();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector146(): DivTestVector {
    return DivTestVector { dividend: 1180591620717440303511, divisor: 255, expected_quot: 4629771061637020798, expected_rem: 21 };
}

pub fn checkDivVector146(): bool {
    let v = divVector146();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector147(): DivTestVector {
    return DivTestVector { dividend: 1180591620717440403502, divisor: 382, expected_quot: 3090553980935707862, expected_rem: 218 };
}

pub fn checkDivVector147(): bool {
    let v = divVector147();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector148(): DivTestVector {
    return DivTestVector { dividend: 1180591620717440503493, divisor: 509, expected_quot: 2319433439523458749, expected_rem: 252 };
}

pub fn checkDivVector148(): bool {
    let v = divVector148();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector149(): DivTestVector {
    return DivTestVector { dividend: 1180591620717440603484, divisor: 636, expected_quot: 1856276133203522961, expected_rem: 288 };
}

pub fn checkDivVector149(): bool {
    let v = divVector149();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector150(): DivTestVector {
    return DivTestVector { dividend: 1180591620717440703475, divisor: 763, expected_quot: 1547302255199791223, expected_rem: 326 };
}

pub fn checkDivVector150(): bool {
    let v = divVector150();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector151(): DivTestVector {
    return DivTestVector { dividend: 1180591620717441303514, divisor: 263, expected_quot: 4488941523640461230, expected_rem: 24 };
}

pub fn checkDivVector151(): bool {
    let v = divVector151();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector152(): DivTestVector {
    return DivTestVector { dividend: 1180591620717441403505, divisor: 394, expected_quot: 2996425433292998486, expected_rem: 21 };
}

pub fn checkDivVector152(): bool {
    let v = divVector152();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector153(): DivTestVector {
    return DivTestVector { dividend: 1180591620717441503496, divisor: 525, expected_quot: 2248745944223698101, expected_rem: 471 };
}

pub fn checkDivVector153(): bool {
    let v = divVector153();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector154(): DivTestVector {
    return DivTestVector { dividend: 1180591620717441603487, divisor: 656, expected_quot: 1799682348654636590, expected_rem: 447 };
}

pub fn checkDivVector154(): bool {
    let v = divVector154();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector155(): DivTestVector {
    return DivTestVector { dividend: 1180591620717441703478, divisor: 787, expected_quot: 1500116417684169890, expected_rem: 48 };
}

pub fn checkDivVector155(): bool {
    let v = divVector155();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector156(): DivTestVector {
    return DivTestVector { dividend: 1180591620717442303517, divisor: 275, expected_quot: 4293060438972517467, expected_rem: 92 };
}

pub fn checkDivVector156(): bool {
    let v = divVector156();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector157(): DivTestVector {
    return DivTestVector { dividend: 1180591620717442403508, divisor: 412, expected_quot: 2865513642518064086, expected_rem: 76 };
}

pub fn checkDivVector157(): bool {
    let v = divVector157();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector158(): DivTestVector {
    return DivTestVector { dividend: 1180591620717442503499, divisor: 549, expected_quot: 2150440110596434432, expected_rem: 331 };
}

pub fn checkDivVector158(): bool {
    let v = divVector158();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector159(): DivTestVector {
    return DivTestVector { dividend: 1180591620717442603490, divisor: 686, expected_quot: 1720979038946709334, expected_rem: 366 };
}

pub fn checkDivVector159(): bool {
    let v = divVector159();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector160(): DivTestVector {
    return DivTestVector { dividend: 1180591620717442703481, divisor: 823, expected_quot: 1434497716546102920, expected_rem: 321 };
}

pub fn checkDivVector160(): bool {
    let v = divVector160();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector161(): DivTestVector {
    return DivTestVector { dividend: 1180591620717443303520, divisor: 279, expected_quot: 4231511185367180299, expected_rem: 99 };
}

pub fn checkDivVector161(): bool {
    let v = divVector161();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector162(): DivTestVector {
    return DivTestVector { dividend: 1180591620717443403511, divisor: 418, expected_quot: 2824381867745079912, expected_rem: 295 };
}

pub fn checkDivVector162(): bool {
    let v = divVector162();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector163(): DivTestVector {
    return DivTestVector { dividend: 1180591620717443503502, divisor: 557, expected_quot: 2119554076691999108, expected_rem: 346 };
}

pub fn checkDivVector163(): bool {
    let v = divVector163();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector164(): DivTestVector {
    return DivTestVector { dividend: 1180591620717443603493, divisor: 696, expected_quot: 1696252328617016671, expected_rem: 477 };
}

pub fn checkDivVector164(): bool {
    let v = divVector164();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector165(): DivTestVector {
    return DivTestVector { dividend: 1180591620717443703484, divisor: 835, expected_quot: 1413882180499932579, expected_rem: 19 };
}

pub fn checkDivVector165(): bool {
    let v = divVector165();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector166(): DivTestVector {
    return DivTestVector { dividend: 1180591620717444303523, divisor: 299, expected_quot: 3948466958921218406, expected_rem: 129 };
}

pub fn checkDivVector166(): bool {
    let v = divVector166();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector167(): DivTestVector {
    return DivTestVector { dividend: 1180591620717444403514, divisor: 448, expected_quot: 2635249153387152686, expected_rem: 186 };
}

pub fn checkDivVector167(): bool {
    let v = divVector167();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector168(): DivTestVector {
    return DivTestVector { dividend: 1180591620717444503505, divisor: 597, expected_quot: 1977540403211799838, expected_rem: 219 };
}

pub fn checkDivVector168(): bool {
    let v = divVector168();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector169(): DivTestVector {
    return DivTestVector { dividend: 1180591620717444603496, divisor: 746, expected_quot: 1582562494259309119, expected_rem: 722 };
}

pub fn checkDivVector169(): bool {
    let v = divVector169();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector170(): DivTestVector {
    return DivTestVector { dividend: 1180591620717444703487, divisor: 895, expected_quot: 1319096782924519221, expected_rem: 692 };
}

pub fn checkDivVector170(): bool {
    let v = divVector170();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector171(): DivTestVector {
    return DivTestVector { dividend: 1180591620717445303526, divisor: 303, expected_quot: 3896341982565826084, expected_rem: 74 };
}

pub fn checkDivVector171(): bool {
    let v = divVector171();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector172(): DivTestVector {
    return DivTestVector { dividend: 1180591620717445403517, divisor: 454, expected_quot: 2600422072064857716, expected_rem: 453 };
}

pub fn checkDivVector172(): bool {
    let v = divVector172();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector173(): DivTestVector {
    return DivTestVector { dividend: 1180591620717445503508, divisor: 605, expected_quot: 1951391108623876865, expected_rem: 183 };
}

pub fn checkDivVector173(): bool {
    let v = divVector173();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector174(): DivTestVector {
    return DivTestVector { dividend: 1180591620717445603499, divisor: 756, expected_quot: 1561629127933129105, expected_rem: 119 };
}

pub fn checkDivVector174(): bool {
    let v = divVector174();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector175(): DivTestVector {
    return DivTestVector { dividend: 1180591620717445703490, divisor: 907, expected_quot: 1301644565289355792, expected_rem: 146 };
}

pub fn checkDivVector175(): bool {
    let v = divVector175();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector176(): DivTestVector {
    return DivTestVector { dividend: 1180591620717446303529, divisor: 315, expected_quot: 3747909907039512074, expected_rem: 219 };
}

pub fn checkDivVector176(): bool {
    let v = divVector176();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector177(): DivTestVector {
    return DivTestVector { dividend: 1180591620717446403520, divisor: 472, expected_quot: 2501253433723403397, expected_rem: 136 };
}

pub fn checkDivVector177(): bool {
    let v = divVector177();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector178(): DivTestVector {
    return DivTestVector { dividend: 1180591620717446503511, divisor: 629, expected_quot: 1876934214177180450, expected_rem: 461 };
}

pub fn checkDivVector178(): bool {
    let v = divVector178();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector179(): DivTestVector {
    return DivTestVector { dividend: 1180591620717446603502, divisor: 786, expected_quot: 1502024962744843007, expected_rem: 0 };
}

pub fn checkDivVector179(): bool {
    let v = divVector179();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector180(): DivTestVector {
    return DivTestVector { dividend: 1180591620717446703493, divisor: 943, expected_quot: 1251952938194535210, expected_rem: 463 };
}

pub fn checkDivVector180(): bool {
    let v = divVector180();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector181(): DivTestVector {
    return DivTestVector { dividend: 1180591620717447303532, divisor: 327, expected_quot: 3610371928799533038, expected_rem: 106 };
}

pub fn checkDivVector181(): bool {
    let v = divVector181();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector182(): DivTestVector {
    return DivTestVector { dividend: 1180591620717447403523, divisor: 490, expected_quot: 2409370654525402864, expected_rem: 163 };
}

pub fn checkDivVector182(): bool {
    let v = divVector182();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector183(): DivTestVector {
    return DivTestVector { dividend: 1180591620717447503514, divisor: 653, expected_quot: 1807950414574957892, expected_rem: 38 };
}

pub fn checkDivVector183(): bool {
    let v = divVector183();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector184(): DivTestVector {
    return DivTestVector { dividend: 1180591620717447603505, divisor: 816, expected_quot: 1446803456761577945, expected_rem: 385 };
}

pub fn checkDivVector184(): bool {
    let v = divVector184();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector185(): DivTestVector {
    return DivTestVector { dividend: 1180591620717447703496, divisor: 979, expected_quot: 1205915853643971096, expected_rem: 512 };
}

pub fn checkDivVector185(): bool {
    let v = divVector185();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector186(): DivTestVector {
    return DivTestVector { dividend: 1180591620717448303535, divisor: 335, expected_quot: 3524154091693875532, expected_rem: 315 };
}

pub fn checkDivVector186(): bool {
    let v = divVector186();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector187(): DivTestVector {
    return DivTestVector { dividend: 1180591620717448403526, divisor: 502, expected_quot: 2351776136887347417, expected_rem: 192 };
}

pub fn checkDivVector187(): bool {
    let v = divVector187();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector188(): DivTestVector {
    return DivTestVector { dividend: 1180591620717448503517, divisor: 669, expected_quot: 1764710942776455162, expected_rem: 139 };
}

pub fn checkDivVector188(): bool {
    let v = divVector188();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector189(): DivTestVector {
    return DivTestVector { dividend: 1180591620717448603508, divisor: 836, expected_quot: 1412190933872546176, expected_rem: 372 };
}

pub fn checkDivVector189(): bool {
    let v = divVector189();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector190(): DivTestVector {
    return DivTestVector { dividend: 1180591620717448703499, divisor: 1003, expected_quot: 1177060439399250950, expected_rem: 649 };
}

pub fn checkDivVector190(): bool {
    let v = divVector190();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector191(): DivTestVector {
    return DivTestVector { dividend: 1180591620717449303538, divisor: 347, expected_quot: 3402281327715992229, expected_rem: 75 };
}

pub fn checkDivVector191(): bool {
    let v = divVector191();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector192(): DivTestVector {
    return DivTestVector { dividend: 1180591620717449403529, divisor: 520, expected_quot: 2270368501379710391, expected_rem: 209 };
}

pub fn checkDivVector192(): bool {
    let v = divVector192();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector193(): DivTestVector {
    return DivTestVector { dividend: 1180591620717449503520, divisor: 693, expected_quot: 1703595412290691924, expected_rem: 188 };
}

pub fn checkDivVector193(): bool {
    let v = divVector193();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector194(): DivTestVector {
    return DivTestVector { dividend: 1180591620717449603511, divisor: 866, expected_quot: 1363269769881581528, expected_rem: 263 };
}

pub fn checkDivVector194(): bool {
    let v = divVector194();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector195(): DivTestVector {
    return DivTestVector { dividend: 1180591620717449703502, divisor: 1039, expected_quot: 1136276824559624353, expected_rem: 735 };
}

pub fn checkDivVector195(): bool {
    let v = divVector195();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector196(): DivTestVector {
    return DivTestVector { dividend: 1180591620717450303541, divisor: 359, expected_quot: 3288556046566713937, expected_rem: 158 };
}

pub fn checkDivVector196(): bool {
    let v = divVector196();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector197(): DivTestVector {
    return DivTestVector { dividend: 1180591620717450403532, divisor: 538, expected_quot: 2194408216946933835, expected_rem: 302 };
}

pub fn checkDivVector197(): bool {
    let v = divVector197();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector198(): DivTestVector {
    return DivTestVector { dividend: 1180591620717450503523, divisor: 717, expected_quot: 1646571298071758024, expected_rem: 315 };
}

pub fn checkDivVector198(): bool {
    let v = divVector198();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector199(): DivTestVector {
    return DivTestVector { dividend: 1180591620717450603514, divisor: 896, expected_quot: 1317624576693583262, expected_rem: 762 };
}

pub fn checkDivVector199(): bool {
    let v = divVector199();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn divVector200(): DivTestVector {
    return DivTestVector { dividend: 1180591620717450703505, divisor: 1075, expected_quot: 1098224763458093677, expected_rem: 730 };
}

pub fn checkDivVector200(): bool {
    let v = divVector200();
    let dr = udivmodti4(v.dividend, v.divisor);
    return dr.quot == v.expected_quot && dr.rem == v.expected_rem;
}

pub fn verifySampleDivVectors(): bool {
    return checkDivVector1() && checkDivVector10() && checkDivVector50() && checkDivVector100() && checkDivVector200();
}

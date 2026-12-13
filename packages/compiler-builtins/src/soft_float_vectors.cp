// packages/compiler-builtins/src/soft_float_vectors.cp — IEEE-754 f16/f32/f64/f128 Conversion & Arithmetic Verification Suite

const std = @import("std");
import { SoftF16, SoftF128, nextafterF64, nextafterF32, ulpDistanceF64, ulpDistanceF32 } from "./soft_float_ieee.cp";
import { powidf2, powisf2, eqdf2, ltdf2, gtdf2 } from "./float_ops.cp";

pub struct FloatConvVector {
    pub id: u32;
    pub val_f64: f64;
    pub exp_pow2: f64;
    pub exp_pow3: f64;
}

pub fn floatVec1(): FloatConvVector {
    return FloatConvVector { id: 1, val_f64: 0.25, exp_pow2: 0.0625, exp_pow3: 0.015625 };
}

pub fn checkFloatVec1(): bool {
    let v = floatVec1();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec2(): FloatConvVector {
    return FloatConvVector { id: 2, val_f64: 0.5, exp_pow2: 0.25, exp_pow3: 0.125 };
}

pub fn checkFloatVec2(): bool {
    let v = floatVec2();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec3(): FloatConvVector {
    return FloatConvVector { id: 3, val_f64: 0.75, exp_pow2: 0.5625, exp_pow3: 0.421875 };
}

pub fn checkFloatVec3(): bool {
    let v = floatVec3();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec4(): FloatConvVector {
    return FloatConvVector { id: 4, val_f64: 1.0, exp_pow2: 1.0, exp_pow3: 1.0 };
}

pub fn checkFloatVec4(): bool {
    let v = floatVec4();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec5(): FloatConvVector {
    return FloatConvVector { id: 5, val_f64: 1.25, exp_pow2: 1.5625, exp_pow3: 1.953125 };
}

pub fn checkFloatVec5(): bool {
    let v = floatVec5();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec6(): FloatConvVector {
    return FloatConvVector { id: 6, val_f64: 1.5, exp_pow2: 2.25, exp_pow3: 3.375 };
}

pub fn checkFloatVec6(): bool {
    let v = floatVec6();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec7(): FloatConvVector {
    return FloatConvVector { id: 7, val_f64: 1.75, exp_pow2: 3.0625, exp_pow3: 5.359375 };
}

pub fn checkFloatVec7(): bool {
    let v = floatVec7();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec8(): FloatConvVector {
    return FloatConvVector { id: 8, val_f64: 2.0, exp_pow2: 4.0, exp_pow3: 8.0 };
}

pub fn checkFloatVec8(): bool {
    let v = floatVec8();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec9(): FloatConvVector {
    return FloatConvVector { id: 9, val_f64: 2.25, exp_pow2: 5.0625, exp_pow3: 11.390625 };
}

pub fn checkFloatVec9(): bool {
    let v = floatVec9();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec10(): FloatConvVector {
    return FloatConvVector { id: 10, val_f64: 2.5, exp_pow2: 6.25, exp_pow3: 15.625 };
}

pub fn checkFloatVec10(): bool {
    let v = floatVec10();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec11(): FloatConvVector {
    return FloatConvVector { id: 11, val_f64: 2.75, exp_pow2: 7.5625, exp_pow3: 20.796875 };
}

pub fn checkFloatVec11(): bool {
    let v = floatVec11();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec12(): FloatConvVector {
    return FloatConvVector { id: 12, val_f64: 3.0, exp_pow2: 9.0, exp_pow3: 27.0 };
}

pub fn checkFloatVec12(): bool {
    let v = floatVec12();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec13(): FloatConvVector {
    return FloatConvVector { id: 13, val_f64: 3.25, exp_pow2: 10.5625, exp_pow3: 34.328125 };
}

pub fn checkFloatVec13(): bool {
    let v = floatVec13();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec14(): FloatConvVector {
    return FloatConvVector { id: 14, val_f64: 3.5, exp_pow2: 12.25, exp_pow3: 42.875 };
}

pub fn checkFloatVec14(): bool {
    let v = floatVec14();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec15(): FloatConvVector {
    return FloatConvVector { id: 15, val_f64: 3.75, exp_pow2: 14.0625, exp_pow3: 52.734375 };
}

pub fn checkFloatVec15(): bool {
    let v = floatVec15();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec16(): FloatConvVector {
    return FloatConvVector { id: 16, val_f64: 4.0, exp_pow2: 16.0, exp_pow3: 64.0 };
}

pub fn checkFloatVec16(): bool {
    let v = floatVec16();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec17(): FloatConvVector {
    return FloatConvVector { id: 17, val_f64: 4.25, exp_pow2: 18.0625, exp_pow3: 76.765625 };
}

pub fn checkFloatVec17(): bool {
    let v = floatVec17();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec18(): FloatConvVector {
    return FloatConvVector { id: 18, val_f64: 4.5, exp_pow2: 20.25, exp_pow3: 91.125 };
}

pub fn checkFloatVec18(): bool {
    let v = floatVec18();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec19(): FloatConvVector {
    return FloatConvVector { id: 19, val_f64: 4.75, exp_pow2: 22.5625, exp_pow3: 107.171875 };
}

pub fn checkFloatVec19(): bool {
    let v = floatVec19();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec20(): FloatConvVector {
    return FloatConvVector { id: 20, val_f64: 5.0, exp_pow2: 25.0, exp_pow3: 125.0 };
}

pub fn checkFloatVec20(): bool {
    let v = floatVec20();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec21(): FloatConvVector {
    return FloatConvVector { id: 21, val_f64: 5.25, exp_pow2: 27.5625, exp_pow3: 144.703125 };
}

pub fn checkFloatVec21(): bool {
    let v = floatVec21();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec22(): FloatConvVector {
    return FloatConvVector { id: 22, val_f64: 5.5, exp_pow2: 30.25, exp_pow3: 166.375 };
}

pub fn checkFloatVec22(): bool {
    let v = floatVec22();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec23(): FloatConvVector {
    return FloatConvVector { id: 23, val_f64: 5.75, exp_pow2: 33.0625, exp_pow3: 190.109375 };
}

pub fn checkFloatVec23(): bool {
    let v = floatVec23();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec24(): FloatConvVector {
    return FloatConvVector { id: 24, val_f64: 6.0, exp_pow2: 36.0, exp_pow3: 216.0 };
}

pub fn checkFloatVec24(): bool {
    let v = floatVec24();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec25(): FloatConvVector {
    return FloatConvVector { id: 25, val_f64: 6.25, exp_pow2: 39.0625, exp_pow3: 244.140625 };
}

pub fn checkFloatVec25(): bool {
    let v = floatVec25();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec26(): FloatConvVector {
    return FloatConvVector { id: 26, val_f64: 6.5, exp_pow2: 42.25, exp_pow3: 274.625 };
}

pub fn checkFloatVec26(): bool {
    let v = floatVec26();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec27(): FloatConvVector {
    return FloatConvVector { id: 27, val_f64: 6.75, exp_pow2: 45.5625, exp_pow3: 307.546875 };
}

pub fn checkFloatVec27(): bool {
    let v = floatVec27();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec28(): FloatConvVector {
    return FloatConvVector { id: 28, val_f64: 7.0, exp_pow2: 49.0, exp_pow3: 343.0 };
}

pub fn checkFloatVec28(): bool {
    let v = floatVec28();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec29(): FloatConvVector {
    return FloatConvVector { id: 29, val_f64: 7.25, exp_pow2: 52.5625, exp_pow3: 381.078125 };
}

pub fn checkFloatVec29(): bool {
    let v = floatVec29();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec30(): FloatConvVector {
    return FloatConvVector { id: 30, val_f64: 7.5, exp_pow2: 56.25, exp_pow3: 421.875 };
}

pub fn checkFloatVec30(): bool {
    let v = floatVec30();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec31(): FloatConvVector {
    return FloatConvVector { id: 31, val_f64: 7.75, exp_pow2: 60.0625, exp_pow3: 465.484375 };
}

pub fn checkFloatVec31(): bool {
    let v = floatVec31();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec32(): FloatConvVector {
    return FloatConvVector { id: 32, val_f64: 8.0, exp_pow2: 64.0, exp_pow3: 512.0 };
}

pub fn checkFloatVec32(): bool {
    let v = floatVec32();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec33(): FloatConvVector {
    return FloatConvVector { id: 33, val_f64: 8.25, exp_pow2: 68.0625, exp_pow3: 561.515625 };
}

pub fn checkFloatVec33(): bool {
    let v = floatVec33();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec34(): FloatConvVector {
    return FloatConvVector { id: 34, val_f64: 8.5, exp_pow2: 72.25, exp_pow3: 614.125 };
}

pub fn checkFloatVec34(): bool {
    let v = floatVec34();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec35(): FloatConvVector {
    return FloatConvVector { id: 35, val_f64: 8.75, exp_pow2: 76.5625, exp_pow3: 669.921875 };
}

pub fn checkFloatVec35(): bool {
    let v = floatVec35();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec36(): FloatConvVector {
    return FloatConvVector { id: 36, val_f64: 9.0, exp_pow2: 81.0, exp_pow3: 729.0 };
}

pub fn checkFloatVec36(): bool {
    let v = floatVec36();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec37(): FloatConvVector {
    return FloatConvVector { id: 37, val_f64: 9.25, exp_pow2: 85.5625, exp_pow3: 791.453125 };
}

pub fn checkFloatVec37(): bool {
    let v = floatVec37();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec38(): FloatConvVector {
    return FloatConvVector { id: 38, val_f64: 9.5, exp_pow2: 90.25, exp_pow3: 857.375 };
}

pub fn checkFloatVec38(): bool {
    let v = floatVec38();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec39(): FloatConvVector {
    return FloatConvVector { id: 39, val_f64: 9.75, exp_pow2: 95.0625, exp_pow3: 926.859375 };
}

pub fn checkFloatVec39(): bool {
    let v = floatVec39();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec40(): FloatConvVector {
    return FloatConvVector { id: 40, val_f64: 10.0, exp_pow2: 100.0, exp_pow3: 1000.0 };
}

pub fn checkFloatVec40(): bool {
    let v = floatVec40();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec41(): FloatConvVector {
    return FloatConvVector { id: 41, val_f64: 10.25, exp_pow2: 105.0625, exp_pow3: 1076.890625 };
}

pub fn checkFloatVec41(): bool {
    let v = floatVec41();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec42(): FloatConvVector {
    return FloatConvVector { id: 42, val_f64: 10.5, exp_pow2: 110.25, exp_pow3: 1157.625 };
}

pub fn checkFloatVec42(): bool {
    let v = floatVec42();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec43(): FloatConvVector {
    return FloatConvVector { id: 43, val_f64: 10.75, exp_pow2: 115.5625, exp_pow3: 1242.296875 };
}

pub fn checkFloatVec43(): bool {
    let v = floatVec43();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec44(): FloatConvVector {
    return FloatConvVector { id: 44, val_f64: 11.0, exp_pow2: 121.0, exp_pow3: 1331.0 };
}

pub fn checkFloatVec44(): bool {
    let v = floatVec44();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec45(): FloatConvVector {
    return FloatConvVector { id: 45, val_f64: 11.25, exp_pow2: 126.5625, exp_pow3: 1423.828125 };
}

pub fn checkFloatVec45(): bool {
    let v = floatVec45();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec46(): FloatConvVector {
    return FloatConvVector { id: 46, val_f64: 11.5, exp_pow2: 132.25, exp_pow3: 1520.875 };
}

pub fn checkFloatVec46(): bool {
    let v = floatVec46();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec47(): FloatConvVector {
    return FloatConvVector { id: 47, val_f64: 11.75, exp_pow2: 138.0625, exp_pow3: 1622.234375 };
}

pub fn checkFloatVec47(): bool {
    let v = floatVec47();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec48(): FloatConvVector {
    return FloatConvVector { id: 48, val_f64: 12.0, exp_pow2: 144.0, exp_pow3: 1728.0 };
}

pub fn checkFloatVec48(): bool {
    let v = floatVec48();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec49(): FloatConvVector {
    return FloatConvVector { id: 49, val_f64: 12.25, exp_pow2: 150.0625, exp_pow3: 1838.265625 };
}

pub fn checkFloatVec49(): bool {
    let v = floatVec49();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec50(): FloatConvVector {
    return FloatConvVector { id: 50, val_f64: 12.5, exp_pow2: 156.25, exp_pow3: 1953.125 };
}

pub fn checkFloatVec50(): bool {
    let v = floatVec50();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec51(): FloatConvVector {
    return FloatConvVector { id: 51, val_f64: 12.75, exp_pow2: 162.5625, exp_pow3: 2072.671875 };
}

pub fn checkFloatVec51(): bool {
    let v = floatVec51();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec52(): FloatConvVector {
    return FloatConvVector { id: 52, val_f64: 13.0, exp_pow2: 169.0, exp_pow3: 2197.0 };
}

pub fn checkFloatVec52(): bool {
    let v = floatVec52();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec53(): FloatConvVector {
    return FloatConvVector { id: 53, val_f64: 13.25, exp_pow2: 175.5625, exp_pow3: 2326.203125 };
}

pub fn checkFloatVec53(): bool {
    let v = floatVec53();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec54(): FloatConvVector {
    return FloatConvVector { id: 54, val_f64: 13.5, exp_pow2: 182.25, exp_pow3: 2460.375 };
}

pub fn checkFloatVec54(): bool {
    let v = floatVec54();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec55(): FloatConvVector {
    return FloatConvVector { id: 55, val_f64: 13.75, exp_pow2: 189.0625, exp_pow3: 2599.609375 };
}

pub fn checkFloatVec55(): bool {
    let v = floatVec55();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec56(): FloatConvVector {
    return FloatConvVector { id: 56, val_f64: 14.0, exp_pow2: 196.0, exp_pow3: 2744.0 };
}

pub fn checkFloatVec56(): bool {
    let v = floatVec56();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec57(): FloatConvVector {
    return FloatConvVector { id: 57, val_f64: 14.25, exp_pow2: 203.0625, exp_pow3: 2893.640625 };
}

pub fn checkFloatVec57(): bool {
    let v = floatVec57();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec58(): FloatConvVector {
    return FloatConvVector { id: 58, val_f64: 14.5, exp_pow2: 210.25, exp_pow3: 3048.625 };
}

pub fn checkFloatVec58(): bool {
    let v = floatVec58();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec59(): FloatConvVector {
    return FloatConvVector { id: 59, val_f64: 14.75, exp_pow2: 217.5625, exp_pow3: 3209.046875 };
}

pub fn checkFloatVec59(): bool {
    let v = floatVec59();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec60(): FloatConvVector {
    return FloatConvVector { id: 60, val_f64: 15.0, exp_pow2: 225.0, exp_pow3: 3375.0 };
}

pub fn checkFloatVec60(): bool {
    let v = floatVec60();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec61(): FloatConvVector {
    return FloatConvVector { id: 61, val_f64: 15.25, exp_pow2: 232.5625, exp_pow3: 3546.578125 };
}

pub fn checkFloatVec61(): bool {
    let v = floatVec61();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec62(): FloatConvVector {
    return FloatConvVector { id: 62, val_f64: 15.5, exp_pow2: 240.25, exp_pow3: 3723.875 };
}

pub fn checkFloatVec62(): bool {
    let v = floatVec62();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec63(): FloatConvVector {
    return FloatConvVector { id: 63, val_f64: 15.75, exp_pow2: 248.0625, exp_pow3: 3906.984375 };
}

pub fn checkFloatVec63(): bool {
    let v = floatVec63();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec64(): FloatConvVector {
    return FloatConvVector { id: 64, val_f64: 16.0, exp_pow2: 256.0, exp_pow3: 4096.0 };
}

pub fn checkFloatVec64(): bool {
    let v = floatVec64();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec65(): FloatConvVector {
    return FloatConvVector { id: 65, val_f64: 16.25, exp_pow2: 264.0625, exp_pow3: 4291.015625 };
}

pub fn checkFloatVec65(): bool {
    let v = floatVec65();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec66(): FloatConvVector {
    return FloatConvVector { id: 66, val_f64: 16.5, exp_pow2: 272.25, exp_pow3: 4492.125 };
}

pub fn checkFloatVec66(): bool {
    let v = floatVec66();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec67(): FloatConvVector {
    return FloatConvVector { id: 67, val_f64: 16.75, exp_pow2: 280.5625, exp_pow3: 4699.421875 };
}

pub fn checkFloatVec67(): bool {
    let v = floatVec67();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec68(): FloatConvVector {
    return FloatConvVector { id: 68, val_f64: 17.0, exp_pow2: 289.0, exp_pow3: 4913.0 };
}

pub fn checkFloatVec68(): bool {
    let v = floatVec68();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec69(): FloatConvVector {
    return FloatConvVector { id: 69, val_f64: 17.25, exp_pow2: 297.5625, exp_pow3: 5132.953125 };
}

pub fn checkFloatVec69(): bool {
    let v = floatVec69();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec70(): FloatConvVector {
    return FloatConvVector { id: 70, val_f64: 17.5, exp_pow2: 306.25, exp_pow3: 5359.375 };
}

pub fn checkFloatVec70(): bool {
    let v = floatVec70();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec71(): FloatConvVector {
    return FloatConvVector { id: 71, val_f64: 17.75, exp_pow2: 315.0625, exp_pow3: 5592.359375 };
}

pub fn checkFloatVec71(): bool {
    let v = floatVec71();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec72(): FloatConvVector {
    return FloatConvVector { id: 72, val_f64: 18.0, exp_pow2: 324.0, exp_pow3: 5832.0 };
}

pub fn checkFloatVec72(): bool {
    let v = floatVec72();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec73(): FloatConvVector {
    return FloatConvVector { id: 73, val_f64: 18.25, exp_pow2: 333.0625, exp_pow3: 6078.390625 };
}

pub fn checkFloatVec73(): bool {
    let v = floatVec73();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec74(): FloatConvVector {
    return FloatConvVector { id: 74, val_f64: 18.5, exp_pow2: 342.25, exp_pow3: 6331.625 };
}

pub fn checkFloatVec74(): bool {
    let v = floatVec74();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec75(): FloatConvVector {
    return FloatConvVector { id: 75, val_f64: 18.75, exp_pow2: 351.5625, exp_pow3: 6591.796875 };
}

pub fn checkFloatVec75(): bool {
    let v = floatVec75();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec76(): FloatConvVector {
    return FloatConvVector { id: 76, val_f64: 19.0, exp_pow2: 361.0, exp_pow3: 6859.0 };
}

pub fn checkFloatVec76(): bool {
    let v = floatVec76();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec77(): FloatConvVector {
    return FloatConvVector { id: 77, val_f64: 19.25, exp_pow2: 370.5625, exp_pow3: 7133.328125 };
}

pub fn checkFloatVec77(): bool {
    let v = floatVec77();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec78(): FloatConvVector {
    return FloatConvVector { id: 78, val_f64: 19.5, exp_pow2: 380.25, exp_pow3: 7414.875 };
}

pub fn checkFloatVec78(): bool {
    let v = floatVec78();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec79(): FloatConvVector {
    return FloatConvVector { id: 79, val_f64: 19.75, exp_pow2: 390.0625, exp_pow3: 7703.734375 };
}

pub fn checkFloatVec79(): bool {
    let v = floatVec79();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec80(): FloatConvVector {
    return FloatConvVector { id: 80, val_f64: 20.0, exp_pow2: 400.0, exp_pow3: 8000.0 };
}

pub fn checkFloatVec80(): bool {
    let v = floatVec80();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec81(): FloatConvVector {
    return FloatConvVector { id: 81, val_f64: 20.25, exp_pow2: 410.0625, exp_pow3: 8303.765625 };
}

pub fn checkFloatVec81(): bool {
    let v = floatVec81();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec82(): FloatConvVector {
    return FloatConvVector { id: 82, val_f64: 20.5, exp_pow2: 420.25, exp_pow3: 8615.125 };
}

pub fn checkFloatVec82(): bool {
    let v = floatVec82();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec83(): FloatConvVector {
    return FloatConvVector { id: 83, val_f64: 20.75, exp_pow2: 430.5625, exp_pow3: 8934.171875 };
}

pub fn checkFloatVec83(): bool {
    let v = floatVec83();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec84(): FloatConvVector {
    return FloatConvVector { id: 84, val_f64: 21.0, exp_pow2: 441.0, exp_pow3: 9261.0 };
}

pub fn checkFloatVec84(): bool {
    let v = floatVec84();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec85(): FloatConvVector {
    return FloatConvVector { id: 85, val_f64: 21.25, exp_pow2: 451.5625, exp_pow3: 9595.703125 };
}

pub fn checkFloatVec85(): bool {
    let v = floatVec85();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec86(): FloatConvVector {
    return FloatConvVector { id: 86, val_f64: 21.5, exp_pow2: 462.25, exp_pow3: 9938.375 };
}

pub fn checkFloatVec86(): bool {
    let v = floatVec86();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec87(): FloatConvVector {
    return FloatConvVector { id: 87, val_f64: 21.75, exp_pow2: 473.0625, exp_pow3: 10289.109375 };
}

pub fn checkFloatVec87(): bool {
    let v = floatVec87();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec88(): FloatConvVector {
    return FloatConvVector { id: 88, val_f64: 22.0, exp_pow2: 484.0, exp_pow3: 10648.0 };
}

pub fn checkFloatVec88(): bool {
    let v = floatVec88();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec89(): FloatConvVector {
    return FloatConvVector { id: 89, val_f64: 22.25, exp_pow2: 495.0625, exp_pow3: 11015.140625 };
}

pub fn checkFloatVec89(): bool {
    let v = floatVec89();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec90(): FloatConvVector {
    return FloatConvVector { id: 90, val_f64: 22.5, exp_pow2: 506.25, exp_pow3: 11390.625 };
}

pub fn checkFloatVec90(): bool {
    let v = floatVec90();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec91(): FloatConvVector {
    return FloatConvVector { id: 91, val_f64: 22.75, exp_pow2: 517.5625, exp_pow3: 11774.546875 };
}

pub fn checkFloatVec91(): bool {
    let v = floatVec91();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec92(): FloatConvVector {
    return FloatConvVector { id: 92, val_f64: 23.0, exp_pow2: 529.0, exp_pow3: 12167.0 };
}

pub fn checkFloatVec92(): bool {
    let v = floatVec92();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec93(): FloatConvVector {
    return FloatConvVector { id: 93, val_f64: 23.25, exp_pow2: 540.5625, exp_pow3: 12568.078125 };
}

pub fn checkFloatVec93(): bool {
    let v = floatVec93();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec94(): FloatConvVector {
    return FloatConvVector { id: 94, val_f64: 23.5, exp_pow2: 552.25, exp_pow3: 12977.875 };
}

pub fn checkFloatVec94(): bool {
    let v = floatVec94();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec95(): FloatConvVector {
    return FloatConvVector { id: 95, val_f64: 23.75, exp_pow2: 564.0625, exp_pow3: 13396.484375 };
}

pub fn checkFloatVec95(): bool {
    let v = floatVec95();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec96(): FloatConvVector {
    return FloatConvVector { id: 96, val_f64: 24.0, exp_pow2: 576.0, exp_pow3: 13824.0 };
}

pub fn checkFloatVec96(): bool {
    let v = floatVec96();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec97(): FloatConvVector {
    return FloatConvVector { id: 97, val_f64: 24.25, exp_pow2: 588.0625, exp_pow3: 14260.515625 };
}

pub fn checkFloatVec97(): bool {
    let v = floatVec97();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec98(): FloatConvVector {
    return FloatConvVector { id: 98, val_f64: 24.5, exp_pow2: 600.25, exp_pow3: 14706.125 };
}

pub fn checkFloatVec98(): bool {
    let v = floatVec98();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec99(): FloatConvVector {
    return FloatConvVector { id: 99, val_f64: 24.75, exp_pow2: 612.5625, exp_pow3: 15160.921875 };
}

pub fn checkFloatVec99(): bool {
    let v = floatVec99();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec100(): FloatConvVector {
    return FloatConvVector { id: 100, val_f64: 25.0, exp_pow2: 625.0, exp_pow3: 15625.0 };
}

pub fn checkFloatVec100(): bool {
    let v = floatVec100();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec101(): FloatConvVector {
    return FloatConvVector { id: 101, val_f64: 25.25, exp_pow2: 637.5625, exp_pow3: 16098.453125 };
}

pub fn checkFloatVec101(): bool {
    let v = floatVec101();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec102(): FloatConvVector {
    return FloatConvVector { id: 102, val_f64: 25.5, exp_pow2: 650.25, exp_pow3: 16581.375 };
}

pub fn checkFloatVec102(): bool {
    let v = floatVec102();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec103(): FloatConvVector {
    return FloatConvVector { id: 103, val_f64: 25.75, exp_pow2: 663.0625, exp_pow3: 17073.859375 };
}

pub fn checkFloatVec103(): bool {
    let v = floatVec103();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec104(): FloatConvVector {
    return FloatConvVector { id: 104, val_f64: 26.0, exp_pow2: 676.0, exp_pow3: 17576.0 };
}

pub fn checkFloatVec104(): bool {
    let v = floatVec104();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec105(): FloatConvVector {
    return FloatConvVector { id: 105, val_f64: 26.25, exp_pow2: 689.0625, exp_pow3: 18087.890625 };
}

pub fn checkFloatVec105(): bool {
    let v = floatVec105();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec106(): FloatConvVector {
    return FloatConvVector { id: 106, val_f64: 26.5, exp_pow2: 702.25, exp_pow3: 18609.625 };
}

pub fn checkFloatVec106(): bool {
    let v = floatVec106();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec107(): FloatConvVector {
    return FloatConvVector { id: 107, val_f64: 26.75, exp_pow2: 715.5625, exp_pow3: 19141.296875 };
}

pub fn checkFloatVec107(): bool {
    let v = floatVec107();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec108(): FloatConvVector {
    return FloatConvVector { id: 108, val_f64: 27.0, exp_pow2: 729.0, exp_pow3: 19683.0 };
}

pub fn checkFloatVec108(): bool {
    let v = floatVec108();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec109(): FloatConvVector {
    return FloatConvVector { id: 109, val_f64: 27.25, exp_pow2: 742.5625, exp_pow3: 20234.828125 };
}

pub fn checkFloatVec109(): bool {
    let v = floatVec109();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec110(): FloatConvVector {
    return FloatConvVector { id: 110, val_f64: 27.5, exp_pow2: 756.25, exp_pow3: 20796.875 };
}

pub fn checkFloatVec110(): bool {
    let v = floatVec110();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec111(): FloatConvVector {
    return FloatConvVector { id: 111, val_f64: 27.75, exp_pow2: 770.0625, exp_pow3: 21369.234375 };
}

pub fn checkFloatVec111(): bool {
    let v = floatVec111();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec112(): FloatConvVector {
    return FloatConvVector { id: 112, val_f64: 28.0, exp_pow2: 784.0, exp_pow3: 21952.0 };
}

pub fn checkFloatVec112(): bool {
    let v = floatVec112();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec113(): FloatConvVector {
    return FloatConvVector { id: 113, val_f64: 28.25, exp_pow2: 798.0625, exp_pow3: 22545.265625 };
}

pub fn checkFloatVec113(): bool {
    let v = floatVec113();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec114(): FloatConvVector {
    return FloatConvVector { id: 114, val_f64: 28.5, exp_pow2: 812.25, exp_pow3: 23149.125 };
}

pub fn checkFloatVec114(): bool {
    let v = floatVec114();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec115(): FloatConvVector {
    return FloatConvVector { id: 115, val_f64: 28.75, exp_pow2: 826.5625, exp_pow3: 23763.671875 };
}

pub fn checkFloatVec115(): bool {
    let v = floatVec115();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec116(): FloatConvVector {
    return FloatConvVector { id: 116, val_f64: 29.0, exp_pow2: 841.0, exp_pow3: 24389.0 };
}

pub fn checkFloatVec116(): bool {
    let v = floatVec116();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec117(): FloatConvVector {
    return FloatConvVector { id: 117, val_f64: 29.25, exp_pow2: 855.5625, exp_pow3: 25025.203125 };
}

pub fn checkFloatVec117(): bool {
    let v = floatVec117();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec118(): FloatConvVector {
    return FloatConvVector { id: 118, val_f64: 29.5, exp_pow2: 870.25, exp_pow3: 25672.375 };
}

pub fn checkFloatVec118(): bool {
    let v = floatVec118();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec119(): FloatConvVector {
    return FloatConvVector { id: 119, val_f64: 29.75, exp_pow2: 885.0625, exp_pow3: 26330.609375 };
}

pub fn checkFloatVec119(): bool {
    let v = floatVec119();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec120(): FloatConvVector {
    return FloatConvVector { id: 120, val_f64: 30.0, exp_pow2: 900.0, exp_pow3: 27000.0 };
}

pub fn checkFloatVec120(): bool {
    let v = floatVec120();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec121(): FloatConvVector {
    return FloatConvVector { id: 121, val_f64: 30.25, exp_pow2: 915.0625, exp_pow3: 27680.640625 };
}

pub fn checkFloatVec121(): bool {
    let v = floatVec121();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec122(): FloatConvVector {
    return FloatConvVector { id: 122, val_f64: 30.5, exp_pow2: 930.25, exp_pow3: 28372.625 };
}

pub fn checkFloatVec122(): bool {
    let v = floatVec122();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec123(): FloatConvVector {
    return FloatConvVector { id: 123, val_f64: 30.75, exp_pow2: 945.5625, exp_pow3: 29076.046875 };
}

pub fn checkFloatVec123(): bool {
    let v = floatVec123();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec124(): FloatConvVector {
    return FloatConvVector { id: 124, val_f64: 31.0, exp_pow2: 961.0, exp_pow3: 29791.0 };
}

pub fn checkFloatVec124(): bool {
    let v = floatVec124();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec125(): FloatConvVector {
    return FloatConvVector { id: 125, val_f64: 31.25, exp_pow2: 976.5625, exp_pow3: 30517.578125 };
}

pub fn checkFloatVec125(): bool {
    let v = floatVec125();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec126(): FloatConvVector {
    return FloatConvVector { id: 126, val_f64: 31.5, exp_pow2: 992.25, exp_pow3: 31255.875 };
}

pub fn checkFloatVec126(): bool {
    let v = floatVec126();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec127(): FloatConvVector {
    return FloatConvVector { id: 127, val_f64: 31.75, exp_pow2: 1008.0625, exp_pow3: 32005.984375 };
}

pub fn checkFloatVec127(): bool {
    let v = floatVec127();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec128(): FloatConvVector {
    return FloatConvVector { id: 128, val_f64: 32.0, exp_pow2: 1024.0, exp_pow3: 32768.0 };
}

pub fn checkFloatVec128(): bool {
    let v = floatVec128();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec129(): FloatConvVector {
    return FloatConvVector { id: 129, val_f64: 32.25, exp_pow2: 1040.0625, exp_pow3: 33542.015625 };
}

pub fn checkFloatVec129(): bool {
    let v = floatVec129();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn floatVec130(): FloatConvVector {
    return FloatConvVector { id: 130, val_f64: 32.5, exp_pow2: 1056.25, exp_pow3: 34328.125 };
}

pub fn checkFloatVec130(): bool {
    let v = floatVec130();
    let p2 = powidf2(v.val_f64, 2);
    let sf128 = SoftF128.fromF64(v.val_f64);
    let back = sf128.toF64();
    return @abs(p2 - v.exp_pow2) <= 1.0e-9 && @abs(back - v.val_f64) <= 1.0e-12;
}

pub fn verifySampleFloatVectors(): bool {
    return checkFloatVec1() && checkFloatVec10() && checkFloatVec50() && checkFloatVec100() && checkFloatVec130();
}

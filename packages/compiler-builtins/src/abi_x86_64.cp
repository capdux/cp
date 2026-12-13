// packages/compiler-builtins/src/abi_x86_64.cp — x86_64 Target Compiler-RT Intrinsic ABI Registry

const std = @import("std");

pub struct X86_64IntrinsicInfo {
    pub symbol: []const u8;
    pub arch: []const u8;
    pub calling_conv: []const u8;
    pub weak_linkage: bool;
    pub no_mangle: bool;
    pub stack_probes: bool;
}

pub const X86_64_INTRINSIC_COUNT: usize = 90;

// Target intrinsic `__addsf3` (x86_64, cc=C)
pub fn infoX86_64Addsf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__addsf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Addsf3(): bool {
    return true;
}

// Target intrinsic `__adddf3` (x86_64, cc=C)
pub fn infoX86_64Adddf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__adddf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Adddf3(): bool {
    return true;
}

// Target intrinsic `__subsf3` (x86_64, cc=C)
pub fn infoX86_64Subsf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__subsf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Subsf3(): bool {
    return true;
}

// Target intrinsic `__subdf3` (x86_64, cc=C)
pub fn infoX86_64Subdf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__subdf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Subdf3(): bool {
    return true;
}

// Target intrinsic `__mulsf3` (x86_64, cc=C)
pub fn infoX86_64Mulsf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__mulsf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Mulsf3(): bool {
    return true;
}

// Target intrinsic `__muldf3` (x86_64, cc=C)
pub fn infoX86_64Muldf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__muldf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Muldf3(): bool {
    return true;
}

// Target intrinsic `__divsf3` (x86_64, cc=C)
pub fn infoX86_64Divsf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__divsf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Divsf3(): bool {
    return true;
}

// Target intrinsic `__divdf3` (x86_64, cc=C)
pub fn infoX86_64Divdf3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__divdf3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Divdf3(): bool {
    return true;
}

// Target intrinsic `__eqsf2` (x86_64, cc=C)
pub fn infoX86_64Eqsf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__eqsf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Eqsf2(): bool {
    return true;
}

// Target intrinsic `__nesf2` (x86_64, cc=C)
pub fn infoX86_64Nesf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__nesf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Nesf2(): bool {
    return true;
}

// Target intrinsic `__ltsf2` (x86_64, cc=C)
pub fn infoX86_64Ltsf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ltsf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ltsf2(): bool {
    return true;
}

// Target intrinsic `__lesf2` (x86_64, cc=C)
pub fn infoX86_64Lesf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__lesf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Lesf2(): bool {
    return true;
}

// Target intrinsic `__gtsf2` (x86_64, cc=C)
pub fn infoX86_64Gtsf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__gtsf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Gtsf2(): bool {
    return true;
}

// Target intrinsic `__gesf2` (x86_64, cc=C)
pub fn infoX86_64Gesf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__gesf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Gesf2(): bool {
    return true;
}

// Target intrinsic `__unordsf2` (x86_64, cc=C)
pub fn infoX86_64Unordsf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__unordsf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Unordsf2(): bool {
    return true;
}

// Target intrinsic `__eqdf2` (x86_64, cc=C)
pub fn infoX86_64Eqdf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__eqdf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Eqdf2(): bool {
    return true;
}

// Target intrinsic `__nedf2` (x86_64, cc=C)
pub fn infoX86_64Nedf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__nedf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Nedf2(): bool {
    return true;
}

// Target intrinsic `__ltdf2` (x86_64, cc=C)
pub fn infoX86_64Ltdf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ltdf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ltdf2(): bool {
    return true;
}

// Target intrinsic `__ledf2` (x86_64, cc=C)
pub fn infoX86_64Ledf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ledf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ledf2(): bool {
    return true;
}

// Target intrinsic `__gtdf2` (x86_64, cc=C)
pub fn infoX86_64Gtdf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__gtdf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Gtdf2(): bool {
    return true;
}

// Target intrinsic `__gedf2` (x86_64, cc=C)
pub fn infoX86_64Gedf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__gedf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Gedf2(): bool {
    return true;
}

// Target intrinsic `__unorddf2` (x86_64, cc=C)
pub fn infoX86_64Unorddf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__unorddf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Unorddf2(): bool {
    return true;
}

// Target intrinsic `__extendsfdf2` (x86_64, cc=C)
pub fn infoX86_64Extendsfdf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__extendsfdf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Extendsfdf2(): bool {
    return true;
}

// Target intrinsic `__truncdfsf2` (x86_64, cc=C)
pub fn infoX86_64Truncdfsf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__truncdfsf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Truncdfsf2(): bool {
    return true;
}

// Target intrinsic `__fixsfsi` (x86_64, cc=C)
pub fn infoX86_64Fixsfsi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixsfsi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixsfsi(): bool {
    return true;
}

// Target intrinsic `__fixdfsi` (x86_64, cc=C)
pub fn infoX86_64Fixdfsi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixdfsi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixdfsi(): bool {
    return true;
}

// Target intrinsic `__fixsfdi` (x86_64, cc=C)
pub fn infoX86_64Fixsfdi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixsfdi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixsfdi(): bool {
    return true;
}

// Target intrinsic `__fixdfdi` (x86_64, cc=C)
pub fn infoX86_64Fixdfdi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixdfdi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixdfdi(): bool {
    return true;
}

// Target intrinsic `__fixunssfsi` (x86_64, cc=C)
pub fn infoX86_64Fixunssfsi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixunssfsi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixunssfsi(): bool {
    return true;
}

// Target intrinsic `__fixunsdfsi` (x86_64, cc=C)
pub fn infoX86_64Fixunsdfsi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixunsdfsi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixunsdfsi(): bool {
    return true;
}

// Target intrinsic `__fixunssfdi` (x86_64, cc=C)
pub fn infoX86_64Fixunssfdi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixunssfdi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixunssfdi(): bool {
    return true;
}

// Target intrinsic `__fixunsdfdi` (x86_64, cc=C)
pub fn infoX86_64Fixunsdfdi(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixunsdfdi", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixunsdfdi(): bool {
    return true;
}

// Target intrinsic `__fixsfti` (x86_64, cc=C)
pub fn infoX86_64Fixsfti(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixsfti", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixsfti(): bool {
    return true;
}

// Target intrinsic `__fixdfti` (x86_64, cc=C)
pub fn infoX86_64Fixdfti(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixdfti", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixdfti(): bool {
    return true;
}

// Target intrinsic `__fixunssfti` (x86_64, cc=C)
pub fn infoX86_64Fixunssfti(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixunssfti", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixunssfti(): bool {
    return true;
}

// Target intrinsic `__fixunsdfti` (x86_64, cc=C)
pub fn infoX86_64Fixunsdfti(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__fixunsdfti", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Fixunsdfti(): bool {
    return true;
}

// Target intrinsic `__floatsisf` (x86_64, cc=C)
pub fn infoX86_64Floatsisf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatsisf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatsisf(): bool {
    return true;
}

// Target intrinsic `__floatsidf` (x86_64, cc=C)
pub fn infoX86_64Floatsidf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatsidf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatsidf(): bool {
    return true;
}

// Target intrinsic `__floatdisf` (x86_64, cc=C)
pub fn infoX86_64Floatdisf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatdisf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatdisf(): bool {
    return true;
}

// Target intrinsic `__floatdidf` (x86_64, cc=C)
pub fn infoX86_64Floatdidf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatdidf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatdidf(): bool {
    return true;
}

// Target intrinsic `__floattisf` (x86_64, cc=C)
pub fn infoX86_64Floattisf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floattisf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floattisf(): bool {
    return true;
}

// Target intrinsic `__floattidf` (x86_64, cc=C)
pub fn infoX86_64Floattidf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floattidf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floattidf(): bool {
    return true;
}

// Target intrinsic `__floatunsisf` (x86_64, cc=C)
pub fn infoX86_64Floatunsisf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatunsisf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatunsisf(): bool {
    return true;
}

// Target intrinsic `__floatunsidf` (x86_64, cc=C)
pub fn infoX86_64Floatunsidf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatunsidf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatunsidf(): bool {
    return true;
}

// Target intrinsic `__floatundisf` (x86_64, cc=C)
pub fn infoX86_64Floatundisf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatundisf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatundisf(): bool {
    return true;
}

// Target intrinsic `__floatundidf` (x86_64, cc=C)
pub fn infoX86_64Floatundidf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatundidf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatundidf(): bool {
    return true;
}

// Target intrinsic `__floatuntisf` (x86_64, cc=C)
pub fn infoX86_64Floatuntisf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatuntisf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatuntisf(): bool {
    return true;
}

// Target intrinsic `__floatuntidf` (x86_64, cc=C)
pub fn infoX86_64Floatuntidf(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__floatuntidf", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Floatuntidf(): bool {
    return true;
}

// Target intrinsic `__powisf2` (x86_64, cc=C)
pub fn infoX86_64Powisf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__powisf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Powisf2(): bool {
    return true;
}

// Target intrinsic `__powidf2` (x86_64, cc=C)
pub fn infoX86_64Powidf2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__powidf2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Powidf2(): bool {
    return true;
}

// Target intrinsic `__mulsc3` (x86_64, cc=C)
pub fn infoX86_64Mulsc3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__mulsc3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Mulsc3(): bool {
    return true;
}

// Target intrinsic `__muldc3` (x86_64, cc=C)
pub fn infoX86_64Muldc3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__muldc3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Muldc3(): bool {
    return true;
}

// Target intrinsic `__divsc3` (x86_64, cc=C)
pub fn infoX86_64Divsc3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__divsc3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Divsc3(): bool {
    return true;
}

// Target intrinsic `__divdc3` (x86_64, cc=C)
pub fn infoX86_64Divdc3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__divdc3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Divdc3(): bool {
    return true;
}

// Target intrinsic `__ashlti3` (x86_64, cc=C)
pub fn infoX86_64Ashlti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ashlti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ashlti3(): bool {
    return true;
}

// Target intrinsic `__ashrti3` (x86_64, cc=C)
pub fn infoX86_64Ashrti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ashrti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ashrti3(): bool {
    return true;
}

// Target intrinsic `__lshrti3` (x86_64, cc=C)
pub fn infoX86_64Lshrti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__lshrti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Lshrti3(): bool {
    return true;
}

// Target intrinsic `__multi3` (x86_64, cc=C)
pub fn infoX86_64Multi3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__multi3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Multi3(): bool {
    return true;
}

// Target intrinsic `__muloti4` (x86_64, cc=C)
pub fn infoX86_64Muloti4(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__muloti4", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Muloti4(): bool {
    return true;
}

// Target intrinsic `__udivti3` (x86_64, cc=C)
pub fn infoX86_64Udivti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__udivti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Udivti3(): bool {
    return true;
}

// Target intrinsic `__umodti3` (x86_64, cc=C)
pub fn infoX86_64Umodti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__umodti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Umodti3(): bool {
    return true;
}

// Target intrinsic `__divti3` (x86_64, cc=C)
pub fn infoX86_64Divti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__divti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Divti3(): bool {
    return true;
}

// Target intrinsic `__modti3` (x86_64, cc=C)
pub fn infoX86_64Modti3(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__modti3", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Modti3(): bool {
    return true;
}

// Target intrinsic `__udivmodti4` (x86_64, cc=C)
pub fn infoX86_64Udivmodti4(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__udivmodti4", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Udivmodti4(): bool {
    return true;
}

// Target intrinsic `__divmodti4` (x86_64, cc=C)
pub fn infoX86_64Divmodti4(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__divmodti4", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Divmodti4(): bool {
    return true;
}

// Target intrinsic `__cmpti2` (x86_64, cc=C)
pub fn infoX86_64Cmpti2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__cmpti2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Cmpti2(): bool {
    return true;
}

// Target intrinsic `__ucmpti2` (x86_64, cc=C)
pub fn infoX86_64Ucmpti2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ucmpti2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ucmpti2(): bool {
    return true;
}

// Target intrinsic `__clzsi2` (x86_64, cc=C)
pub fn infoX86_64Clzsi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__clzsi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Clzsi2(): bool {
    return true;
}

// Target intrinsic `__clzdi2` (x86_64, cc=C)
pub fn infoX86_64Clzdi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__clzdi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Clzdi2(): bool {
    return true;
}

// Target intrinsic `__clzti2` (x86_64, cc=C)
pub fn infoX86_64Clzti2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__clzti2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Clzti2(): bool {
    return true;
}

// Target intrinsic `__ctzsi2` (x86_64, cc=C)
pub fn infoX86_64Ctzsi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ctzsi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ctzsi2(): bool {
    return true;
}

// Target intrinsic `__ctzdi2` (x86_64, cc=C)
pub fn infoX86_64Ctzdi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ctzdi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ctzdi2(): bool {
    return true;
}

// Target intrinsic `__ctzti2` (x86_64, cc=C)
pub fn infoX86_64Ctzti2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ctzti2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ctzti2(): bool {
    return true;
}

// Target intrinsic `__popcountsi2` (x86_64, cc=C)
pub fn infoX86_64Popcountsi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__popcountsi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Popcountsi2(): bool {
    return true;
}

// Target intrinsic `__popcountdi2` (x86_64, cc=C)
pub fn infoX86_64Popcountdi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__popcountdi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Popcountdi2(): bool {
    return true;
}

// Target intrinsic `__popcountti2` (x86_64, cc=C)
pub fn infoX86_64Popcountti2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__popcountti2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Popcountti2(): bool {
    return true;
}

// Target intrinsic `__paritysi2` (x86_64, cc=C)
pub fn infoX86_64Paritysi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__paritysi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Paritysi2(): bool {
    return true;
}

// Target intrinsic `__paritydi2` (x86_64, cc=C)
pub fn infoX86_64Paritydi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__paritydi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Paritydi2(): bool {
    return true;
}

// Target intrinsic `__bswapsi2` (x86_64, cc=C)
pub fn infoX86_64Bswapsi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__bswapsi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Bswapsi2(): bool {
    return true;
}

// Target intrinsic `__bswapdi2` (x86_64, cc=C)
pub fn infoX86_64Bswapdi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__bswapdi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Bswapdi2(): bool {
    return true;
}

// Target intrinsic `__ffssi2` (x86_64, cc=C)
pub fn infoX86_64Ffssi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ffssi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ffssi2(): bool {
    return true;
}

// Target intrinsic `__ffsdi2` (x86_64, cc=C)
pub fn infoX86_64Ffsdi2(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__ffsdi2", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Ffsdi2(): bool {
    return true;
}

// Target intrinsic `__rust_probestack` (x86_64, cc=C)
pub fn infoX86_64RustProbestack(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__rust_probestack", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: true };
}

pub fn hasSymbolX86_64RustProbestack(): bool {
    return true;
}

// Target intrinsic `__chkstk` (x86_64, cc=C)
pub fn infoX86_64Chkstk(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "__chkstk", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: true };
}

pub fn hasSymbolX86_64Chkstk(): bool {
    return true;
}

// Target intrinsic `memcpy` (x86_64, cc=C)
pub fn infoX86_64Memcpy(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "memcpy", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Memcpy(): bool {
    return true;
}

// Target intrinsic `memmove` (x86_64, cc=C)
pub fn infoX86_64Memmove(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "memmove", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Memmove(): bool {
    return true;
}

// Target intrinsic `memset` (x86_64, cc=C)
pub fn infoX86_64Memset(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "memset", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Memset(): bool {
    return true;
}

// Target intrinsic `memcmp` (x86_64, cc=C)
pub fn infoX86_64Memcmp(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "memcmp", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Memcmp(): bool {
    return true;
}

// Target intrinsic `bcmp` (x86_64, cc=C)
pub fn infoX86_64Bcmp(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "bcmp", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Bcmp(): bool {
    return true;
}

// Target intrinsic `strlen` (x86_64, cc=C)
pub fn infoX86_64Strlen(): X86_64IntrinsicInfo {
    return X86_64IntrinsicInfo { symbol: "strlen", arch: "x86_64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolX86_64Strlen(): bool {
    return true;
}

pub fn lookupX86_64Intrinsic(name: []const u8): (X86_64IntrinsicInfo)? {
    if (std.mem.eql(u8, name, "__addsf3")) { return infoX86_64Addsf3(); }
    if (std.mem.eql(u8, name, "__adddf3")) { return infoX86_64Adddf3(); }
    if (std.mem.eql(u8, name, "__subsf3")) { return infoX86_64Subsf3(); }
    if (std.mem.eql(u8, name, "__subdf3")) { return infoX86_64Subdf3(); }
    if (std.mem.eql(u8, name, "__mulsf3")) { return infoX86_64Mulsf3(); }
    if (std.mem.eql(u8, name, "__muldf3")) { return infoX86_64Muldf3(); }
    if (std.mem.eql(u8, name, "__divsf3")) { return infoX86_64Divsf3(); }
    if (std.mem.eql(u8, name, "__divdf3")) { return infoX86_64Divdf3(); }
    if (std.mem.eql(u8, name, "__eqsf2")) { return infoX86_64Eqsf2(); }
    if (std.mem.eql(u8, name, "__nesf2")) { return infoX86_64Nesf2(); }
    if (std.mem.eql(u8, name, "__ltsf2")) { return infoX86_64Ltsf2(); }
    if (std.mem.eql(u8, name, "__lesf2")) { return infoX86_64Lesf2(); }
    if (std.mem.eql(u8, name, "__gtsf2")) { return infoX86_64Gtsf2(); }
    if (std.mem.eql(u8, name, "__gesf2")) { return infoX86_64Gesf2(); }
    if (std.mem.eql(u8, name, "__unordsf2")) { return infoX86_64Unordsf2(); }
    if (std.mem.eql(u8, name, "__eqdf2")) { return infoX86_64Eqdf2(); }
    if (std.mem.eql(u8, name, "__nedf2")) { return infoX86_64Nedf2(); }
    if (std.mem.eql(u8, name, "__ltdf2")) { return infoX86_64Ltdf2(); }
    if (std.mem.eql(u8, name, "__ledf2")) { return infoX86_64Ledf2(); }
    if (std.mem.eql(u8, name, "__gtdf2")) { return infoX86_64Gtdf2(); }
    if (std.mem.eql(u8, name, "__gedf2")) { return infoX86_64Gedf2(); }
    if (std.mem.eql(u8, name, "__unorddf2")) { return infoX86_64Unorddf2(); }
    if (std.mem.eql(u8, name, "__extendsfdf2")) { return infoX86_64Extendsfdf2(); }
    if (std.mem.eql(u8, name, "__truncdfsf2")) { return infoX86_64Truncdfsf2(); }
    if (std.mem.eql(u8, name, "__fixsfsi")) { return infoX86_64Fixsfsi(); }
    if (std.mem.eql(u8, name, "__fixdfsi")) { return infoX86_64Fixdfsi(); }
    if (std.mem.eql(u8, name, "__fixsfdi")) { return infoX86_64Fixsfdi(); }
    if (std.mem.eql(u8, name, "__fixdfdi")) { return infoX86_64Fixdfdi(); }
    if (std.mem.eql(u8, name, "__fixunssfsi")) { return infoX86_64Fixunssfsi(); }
    if (std.mem.eql(u8, name, "__fixunsdfsi")) { return infoX86_64Fixunsdfsi(); }
    if (std.mem.eql(u8, name, "__fixunssfdi")) { return infoX86_64Fixunssfdi(); }
    if (std.mem.eql(u8, name, "__fixunsdfdi")) { return infoX86_64Fixunsdfdi(); }
    if (std.mem.eql(u8, name, "__fixsfti")) { return infoX86_64Fixsfti(); }
    if (std.mem.eql(u8, name, "__fixdfti")) { return infoX86_64Fixdfti(); }
    if (std.mem.eql(u8, name, "__fixunssfti")) { return infoX86_64Fixunssfti(); }
    if (std.mem.eql(u8, name, "__fixunsdfti")) { return infoX86_64Fixunsdfti(); }
    if (std.mem.eql(u8, name, "__floatsisf")) { return infoX86_64Floatsisf(); }
    if (std.mem.eql(u8, name, "__floatsidf")) { return infoX86_64Floatsidf(); }
    if (std.mem.eql(u8, name, "__floatdisf")) { return infoX86_64Floatdisf(); }
    if (std.mem.eql(u8, name, "__floatdidf")) { return infoX86_64Floatdidf(); }
    if (std.mem.eql(u8, name, "__floattisf")) { return infoX86_64Floattisf(); }
    if (std.mem.eql(u8, name, "__floattidf")) { return infoX86_64Floattidf(); }
    if (std.mem.eql(u8, name, "__floatunsisf")) { return infoX86_64Floatunsisf(); }
    if (std.mem.eql(u8, name, "__floatunsidf")) { return infoX86_64Floatunsidf(); }
    if (std.mem.eql(u8, name, "__floatundisf")) { return infoX86_64Floatundisf(); }
    if (std.mem.eql(u8, name, "__floatundidf")) { return infoX86_64Floatundidf(); }
    if (std.mem.eql(u8, name, "__floatuntisf")) { return infoX86_64Floatuntisf(); }
    if (std.mem.eql(u8, name, "__floatuntidf")) { return infoX86_64Floatuntidf(); }
    if (std.mem.eql(u8, name, "__powisf2")) { return infoX86_64Powisf2(); }
    if (std.mem.eql(u8, name, "__powidf2")) { return infoX86_64Powidf2(); }
    if (std.mem.eql(u8, name, "__mulsc3")) { return infoX86_64Mulsc3(); }
    if (std.mem.eql(u8, name, "__muldc3")) { return infoX86_64Muldc3(); }
    if (std.mem.eql(u8, name, "__divsc3")) { return infoX86_64Divsc3(); }
    if (std.mem.eql(u8, name, "__divdc3")) { return infoX86_64Divdc3(); }
    if (std.mem.eql(u8, name, "__ashlti3")) { return infoX86_64Ashlti3(); }
    if (std.mem.eql(u8, name, "__ashrti3")) { return infoX86_64Ashrti3(); }
    if (std.mem.eql(u8, name, "__lshrti3")) { return infoX86_64Lshrti3(); }
    if (std.mem.eql(u8, name, "__multi3")) { return infoX86_64Multi3(); }
    if (std.mem.eql(u8, name, "__muloti4")) { return infoX86_64Muloti4(); }
    if (std.mem.eql(u8, name, "__udivti3")) { return infoX86_64Udivti3(); }
    if (std.mem.eql(u8, name, "__umodti3")) { return infoX86_64Umodti3(); }
    if (std.mem.eql(u8, name, "__divti3")) { return infoX86_64Divti3(); }
    if (std.mem.eql(u8, name, "__modti3")) { return infoX86_64Modti3(); }
    if (std.mem.eql(u8, name, "__udivmodti4")) { return infoX86_64Udivmodti4(); }
    if (std.mem.eql(u8, name, "__divmodti4")) { return infoX86_64Divmodti4(); }
    if (std.mem.eql(u8, name, "__cmpti2")) { return infoX86_64Cmpti2(); }
    if (std.mem.eql(u8, name, "__ucmpti2")) { return infoX86_64Ucmpti2(); }
    if (std.mem.eql(u8, name, "__clzsi2")) { return infoX86_64Clzsi2(); }
    if (std.mem.eql(u8, name, "__clzdi2")) { return infoX86_64Clzdi2(); }
    if (std.mem.eql(u8, name, "__clzti2")) { return infoX86_64Clzti2(); }
    if (std.mem.eql(u8, name, "__ctzsi2")) { return infoX86_64Ctzsi2(); }
    if (std.mem.eql(u8, name, "__ctzdi2")) { return infoX86_64Ctzdi2(); }
    if (std.mem.eql(u8, name, "__ctzti2")) { return infoX86_64Ctzti2(); }
    if (std.mem.eql(u8, name, "__popcountsi2")) { return infoX86_64Popcountsi2(); }
    if (std.mem.eql(u8, name, "__popcountdi2")) { return infoX86_64Popcountdi2(); }
    if (std.mem.eql(u8, name, "__popcountti2")) { return infoX86_64Popcountti2(); }
    if (std.mem.eql(u8, name, "__paritysi2")) { return infoX86_64Paritysi2(); }
    if (std.mem.eql(u8, name, "__paritydi2")) { return infoX86_64Paritydi2(); }
    if (std.mem.eql(u8, name, "__bswapsi2")) { return infoX86_64Bswapsi2(); }
    if (std.mem.eql(u8, name, "__bswapdi2")) { return infoX86_64Bswapdi2(); }
    if (std.mem.eql(u8, name, "__ffssi2")) { return infoX86_64Ffssi2(); }
    if (std.mem.eql(u8, name, "__ffsdi2")) { return infoX86_64Ffsdi2(); }
    if (std.mem.eql(u8, name, "__rust_probestack")) { return infoX86_64RustProbestack(); }
    if (std.mem.eql(u8, name, "__chkstk")) { return infoX86_64Chkstk(); }
    if (std.mem.eql(u8, name, "memcpy")) { return infoX86_64Memcpy(); }
    if (std.mem.eql(u8, name, "memmove")) { return infoX86_64Memmove(); }
    if (std.mem.eql(u8, name, "memset")) { return infoX86_64Memset(); }
    if (std.mem.eql(u8, name, "memcmp")) { return infoX86_64Memcmp(); }
    if (std.mem.eql(u8, name, "bcmp")) { return infoX86_64Bcmp(); }
    if (std.mem.eql(u8, name, "strlen")) { return infoX86_64Strlen(); }
    return null;
}

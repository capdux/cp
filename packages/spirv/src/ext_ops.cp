// packages/spirv/src/ext_ops.cp — SPIR-V Enumerations & Conversion Helpers

const std = @import("std");

pub enum ArmMotionEngine100Op: u32 {
    MIN_SAD = 0,
    MIN_SAD_COST = 1,
    RAW_SAD = 2,
}

pub fn armMotionEngine100OpToU32(v: ArmMotionEngine100Op): u32 {
    return @intFromEnum(v);
}

pub fn armMotionEngine100OpFromU32(n: u32): (ArmMotionEngine100Op)? {
    switch (n) {
        0...2 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn armMotionEngine100OpName(v: ArmMotionEngine100Op): []const u8 {
    return @tagName(v);
}

pub fn armMotionEngine100OpFromStr(s: []const u8): (ArmMotionEngine100Op)? {
    return std.meta.stringToEnum(ArmMotionEngine100Op, s);
}

pub enum DebuginfoOp: u32 {
    DebugInfoNone = 0,
    DebugCompilationUnit = 1,
    DebugTypeBasic = 2,
    DebugTypePointer = 3,
    DebugTypeQualifier = 4,
    DebugTypeArray = 5,
    DebugTypeVector = 6,
    DebugTypedef = 7,
    DebugTypeFunction = 8,
    DebugTypeEnum = 9,
    DebugTypeComposite = 10,
    DebugTypeMember = 11,
    DebugTypeInheritance = 12,
    DebugTypePtrToMember = 13,
    DebugTypeTemplate = 14,
    DebugTypeTemplateParameter = 15,
    DebugTypeTemplateTemplateParameter = 16,
    DebugTypeTemplateParameterPack = 17,
    DebugGlobalVariable = 18,
    DebugFunctionDeclaration = 19,
    DebugFunction = 20,
    DebugLexicalBlock = 21,
    DebugLexicalBlockDiscriminator = 22,
    DebugScope = 23,
    DebugNoScope = 24,
    DebugInlinedAt = 25,
    DebugLocalVariable = 26,
    DebugInlinedVariable = 27,
    DebugDeclare = 28,
    DebugValue = 29,
    DebugOperation = 30,
    DebugExpression = 31,
    DebugMacroDef = 32,
    DebugMacroUndef = 33,
}

pub fn debuginfoOpToU32(v: DebuginfoOp): u32 {
    return @intFromEnum(v);
}

pub fn debuginfoOpFromU32(n: u32): (DebuginfoOp)? {
    switch (n) {
        0...33 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn debuginfoOpName(v: DebuginfoOp): []const u8 {
    return @tagName(v);
}

pub fn debuginfoOpFromStr(s: []const u8): (DebuginfoOp)? {
    return std.meta.stringToEnum(DebuginfoOp, s);
}

pub enum GlslStd450Op: u32 {
    Round = 1,
    RoundEven = 2,
    Trunc = 3,
    FAbs = 4,
    SAbs = 5,
    FSign = 6,
    SSign = 7,
    Floor = 8,
    Ceil = 9,
    Fract = 10,
    Radians = 11,
    Degrees = 12,
    Sin = 13,
    Cos = 14,
    Tan = 15,
    Asin = 16,
    Acos = 17,
    Atan = 18,
    Sinh = 19,
    Cosh = 20,
    Tanh = 21,
    Asinh = 22,
    Acosh = 23,
    Atanh = 24,
    Atan2 = 25,
    Pow = 26,
    Exp = 27,
    Log = 28,
    Exp2 = 29,
    Log2 = 30,
    Sqrt = 31,
    InverseSqrt = 32,
    Determinant = 33,
    MatrixInverse = 34,
    Modf = 35,
    ModfStruct = 36,
    FMin = 37,
    UMin = 38,
    SMin = 39,
    FMax = 40,
    UMax = 41,
    SMax = 42,
    FClamp = 43,
    UClamp = 44,
    SClamp = 45,
    FMix = 46,
    IMix = 47,
    Step = 48,
    SmoothStep = 49,
    Fma = 50,
    Frexp = 51,
    FrexpStruct = 52,
    Ldexp = 53,
    PackSnorm4x8 = 54,
    PackUnorm4x8 = 55,
    PackSnorm2x16 = 56,
    PackUnorm2x16 = 57,
    PackHalf2x16 = 58,
    PackDouble2x32 = 59,
    UnpackSnorm2x16 = 60,
    UnpackUnorm2x16 = 61,
    UnpackHalf2x16 = 62,
    UnpackSnorm4x8 = 63,
    UnpackUnorm4x8 = 64,
    UnpackDouble2x32 = 65,
    Length = 66,
    Distance = 67,
    Cross = 68,
    Normalize = 69,
    FaceForward = 70,
    Reflect = 71,
    Refract = 72,
    FindILsb = 73,
    FindSMsb = 74,
    FindUMsb = 75,
    InterpolateAtCentroid = 76,
    InterpolateAtSample = 77,
    InterpolateAtOffset = 78,
    NMin = 79,
    NMax = 80,
    NClamp = 81,
}

pub fn glslStd450OpToU32(v: GlslStd450Op): u32 {
    return @intFromEnum(v);
}

pub fn glslStd450OpFromU32(n: u32): (GlslStd450Op)? {
    switch (n) {
        1...81 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn glslStd450OpName(v: GlslStd450Op): []const u8 {
    return @tagName(v);
}

pub fn glslStd450OpFromStr(s: []const u8): (GlslStd450Op)? {
    return std.meta.stringToEnum(GlslStd450Op, s);
}

pub enum NonsemanticClspvreflectionOp: u32 {
    Kernel = 1,
    ArgumentInfo = 2,
    ArgumentStorageBuffer = 3,
    ArgumentUniform = 4,
    ArgumentPodStorageBuffer = 5,
    ArgumentPodUniform = 6,
    ArgumentPodPushConstant = 7,
    ArgumentSampledImage = 8,
    ArgumentStorageImage = 9,
    ArgumentSampler = 10,
    ArgumentWorkgroup = 11,
    SpecConstantWorkgroupSize = 12,
    SpecConstantGlobalOffset = 13,
    SpecConstantWorkDim = 14,
    PushConstantGlobalOffset = 15,
    PushConstantEnqueuedLocalSize = 16,
    PushConstantGlobalSize = 17,
    PushConstantRegionOffset = 18,
    PushConstantNumWorkgroups = 19,
    PushConstantRegionGroupOffset = 20,
    ConstantDataStorageBuffer = 21,
    ConstantDataUniform = 22,
    LiteralSampler = 23,
    PropertyRequiredWorkgroupSize = 24,
    SpecConstantSubgroupMaxSize = 25,
    ArgumentPointerPushConstant = 26,
    ArgumentPointerUniform = 27,
    ProgramScopeVariablesStorageBuffer = 28,
    ProgramScopeVariablePointerRelocation = 29,
    ImageArgumentInfoChannelOrderPushConstant = 30,
    ImageArgumentInfoChannelDataTypePushConstant = 31,
    ImageArgumentInfoChannelOrderUniform = 32,
    ImageArgumentInfoChannelDataTypeUniform = 33,
    ArgumentStorageTexelBuffer = 34,
    ArgumentUniformTexelBuffer = 35,
    ConstantDataPointerPushConstant = 36,
    ProgramScopeVariablePointerPushConstant = 37,
    PrintfInfo = 38,
    PrintfBufferStorageBuffer = 39,
    PrintfBufferPointerPushConstant = 40,
    NormalizedSamplerMaskPushConstant = 41,
    WorkgroupVariableSize = 42,
}

pub fn nonsemanticClspvreflectionOpToU32(v: NonsemanticClspvreflectionOp): u32 {
    return @intFromEnum(v);
}

pub fn nonsemanticClspvreflectionOpFromU32(n: u32): (NonsemanticClspvreflectionOp)? {
    switch (n) {
        1...42 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn nonsemanticClspvreflectionOpName(v: NonsemanticClspvreflectionOp): []const u8 {
    return @tagName(v);
}

pub fn nonsemanticClspvreflectionOpFromStr(s: []const u8): (NonsemanticClspvreflectionOp)? {
    return std.meta.stringToEnum(NonsemanticClspvreflectionOp, s);
}

pub enum NonsemanticDebugbreakOp: u32 {
    DebugBreak = 1,
}

pub fn nonsemanticDebugbreakOpToU32(v: NonsemanticDebugbreakOp): u32 {
    return @intFromEnum(v);
}

pub fn nonsemanticDebugbreakOpFromU32(n: u32): (NonsemanticDebugbreakOp)? {
    switch (n) {
        1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn nonsemanticDebugbreakOpName(v: NonsemanticDebugbreakOp): []const u8 {
    return @tagName(v);
}

pub fn nonsemanticDebugbreakOpFromStr(s: []const u8): (NonsemanticDebugbreakOp)? {
    return std.meta.stringToEnum(NonsemanticDebugbreakOp, s);
}

pub enum NonsemanticDebugprintfOp: u32 {
    DebugPrintf = 1,
}

pub fn nonsemanticDebugprintfOpToU32(v: NonsemanticDebugprintfOp): u32 {
    return @intFromEnum(v);
}

pub fn nonsemanticDebugprintfOpFromU32(n: u32): (NonsemanticDebugprintfOp)? {
    switch (n) {
        1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn nonsemanticDebugprintfOpName(v: NonsemanticDebugprintfOp): []const u8 {
    return @tagName(v);
}

pub fn nonsemanticDebugprintfOpFromStr(s: []const u8): (NonsemanticDebugprintfOp)? {
    return std.meta.stringToEnum(NonsemanticDebugprintfOp, s);
}

pub enum NonsemanticShaderDebuginfo100Op: u32 {
    DebugInfoNone = 0,
    DebugCompilationUnit = 1,
    DebugTypeBasic = 2,
    DebugTypePointer = 3,
    DebugTypeQualifier = 4,
    DebugTypeArray = 5,
    DebugTypeVector = 6,
    DebugTypedef = 7,
    DebugTypeFunction = 8,
    DebugTypeEnum = 9,
    DebugTypeComposite = 10,
    DebugTypeMember = 11,
    DebugTypeInheritance = 12,
    DebugTypePtrToMember = 13,
    DebugTypeTemplate = 14,
    DebugTypeTemplateParameter = 15,
    DebugTypeTemplateTemplateParameter = 16,
    DebugTypeTemplateParameterPack = 17,
    DebugGlobalVariable = 18,
    DebugFunctionDeclaration = 19,
    DebugFunction = 20,
    DebugLexicalBlock = 21,
    DebugLexicalBlockDiscriminator = 22,
    DebugScope = 23,
    DebugNoScope = 24,
    DebugInlinedAt = 25,
    DebugLocalVariable = 26,
    DebugInlinedVariable = 27,
    DebugDeclare = 28,
    DebugValue = 29,
    DebugOperation = 30,
    DebugExpression = 31,
    DebugMacroDef = 32,
    DebugMacroUndef = 33,
    DebugImportedEntity = 34,
    DebugSource = 35,
    DebugFunctionDefinition = 101,
    DebugSourceContinued = 102,
    DebugLine = 103,
    DebugNoLine = 104,
    DebugBuildIdentifier = 105,
    DebugStoragePath = 106,
    DebugEntryPoint = 107,
    DebugTypeMatrix = 108,
}

pub fn nonsemanticShaderDebuginfo100OpToU32(v: NonsemanticShaderDebuginfo100Op): u32 {
    return @intFromEnum(v);
}

pub fn nonsemanticShaderDebuginfo100OpFromU32(n: u32): (NonsemanticShaderDebuginfo100Op)? {
    switch (n) {
        0...35 => return @enumFromInt(n),
        101...108 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn nonsemanticShaderDebuginfo100OpName(v: NonsemanticShaderDebuginfo100Op): []const u8 {
    return @tagName(v);
}

pub fn nonsemanticShaderDebuginfo100OpFromStr(s: []const u8): (NonsemanticShaderDebuginfo100Op)? {
    return std.meta.stringToEnum(NonsemanticShaderDebuginfo100Op, s);
}

pub enum NonsemanticVkspreflectionOp: u32 {
    Configuration = 1,
    StartCounter = 2,
    StopCounter = 3,
    PushConstants = 4,
    SpecializationMapEntry = 5,
    DescriptorSetBuffer = 6,
    DescriptorSetImage = 7,
    DescriptorSetSampler = 8,
}

pub fn nonsemanticVkspreflectionOpToU32(v: NonsemanticVkspreflectionOp): u32 {
    return @intFromEnum(v);
}

pub fn nonsemanticVkspreflectionOpFromU32(n: u32): (NonsemanticVkspreflectionOp)? {
    switch (n) {
        1...8 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn nonsemanticVkspreflectionOpName(v: NonsemanticVkspreflectionOp): []const u8 {
    return @tagName(v);
}

pub fn nonsemanticVkspreflectionOpFromStr(s: []const u8): (NonsemanticVkspreflectionOp)? {
    return std.meta.stringToEnum(NonsemanticVkspreflectionOp, s);
}

pub enum OpenclDebuginfo100Op: u32 {
    DebugInfoNone = 0,
    DebugCompilationUnit = 1,
    DebugTypeBasic = 2,
    DebugTypePointer = 3,
    DebugTypeQualifier = 4,
    DebugTypeArray = 5,
    DebugTypeVector = 6,
    DebugTypedef = 7,
    DebugTypeFunction = 8,
    DebugTypeEnum = 9,
    DebugTypeComposite = 10,
    DebugTypeMember = 11,
    DebugTypeInheritance = 12,
    DebugTypePtrToMember = 13,
    DebugTypeTemplate = 14,
    DebugTypeTemplateParameter = 15,
    DebugTypeTemplateTemplateParameter = 16,
    DebugTypeTemplateParameterPack = 17,
    DebugGlobalVariable = 18,
    DebugFunctionDeclaration = 19,
    DebugFunction = 20,
    DebugLexicalBlock = 21,
    DebugLexicalBlockDiscriminator = 22,
    DebugScope = 23,
    DebugNoScope = 24,
    DebugInlinedAt = 25,
    DebugLocalVariable = 26,
    DebugInlinedVariable = 27,
    DebugDeclare = 28,
    DebugValue = 29,
    DebugOperation = 30,
    DebugExpression = 31,
    DebugMacroDef = 32,
    DebugMacroUndef = 33,
    DebugImportedEntity = 34,
    DebugSource = 35,
    DebugModuleINTEL = 36,
}

pub fn openclDebuginfo100OpToU32(v: OpenclDebuginfo100Op): u32 {
    return @intFromEnum(v);
}

pub fn openclDebuginfo100OpFromU32(n: u32): (OpenclDebuginfo100Op)? {
    switch (n) {
        0...36 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn openclDebuginfo100OpName(v: OpenclDebuginfo100Op): []const u8 {
    return @tagName(v);
}

pub fn openclDebuginfo100OpFromStr(s: []const u8): (OpenclDebuginfo100Op)? {
    return std.meta.stringToEnum(OpenclDebuginfo100Op, s);
}

pub enum OpenclStd100Op: u32 {
    acos = 0,
    acosh = 1,
    acospi = 2,
    asin = 3,
    asinh = 4,
    asinpi = 5,
    atan = 6,
    atan2 = 7,
    atanh = 8,
    atanpi = 9,
    atan2pi = 10,
    cbrt = 11,
    ceil = 12,
    copysign = 13,
    cos = 14,
    cosh = 15,
    cospi = 16,
    erfc = 17,
    erf = 18,
    exp = 19,
    exp2 = 20,
    exp10 = 21,
    expm1 = 22,
    fabs = 23,
    fdim = 24,
    floor = 25,
    fma = 26,
    fmax = 27,
    fmin = 28,
    fmod = 29,
    fract = 30,
    frexp = 31,
    hypot = 32,
    ilogb = 33,
    ldexp = 34,
    lgamma = 35,
    lgamma_r = 36,
    log = 37,
    log2 = 38,
    log10 = 39,
    log1p = 40,
    logb = 41,
    mad = 42,
    maxmag = 43,
    minmag = 44,
    modf = 45,
    nan = 46,
    nextafter = 47,
    pow = 48,
    pown = 49,
    powr = 50,
    remainder = 51,
    remquo = 52,
    rint = 53,
    rootn = 54,
    round = 55,
    rsqrt = 56,
    sin = 57,
    sincos = 58,
    sinh = 59,
    sinpi = 60,
    sqrt = 61,
    tan = 62,
    tanh = 63,
    tanpi = 64,
    tgamma = 65,
    trunc = 66,
    half_cos = 67,
    half_divide = 68,
    half_exp = 69,
    half_exp2 = 70,
    half_exp10 = 71,
    half_log = 72,
    half_log2 = 73,
    half_log10 = 74,
    half_powr = 75,
    half_recip = 76,
    half_rsqrt = 77,
    half_sin = 78,
    half_sqrt = 79,
    half_tan = 80,
    native_cos = 81,
    native_divide = 82,
    native_exp = 83,
    native_exp2 = 84,
    native_exp10 = 85,
    native_log = 86,
    native_log2 = 87,
    native_log10 = 88,
    native_powr = 89,
    native_recip = 90,
    native_rsqrt = 91,
    native_sin = 92,
    native_sqrt = 93,
    native_tan = 94,
    fclamp = 95,
    degrees = 96,
    fmax_common = 97,
    fmin_common = 98,
    mix = 99,
    radians = 100,
    step = 101,
    smoothstep = 102,
    sign = 103,
    cross = 104,
    distance = 105,
    length = 106,
    normalize = 107,
    fast_distance = 108,
    fast_length = 109,
    fast_normalize = 110,
    s_abs = 141,
    s_abs_diff = 142,
    s_add_sat = 143,
    u_add_sat = 144,
    s_hadd = 145,
    u_hadd = 146,
    s_rhadd = 147,
    u_rhadd = 148,
    s_clamp = 149,
    u_clamp = 150,
    clz = 151,
    ctz = 152,
    s_mad_hi = 153,
    u_mad_sat = 154,
    s_mad_sat = 155,
    s_max = 156,
    u_max = 157,
    s_min = 158,
    u_min = 159,
    s_mul_hi = 160,
    rotate = 161,
    s_sub_sat = 162,
    u_sub_sat = 163,
    u_upsample = 164,
    s_upsample = 165,
    popcount = 166,
    s_mad24 = 167,
    u_mad24 = 168,
    s_mul24 = 169,
    u_mul24 = 170,
    vloadn = 171,
    vstoren = 172,
    vload_half = 173,
    vload_halfn = 174,
    vstore_half = 175,
    vstore_half_r = 176,
    vstore_halfn = 177,
    vstore_halfn_r = 178,
    vloada_halfn = 179,
    vstorea_halfn = 180,
    vstorea_halfn_r = 181,
    shuffle = 182,
    shuffle2 = 183,
    printf = 184,
    prefetch = 185,
    bitselect = 186,
    select = 187,
    u_abs = 201,
    u_abs_diff = 202,
    u_mul_hi = 203,
    u_mad_hi = 204,
}

pub fn openclStd100OpToU32(v: OpenclStd100Op): u32 {
    return @intFromEnum(v);
}

pub fn openclStd100OpFromU32(n: u32): (OpenclStd100Op)? {
    switch (n) {
        0...110 => return @enumFromInt(n),
        141...187 => return @enumFromInt(n),
        201...204 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn openclStd100OpName(v: OpenclStd100Op): []const u8 {
    return @tagName(v);
}

pub fn openclStd100OpFromStr(s: []const u8): (OpenclStd100Op)? {
    return std.meta.stringToEnum(OpenclStd100Op, s);
}

pub enum SpvAmdGcnShaderOp: u32 {
    CubeFaceIndexAMD = 1,
    CubeFaceCoordAMD = 2,
    TimeAMD = 3,
}

pub fn spvAmdGcnShaderOpToU32(v: SpvAmdGcnShaderOp): u32 {
    return @intFromEnum(v);
}

pub fn spvAmdGcnShaderOpFromU32(n: u32): (SpvAmdGcnShaderOp)? {
    switch (n) {
        1...3 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn spvAmdGcnShaderOpName(v: SpvAmdGcnShaderOp): []const u8 {
    return @tagName(v);
}

pub fn spvAmdGcnShaderOpFromStr(s: []const u8): (SpvAmdGcnShaderOp)? {
    return std.meta.stringToEnum(SpvAmdGcnShaderOp, s);
}

pub enum SpvAmdShaderBallotOp: u32 {
    SwizzleInvocationsAMD = 1,
    SwizzleInvocationsMaskedAMD = 2,
    WriteInvocationAMD = 3,
    MbcntAMD = 4,
}

pub fn spvAmdShaderBallotOpToU32(v: SpvAmdShaderBallotOp): u32 {
    return @intFromEnum(v);
}

pub fn spvAmdShaderBallotOpFromU32(n: u32): (SpvAmdShaderBallotOp)? {
    switch (n) {
        1...4 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn spvAmdShaderBallotOpName(v: SpvAmdShaderBallotOp): []const u8 {
    return @tagName(v);
}

pub fn spvAmdShaderBallotOpFromStr(s: []const u8): (SpvAmdShaderBallotOp)? {
    return std.meta.stringToEnum(SpvAmdShaderBallotOp, s);
}

pub enum SpvAmdShaderExplicitVertexParameterOp: u32 {
    InterpolateAtVertexAMD = 1,
}

pub fn spvAmdShaderExplicitVertexParameterOpToU32(v: SpvAmdShaderExplicitVertexParameterOp): u32 {
    return @intFromEnum(v);
}

pub fn spvAmdShaderExplicitVertexParameterOpFromU32(n: u32): (SpvAmdShaderExplicitVertexParameterOp)? {
    switch (n) {
        1 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn spvAmdShaderExplicitVertexParameterOpName(v: SpvAmdShaderExplicitVertexParameterOp): []const u8 {
    return @tagName(v);
}

pub fn spvAmdShaderExplicitVertexParameterOpFromStr(s: []const u8): (SpvAmdShaderExplicitVertexParameterOp)? {
    return std.meta.stringToEnum(SpvAmdShaderExplicitVertexParameterOp, s);
}

pub enum SpvAmdShaderTrinaryMinmaxOp: u32 {
    FMin3AMD = 1,
    UMin3AMD = 2,
    SMin3AMD = 3,
    FMax3AMD = 4,
    UMax3AMD = 5,
    SMax3AMD = 6,
    FMid3AMD = 7,
    UMid3AMD = 8,
    SMid3AMD = 9,
}

pub fn spvAmdShaderTrinaryMinmaxOpToU32(v: SpvAmdShaderTrinaryMinmaxOp): u32 {
    return @intFromEnum(v);
}

pub fn spvAmdShaderTrinaryMinmaxOpFromU32(n: u32): (SpvAmdShaderTrinaryMinmaxOp)? {
    switch (n) {
        1...9 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn spvAmdShaderTrinaryMinmaxOpName(v: SpvAmdShaderTrinaryMinmaxOp): []const u8 {
    return @tagName(v);
}

pub fn spvAmdShaderTrinaryMinmaxOpFromStr(s: []const u8): (SpvAmdShaderTrinaryMinmaxOp)? {
    return std.meta.stringToEnum(SpvAmdShaderTrinaryMinmaxOp, s);
}

pub enum Tosa0010001Op: u32 {
    ARGMAX = 0,
    AVG_POOL2D = 1,
    CONV2D = 2,
    CONV3D = 3,
    DEPTHWISE_CONV2D = 4,
    FFT2D = 5,
    MATMUL = 6,
    MAX_POOL2D = 7,
    RFFT2D = 8,
    TRANSPOSE_CONV2D = 9,
    CLAMP = 10,
    ERF = 11,
    SIGMOID = 12,
    TANH = 13,
    ADD = 14,
    ARITHMETIC_RIGHT_SHIFT = 15,
    BITWISE_AND = 16,
    BITWISE_OR = 17,
    BITWISE_XOR = 18,
    INTDIV = 19,
    LOGICAL_AND = 20,
    LOGICAL_LEFT_SHIFT = 21,
    LOGICAL_RIGHT_SHIFT = 22,
    LOGICAL_OR = 23,
    LOGICAL_XOR = 24,
    MAXIMUM = 25,
    MINIMUM = 26,
    MUL = 27,
    POW = 28,
    SUB = 29,
    TABLE = 30,
    ABS = 31,
    BITWISE_NOT = 32,
    CEIL = 33,
    CLZ = 34,
    COS = 35,
    EXP = 36,
    FLOOR = 37,
    LOG = 38,
    LOGICAL_NOT = 39,
    NEGATE = 40,
    RECIPROCAL = 41,
    RSQRT = 42,
    SIN = 43,
    SELECT = 44,
    EQUAL = 45,
    GREATER = 46,
    GREATER_EQUAL = 47,
    REDUCE_ALL = 48,
    REDUCE_ANY = 49,
    REDUCE_MAX = 50,
    REDUCE_MIN = 51,
    REDUCE_PRODUCT = 52,
    REDUCE_SUM = 53,
    CONCAT = 54,
    PAD = 55,
    RESHAPE = 56,
    REVERSE = 57,
    SLICE = 58,
    TILE = 59,
    TRANSPOSE = 60,
    GATHER = 61,
    SCATTER = 62,
    RESIZE = 63,
    CAST = 64,
    RESCALE = 65,
}

pub fn tosa0010001OpToU32(v: Tosa0010001Op): u32 {
    return @intFromEnum(v);
}

pub fn tosa0010001OpFromU32(n: u32): (Tosa0010001Op)? {
    switch (n) {
        0...65 => return @enumFromInt(n),
        else => return null,
    }
}

pub fn tosa0010001OpName(v: Tosa0010001Op): []const u8 {
    return @tagName(v);
}

pub fn tosa0010001OpFromStr(s: []const u8): (Tosa0010001Op)? {
    return std.meta.stringToEnum(Tosa0010001Op, s);
}


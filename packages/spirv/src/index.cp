// Source: crates.io/spirv@0.4.0+sdk-1.4.341.0 (https://github.com/gfx-rs/rspirv, Apache-2.0) | Upstream LOC: 5526 -> CP LOC: 4661 (84.3%)
//
// Pure CP 1:1 port of crates.io/spirv@0.4.0+sdk-1.4.341.0 (SPIR-V 1.6.4 binary header, bitflags, enums & opcodes)

export {
    Word, MAGIC_NUMBER, MAJOR_VERSION, MINOR_VERSION, REVISION, VERSION_WORD,
    encodeVersion, decodeMajorVersion, decodeMinorVersion, encodeInstructionWord, decodeWordCount, decodeOpcode,
    SpirvHeader, ImageOperands, FPFastMathMode, SelectionControl, LoopControl, FunctionControl,
    MemorySemantics, MemoryAccess, KernelProfilingInfo, RayFlags, FragmentShadingRate, RawAccessChainOperands,
    CooperativeMatrixOperands, CooperativeMatrixReduce, TensorAddressingOperands, MatrixMultiplyAccumulateOperands, TensorOperands,
} from "./bitflags.cp";

export {
    SourceLanguage, sourceLanguageToU32, sourceLanguageFromU32, sourceLanguageName, sourceLanguageFromStr, ExecutionModel,
    executionModelToU32, executionModelFromU32, executionModelName, executionModelFromStr, ExecutionModelAlias, AddressingModel,
    addressingModelToU32, addressingModelFromU32, addressingModelName, addressingModelFromStr, AddressingModelAlias, MemoryModel,
    memoryModelToU32, memoryModelFromU32, memoryModelName, memoryModelFromStr, MemoryModelAlias, ExecutionMode,
    executionModeToU32, executionModeFromU32, executionModeName, executionModeFromStr, ExecutionModeAlias, StorageClass,
    storageClassToU32, storageClassFromU32, storageClassName, storageClassFromStr, StorageClassAlias, Dim,
    dimToU32, dimFromU32, dimName, dimFromStr, SamplerAddressingMode, samplerAddressingModeToU32,
    samplerAddressingModeFromU32, samplerAddressingModeName, samplerAddressingModeFromStr, SamplerFilterMode, samplerFilterModeToU32, samplerFilterModeFromU32,
    samplerFilterModeName, samplerFilterModeFromStr, ImageFormat, imageFormatToU32, imageFormatFromU32, imageFormatName,
    imageFormatFromStr, ImageChannelOrder, imageChannelOrderToU32, imageChannelOrderFromU32, imageChannelOrderName, imageChannelOrderFromStr,
    ImageChannelDataType, imageChannelDataTypeToU32, imageChannelDataTypeFromU32, imageChannelDataTypeName, imageChannelDataTypeFromStr, FPRoundingMode,
    fpRoundingModeToU32, fpRoundingModeFromU32, fpRoundingModeName, fpRoundingModeFromStr, FPDenormMode, fpDenormModeToU32,
    fpDenormModeFromU32, fpDenormModeName, fpDenormModeFromStr, QuantizationModes, quantizationModesToU32, quantizationModesFromU32,
    quantizationModesName, quantizationModesFromStr, FPOperationMode, fpOperationModeToU32, fpOperationModeFromU32, fpOperationModeName,
    fpOperationModeFromStr, OverflowModes, overflowModesToU32, overflowModesFromU32, overflowModesName, overflowModesFromStr,
    LinkageType, linkageTypeToU32, linkageTypeFromU32, linkageTypeName, linkageTypeFromStr, AccessQualifier,
    accessQualifierToU32, accessQualifierFromU32, accessQualifierName, accessQualifierFromStr, HostAccessQualifier, hostAccessQualifierToU32,
    hostAccessQualifierFromU32, hostAccessQualifierName, hostAccessQualifierFromStr, FunctionParameterAttribute, functionParameterAttributeToU32, functionParameterAttributeFromU32,
    functionParameterAttributeName, functionParameterAttributeFromStr, FunctionParameterAttributeAlias, Decoration, decorationToU32, decorationFromU32,
    decorationName, decorationFromStr, DecorationAlias, BuiltIn, builtInToU32, builtInFromU32,
    builtInName, builtInFromStr, BuiltInAlias, Scope, scopeToU32, scopeFromU32,
    scopeName, scopeFromStr, ScopeAlias, GroupOperation, groupOperationToU32, groupOperationFromU32,
    groupOperationName, groupOperationFromStr, GroupOperationAlias, KernelEnqueueFlags, kernelEnqueueFlagsToU32, kernelEnqueueFlagsFromU32,
    kernelEnqueueFlagsName, kernelEnqueueFlagsFromStr,
} from "./enums_core.cp";

export {
    Capability, capabilityToU32, capabilityFromU32, capabilityName, capabilityFromStr, CapabilityAlias,
    RayQueryIntersection, rayQueryIntersectionToU32, rayQueryIntersectionFromU32, rayQueryIntersectionName, rayQueryIntersectionFromStr, RayQueryCommittedIntersectionType,
    rayQueryCommittedIntersectionTypeToU32, rayQueryCommittedIntersectionTypeFromU32, rayQueryCommittedIntersectionTypeName, rayQueryCommittedIntersectionTypeFromStr, RayQueryCandidateIntersectionType, rayQueryCandidateIntersectionTypeToU32,
    rayQueryCandidateIntersectionTypeFromU32, rayQueryCandidateIntersectionTypeName, rayQueryCandidateIntersectionTypeFromStr, PackedVectorFormat, packedVectorFormatToU32, packedVectorFormatFromU32,
    packedVectorFormatName, packedVectorFormatFromStr, PackedVectorFormatAlias, CooperativeMatrixLayout, cooperativeMatrixLayoutToU32, cooperativeMatrixLayoutFromU32,
    cooperativeMatrixLayoutName, cooperativeMatrixLayoutFromStr, CooperativeMatrixUse, cooperativeMatrixUseToU32, cooperativeMatrixUseFromU32, cooperativeMatrixUseName,
    cooperativeMatrixUseFromStr, TensorClampMode, tensorClampModeToU32, tensorClampModeFromU32, tensorClampModeName, tensorClampModeFromStr,
    InitializationModeQualifier, initializationModeQualifierToU32, initializationModeQualifierFromU32, initializationModeQualifierName, initializationModeQualifierFromStr, InitializationModeQualifierAlias,
    LoadCacheControl, loadCacheControlToU32, loadCacheControlFromU32, loadCacheControlName, loadCacheControlFromStr, StoreCacheControl,
    storeCacheControlToU32, storeCacheControlFromU32, storeCacheControlName, storeCacheControlFromStr, NamedMaximumNumberOfRegisters, namedMaximumNumberOfRegistersToU32,
    namedMaximumNumberOfRegistersFromU32, namedMaximumNumberOfRegistersName, namedMaximumNumberOfRegistersFromStr, FPEncoding, fpEncodingToU32, fpEncodingFromU32,
    fpEncodingName, fpEncodingFromStr, CooperativeVectorMatrixLayout, cooperativeVectorMatrixLayoutToU32, cooperativeVectorMatrixLayoutFromU32, cooperativeVectorMatrixLayoutName,
    cooperativeVectorMatrixLayoutFromStr, ComponentType, componentTypeToU32, componentTypeFromU32, componentTypeName, componentTypeFromStr,
} from "./enums_cap.cp";

export {
    Op, opToU32, opFromU32, opName, opFromStr, OpAlias,
} from "./ops.cp";

export {
    ArmMotionEngine100Op, armMotionEngine100OpToU32, armMotionEngine100OpFromU32, armMotionEngine100OpName, armMotionEngine100OpFromStr, DebuginfoOp,
    debuginfoOpToU32, debuginfoOpFromU32, debuginfoOpName, debuginfoOpFromStr, GlslStd450Op, glslStd450OpToU32,
    glslStd450OpFromU32, glslStd450OpName, glslStd450OpFromStr, NonsemanticClspvreflectionOp, nonsemanticClspvreflectionOpToU32, nonsemanticClspvreflectionOpFromU32,
    nonsemanticClspvreflectionOpName, nonsemanticClspvreflectionOpFromStr, NonsemanticDebugbreakOp, nonsemanticDebugbreakOpToU32, nonsemanticDebugbreakOpFromU32, nonsemanticDebugbreakOpName,
    nonsemanticDebugbreakOpFromStr, NonsemanticDebugprintfOp, nonsemanticDebugprintfOpToU32, nonsemanticDebugprintfOpFromU32, nonsemanticDebugprintfOpName, nonsemanticDebugprintfOpFromStr,
    NonsemanticShaderDebuginfo100Op, nonsemanticShaderDebuginfo100OpToU32, nonsemanticShaderDebuginfo100OpFromU32, nonsemanticShaderDebuginfo100OpName, nonsemanticShaderDebuginfo100OpFromStr, NonsemanticVkspreflectionOp,
    nonsemanticVkspreflectionOpToU32, nonsemanticVkspreflectionOpFromU32, nonsemanticVkspreflectionOpName, nonsemanticVkspreflectionOpFromStr, OpenclDebuginfo100Op, openclDebuginfo100OpToU32,
    openclDebuginfo100OpFromU32, openclDebuginfo100OpName, openclDebuginfo100OpFromStr, OpenclStd100Op, openclStd100OpToU32, openclStd100OpFromU32,
    openclStd100OpName, openclStd100OpFromStr, SpvAmdGcnShaderOp, spvAmdGcnShaderOpToU32, spvAmdGcnShaderOpFromU32, spvAmdGcnShaderOpName,
    spvAmdGcnShaderOpFromStr, SpvAmdShaderBallotOp, spvAmdShaderBallotOpToU32, spvAmdShaderBallotOpFromU32, spvAmdShaderBallotOpName, spvAmdShaderBallotOpFromStr,
    SpvAmdShaderExplicitVertexParameterOp, spvAmdShaderExplicitVertexParameterOpToU32, spvAmdShaderExplicitVertexParameterOpFromU32, spvAmdShaderExplicitVertexParameterOpName, spvAmdShaderExplicitVertexParameterOpFromStr, SpvAmdShaderTrinaryMinmaxOp,
    spvAmdShaderTrinaryMinmaxOpToU32, spvAmdShaderTrinaryMinmaxOpFromU32, spvAmdShaderTrinaryMinmaxOpName, spvAmdShaderTrinaryMinmaxOpFromStr, Tosa0010001Op, tosa0010001OpToU32,
    tosa0010001OpFromU32, tosa0010001OpName, tosa0010001OpFromStr,
} from "./ext_ops.cp";


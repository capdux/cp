// Source: crates.io/wasmprinter@0.264.0 (https://github.com/bytecodealliance/wasm-tools/tree/main/crates/wasmprinter, Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT) | Upstream LOC: 6436 -> CP LOC: 5171 (80.3%)
//
// WebAssembly binary (Core Module & Component Model) to WAT text format disassembler (`wasmprinter` v0.264.0).
// Built on `cap:leb128` + `cap:bin`.

import { ColorKind, PrintStyle, PrintBuffer, isValidWatIdent } from "./print.cp";
import {
    WASM_MAGIC_BYTES,
    CORE_MODULE_VERSION,
    COMPONENT_VERSION_13,
    WasmBinaryKind,
    WasmHeader,
    RawSection,
    BinaryReader,
} from "./reader.cp";
import {
    SEC_CUSTOM,
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_TABLE,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_EXPORT,
    SEC_START,
    SEC_ELEMENT,
    SEC_CODE,
    SEC_DATA,
    SEC_DATA_COUNT,
    SEC_TAG,
    EXTERN_FUNC,
    EXTERN_TABLE,
    EXTERN_MEMORY,
    EXTERN_GLOBAL,
    EXTERN_TAG,
    HeapTypeKind,
    HeapType,
    ValTypeKind,
    ValType,
    BlockTypeKind,
    BlockType,
    Limits,
    MemArg,
    TableType,
    GlobalType,
    NameEntry,
    IndirectNameEntry,
    ModuleNames,
    readHeapType,
    readValType,
} from "./types.cp";
import { ControlKind, ControlFrame, OperandStack, OperatorSeparator, OperatorState } from "./operand_stack.cp";
import { printExpression, printSingleOp, coreNumericOpcodeName } from "./operator_core.cp";
import { printPrefixedOp } from "./operator_ext.cp";
import { Config, FuncTypeSig, CoreModulePrinter } from "./module_printer.cp";
import {
    COMP_SEC_CUSTOM,
    COMP_SEC_CORE_MODULE,
    COMP_SEC_CORE_INSTANCE,
    COMP_SEC_CORE_TYPE,
    COMP_SEC_COMPONENT,
    COMP_SEC_INSTANCE,
    COMP_SEC_ALIAS,
    COMP_SEC_TYPE,
    COMP_SEC_CANON,
    COMP_SEC_START,
    COMP_SEC_IMPORT,
    COMP_SEC_EXPORT,
    ComponentPrinter,
} from "./component.cp";
import { simdFullOpcodeName, OpArity, coreOpcodeArity } from "./simd_full.cp";
import { FoldedExpr, printFoldedExpression } from "./folded.cp";
import {
    coreSectionName,
    SectionSummary,
    WasmSummary,
    summarizeWasm,
    WriteChunkFn,
    PrintSink,
    printFile,
} from "./inspector.cp";
import {
    ProducerValue,
    ProducerField,
    ProducersSection,
    FeatureStatus,
    TargetFeature,
    TargetFeaturesSection,
    DylinkMemInfo,
    DylinkSection,
    RelocEntry,
    RelocSection,
    printKnownCustomSection,
} from "./custom_sections.cp";

const std = @import("std");

export {
    ColorKind,
    PrintStyle,
    PrintBuffer,
    isValidWatIdent,
    WASM_MAGIC_BYTES,
    CORE_MODULE_VERSION,
    COMPONENT_VERSION_13,
    WasmBinaryKind,
    WasmHeader,
    RawSection,
    BinaryReader,
    SEC_CUSTOM,
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_TABLE,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_EXPORT,
    SEC_START,
    SEC_ELEMENT,
    SEC_CODE,
    SEC_DATA,
    SEC_DATA_COUNT,
    SEC_TAG,
    EXTERN_FUNC,
    EXTERN_TABLE,
    EXTERN_MEMORY,
    EXTERN_GLOBAL,
    EXTERN_TAG,
    HeapTypeKind,
    HeapType,
    ValTypeKind,
    ValType,
    BlockTypeKind,
    BlockType,
    Limits,
    MemArg,
    TableType,
    GlobalType,
    NameEntry,
    IndirectNameEntry,
    ModuleNames,
    readHeapType,
    readValType,
    ControlKind,
    ControlFrame,
    OperandStack,
    OperatorSeparator,
    OperatorState,
    printExpression,
    printSingleOp,
    coreNumericOpcodeName,
    printPrefixedOp,
    Config,
    FuncTypeSig,
    CoreModulePrinter,
    COMP_SEC_CUSTOM,
    COMP_SEC_CORE_MODULE,
    COMP_SEC_CORE_INSTANCE,
    COMP_SEC_CORE_TYPE,
    COMP_SEC_COMPONENT,
    COMP_SEC_INSTANCE,
    COMP_SEC_ALIAS,
    COMP_SEC_TYPE,
    COMP_SEC_CANON,
    COMP_SEC_START,
    COMP_SEC_IMPORT,
    COMP_SEC_EXPORT,
    ComponentPrinter,
    simdFullOpcodeName,
    OpArity,
    coreOpcodeArity,
    FoldedExpr,
    printFoldedExpression,
    coreSectionName,
    SectionSummary,
    WasmSummary,
    summarizeWasm,
    WriteChunkFn,
    PrintSink,
    printFile,
    ProducerValue,
    ProducerField,
    ProducersSection,
    FeatureStatus,
    TargetFeature,
    TargetFeaturesSection,
    DylinkMemInfo,
    DylinkSection,
    RelocEntry,
    RelocSection,
    printKnownCustomSection,
};

/// Disassemble any WebAssembly binary (Core Module or Component) into a WAT UTF-8 string (`wasmprinter::print_bytes`).
pub fn printBytes(allocator: std.mem.Allocator, wasm: []const u8): ![]u8 {
    return try printBytesWithConfig(allocator, wasm, Config.default());
}

/// Disassemble any WebAssembly binary into WAT using a custom `Config` (`Config::print`).
pub fn printBytesWithConfig(allocator: std.mem.Allocator, wasm: []const u8, config: Config): ![]u8 {
    let r = BinaryReader.init(wasm);
    const hdr = try r.readHeader();

    let p = PrintBuffer.init(allocator);
    errdefer p.deinit();
    p.style = config.style;
    p.indent_text = config.indent_text;
    p.print_offsets = config.print_offsets;

    switch (hdr.kind) {
        WasmBinaryKind.CoreModule => {
            let mp = CoreModulePrinter.init(allocator, config);
            defer mp.deinit();
            try mp.printModule(wasm, &p);
        },
        WasmBinaryKind.Component => {
            let cp = ComponentPrinter.init(allocator, config);
            try cp.printComponent(wasm, &p);
        },
    }
    return try p.toOwnedSlice();
}

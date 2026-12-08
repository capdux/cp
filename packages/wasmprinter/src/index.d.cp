// Type definitions for CP

import { ColorKind, PrintStyle, PrintBuffer, isValidWatIdent } from "./print.cp";
import { WASM_MAGIC_BYTES, CORE_MODULE_VERSION, COMPONENT_VERSION_13, WasmBinaryKind, WasmHeader, RawSection, BinaryReader } from "./reader.cp";
import { SEC_CUSTOM, SEC_TYPE, SEC_IMPORT, SEC_FUNCTION, SEC_TABLE, SEC_MEMORY, SEC_GLOBAL, SEC_EXPORT, SEC_START, SEC_ELEMENT, SEC_CODE, SEC_DATA, SEC_DATA_COUNT, SEC_TAG, EXTERN_FUNC, EXTERN_TABLE, EXTERN_MEMORY, EXTERN_GLOBAL, EXTERN_TAG, HeapTypeKind, HeapType, ValTypeKind, ValType, BlockTypeKind, BlockType, Limits, MemArg, TableType, GlobalType, NameEntry, IndirectNameEntry, ModuleNames, readHeapType, readValType } from "./types.cp";
import { ControlKind, ControlFrame, OperandStack, OperatorSeparator, OperatorState } from "./operand_stack.cp";
import { printExpression, printSingleOp, coreNumericOpcodeName } from "./operator_core.cp";
import { printPrefixedOp } from "./operator_ext.cp";
import { Config, FuncTypeSig, CoreModulePrinter } from "./module_printer.cp";
import { COMP_SEC_CUSTOM, COMP_SEC_CORE_MODULE, COMP_SEC_CORE_INSTANCE, COMP_SEC_CORE_TYPE, COMP_SEC_COMPONENT, COMP_SEC_INSTANCE, COMP_SEC_ALIAS, COMP_SEC_TYPE, COMP_SEC_CANON, COMP_SEC_START, COMP_SEC_IMPORT, COMP_SEC_EXPORT, ComponentPrinter } from "./component.cp";
import { simdFullOpcodeName, OpArity, coreOpcodeArity } from "./simd_full.cp";
import { FoldedExpr, printFoldedExpression } from "./folded.cp";
import { coreSectionName, SectionSummary, WasmSummary, summarizeWasm, WriteChunkFn, PrintSink, printFile } from "./inspector.cp";
import { ProducerValue, ProducerField, ProducersSection, FeatureStatus, TargetFeature, TargetFeaturesSection, DylinkMemInfo, DylinkSection, RelocEntry, RelocSection, printKnownCustomSection } from "./custom_sections.cp";
export fn printBytes(allocator: std.mem.Allocator, wasm: &[]u8): ![]u8;
export fn printBytesWithConfig(allocator: std.mem.Allocator, wasm: &[]u8, config: Config): ![]u8;

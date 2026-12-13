// Type definitions for CP

export class TargetSpec {
    os: TargetOs,
    env: TargetEnv,
    arch: TargetArch,
    pointer_width: u8,
    has_used_linker: bool,
    fn linuxGnu(): TargetSpec;
    fn linuxMusl(): TargetSpec;
    fn macosAarch64(): TargetSpec;
    fn windowsMsvc(): TargetSpec;
    fn windowsGnu(): TargetSpec;
    fn freebsd(): TargetSpec;
    fn wasm32Wasi(): TargetSpec;
    fn objectFormat(): ObjectFormat;
    fn initSectionName(): &[]u8;
    fn finiSectionName(): &[]u8;
    fn defaultExitMechanism(at_module_exit: bool): DtorMechanism;
    fn cAbiString(): &[]u8;
    fn formatTriple(allocator: std.mem.Allocator): ![]u8;
}

export fn formatPrioritySection(allocator: std.mem.Allocator, target: TargetSpec, priority: u16?): ![]u8;
export class DtorAttr {
    used_mode: UsedMode,
    link_section: ([]u8)?,
    crate_path: ([]u8)?,
    anonymous: bool,
    at_module_exit: bool,
    priority: u16?,
    fn defaults(): DtorAttr;
    fn effectiveCratePath(): &[]u8;
    fn validate(): !void;
    fn clone(allocator: std.mem.Allocator): !DtorAttr;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn trimWs(s: &[]u8): &[]u8;
export fn parseQuotedStr(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn splitAttrArgs(allocator: std.mem.Allocator, raw: &[]u8): ![]&[]u8;
export fn parseDtorAttribute(allocator: std.mem.Allocator, raw_args: &[]u8): !DtorAttr;
import { DtorError } from "./attrs.cp";
export class ParsedFn {
    visibility: Visibility,
    is_unsafe: bool,
    is_const: bool,
    is_async: bool,
    is_extern: bool,
    abi: ([]u8)?,
    name: []u8,
    has_generics: bool,
    param_count: usize,
    return_type: ([]u8)?,
    body: []u8,
    outer_attrs: std.ArrayList([]u8),
    fn validateForDtor(): !void;
    fn isValidDtorName(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isWs(c: u8): bool;
export fn isIdentCh(c: u8): bool;
export fn skipWs(src: &[]u8, pos: usize): usize;
export fn readWord(src: &[]u8, pos: usize): struct { word: []const u8, next: usize };
export fn findMatchingDelim(src: &[]u8, open_pos: usize, open_ch: u8, close_ch: u8): usize?;
export fn parseFnItem(allocator: std.mem.Allocator, src: &[]u8): !ParsedFn;
import { DtorAttr, DtorError } from "./attrs.cp";
import { ParsedFn } from "./parse.cp";
import { DtorMechanism, TargetSpec, formatPrioritySection } from "./target.cp";
export class GeneratedDtor {
    mechanism: DtorMechanism,
    section_name: []u8,
    symbol_name: []u8,
    code: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn resolveMechanism(attr: &DtorAttr, target: TargetSpec): DtorMechanism;
export fn generateDtorCode(allocator: std.mem.Allocator, func: &ParsedFn, attr: &DtorAttr, target: TargetSpec): !GeneratedDtor;
export fn emitInitAtexit(allocator: std.mem.Allocator, func: &ParsedFn, attr: &DtorAttr, init_section: &[]u8, symbol_name: &[]u8): ![]u8;
export fn emitInitCxaAtexit(allocator: std.mem.Allocator, func: &ParsedFn, attr: &DtorAttr, init_section: &[]u8, symbol_name: &[]u8): ![]u8;
export fn emitDirectSection(allocator: std.mem.Allocator, func: &ParsedFn, attr: &DtorAttr, section_name: &[]u8, symbol_name: &[]u8): ![]u8;
export fn emitDeclarativeMacroWrapper(allocator: std.mem.Allocator, fn_name: &[]u8, attr: &DtorAttr): ![]u8;
export fn codeContainsSection(code: &[]u8, section: &[]u8): bool;
import { DtorError } from "./attrs.cp";
export class DtorEntry {
    id: u64,
    name: []u8,
    module_name: []u8,
    scope: DtorScope,
    priority: u16,
    registration_order: u64,
    callback: DtorCallback?,
    user_data: (&mut anyopaque)?,
    executed: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ExecutionRecord {
    id: u64,
    name: []u8,
    module_name: []u8,
    scope: DtorScope,
    priority: u16,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DtorRegistry {
    entries: std.ArrayList(DtorEntry),
    trace: std.ArrayList(ExecutionRecord),
    phase: ExitPhase,
    next_id: u64,
    in_progress: bool,
    fn init(): DtorRegistry;
    fn register(_: auto, allocator: std.mem.Allocator, name: &[]u8, cb: DtorCallback?, ctx: (&mut anyopaque)?): !u64;
    fn registerAtModuleExit(_: auto, allocator: std.mem.Allocator, module_name: &[]u8, name: &[]u8, cb: DtorCallback?, ctx: (&mut anyopaque)?): !u64;
    fn registerDetailed(_: auto, allocator: std.mem.Allocator, name: &[]u8, module_name: &[]u8, scope: DtorScope, priority: u16, cb: DtorCallback?, ctx: (&mut anyopaque)?): !u64;
    fn shouldRunBefore(a: DtorEntry, b: DtorEntry): bool;
    fn executeIndex(_: auto, allocator: std.mem.Allocator, idx: usize): !void;
    fn runModuleExit(_: auto, allocator: std.mem.Allocator, module_name: &[]u8): !usize;
    fn runProcessExit(_: auto, allocator: std.mem.Allocator): !usize;
    fn pendingCount(): usize;
    fn executedCount(): usize;
    fn totalRegistered(): usize;
    fn traceNames(allocator: std.mem.Allocator): ![]&[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { DtorMechanism, ObjectFormat, TargetArch, TargetEnv, TargetOs, TargetSpec } from "./target.cp";
export class TargetCapabilities {
    target: TargetSpec,
    supports_atexit: bool,
    supports_cxa_atexit: bool,
    supports_fini_array: bool,
    supports_mod_term_func: bool,
    supports_crt_xpu: bool,
    supports_used_linker: bool,
    supports_dso_handle: bool,
    requires_ctor_shim: bool,
    fn detect(spec: TargetSpec): TargetCapabilities;
    fn isSupported(): bool;
    fn preferredProcessExitMechanism(): DtorMechanism;
    fn preferredModuleExitMechanism(): DtorMechanism;
    fn formatReport(allocator: std.mem.Allocator): ![]u8;
}

export fn lookupStandardTarget(triple: &[]u8): TargetSpec?;
export fn elfCfgPredicate(): &[]u8;
export fn appleCfgPredicate(): &[]u8;
export fn windowsCfgPredicate(): &[]u8;
import { DtorError } from "./attrs.cp";
export class DsoHandle {
    id: usize,
    name: []u8,
    unloaded: bool,
    fn init(allocator: std.mem.Allocator, id: usize, name: &[]u8): !DsoHandle;
    fn isMainExecutable(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CxaAtexitEntry {
    func: CxaExitFn?,
    arg: (&mut anyopaque)?,
    dso_id: usize,
    label: []u8,
    called: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CxaAtexitTable {
    entries: std.ArrayList(CxaAtexitEntry),
    call_log: std.ArrayList([]u8),
    fn init(): CxaAtexitTable;
    fn register(_: auto, allocator: std.mem.Allocator, label: &[]u8, func: CxaExitFn?, arg: (&mut anyopaque)?, dso_id: usize): !void;
    fn finalize(_: auto, allocator: std.mem.Allocator, dso_id_opt: usize?): !usize;
    fn pendingCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SectionSlot {
    section: []u8,
    symbol: []u8,
    priority: u16,
    func: CExitFn?,
    ran: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LinkerSectionRunner {
    slots: std.ArrayList(SectionSlot),
    reverse_walk: bool,
    executed_symbols: std.ArrayList([]u8),
    fn initElf(): LinkerSectionRunner;
    fn initMachO(): LinkerSectionRunner;
    fn initCoff(): LinkerSectionRunner;
    fn appendSlot(_: auto, allocator: std.mem.Allocator, section: &[]u8, symbol: &[]u8, priority: u16, func: CExitFn?): !void;
    fn runSection(_: auto, allocator: std.mem.Allocator, section_filter: (&[]u8)?): !usize;
    fn slotCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn assertAllFinalized(table: &CxaAtexitTable): !void;
import { DtorAttr, DtorError, parseDtorAttribute } from "./attrs.cp";
import { GeneratedDtor, generateDtorCode } from "./codegen.cp";
import { ParsedFn, parseFnItem } from "./parse.cp";
import { TargetSpec } from "./target.cp";
export class DeclarativeItem {
    attr: DtorAttr,
    func: ParsedFn,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DeclarativeBlock {
    items: std.ArrayList(DeclarativeItem),
    fn empty(): DeclarativeBlock;
    fn itemCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ExpandedBlock {
    outputs: std.ArrayList(GeneratedDtor),
    combined_code: []u8,
    fn count(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isSpace(c: u8): bool;
export fn skipWsDecl(src: &[]u8, pos: usize): usize;
export fn findBalanced(src: &[]u8, start: usize, open_ch: u8, close_ch: u8): usize?;
export fn extractDtorAttrArgs(raw_attr: &[]u8): !&[]u8;
export fn parseDeclarativeBlock(allocator: std.mem.Allocator, block_src: &[]u8): !DeclarativeBlock;
export fn expandDeclarativeBlock(allocator: std.mem.Allocator, block: &DeclarativeBlock, target: TargetSpec): !ExpandedBlock;
export fn expandDeclarativeSource(allocator: std.mem.Allocator, block_src: &[]u8, target: TargetSpec): !ExpandedBlock;
import { DtorMechanism, ObjectFormat, TargetEnv, TargetOs, TargetSpec } from "./target.cp";
export class PlatformRule {
    os: TargetOs,
    env: TargetEnv,
    object_format: ObjectFormat,
    init_section: &[]u8,
    fini_section: &[]u8,
    process_exit_mech: DtorMechanism,
    module_exit_mech: DtorMechanism,
    supports_priority: bool,
    supports_used_linker: bool,
    cfg_expr: &[]u8,
    fn summary(allocator: std.mem.Allocator): ![]u8;
}

export fn queryPlatformRule(spec: TargetSpec): PlatformRule?;
export fn countPlatformsByFormat(fmt: ObjectFormat): usize;
export fn emitMultiTargetCfgBlock(allocator: std.mem.Allocator, at_module_exit: bool): ![]u8;
import { DtorAttr } from "./attrs.cp";
import { ParsedFn } from "./parse.cp";
import { ObjectFormat, TargetSpec } from "./target.cp";
export class DtorDiagnostic {
    level: DiagnosticLevel,
    code: &[]u8,
    message: []u8,
    fn init(allocator: std.mem.Allocator, level: DiagnosticLevel, code: &[]u8, msg: &[]u8): !DtorDiagnostic;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DtorAuditReport {
    items: std.ArrayList(DtorDiagnostic),
    fn empty(): DtorAuditReport;
    fn push(_: auto, allocator: std.mem.Allocator, level: DiagnosticLevel, code: &[]u8, msg: &[]u8): !void;
    fn errorCount(): usize;
    fn warningCount(): usize;
    fn isClean(): bool;
    fn totalCount(): usize;
    fn formatAll(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn auditDtorItem(allocator: std.mem.Allocator, func: &ParsedFn, attr: &DtorAttr, target: TargetSpec): !DtorAuditReport;
export fn hasDuplicateDtorName(names: &[]&[]u8): bool;

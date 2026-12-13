// Type definitions for CP

export enum Endianness {
    little,
    big
}

export enum CpuFamily {
    unknown,
    intel32,
    intel64,
    arm32,
    arm64,
    mips32,
    mips64,
    ppc32,
    ppc64,
    wasm32,
    il,
    riscv32,
    riscv64
}

export enum Arch {
    unknown,
    x86,
    x86_unknown,
    amd64,
    amd64_h,
    amd64_unknown,
    arm,
    arm_v5,
    arm_v6,
    arm_v6m,
    arm_v7,
    arm_v7f,
    arm_v7s,
    arm_v7k,
    arm_v7m,
    arm_v7em,
    arm_unknown,
    arm64,
    arm64_v8,
    arm64_e,
    arm64_unknown,
    arm64_32,
    arm64_32_v8,
    arm64_32_unknown,
    ppc,
    ppc64,
    mips,
    mips64,
    wasm32,
    riscv32,
    riscv64
}

export enum Language {
    unknown,
    c,
    d,
    go,
    obj_c,
    obj_cxx,
    rust,
    swift,
    cxx,
    csharp,
    visual_basic,
    fsharp,
    java,
    kotlin,
    scala,
    python,
    ruby,
    javascript,
    typescript,
    dart,
    zig_lang
}

export enum NameMangling {
    mangled,
    unmangled,
    unknown
}

export class Name {
    raw: &[]u8,
    mangling_state: NameMangling,
    lang: Language,
    fn init(raw_str: &[]u8, mangling_state: NameMangling, lang: Language): Name;
    fn fromStr(raw_str: &[]u8): Name;
    fn asStr(): &[]u8;
    fn language(): Language;
    fn setLanguage(_: auto, lang: Language);
    fn mangling(): NameMangling;
    fn setMangling(_: auto, m: NameMangling);
    fn isEmpty(): bool;
    fn eql(other: Name): bool;
}

export enum ObjectClass {
    none,
    executable,
    library,
    debug,
    other
}

export enum ObjectKind {
    elf,
    macho,
    pe,
    pdb,
    breakpad,
    sourcebundle,
    wasm,
    portablepdb,
    ppdb,
    unknown
}

export class DebugId {
    uuid: [16]u8,
    appendix: u32,
    fn nil(): DebugId;
    fn fromUuidAndAppendix(uuid: [16]u8, appendix: u32): DebugId;
    fn parseBreakpad(s: &[]u8): !DebugId;
    fn parse(s: &[]u8): !DebugId;
    fn isNil(): bool;
    fn eql(other: DebugId): bool;
    fn formatBreakpad(alloc: std.mem.Allocator): ![]u8;
    fn formatUuid(alloc: std.mem.Allocator): ![]u8;
}

export class CodeId {
    bytes: [32]u8,
    len: usize,
    fn empty(): CodeId;
    fn fromBytes(slice: &[]u8): !CodeId;
    fn parse(hex_str: &[]u8): !CodeId;
    fn isEmpty(): bool;
    fn asSlice(_: auto): &[]u8;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: CodeId): bool;
}

export class PathSplit {
    dir: (&[]u8)?,
    file: &[]u8,
}

export fn isWindowsDrivePath(path: &[]u8): bool;
export fn isWindowsUncPath(path: &[]u8): bool;
export fn isWindowsPath(path: &[]u8): bool;
export fn isAbsolutePath(path: &[]u8): bool;
export fn isPathSep(b: u8): bool;
export fn joinPath(alloc: std.mem.Allocator, base: &[]u8, other: &[]u8): ![]u8;
export fn cleanPath(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn splitPathBytes(path: &[]u8): PathSplit;
export fn splitPath(path: &[]u8): PathSplit;
export fn basename(path: &[]u8): &[]u8;
export fn dirname(path: &[]u8): (&[]u8)?;
export fn fileExtension(path: &[]u8): (&[]u8)?;
export fn shortenPath(alloc: std.mem.Allocator, path: &[]u8, max_len: usize): ![]u8;
export fn toPosixSeparators(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export class InstructionInfo {
    arch: Arch,
    addr: u64,
    crashing_frame: bool,
    signal_num: u32?,
    ip_reg: u64?,
    fn init(arch: Arch, instruction_address: u64): InstructionInfo;
    fn architecture(): Arch;
    fn rawAddress(): u64;
    fn setCrashingFrame(_: auto, flag: bool);
    fn withCrashingFrame(flag: bool): InstructionInfo;
    fn setSignal(_: auto, sig: u32?);
    fn withSignal(sig: u32?): InstructionInfo;
    fn setIpRegisterValue(_: auto, val: u64?);
    fn withIpRegisterValue(val: u64?): InstructionInfo;
    fn alignedAddress(): u64;
    fn previousAddress(): u64;
    fn isCrashSignal(): bool;
    fn shouldAdjustCaller(): bool;
    fn callerAddress(): u64;
}

export fn resolveStackAddresses(arch: Arch, addrs: []u64, first_is_crashing: bool, signal_num: u32?, ip_reg: u64?);
export enum AccessPattern {
    normal,
    random,
    sequential,
    will_need,
    dont_need
}

export enum ByteViewBacking {
    borrowed,
    owned,
    mapped
}

export class ByteView {
    data: &[]u8,
    backing: ByteViewBacking,
    owned_buf: ([]u8)?,
    mapped_ptr: usize,
    mapped_len: usize,
    fn empty(): ByteView;
    fn fromSlice(buf: &[]u8): ByteView;
    fn fromOwned(buf: []u8): ByteView;
    fn copyFromSlice(alloc: std.mem.Allocator, slice: &[]u8): !ByteView;
    fn open(alloc: std.mem.Allocator, path: &[]u8): !ByteView;
    fn backingKind(): ByteViewBacking;
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn byteAt(index: usize): u8?;
    fn subslice(start: usize, end: usize): ByteView;
    fn hasPrefix(prefix: &[]u8): bool;
    fn eql(other: ByteView): bool;
    fn hint(pattern: AccessPattern): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SelfCell {
    owner_val: O,
    derived_val: D,
    fn init(owner_val: O, derived_val: D): SelfCell<O, D>;
    fn owner(): O;
    fn ownerMut(_: auto): &mut O;
    fn get(): D;
    fn getMut(_: auto): &mut D;
    fn intoOwner(): O;
}

export class ByteViewHeader {
    magic: [4]u8,
    size: usize,
    checksum: u32,
    fn parse(data: &[]u8): ByteViewHeader;
}

export class ByteViewCell {
    cell: SelfCell<ByteView, ByteViewHeader>,
    fn init(view: ByteView): ByteViewCell;
    fn owner(): ByteView;
    fn get(): ByteViewHeader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SourceLinkPatternKind {
    exact,
    prefix
}

export class SourceLinkEntry {
    kind: SourceLinkPatternKind,
    pattern_lower: []u8,
    target: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ResolvedUrl {
    value: ([]u8)?,
    fn isMatched(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SourceLinkMappings {
    entries: std.ArrayListUnmanaged(SourceLinkEntry),
    fn init(): SourceLinkMappings;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEmpty(): bool;
    fn len(): usize;
    fn add(_: auto, alloc: std.mem.Allocator, pattern: &[]u8, target: &[]u8): !void;
    fn resolve(alloc: std.mem.Allocator, path: &[]u8): !ResolvedUrl;
}

export enum RegisterRole {
    general,
    instruction_pointer,
    stack_pointer,
    frame_pointer,
    link_register,
    flags,
    floating_point,
    vector,
    segment
}

export class RegisterInfo {
    name: &[]u8,
    dwarf_id: u16,
    size_bytes: u8,
    role: RegisterRole,
    fn init(reg_name: &[]u8, dwarf_num: u16, bytes: u8, reg_role: RegisterRole): RegisterInfo;
    fn isSpecial(): bool;
    fn eql(other: RegisterInfo): bool;
}

export class RegisterValue {
    name: &[]u8,
    value: u64,
    fn init(reg_name: &[]u8, val: u64): RegisterValue;
    fn formatHex(alloc: std.mem.Allocator): ![]u8;
}

export fn x86RegisterByDwarf(dwarf_id: u16): RegisterInfo?;
export fn x8664RegisterByDwarf(dwarf_id: u16): RegisterInfo?;
export fn arm32RegisterByDwarf(dwarf_id: u16): RegisterInfo?;
export fn arm64RegisterByDwarf(dwarf_id: u16): RegisterInfo?;
export fn riscvRegisterByDwarf(dwarf_id: u16, size_bytes: u8): RegisterInfo?;
export fn registerByDwarfId(arch: Arch, dwarf_id: u16): RegisterInfo?;
export fn registerByName(arch: Arch, reg_name: &[]u8): RegisterInfo?;
export fn spRegisterName(arch: Arch): (&[]u8)?;
export fn fpRegisterName(arch: Arch): (&[]u8)?;
export fn lrRegisterName(arch: Arch): (&[]u8)?;
export class RegisterSet {
    arch: Arch,
    entries: [32]RegisterValue,
    count: usize,
    fn init(arch: Arch): RegisterSet;
    fn set(_: auto, reg_name: &[]u8, val: u64): bool;
    fn get(reg_name: &[]u8): u64?;
    fn ipValue(): u64?;
    fn spValue(): u64?;
    fn len(): usize;
}


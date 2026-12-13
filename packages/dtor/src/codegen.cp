// dtor::codegen — Platform-specific destructor macro expansion & linker section codegen (src/macros/perform.rs)
const std = @import("std");
import { DtorAttr, DtorError } from "./attrs.cp";
import { ParsedFn } from "./parse.cp";
import { DtorMechanism, TargetSpec, formatPrioritySection } from "./target.cp";

/// Generated Rust/CP expansion output for a `#[dtor]` function.
pub struct GeneratedDtor {
    pub mechanism: DtorMechanism,
    pub section_name: []u8,
    pub symbol_name: []u8,
    pub code: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.section_name);
        allocator.free(_.symbol_name);
        allocator.free(_.code);
    }
}

/// Resolve the effective `DtorMechanism` for a `DtorAttr` + `TargetSpec`.
pub fn resolveMechanism(attr: *const DtorAttr, target: TargetSpec): DtorMechanism {
    if (attr.link_section != null) return .CustomLinkSection;
    return target.defaultExitMechanism(attr.at_module_exit);
}

/// Generate the linker-section destructor expansion code for a validated `ParsedFn`.
pub fn generateDtorCode(
    allocator: std.mem.Allocator,
    func: *const ParsedFn,
    attr: *const DtorAttr,
    target: TargetSpec,
): !GeneratedDtor {
    try func.validateForDtor();
    try attr.validate();

    const mech = resolveMechanism(attr, target);
    if (mech == .Unsupported) return DtorError.UnsupportedTarget;

    const section_name = if (custom_sec := attr.link_section)
        try allocator.dupe(u8, custom_sec)
    else if (mech == .InitPlusAtexit or mech == .InitPlusCxaAtexit)
        try allocator.dupe(u8, target.initSectionName())
    else
        try formatPrioritySection(allocator, target, attr.priority);
    errdefer allocator.free(section_name);

    const sym_prefix: []const u8 = if (attr.anonymous) "__dtor_anon_" else "__dtor_";
    const symbol_name = try std.fmt.allocPrint(allocator, "{s}{s}", .{ sym_prefix, func.name });
    errdefer allocator.free(symbol_name);

    const code = switch (mech) {
        .InitPlusAtexit => try emitInitAtexit(allocator, func, attr, section_name, symbol_name),
        .InitPlusCxaAtexit => try emitInitCxaAtexit(allocator, func, attr, section_name, symbol_name),
        .ElfFiniArray, .MachOModTermFunc, .WindowsCrtXpu, .CustomLinkSection => try emitDirectSection(allocator, func, attr, section_name, symbol_name),
        .Unsupported => return DtorError.UnsupportedTarget,
    };

    return .{
        .mechanism = mech,
        .section_name = section_name,
        .symbol_name = symbol_name,
        .code = code,
    };
}

fn emitInitAtexit(
    allocator: std.mem.Allocator,
    func: *const ParsedFn,
    attr: *const DtorAttr,
    init_section: []const u8,
    symbol_name: []const u8,
): ![]u8 {
    const used_attr = attr.used_mode.rustAttr();
    const crate_path = attr.effectiveCratePath();
    const unsafe_kw: []const u8 = if (func.is_unsafe) "unsafe " else "";

    return try std.fmt.allocPrint(
        allocator,
        \\{s}{s}fn {s}() {s}
        \\#[allow(non_upper_case_globals)]
        \\{s}
        \\#[link_section = "{s}"]
        \\static {s}_init: extern "C" fn() = {{
        \\    extern "C" fn __register_dtor() {{
        \\        extern "C" fn __run_dtor() {{ {s}(); }}
        \\        unsafe {{ {s}::__support::atexit(__run_dtor); }}
        \\    }}
        \\    __register_dtor
        \\}};
        \\
        ,
        .{ func.visibility.rustPrefix(), unsafe_kw, func.name, func.body, used_attr, init_section, symbol_name, func.name, crate_path },
    );
}

fn emitInitCxaAtexit(
    allocator: std.mem.Allocator,
    func: *const ParsedFn,
    attr: *const DtorAttr,
    init_section: []const u8,
    symbol_name: []const u8,
): ![]u8 {
    const used_attr = attr.used_mode.rustAttr();
    const crate_path = attr.effectiveCratePath();
    const unsafe_kw: []const u8 = if (func.is_unsafe) "unsafe " else "";

    return try std.fmt.allocPrint(
        allocator,
        \\{s}{s}fn {s}() {s}
        \\#[allow(non_upper_case_globals)]
        \\{s}
        \\#[link_section = "{s}"]
        \\static {s}_cxa_init: extern "C" fn() = {{
        \\    extern "C" fn __register_cxa_dtor() {{
        \\        extern "C" fn __run_dtor(_arg: *mut core::ffi::c_void) {{ {s}(); }}
        \\        unsafe {{ {s}::__support::cxa_atexit(__run_dtor, core::ptr::null_mut()); }}
        \\    }}
        \\    __register_cxa_dtor
        \\}};
        \\
        ,
        .{ func.visibility.rustPrefix(), unsafe_kw, func.name, func.body, used_attr, init_section, symbol_name, func.name, crate_path },
    );
}

fn emitDirectSection(
    allocator: std.mem.Allocator,
    func: *const ParsedFn,
    attr: *const DtorAttr,
    section_name: []const u8,
    symbol_name: []const u8,
): ![]u8 {
    const used_attr = attr.used_mode.rustAttr();
    const unsafe_kw: []const u8 = if (func.is_unsafe) "unsafe " else "";

    return try std.fmt.allocPrint(
        allocator,
        \\{s}{s}fn {s}() {s}
        \\#[allow(non_upper_case_globals)]
        \\{s}
        \\#[link_section = "{s}"]
        \\static {s}_fini: extern "C" fn() = {{
        \\    extern "C" fn __fini_trampoline() {{ {s}(); }}
        \\    __fini_trampoline
        \\}};
        \\
        ,
        .{ func.visibility.rustPrefix(), unsafe_kw, func.name, func.body, used_attr, section_name, symbol_name, func.name },
    );
}

/// Emit a declarative `dtor::declarative::dtor! { ... }` invocation string for documentation/tooling.
pub fn emitDeclarativeMacroWrapper(allocator: std.mem.Allocator, fn_name: []const u8, attr: *const DtorAttr): ![]u8 {
    const attr_str = try attr.format(allocator);
    defer allocator.free(attr_str);
    return try std.fmt.allocPrint(
        allocator,
        \\::dtor::declarative::dtor! {{
        \\    {s}
        \\    fn {s}() {{ /* body */ }}
        \\}}
        \\
        ,
        .{ attr_str, fn_name },
    );
}

/// Check whether a generated code snippet contains a given linker section directive.
pub fn codeContainsSection(code: []const u8, section: []const u8): bool {
    return std.mem.indexOf(u8, code, section) != null;
}

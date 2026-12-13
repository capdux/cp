// Unit tests for packages/dtor (crates.io/dtor@1.0.7)
const std = @import("std");
import {
    DtorAttr,
    DtorError,
    DtorMechanism,
    DtorRegistry,
    DtorScope,
    ExitPhase,
    ObjectFormat,
    TargetCapabilities,
    TargetSpec,
    UsedMode,
    codeContainsSection,
    emitDeclarativeMacroWrapper,
    generateDtorCode,
    lookupStandardTarget,
    parseDtorAttribute,
    parseFnItem,
} from "../../packages/dtor/src/index.cp";

const CounterCtx = struct {
    hits: usize = 0,
};

fn bumpCounter(ptr: *anyopaque) {
    unsafe {
        let ctx: *CounterCtx = @ptrCast(@alignCast(ptr));
        ctx.hits += 1;
    }
}

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. TargetSpec & TargetCapabilities across Linux/macOS/Windows/Wasm
    const linux = lookupStandardTarget("x86_64-unknown-linux-gnu").?;
    const linux_caps = TargetCapabilities.detect(linux);
    try std.testing.expect(linux_caps.supports_cxa_atexit);
    try std.testing.expectEqual(DtorMechanism.InitPlusCxaAtexit, linux_caps.preferredProcessExitMechanism());
    try std.testing.expectEqual(DtorMechanism.ElfFiniArray, linux_caps.preferredModuleExitMechanism());

    const mac = TargetSpec.macosAarch64();
    const mac_caps = TargetCapabilities.detect(mac);
    try std.testing.expectEqual(ObjectFormat.MachO, mac.objectFormat());
    try std.testing.expectEqual(DtorMechanism.MachOModTermFunc, mac_caps.preferredModuleExitMechanism());

    const win = TargetSpec.windowsMsvc();
    try std.testing.expectEqualStrings(".CRT$XPU", win.finiSectionName());

    const wasi = TargetSpec.wasm32Wasi();
    try std.testing.expect(!TargetCapabilities.detect(wasi).isSupported());

    // 2. Attribute parsing & validation
    let attr = try parseDtorAttribute(allocator, "used(linker), link_section = \".custom_fini\", crate_path = my::dtor, anonymous");
    defer attr.deinit(allocator);
    try std.testing.expectEqual(UsedMode.Linker, attr.used_mode);
    try std.testing.expect(attr.anonymous);
    try std.testing.expectEqualStrings(".custom_fini", attr.link_section.?);
    try std.testing.expectEqualStrings("my::dtor", attr.effectiveCratePath());

    try std.testing.expectError(
        DtorError.ConflictingOptions,
        parseDtorAttribute(allocator, "at_module_exit, link_section = \".fini\""),
    );

    // 3. Function item parsing & validation
    let fn_ok = try parseFnItem(allocator, "pub unsafe fn cleanup_global() { do_cleanup(); }");
    defer fn_ok.deinit(allocator);
    try fn_ok.validateForDtor();
    try std.testing.expect(fn_ok.is_unsafe);
    try std.testing.expectEqualStrings("cleanup_global", fn_ok.name);

    let fn_bad = try parseFnItem(allocator, "async fn bad_dtor() {}");
    defer fn_bad.deinit(allocator);
    try std.testing.expectError(DtorError.AsyncNotAllowed, fn_bad.validateForDtor());

    // 4. Code generation for Linux __cxa_atexit, macOS mod_term_func, Windows .CRT$XPU
    let attr_default = DtorAttr.defaults();
    let gen_linux = try generateDtorCode(allocator, &fn_ok, &attr_default, linux);
    defer gen_linux.deinit(allocator);
    try std.testing.expectEqual(DtorMechanism.InitPlusCxaAtexit, gen_linux.mechanism);
    try std.testing.expect(codeContainsSection(gen_linux.code, ".init_array"));
    try std.testing.expect(codeContainsSection(gen_linux.code, "cxa_atexit"));

    let attr_mod = try parseDtorAttribute(allocator, "at_module_exit");
    defer attr_mod.deinit(allocator);
    let gen_mac = try generateDtorCode(allocator, &fn_ok, &attr_mod, mac);
    defer gen_mac.deinit(allocator);
    try std.testing.expect(codeContainsSection(gen_mac.code, "__DATA,__mod_term_func"));

    const decl_wrap = try emitDeclarativeMacroWrapper(allocator, "cleanup_global", &attr_mod);
    defer allocator.free(decl_wrap);
    try std.testing.expect(std.mem.indexOf(u8, decl_wrap, "declarative::dtor!") != null);

    // 5. Runtime LIFO + priority + module-exit DtorRegistry
    let reg = DtorRegistry.init();
    defer reg.deinit(allocator);
    let counter = CounterCtx{ .hits = 0 };

    * = try reg.register(allocator, "first_registered", bumpCounter, &counter);
    * = try reg.register(allocator, "second_registered", bumpCounter, &counter);
    * = try reg.registerDetailed(allocator, "high_prio", "main", .ProcessExit, 100, bumpCounter, &counter);
    * = try reg.registerAtModuleExit(allocator, "plugin_a", "plugin_cleanup", bumpCounter, &counter);

    const mod_ran = try reg.runModuleExit(allocator, "plugin_a");
    try std.testing.expectEqual(@as(usize, 1), mod_ran);
    try std.testing.expectEqual(@as(usize, 1), counter.hits);

    const proc_ran = try reg.runProcessExit(allocator);
    try std.testing.expectEqual(@as(usize, 3), proc_ran);
    try std.testing.expectEqual(@as(usize, 4), counter.hits);
    try std.testing.expectEqual(ExitPhase.Exited, reg.phase);

    const names = try reg.traceNames(allocator);
    defer allocator.free(names);
    try std.testing.expectEqualStrings("plugin_cleanup", names[0]);
    try std.testing.expectEqualStrings("high_prio", names[1]);
    try std.testing.expectEqualStrings("second_registered", names[2]);
    try std.testing.expectEqualStrings("first_registered", names[3]);

    std.debug.print("testPkgDtor: PASS\n", .{});
}

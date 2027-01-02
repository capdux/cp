// cap/test/testPkgWast.cp — Comprehensive tests for wast@264.0.0 package
import { ManagedVec } from "cap:col";
import {
    Lexer,
    TokenKind,
    ParseBuffer,
    watToWasm,
    watToWasmWithOptions,
    EncodeOptions,
    GenerateDwarf,
    parseModuleFromBuffer,
    parseComponentFromBuffer,
    parseWastFromBuffer,
    resolveModule,
    validateCoreModule,
    formatCoreModule,
    resolveComponent,
    validateComponent,
    formatComponent,
    ComponentSummary,
    WastDirectiveKind,
    WastRetCoreKind,
    WastArgCoreKind,
    WastArgCore,
    WastRetCore,
    WastScriptSummary,
    matchesWastRetCore,
    matchesF32Pattern,
    matchesF64Pattern,
    NanPatternF32,
    NanPatternF64,
    parseV128Pattern,
    parseWastEither,
    formatWastArgCore,
    formatWastRetCore,
    parseWastVal,
    formatWastVal,
    WastValKind,
    parseItemRef,
    Gensym,
    ComponentField,
    CORE_WASM_HEADER,
    COMPONENT_WASM_HEADER,
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_EXPORT,
    SEC_CODE,
    SEC_DATA,
    SEC_DATA_COUNT,
    SEC_TAG,
    SEC_CUSTOM,
    inspectWasmBinary,
    BinaryKind,
    decodeCoreBinarySummary,
    decodeComponentBinarySummary,
    parseWatI32,
    parseWatI64,
    parseWatU64,
    parseWatF32,
    parseWatF64,
    unescapeWatString,
    Float32,
    Float64,
    V128Const,
    Span,
    WastError,
    ErrorKind,
    classifyKeyword,
    KeywordCategory,
    DwarfBuilder,
    BinaryWriter,
    NameSectionBuilder,
    BranchHint,
    encodeBranchHintsSection,
    tryParseExtInstruction,
    ExtInstrKind,
    simdOpName,
    gcOpName,
    atomicOpName,
    miscFcOpName,
    simpleOpName,
    ExprMetrics,
    instructionStackEffect,
} from "wast";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

fn assertEqBytes(a: []const u8, b: []const u8) {
    if (!std.mem.eql(u8, a, b)) @panic("byte slice mismatch");
}

fn contains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // -------------------------------------------------------------------------
    // 1. Lexer, Numeric/Float/String Parsing, Diagnostics, and Keyword Registry
    // -------------------------------------------------------------------------
    {
        let lex = Lexer.init("(module ;; line comment\n (; nested (; block ;) comment ;) (func $add (param $a i32) (result i32) (i32.add (local.get $a) (i32.const 0x2a))))");
        let toks = try lex.tokenizeNonTrivia(alloc);
        defer toks.deinit();
        assertTrue(toks.items.len > 15);
        assertTrue(toks.items[0].kind == TokenKind.LParen);
        assertTrue(toks.items[1].kind == TokenKind.Keyword);

        assertTrue((try parseWatI32("42", true)) == 42);
        assertTrue((try parseWatI32("-0x1_0", true)) == -16);
        assertTrue((try parseWatI32("-2147483648", true)) == -2147483648);
        assertTrue((try parseWatI64("0xffff_ffff_ffff_ffff", true)) == -1);
        assertTrue((try parseWatU64("1_000_000")) == 1000000);

        const f32v = try parseWatF32("3.5");
        assertTrue(f32v.toF32() == 3.5);
        const f32_nan = try parseWatF32("nan");
        assertTrue(f32_nan.isCanonicalNan());
        const f64_inf = try parseWatF64("-inf");
        assertTrue(std.math.isNegativeInf(f64_inf.toF64()));
        const f64_nan = try parseWatF64("nan:0x1234");
        assertTrue(f64_nan.isNan());

        const unesc = try unescapeWatString(alloc, "\"hello\\n\\21\\u{2603}\"");
        defer alloc.free(unesc);
        assertTrue(unesc[5] == '\n');
        assertTrue(unesc[6] == '!');

        // Error diagnostic formatting
        let err_val = WastError.parse(Span.fromOffset(10), "(module\n  (bad_token))", "unexpected token");
        err_val.setPath("test.wat");
        const formatted = try err_val.format(alloc);
        defer alloc.free(formatted);
        assertTrue(contains(formatted, "test.wat:2:3"));
        assertTrue(contains(formatted, "(bad_token))"));

        // Keyword classification
        assertTrue(classifyKeyword("func") == KeywordCategory.ModuleField);
        assertTrue(classifyKeyword("i32x4.add") == KeywordCategory.SimdInstruction);
        assertTrue(classifyKeyword("struct.new") == KeywordCategory.GcInstruction);
        assertTrue(classifyKeyword("i32.atomic.rmw.add") == KeywordCategory.AtomicInstruction);
        assertTrue(classifyKeyword("assert_return") == KeywordCategory.WastDirective);
        assertTrue(classifyKeyword("component") == KeywordCategory.ComponentKeyword);
        assertTrue(std.mem.eql(u8, simdOpName(0xae), "i32x4.add"));
        assertTrue(std.mem.eql(u8, gcOpName(0x00), "struct.new"));
        assertTrue(std.mem.eql(u8, atomicOpName(0x1e), "i32.atomic.rmw.add"));
        assertTrue(std.mem.eql(u8, miscFcOpName(0x0a), "memory.copy"));
        assertTrue(std.mem.eql(u8, simpleOpName(0x6a), "i32.add"));
    }

    // -------------------------------------------------------------------------
    // 2. Empty Core Module -> Exact 8-byte Header
    // -------------------------------------------------------------------------
    {
        const wasm = try watToWasm(alloc, "(module)");
        defer alloc.free(wasm);
        assertEqBytes(wasm, CORE_WASM_HEADER[0..]);
    }

    // -------------------------------------------------------------------------
    // 3. Full Core Module: Imports, Inline Exports, Folded & Flat Control Flow,
    //    Memory + Inline Data, Table + Inline Elem, Globals, Custom Sections,
    //    Name Resolution, Validation, Pretty-Printing, and Binary Round-Trip
    // -------------------------------------------------------------------------
    {
        const src =
            \\(module $calc
            \\  (type $binop (func (param i32 i32) (result i32)))
            \\  (import "env" "log" (func $log (param i32)))
            \\  (memory $mem (export "mem") (data "hello wasm"))
            \\  (table $tbl funcref (elem $add))
            \\  (global $counter (export "counter") (mut i32) (i32.const 100))
            \\  (func $add (export "add") (param $x i32) (param $y i32) (result i32)
            \\    (local $tmp i32)
            \\    (local.set $tmp (i32.add (local.get $x) (local.get $y)))
            \\    (call $log (local.get $tmp))
            \\    (if (result i32) (i32.gt_s (local.get $tmp) (i32.const 0))
            \\      (then (local.get $tmp))
            \\      (else (i32.const 0))))
            \\  (func $loop_sum (export "loop_sum") (param $n i32) (result i32)
            \\    (local $acc i32)
            \\    (block $done
            \\      (loop $again
            \\        (br_if $done (i32.le_s (local.get $n) (i32.const 0)))
            \\        (local.set $acc (i32.add (local.get $acc) (local.get $n)))
            \\        (local.set $n (i32.sub (local.get $n) (i32.const 1)))
            \\        (br $again)))
            \\    (local.get $acc))
            \\  (@producers
            \\    (processed-by "wast-cp" "264.0.0"))
            \\  (@custom "my_meta" "abc123")
            \\)
        ;

        // Parse, resolve, validate, and pretty-print AST
        let buf = try ParseBuffer.init(alloc, src);
        defer buf.deinit();
        let mod = try parseModuleFromBuffer(&buf);
        defer mod.deinit(alloc);

        let names = try resolveModule(alloc, &mod);
        defer names.deinit(alloc);
        assertTrue(names.lookupFunc("log").? == 0);
        assertTrue(names.lookupFunc("add").? == 1);
        assertTrue(names.lookupFunc("loop_sum").? == 2);
        assertTrue(names.lookupType("binop").? == 0);

        let vrep = try validateCoreModule(alloc, &mod);
        defer vrep.deinit(alloc);
        assertTrue(vrep.isOk());
        assertTrue(vrep.func_count == 3);
        assertTrue(vrep.memory_count == 1);
        assertTrue(vrep.table_count == 1);
        assertTrue(vrep.global_count == 1);
        assertTrue(vrep.export_count == 4);

        const pretty = try formatCoreModule(alloc, &mod);
        defer alloc.free(pretty);
        assertTrue(contains(pretty, "(module $calc"));
        assertTrue(contains(pretty, "(export \"add\""));

        // Encode with name section enabled & verify binary structure
        let opts = EncodeOptions.default();
        * = opts.names(true);
        const wasm = try watToWasmWithOptions(alloc, src, opts);
        defer alloc.free(wasm);
        assertEqBytes(wasm[0..8], CORE_WASM_HEADER[0..]);

        let insp = try inspectWasmBinary(alloc, wasm);
        defer insp.deinit(alloc);
        assertTrue(insp.kind == BinaryKind.CoreModule);
        assertTrue(insp.findSection(SEC_TYPE) != null);
        assertTrue(insp.findSection(SEC_IMPORT) != null);
        assertTrue(insp.findSection(SEC_FUNCTION) != null);
        assertTrue(insp.findSection(SEC_CODE) != null);
        assertTrue(insp.findSection(SEC_DATA) != null);
        assertTrue(insp.hasCustomSection("name"));
        assertTrue(insp.hasCustomSection("producers"));
        assertTrue(insp.hasCustomSection("my_meta"));

        let dec_sum = try decodeCoreBinarySummary(alloc, wasm);
        defer dec_sum.deinit(alloc);
        assertTrue(dec_sum.defined_funcs == 2);
        assertTrue(dec_sum.code_bodies == 2);
        assertTrue(dec_sum.memories == 1);
        assertTrue(dec_sum.globals == 1);
        assertTrue(dec_sum.findImport("env", "log") != null);
        assertTrue(dec_sum.findExport("add").?.index == 1);
        assertTrue(dec_sum.findExport("loop_sum").?.index == 2);
        assertTrue(dec_sum.findExport("mem") != null);
        assertTrue(dec_sum.findExport("counter") != null);

        // Extended NameSectionBuilder + BranchHints
        let nsb = try NameSectionBuilder.fromModule(alloc, &mod, &names);
        defer nsb.deinit(alloc);
        let nw = BinaryWriter.init(alloc);
        defer nw.deinit();
        try nsb.encodeInto(alloc, &nw);
        assertTrue(nw.len() > 20);

        let hints: [1]BranchHint = [BranchHint.init(Span.zero(), true)];
        try encodeBranchHintsSection(alloc, &nw, hints[0..]);
        assertTrue(nw.len() > 40);
    }

    // -------------------------------------------------------------------------
    // 4. SIMD, GC, Exception Handling, Bulk Memory, Atomics, Stack Switching
    // -------------------------------------------------------------------------
    {
        const ext_src =
            \\(module
            \\  (type $pt (struct (field $x i32) (field $y (mut i32))))
            \\  (type $arr (array (mut i32)))
            \\  (memory 1 2 shared)
            \\  (tag $err (param i32))
            \\  (data $d "payload")
            \\  (func $simd_gc (export "simd_gc") (result i32)
            \\    (local $v v128)
            \\    (local $p (ref null $pt))
            \\    (local.set $v
            \\      (i32x4.add
            \\        (v128.const i32x4 1 2 3 4)
            \\        (v128.const i32x4 10 20 30 40)))
            \\    (local.set $p (struct.new $pt (i32.const 7) (i32.const 8)))
            \\    (memory.init $d (i32.const 0) (i32.const 0) (i32.const 7))
            \\    (drop (i32.atomic.rmw.add (i32.const 0) (i32.const 1)))
            \\    (atomic.fence)
            \\    (struct.get $pt $x (local.get $p)))
            \\  (func $try_fn (export "try_fn")
            \\    (block $caught (result i32)
            \\      (try_table (catch $err $caught)
            \\        (throw $err (i32.const 99)))
            \\      (i32.const 0))
            \\    (drop))
            \\)
        ;
        const wasm = try watToWasm(alloc, ext_src);
        defer alloc.free(wasm);
        assertEqBytes(wasm[0..8], CORE_WASM_HEADER[0..]);

        let insp = try inspectWasmBinary(alloc, wasm);
        defer insp.deinit(alloc);
        assertTrue(insp.findSection(SEC_TAG) != null);
        assertTrue(insp.findSection(SEC_DATA_COUNT) != null);

        // Stack switching & wide arithmetic parser
        let sbuf = try ParseBuffer.init(alloc, "cont.new 0 i64.add128");
        defer sbuf.deinit();
        let sp = sbuf.parser();
        let e1 = (try tryParseExtInstruction(&sp)).?;
        defer e1.deinit(alloc);
        assertTrue(e1.kind == ExtInstrKind.ContNew);
        let e2 = (try tryParseExtInstruction(&sp)).?;
        defer e2.deinit(alloc);
        assertTrue(e2.kind == ExtInstrKind.I64Add128);
    }

    // -------------------------------------------------------------------------
    // 5. DWARF Debug Info Section Generation
    // -------------------------------------------------------------------------
    {
        let dw = DwarfBuilder.init(GenerateDwarf.Lines, "sample.wat", "(module\n  (func (i32.const 1)))\n");
        defer dw.deinit(alloc);
        try dw.recordInstr(alloc, 4, Span.fromOffset(10));
        try dw.recordSubprogram(alloc, "main", 0, 4, 12, Span.fromOffset(10));

        let w = BinaryWriter.init(alloc);
        defer w.deinit();
        try w.writeCoreHeader();
        try dw.emitSections(alloc, &w);

        let insp = try inspectWasmBinary(alloc, w.bytes());
        defer insp.deinit(alloc);
        assertTrue(insp.hasCustomSection(".debug_str"));
        assertTrue(insp.hasCustomSection(".debug_abbrev"));
        assertTrue(insp.hasCustomSection(".debug_info"));
        assertTrue(insp.hasCustomSection(".debug_line"));
    }

    // -------------------------------------------------------------------------
    // 6. Component Model WAT, Types, Canon Lift/Lower, ItemRef, WastVal, Binary
    // -------------------------------------------------------------------------
    {
        const comp_src =
            \\(component $app
            \\  (type $point (record (field "x" f32) (field "y" f32)))
            \\  (type $color (enum "red" "green" "blue"))
            \\  (type $opt_u32 (option u32))
            \\  (type $res (result string (error u32)))
            \\  (core module $m
            \\    (func (export "f") (param i32) (result i32)
            \\      (i32.add (local.get 0) (i32.const 1))))
            \\  (core instance $i (instantiate $m))
            \\  (alias core export $i "f" (core func $f))
            \\  (type $ft (func (param "x" u32) (result u32)))
            \\  (canon lift (core func $f) (func $lifted (type $ft)))
            \\  (export "inc" (func $lifted))
            \\)
        ;

        let cbuf = try ParseBuffer.init(alloc, comp_src);
        defer cbuf.deinit();
        let comp = try parseComponentFromBuffer(&cbuf);
        defer comp.deinit(alloc);

        const csum = ComponentSummary.fromComponent(&comp);
        assertTrue(csum.core_modules == 1);
        assertTrue(csum.comp_types == 5);
        assertTrue(csum.exports == 1);

        let cns = try resolveComponent(alloc, &comp);
        defer cns.deinit(alloc);
        let cvrep = try validateComponent(alloc, &comp);
        defer cvrep.deinit(alloc);
        assertTrue(cvrep.isOk());

        const cpretty = try formatComponent(alloc, &comp);
        defer alloc.free(cpretty);
        assertTrue(contains(cpretty, "(component $app"));
        assertTrue(contains(cpretty, "(record (field \"x\" f32)"));

        const cwasm = try watToWasm(alloc, comp_src);
        defer alloc.free(cwasm);
        assertEqBytes(cwasm[0..8], COMPONENT_WASM_HEADER[0..]);

        let cdec = try decodeComponentBinarySummary(alloc, cwasm);
        defer cdec.deinit(alloc);
        assertTrue(cdec.core_module_sections == 1);
        assertTrue(cdec.canon_sections == 1);
        assertTrue(cdec.hasExport("inc"));

        // Component WastVal parsing, equality, formatting
        let vbuf = try ParseBuffer.init(alloc, "(record.const (field \"id\" (u32.const 7)) (field \"tags\" (list.const (str.const \"a\") (str.const \"b\"))))");
        defer vbuf.deinit();
        let vp = vbuf.parser();
        let wval = try parseWastVal(&vp);
        defer wval.deinit(alloc);
        assertTrue(wval.kind == WastValKind.Record);
        assertTrue(wval.eql(&wval));
        const wv_str = try formatWastVal(alloc, &wval);
        defer alloc.free(wv_str);
        assertTrue(contains(wv_str, "(record.const"));

        // ItemRef chained alias expansion
        let rbuf = try ParseBuffer.init(alloc, "(func $inst \"a\" \"b\")");
        defer rbuf.deinit();
        let rp = rbuf.parser();
        let iref = try parseItemRef(&rp);
        defer iref.deinit(alloc);
        assertTrue(iref.isChained());
        let gs = Gensym.init();
        let expanded = ManagedVec<ComponentField>.init(alloc);
        defer {
            let k: usize = 0;
            while (k < expanded.items.len) {
                expanded.items[k].deinit(alloc);
                k += 1;
            }
            expanded.deinit();
        }
        * = try iref.expandInto(alloc, Span.zero(), &gs, *expanded);
        assertTrue(expanded.items.len == 2);
    }

    // -------------------------------------------------------------------------
    // 7. WAST Script Directives, NaN & V128 Pattern Matching, WastEither
    // -------------------------------------------------------------------------
    {
        const script =
            \\(module $m
            \\  (func (export "add") (param i32 i32) (result i32)
            \\    local.get 0
            \\    local.get 1
            \\    i32.add))
            \\(register "math" $m)
            \\(assert_return (invoke "add" (i32.const 2) (i32.const 3)) (i32.const 5))
            \\(assert_return (invoke "nan_fn") (f32.const nan:canonical))
            \\(assert_trap (invoke "div" (i32.const 1) (i32.const 0)) "integer divide by zero")
            \\(assert_malformed (module quote "(invalid") "unexpected")
            \\(assert_invalid (module (func (result i32))) "type mismatch")
        ;
        let buf = try ParseBuffer.init(alloc, script);
        defer buf.deinit();
        let w = try parseWastFromBuffer(&buf);
        defer w.deinit(alloc);

        const sum = WastScriptSummary.analyze(&w);
        assertTrue(sum.total_directives == 7);
        assertTrue(sum.modules == 1);
        assertTrue(sum.registers == 1);
        assertTrue(sum.assert_returns == 2);
        assertTrue(sum.assert_traps == 1);
        assertTrue(sum.assert_malformed == 1);
        assertTrue(sum.assert_invalid == 1);

        // Matching checks
        const arg5 = WastArgCore.i32Val(5);
        const ret5 = WastRetCore.i32Val(5);
        assertTrue(matchesWastRetCore(&ret5, &arg5));

        const cnan = Float32.fromBits(0x7FC0_0000);
        assertTrue(matchesF32Pattern(NanPatternF32.canonical(), cnan));
        assertTrue(matchesF32Pattern(NanPatternF32.arithmetic(), cnan));

        // V128Pattern with NaN lane
        let pbuf = try ParseBuffer.init(alloc, "f32x4 nan:canonical 1.0 2.0 nan:arithmetic");
        defer pbuf.deinit();
        let pp = pbuf.parser();
        const vpat = try parseV128Pattern(&pp);
        const v_lanes: [4]Float32 = [cnan, Float32.fromF32(1.0), Float32.fromF32(2.0), cnan];
        const actual_v = V128Const.fromF32x4(v_lanes);
        assertTrue(vpat.matches(actual_v));

        // WastEither
        let ebuf = try ParseBuffer.init(alloc, "(either (i32.const 1) (i32.const 2))");
        defer ebuf.deinit();
        let ep = ebuf.parser();
        let either = try parseWastEither(&ep);
        defer either.deinit(alloc);
        assertTrue(either.len() == 2);

        const fmt_arg = try formatWastArgCore(alloc, &arg5);
        defer alloc.free(fmt_arg);
        assertEqBytes(fmt_arg, "(i32.const 5)");
        const fmt_ret = try formatWastRetCore(alloc, &ret5);
        defer alloc.free(fmt_ret);
        assertEqBytes(fmt_ret, "(i32.const 5)");
    }

    std.debug.print("testPkgWast: all 7 comprehensive test suites passed!\n", .{});
}

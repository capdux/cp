// cap/test/testPkgInferno.cp — Comprehensive tests for the `inferno` package
const std = @import("std");
import { expect } from "cap:test";
import {
    fixPartiallyDemangledRustSymbol,
    isVmlinux,
    isKernel,
    tidyGeneric,
    tidyJava,
    PerfOptions,
    PerfFolder,
    DtraceOptions,
    DtraceFolder,
    SampleOptions,
    SampleFolder,
    VtuneOptions,
    VtuneFolder,
    GhcSource,
    GhcprofOptions,
    GhcprofFolder,
    VsprofFolder,
    getNextNumber,
    XctraceFolder,
    RecursiveFolder,
    DetectedFormat,
    GuessFolder,
    DifferentialOptions,
    stripHexAddress,
    diffFromSlices,
    Color,
    BasicPalette,
    MultiPalette,
    Palette,
    BackgroundColor,
    parseHexColor,
    resolveJava,
    resolvePerl,
    resolvePython,
    resolveJs,
    resolveRust,
    PaletteMap,
    parsePaletteLine,
    namehash,
    colorScale,
    FuncFrameAttrsMap,
    mergeFrames,
    Direction,
    FlamegraphOptions,
    deannotate,
    fromLines,
    fromSlice,
    InfernoCommand,
    parseFlamegraphArgs,
    runInfernoCommand,
} from "inferno";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Rust symbol demangling & matcher helpers
    {
        let r1 = try fixPartiallyDemangledRustSymbol(alloc, "std::sys::unix::fs::File::open::hb90e1c1c787080f0");
        defer r1.deinit(alloc);
        expect(std.mem.eql(u8, r1.slice, "std::sys::unix::fs::File::open"));

        let r2 = try fixPartiallyDemangledRustSymbol(
            alloc,
            "_$LT$F$u20$as$u20$alloc..boxed..FnBox$LT$A$GT$$GT$::call_box::h8612a2a83552fc2d",
        );
        defer r2.deinit(alloc);
        expect(std.mem.eql(u8, r2.slice, "<F as alloc::boxed::FnBox<A>>::call_box"));

        let r3 = try fixPartiallyDemangledRustSymbol(alloc, "plain_c_function");
        defer r3.deinit(alloc);
        expect(!r3.owned);
        expect(std.mem.eql(u8, r3.slice, "plain_c_function"));

        expect(isVmlinux("/usr/lib/debug/boot/vmlinux-5.4.14-cloudflare-2020.1.11"));
        expect(!isVmlinux("vmlinux/"));
        expect(isKernel("[kernel.kallsyms]"));
        expect(isKernel("module.ko"));
        expect(!isKernel("[unknown]"));

        const tg1 = try tidyGeneric(alloc, "go/build.(*importReader).readByte");
        defer alloc.free(tg1);
        expect(std.mem.eql(u8, tg1, "go/build.(*importReader).readByte"));

        const tg2 = try tidyGeneric(alloc, "foo<Vec::<usize>>(Vec<usize>)");
        defer alloc.free(tg2);
        expect(std.mem.eql(u8, tg2, "foo<Vec::<usize>>"));

        const tj = try tidyJava(alloc, "Lorg/mozilla/javascript/ContextFactory:.call");
        defer alloc.free(tj);
        expect(std.mem.eql(u8, tj, "org/mozilla/javascript/ContextFactory:.call"));
    }

    // 2. Perf collapser
    {
        const perf_input =
            "# perf script header\n" ++
            "myapp 1234/5678 100.000001: 10 cycles:\n" ++
            "\tffffffff8103ce3b native_safe_halt+0x10 ([kernel.kallsyms])\n" ++
            "\t00007f0012345678 work(int) (/usr/bin/myapp)\n" ++
            "\t00007f0012340000 main (/usr/bin/myapp)\n" ++
            "\n" ++
            "myapp 1234/5678 100.000002: 5 cycles:\n" ++
            "\t00007f0012345678 work(int) (/usr/bin/myapp)\n" ++
            "\t00007f0012340000 main (/usr/bin/myapp)\n" ++
            "\n";

        let opts = PerfOptions.defaultOptions();
        opts.annotate_kernel = true;
        let folder = PerfFolder.fromOptions(alloc, opts);
        defer folder.deinit();

        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(perf_input, &out);

        expect(std.mem.indexOf(u8, out.items, "myapp;main;work;native_safe_halt_[k] 10\n") != null);
        expect(std.mem.indexOf(u8, out.items, "myapp;main;work 5\n") != null);
    }

    // 3. DTrace collapser
    {
        const dtrace_input =
            "dtrace: description 'profile-97' matched 1 probe\n" ++
            "\n" ++
            "              unix`tsc_gethrtimeunscaled+0x21\n" ++
            "              genunix`syscall_mstate+0x5d\n" ++
            "              unix`sys_syscall+0x10e\n" ++
            "                3\n" ++
            "\n";

        let folder = DtraceFolder.init(alloc);
        defer folder.deinit();
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(dtrace_input, &out);
        expect(std.mem.eql(u8, out.items, "unix`sys_syscall;genunix`syscall_mstate;unix`tsc_gethrtimeunscaled 3\n"));
        expect(std.mem.eql(u8, DtraceFolder.uncpp("TestClass::Method(int)"), "TestClass::Method"));
    }

    // 4. macOS sample collapser
    {
        const sample_input =
            "Sampling process 1234 for 1 seconds\n" ++
            "Call graph:\n" ++
            "    100 Thread_1\n" ++
            "    + 100 start  (in libdyld.dylib) + 1\n" ++
            "    +   60 main  (in myapp) + 10\n" ++
            "    +     60 compute  (in myapp) + 20\n" ++
            "    +   40 __psynch_cvwait  (in libsystem_kernel.dylib) + 5\n" ++
            "Total number in stack (recursive counted multiple, when >=5):\n";

        let folder = SampleFolder.init(alloc);
        defer folder.deinit();
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(sample_input, &out);
        expect(std.mem.eql(u8, out.items, "Thread_1;libdyld`start;myapp`main;myapp`compute 60\n"));
    }

    // 5. VTune CSV collapser
    {
        const vtune_input =
            "Function Stack,CPU Time:Self,Module\n" ++
            "main,0.000,app.exe\n" ++
            " \"do work\",0.250,app.exe\n" ++
            "  leaf,0.125,lib.dll\n";

        let folder = VtuneFolder.init(alloc);
        defer folder.deinit();
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(vtune_input, &out);
        expect(std.mem.indexOf(u8, out.items, "app.exe`main;app.exe`do work 250\n") != null);
        expect(std.mem.indexOf(u8, out.items, "app.exe`main;app.exe`do work;lib.dll`leaf 125\n") != null);
    }

    // 6. GHC .prof collapser
    {
        const ghc_input =
            "COST CENTRE   MODULE   SRC   no. entries  %time %alloc   %time %alloc\n" ++
            "\n" ++
            "MAIN          MAIN     <built-in> 1 0      0.0   0.0     100.0 100.0\n" ++
            " main         Main     Main.hs:1  2 1     12.5   5.0     100.0 100.0\n" ++
            "  helper      Main     Main.hs:5  3 4     87.5  95.0      87.5  95.0\n";

        let folder = GhcprofFolder.init(alloc);
        defer folder.deinit();
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(ghc_input, &out);
        expect(std.mem.indexOf(u8, out.items, "MAIN.MAIN;Main.main 125\n") != null);
        expect(std.mem.indexOf(u8, out.items, "MAIN.MAIN;Main.main;Main.helper 875\n") != null);
    }

    // 7. Visual Studio profiler CSV collapser
    {
        const num = try getNextNumber("\"2,893,824\",54.37,");
        expect(num.value == 2893824);

        const vs_input =
            "Level,Function Name,Number of Calls,Elapsed Inclusive Time %,Elapsed Exclusive Time %,Avg Elapsed Inclusive Time,Avg Elapsed Exclusive Time,Module Name,\n" ++
            "1,\"Main\",500,100.0,40.0,1.0,0.4,\"App.exe\",\n" ++
            "2,\"Work\",300,60.0,60.0,0.6,0.6,\"App.exe\",\n";

        let folder = VsprofFolder.init(alloc);
        defer folder.deinit();
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(vs_input, &out);
        expect(std.mem.eql(u8, out.items, "Main;Work 300\n"));
    }

    // 8. xctrace XML collapser
    {
        const xct_input =
            "<?xml version=\"1.0\"?>\n" ++
            "<trace-query-result>\n" ++
            "<node xpath='//trace-toc[1]/run[1]/data[1]/table[1]'>\n" ++
            "  <row><backtrace id=\"10\">" ++
            "<frame id=\"11\" name=\"demo::foo::ha31fba0d06a8a3eb\" addr=\"0x1\"></frame>" ++
            "<frame id=\"12\" name=\"main\" addr=\"0x2\"></frame>" ++
            "</backtrace></row>\n" ++
            "  <row><backtrace ref=\"10\"/></row>\n" ++
            "</node>\n" ++
            "</trace-query-result>\n";

        let folder = XctraceFolder.init(alloc);
        defer folder.deinit();
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try folder.collapse(xct_input, &out);
        expect(std.mem.eql(u8, out.items, "main;demo::foo 2\n"));
    }

    // 9. Recursive collapser & Guess auto-detection
    {
        const rec_input = "main;rec;rec;rec;leaf 4\nmain;rec;leaf 2\n";
        let rec_folder = RecursiveFolder.init(alloc);
        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        try rec_folder.collapse(rec_input, &out);
        expect(std.mem.eql(u8, out.items, "main;rec;leaf 6\n"));

        let guess = GuessFolder.init(alloc);
        expect(guess.detectFormat("Function Stack,CPU Time:Self,Module\nmain,0.1,app\n") == DetectedFormat.Vtune);
        expect(guess.detectFormat("<?xml version=\"1.0\"?>\n<trace-query-result>\n") == DetectedFormat.Xctrace);
    }

    // 10. Differential folded stacks
    {
        const stripped = try stripHexAddress(alloc, "main;0x45ef2173;foo");
        defer alloc.free(stripped);
        expect(std.mem.eql(u8, stripped, "main;0x...;foo"));

        const before = "a;b 10\na;c 20\n";
        const after = "a;b 30\na;d 30\n";
        let diff_out: std.ArrayListUnmanaged(u8) = .empty;
        defer diff_out.deinit(alloc);
        try diffFromSlices(alloc, DifferentialOptions { normalize: true, strip_hex: false }, before, after, &diff_out);
        expect(std.mem.indexOf(u8, diff_out.items, "a;b 20 30\n") != null);
        expect(std.mem.indexOf(u8, diff_out.items, "a;c 40 0\n") != null);
        expect(std.mem.indexOf(u8, diff_out.items, "a;d 0 30\n") != null);
    }

    // 11. Color palettes, namehash, colorScale & PaletteMap
    {
        expect(parseHexColor("#abcdef").?.eql(Color.rgb(0xab, 0xcd, 0xef)));
        expect(parseHexColor("invalid") == null);
        expect(resolveJava("foo_[k]") == BasicPalette.Orange);
        expect(resolveJava("java/lang/String") == BasicPalette.Green);
        expect(resolvePerl("foo.pl") == BasicPalette.Green);
        expect(resolvePython(".venv/lib/python3.11/site-packages/pkg/a.py") == BasicPalette.Aqua);
        expect(resolveJs("app/node_modules/pkg/index.js") == BasicPalette.Purple);
        expect(resolveRust("std::io::Read::read") == BasicPalette.Orange);
        expect(resolveRust("mycrate::worker::run") == BasicPalette.Aqua);
        expect(namehash("", false) == 1.0);
        expect(colorScale(0, 100).eql(Color.rgb(250, 250, 250)));
        expect(colorScale(100, 100).eql(Color.rgb(255, 100, 100)));
        expect(colorScale(-100, 100).eql(Color.rgb(100, 100, 255)));

        const parsed_line = try parsePaletteLine("foo->rgb(10, 20, 30)");
        expect(std.mem.eql(u8, parsed_line.name, "foo"));
        expect(parsed_line.color.eql(Color.rgb(10, 20, 30)));

        let pm = PaletteMap.init(alloc);
        defer pm.deinit();
        * = try pm.insert("foo", Color.rgb(10, 20, 30));
        * = try pm.insert("bar", Color.rgb(40, 50, 60));
        let pm_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer pm_buf.deinit(alloc);
        try pm.toWriter(&pm_buf);
        expect(std.mem.eql(u8, pm_buf.items, "bar->rgb(40,50,60)\nfoo->rgb(10,20,30)\n"));
    }

    // 12. FuncFrameAttrsMap, mergeFrames, SVG Flamegraph & CLI runner
    {
        const attrs_txt = "bar\tclass=bar class\thref=https://example.com\ta_extra=data-x=1 data-y=\"two\"\n";
        let fam = try FuncFrameAttrsMap.fromSlice(alloc, attrs_txt);
        defer fam.deinit();
        const fa = fam.frameattrsForFunc("bar").?;
        expect(std.mem.eql(u8, fa.getAttr("xlink:href").?, "https://example.com"));
        expect(std.mem.eql(u8, fa.getAttr("target").?, "_top"));
        expect(std.mem.eql(u8, fa.getAttr("data-y").?, "two"));

        const merge_lines: [2][]const u8 = ["a;b 10 5", "a;c 3"];
        let merged = try mergeFrames(alloc, &merge_lines, true);
        defer merged.deinit(alloc);
        expect(merged.time == 8);
        let found_c_no_delta = false;
        for (f of merged.frames.items) {
            if (std.mem.eql(u8, f.location.function, "c")) {
                expect(f.delta == null);
                found_c_no_delta = true;
            }
        }
        expect(found_c_no_delta);

        expect(std.mem.eql(u8, deannotate("foo_[k]"), "foo"));
        expect(std.mem.eql(u8, deannotate("foo"), "foo"));

        let fg_opts = FlamegraphOptions.defaultOptions();
        fg_opts.title = "Test Profile";
        fg_opts.subtitle = "CP Inferno";
        fg_opts.colors = Palette.fromMulti(MultiPalette.Rust);
        fg_opts.deterministic = true;
        fg_opts.func_frameattrs = &fam;

        let svg_out: std.ArrayListUnmanaged(u8) = .empty;
        defer svg_out.deinit(alloc);
        try fromSlice(alloc, &fg_opts, "main;bar 15\nmain;std::io::read 10\n", &svg_out);

        expect(std.mem.startsWith(u8, svg_out.items, "<?xml version=\"1.0\" standalone=\"no\"?>"));
        expect(std.mem.indexOf(u8, svg_out.items, "Test Profile") != null);
        expect(std.mem.indexOf(u8, svg_out.items, "CP Inferno") != null);
        expect(std.mem.indexOf(u8, svg_out.items, "total_samples=\"25\"") != null);
        expect(std.mem.indexOf(u8, svg_out.items, "xlink:href=\"https://example.com\"") != null);

        // CLI argument parsing & runner
        const cli_args: [3][]const u8 = ["--inverted", "--colors", "rust"];
        let cli_cfg = try parseFlamegraphArgs(alloc, &cli_args);
        defer cli_cfg.deinit();
        expect(cli_cfg.options.direction == Direction.Inverted);
        expect(std.mem.eql(u8, cli_cfg.options.title, "Icicle Graph"));

        let cli_svg: std.ArrayListUnmanaged(u8) = .empty;
        defer cli_svg.deinit(alloc);
        try runInfernoCommand(alloc, InfernoCommand.Flamegraph, &cli_args, "main;work 12\n", null, &cli_svg);
        expect(std.mem.indexOf(u8, cli_svg.items, "Icicle Graph") != null);
    }
}

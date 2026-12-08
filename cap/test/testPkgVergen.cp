// cap/test/testPkgVergen.cp — Comprehensive tests for `vergen`
const std = @import("std");
import { expect, expect_eq } from "cap:test";
import {
    Emitter,
    Build,
    Cargo,
    Rustc,
    Sysinfo,
    SystemSnapshot,
    DependencyKind,
    DependencyEntry,
    AddCustomEntries,
    CustomEntry,
    RefreshKind,
    CpuRefreshKind,
    formatTotalMemory,
    VERGEN_IDEMPOTENT_OUTPUT,
    BUILD_DATE_NAME,
    BUILD_TIMESTAMP_NAME,
    BUILD_TIMESTAMP_UNIX_NAME,
    CARGO_DEBUG,
    CARGO_FEATURES,
    CARGO_OPT_LEVEL,
    CARGO_TARGET_TRIPLE,
    CARGO_DEPENDENCIES,
    RUSTC_CHANNEL_NAME,
    RUSTC_COMMIT_DATE,
    RUSTC_COMMIT_HASH,
    RUSTC_HOST_TRIPLE_NAME,
    RUSTC_LLVM_VERSION,
    RUSTC_SEMVER_NAME,
    SYSINFO_NAME,
    SYSINFO_OS_VERSION,
    SYSINFO_USER,
    SYSINFO_MEMORY,
    SYSINFO_CPU_VENDOR,
    SYSINFO_CPU_CORE_COUNT,
    SYSINFO_CPU_NAME,
    SYSINFO_CPU_BRAND,
    SYSINFO_CPU_FREQUENCY,
} from "vergen";

fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // 1. Build feature with SOURCE_DATE_EPOCH (upstream doc example: 1671809360 -> 2022-12-23T15:29:20.000000000Z)
    {
        let em = Emitter.new(alloc);
        defer em.deinit(alloc);
        * = em.withEnv("SOURCE_DATE_EPOCH", "1671809360")?;
        let bb = Build.allBuilder();
        const build = bb.buildTimestampUnix(true).build();
        * = em.addBuild(alloc, build)?;

        expect(std.mem.eql(u8, em.get(BUILD_DATE_NAME).?, "2022-12-23"));
        expect(std.mem.eql(u8, em.get(BUILD_TIMESTAMP_NAME).?, "2022-12-23T15:29:20.000000000Z"));
        expect(std.mem.eql(u8, em.get(BUILD_TIMESTAMP_UNIX_NAME).?, "1671809360"));

        const buf = em.emitToBuffer(alloc)?;
        expect(std.mem.indexOf(u8, buf, "cargo:rustc-env=VERGEN_BUILD_DATE=2022-12-23\n") != null);
        expect(std.mem.indexOf(u8, buf, "cargo:rerun-if-env-changed=SOURCE_DATE_EPOCH\n") != null);
    }

    // 2. Build feature in idempotent mode (emits VERGEN_IDEMPOTENT_OUTPUT + warnings)
    {
        let em = Emitter.new(alloc);
        defer em.deinit(alloc);
        * = em.idempotent().addBuild(alloc, Build.allBuild())?;
        expect(std.mem.eql(u8, em.get(BUILD_DATE_NAME).?, VERGEN_IDEMPOTENT_OUTPUT));
        expect(std.mem.eql(u8, em.get(BUILD_TIMESTAMP_NAME).?, VERGEN_IDEMPOTENT_OUTPUT));
        expect_eq(em.warnings.len(), 2);
    }

    // 3. Cargo feature (DEBUG, OPT_LEVEL, TARGET, CARGO_FEATURE_*, DEPENDENCIES with regex & kind filter)
    {
        let em = Emitter.new(alloc);
        defer em.deinit(alloc);
        * = em.withEnv("DEBUG", "true")?;
        * = em.withEnv("OPT_LEVEL", "3")?;
        * = em.withEnv("TARGET", "x86_64-unknown-linux-gnu")?;
        * = em.withEnv("CARGO_FEATURE_BUILD", "")?;
        * = em.withEnv("CARGO_FEATURE_CARGO_METADATA", "")?;

        const deps: [3]DependencyEntry = .{
            DependencyEntry{ .name = "serde", .version = "1.0.210", .kind = DependencyKind.Normal },
            DependencyEntry{ .name = "serde_json", .version = "1.0.128", .kind = DependencyKind.Normal },
            DependencyEntry{ .name = "cc", .version = "1.1.0", .kind = DependencyKind.Build },
        };
        let cb = Cargo.allBuilder();
        const cargo = cb
            .dependencies(true)
            .nameFilter("^serde")
            .depKindFilter(DependencyKind.Normal)
            .withDependencyEntries(&deps)
            .build();
        * = em.addCargo(alloc, cargo)?;

        expect(std.mem.eql(u8, em.get(CARGO_DEBUG).?, "true"));
        expect(std.mem.eql(u8, em.get(CARGO_OPT_LEVEL).?, "3"));
        expect(std.mem.eql(u8, em.get(CARGO_TARGET_TRIPLE).?, "x86_64-unknown-linux-gnu"));
        expect(std.mem.eql(u8, em.get(CARGO_FEATURES).?, "build,cargo-metadata"));
        expect(std.mem.eql(u8, em.get(CARGO_DEPENDENCIES).?, "serde 1.0.210,serde_json 1.0.128"));
    }

    // 4. Rustc feature parsing `rustc -vV`
    {
        const sample_rustc =
            "rustc 1.82.0-nightly (a8486b64b 2024-08-24)\n" ++
            "binary: rustc\n" ++
            "commit-hash: a8486b64b0c87dabd045453b6c81500015d122d6\n" ++
            "commit-date: 2024-08-24\n" ++
            "host: x86_64-unknown-linux-gnu\n" ++
            "release: 1.82.0-nightly\n" ++
            "LLVM version: 19.1.0\n";

        let em = Emitter.new(alloc);
        defer em.deinit(alloc);
        let rb = Rustc.allBuilder();
        const rustc = rb.withVersionText(sample_rustc).build();
        * = em.addRustc(alloc, rustc)?;

        expect(std.mem.eql(u8, em.get(RUSTC_CHANNEL_NAME).?, "nightly"));
        expect(std.mem.eql(u8, em.get(RUSTC_COMMIT_DATE).?, "2024-08-24"));
        expect(std.mem.eql(u8, em.get(RUSTC_COMMIT_HASH).?, "a8486b64b0c87dabd045453b6c81500015d122d6"));
        expect(std.mem.eql(u8, em.get(RUSTC_HOST_TRIPLE_NAME).?, "x86_64-unknown-linux-gnu"));
        expect(std.mem.eql(u8, em.get(RUSTC_LLVM_VERSION).?, "19.1.0"));
        expect(std.mem.eql(u8, em.get(RUSTC_SEMVER_NAME).?, "1.82.0-nightly"));
    }

    // 5. Sysinfo feature with injected snapshot + RefreshKind + Custom entries
    {
        const rk = RefreshKind.nothing().withCpu(CpuRefreshKind.everything().withoutFrequency());
        expect(rk.cpu.cpu_usage);
        expect(!rk.cpu.frequency);

        const snap = SystemSnapshot{
            .os_name = "Linux",
            .os_version = "Ubuntu 24.04",
            .user = "builder",
            .total_memory_bytes = 32 * 1024 * 1024 * 1024,
            .cpu_vendor = "AuthenticAMD",
            .cpu_core_count = 16,
            .cpu_name = "cpu0,cpu1",
            .cpu_brand = "AMD EPYC",
            .cpu_frequency_mhz = 3500,
        };

        let em = Emitter.new(alloc);
        defer em.deinit(alloc);
        let sb = Sysinfo.allBuilder();
        const si = sb.refreshKind(rk).withSnapshot(snap).build();
        * = em.addSysinfo(alloc, si)?;

        const custom_items: [1]CustomEntry = .{
            CustomEntry{ .key = "MY_CUSTOM_KEY", .value = "my_custom_val" },
        };
        * = em.addCustomEntries(alloc, AddCustomEntries.fromSlice(&custom_items))?;

        expect(std.mem.eql(u8, em.get(SYSINFO_NAME).?, "Linux"));
        expect(std.mem.eql(u8, em.get(SYSINFO_OS_VERSION).?, "Ubuntu 24.04"));
        expect(std.mem.eql(u8, em.get(SYSINFO_USER).?, "builder"));
        expect(std.mem.eql(u8, em.get(SYSINFO_MEMORY).?, "32 GiB"));
        expect(std.mem.eql(u8, em.get(SYSINFO_CPU_VENDOR).?, "AuthenticAMD"));
        expect(std.mem.eql(u8, em.get(SYSINFO_CPU_CORE_COUNT).?, "16"));
        expect(std.mem.eql(u8, em.get(SYSINFO_CPU_NAME).?, "cpu0,cpu1"));
        expect(std.mem.eql(u8, em.get(SYSINFO_CPU_BRAND).?, "AMD EPYC"));
        expect(std.mem.eql(u8, em.get(SYSINFO_CPU_FREQUENCY).?, "3500"));
        expect(std.mem.eql(u8, em.get("MY_CUSTOM_KEY").?, "my_custom_val"));

        // Memory formatter helper check
        expect(std.mem.eql(u8, formatTotalMemory(alloc, 512)?, "512 B"));
        expect(std.mem.eql(u8, formatTotalMemory(alloc, 2 * 1024 * 1024)?, "2 MiB"));
    }
}

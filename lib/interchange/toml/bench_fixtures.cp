// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `crates/benchmarks` (`0-cargo`, `1-map`, `2-array`, `3-keys` corpus generators & benchmark runner).

const std = @import("std");
import { fromStr } from "./de.cp";
import { toString, toStringPretty } from "./ser.cp";
import { parseDocumentMut } from "./edit_parser.cp";
import { Source } from "./source.cp";
import { VecErrorSink } from "./error.cp";
import { VecEventReceiver, Parser } from "./parser.cp";

/// Compile-time feature gate for TOML benchmark corpus generators and harness.
const FEATURE_TOML_BENCHMARKS: bool = true;

/// Benchmark workload category mirroring `crates/benchmarks/benches/*`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BenchWorkloadKind: u8 {
    /// Cargo.toml realistic manifest workload (`0-cargo.rs`).
    CargoManifest = 0,
    /// Large flat/nested map workload (`1-map.rs`).
    LargeMap = 1,
    /// Large array of integers/strings/tables workload (`2-array.rs`).
    LargeArray = 2,
    /// Complex bare/quoted/dotted keys workload (`3-keys.rs`).
    ComplexKeys = 3,
}

/// Metrics produced by a single TOML benchmark execution.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlBenchStats {
    /// Workload name.
    pub name: []const u8 = "",
    /// Input document size in bytes.
    pub input_bytes: usize = 0,
    /// Number of iterations executed.
    pub iterations: usize = 0,
    /// Number of iterations that succeeded.
    pub succeeded: usize = 0,
    /// Total events emitted across all iterations (for parser benchmarks).
    pub total_events: usize = 0,
    /// Total output bytes produced across all iterations (for serializer benchmarks).
    pub total_output_bytes: usize = 0,
}

/// Generates a realistic Cargo.toml-style manifest corpus with `dep_count` dependencies (`0-cargo.rs`).
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn generateCargoFixture(allocator: std.mem.Allocator, dep_count: usize): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator,
        "[package]\n"
        ++ "name = \"cap-runtime\"\n"
        ++ "version = \"0.14.0\"\n"
        ++ "edition = \"2024\"\n"
        ++ "license = \"MIT OR Apache-2.0\"\n"
        ++ "description = \"High-concurrency native CP runtime\"\n"
        ++ "keywords = [\"toml\", \"parser\", \"compiler\", \"agent\"]\n"
        ++ "\n"
        ++ "[features]\n"
        ++ "default = [\"std\", \"parse\", \"display\"]\n"
        ++ "std = []\n"
        ++ "parse = []\n"
        ++ "display = []\n"
        ++ "\n"
        ++ "[dependencies]\n"
    );

    let i: usize = 0;
    while (i < dep_count) {
        let line = try std.fmt.allocPrint(
            allocator,
            "dep_{d} = {{ version = \"1.{d}.0\", features = [\"serde\", \"alloc\"] }}\n",
            .{ i, i % 20 },
        );
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }

    try out.appendSlice(allocator, "\n[[bin]]\nname = \"cap\"\npath = \"src/main.rs\"\n");
    return try out.toOwnedSlice(allocator);
}

/// Generates a large nested map corpus with `section_count` tables × `keys_per_section` keys (`1-map.rs`).
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn generateLargeMapFixture(
    allocator: std.mem.Allocator,
    section_count: usize,
    keys_per_section: usize,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let s: usize = 0;
    while (s < section_count) {
        let hdr = try std.fmt.allocPrint(allocator, "[section_{d}]\n", .{s});
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);
        let k: usize = 0;
        while (k < keys_per_section) {
            let line = try std.fmt.allocPrint(
                allocator,
                "key_{d} = {d}\n",
                .{ k, (s * 1000) + k },
            );
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            k += 1;
        }
        try out.append(allocator, '\n');
        s += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Generates a large array corpus with `elem_count` elements across integer, string, and inline-table arrays (`2-array.rs`).
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn generateLargeArrayFixture(allocator: std.mem.Allocator, elem_count: usize): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "integers = [");
    let i: usize = 0;
    while (i < elem_count) {
        if (i > 0) { try out.appendSlice(allocator, ", "); }
        let s = try std.fmt.allocPrint(allocator, "{d}", .{i});
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
        i += 1;
    }
    try out.appendSlice(allocator, "]\n\nstrings = [");
    let j: usize = 0;
    while (j < elem_count) {
        if (j > 0) { try out.appendSlice(allocator, ", "); }
        let s = try std.fmt.allocPrint(allocator, "\"item_{d}\"", .{j});
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
        j += 1;
    }
    try out.appendSlice(allocator, "]\n");
    return try out.toOwnedSlice(allocator);
}

/// Generates a complex-keys corpus exercising bare, quoted, escaped, and deeply dotted keys (`3-keys.rs`).
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn generateComplexKeysFixture(allocator: std.mem.Allocator, entry_count: usize): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < entry_count) {
        let line = try std.fmt.allocPrint(
            allocator,
            "a_{d}.\"quoted.key.{d}\".'literal_{d}' = \"value_{d}\"\n",
            .{ i, i, i, i },
        );
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Runs `iterations` passes of the `toml_parser` event-stream parser on `input`.
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn benchEventParser(
    allocator: std.mem.Allocator,
    name: []const u8,
    input: []const u8,
    iterations: usize,
): !TomlBenchStats {
    let stats = TomlBenchStats{
        name: name,
        input_bytes: input.len,
        iterations: iterations,
    };
    let source = Source.new(input);
    let i: usize = 0;
    while (i < iterations) {
        let events = VecEventReceiver.init(allocator);
        defer events.deinit();
        let errors = VecErrorSink.init(allocator);
        defer errors.deinit();
        try Parser.parseDocument(allocator, source, &events, &errors);
        stats.total_events += events.eventCount();
        if (errors.isEmpty()) {
            stats.succeeded += 1;
        }
        i += 1;
    }
    return stats;
}

/// Runs `iterations` passes of `fromStr` + `toString` round-trip on `input`.
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn benchDomRoundtrip(
    allocator: std.mem.Allocator,
    name: []const u8,
    input: []const u8,
    iterations: usize,
): !TomlBenchStats {
    let stats = TomlBenchStats{
        name: name,
        input_bytes: input.len,
        iterations: iterations,
    };
    let i: usize = 0;
    while (i < iterations) {
        let res = try fromStr(allocator, input);
        if (res.is_ok) {
            let tbl = res.table;
            defer tbl.deinit(allocator);
            let encoded = try toString(allocator, &tbl);
            defer allocator.free(encoded);
            stats.total_output_bytes += encoded.len;
            stats.succeeded += 1;
        }
        i += 1;
    }
    return stats;
}

/// Runs `iterations` passes of lossless `parseDocumentMut` + `toTomlString` on `input`.
@cfg(FEATURE_TOML_BENCHMARKS)
pub fn benchEditRoundtrip(
    allocator: std.mem.Allocator,
    name: []const u8,
    input: []const u8,
    iterations: usize,
): !TomlBenchStats {
    let stats = TomlBenchStats{
        name: name,
        input_bytes: input.len,
        iterations: iterations,
    };
    let i: usize = 0;
    while (i < iterations) {
        let res = try parseDocumentMut(allocator, input);
        if (res.is_ok) {
            let doc = res.doc;
            defer doc.deinit(allocator);
            let rendered = try doc.toTomlString(allocator);
            defer allocator.free(rendered);
            stats.total_output_bytes += rendered.len;
            stats.succeeded += 1;
        }
        i += 1;
    }
    return stats;
}

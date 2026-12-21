// Source: crates.io/toml (https://github.com/toml-rs/toml)
// TOML 1.0 & 1.1 compliance verification harness (datetime, lexer, decoder, parser, CST round-trip, serializer, diff/merge).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Datetime, Date, Time, Offset } from "./datetime.cp";
import { Source } from "./source.cp";
import { VecErrorSink } from "./error.cp";
import { Lexer, Token } from "./lexer.cp";
import { VecEventReceiver, Parser } from "./parser.cp";
import { parseDocumentMut } from "./edit_parser.cp";
import { fromStr } from "./de.cp";
import { toString, toStringPretty } from "./ser.cp";
import { diffTables } from "./diff_merge.cp";
import { TomlLinter, TomlLintConfig } from "./diagnostics.cp";

/// Compile-time feature gate for built-in TOML 1.0/1.1 compliance verification suite.
const FEATURE_TOML_COMPLIANCE: bool = true;

/// Outcome of a single TOML compliance check.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ComplianceCheckResult {
    /// Name of the compliance case.
    pub name: []const u8 = "",
    /// Whether the check passed.
    pub passed: bool = false,
    /// Diagnostic detail when `passed == false`.
    pub detail: []const u8 = "",
}

/// Aggregated report produced by `runFullComplianceSuite`.
pub struct ComplianceReport {
    /// Allocator owning `checks`.
    pub allocator: std.mem.Allocator,
    /// Individual check outcomes.
    pub checks: ManagedVec<ComplianceCheckResult>,
    /// Number of passed checks.
    pub passed_count: usize = 0,
    /// Number of failed checks.
    pub failed_count: usize = 0,

    /// Creates an empty `ComplianceReport`.
    pub static fn init(allocator: std.mem.Allocator): ComplianceReport {
        return ComplianceReport{
            allocator: allocator,
            checks: ManagedVec<ComplianceCheckResult>.init(allocator),
        };
    }

    /// Releases check storage.
    pub fn deinit(*_) {
        _.checks.deinit();
    }

    /// Records a single check outcome.
    pub fn record(*_, name: []const u8, ok: bool, detail: []const u8): !void {
        if (ok) {
            _.passed_count += 1;
        } else {
            _.failed_count += 1;
        }
        try _.checks.push(ComplianceCheckResult{
            name: name,
            passed: ok,
            detail: detail,
        });
    }

    /// Returns `true` if every recorded check passed.
    pub fn allPassed(): bool {
        return _.failed_count == 0;
    }

    /// Formats a summary string of the compliance run.
    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendFmt(
            "TOML compliance: {d} passed, {d} failed ({d} total)",
            .{ _.passed_count, _.failed_count, _.checks.items.len },
        );
        return try out.toOwnedSlice();
    }
}

/// Runs RFC 3339 & TOML 1.0/1.1 datetime compliance checks.
@cfg(FEATURE_TOML_COMPLIANCE)
pub fn runDatetimeCompliance(report: *ComplianceReport): !void {
    let odt = Datetime.fromStr("1979-05-27T07:32:00Z");
    try report.record("datetime.offset_utc", odt.is_ok and odt.value.kind() == .OffsetDateTime, "offset UTC parse");

    let odt_space = Datetime.fromStr("1979-05-27 00:32:00.999999-07:00");
    try report.record("datetime.offset_space_frac", odt_space.is_ok and odt_space.value.kind() == .OffsetDateTime, "space + frac + offset");

    let ldt = Datetime.fromStr("1979-05-27T07:32:00");
    try report.record("datetime.local_datetime", ldt.is_ok and ldt.value.kind() == .LocalDateTime, "local datetime");

    let ld = Datetime.fromStr("1979-05-27");
    try report.record("datetime.local_date", ld.is_ok and ld.value.kind() == .LocalDate, "local date");

    let lt = Datetime.fromStr("07:32:00.123456789");
    try report.record("datetime.local_time", lt.is_ok and lt.value.kind() == .LocalTime, "local time with ns");

    let lt11 = Datetime.fromStr("07:32");
    try report.record("datetime.toml11_optional_seconds", lt11.is_ok and lt11.value.kind() == .LocalTime, "TOML 1.1 HH:MM");

    let leap_ok = Date.fromStr("2024-02-29");
    try report.record("datetime.leap_year_valid", leap_ok.is_ok, "2024-02-29 valid");

    let leap_bad = Date.fromStr("2023-02-29");
    try report.record("datetime.non_leap_year_rejected", !leap_bad.is_ok, "2023-02-29 rejected");

    let bad_month = Date.fromStr("2024-13-01");
    try report.record("datetime.invalid_month_rejected", !bad_month.is_ok, "month 13 rejected");

    let bad_hour = Time.fromStr("25:00:00");
    try report.record("datetime.invalid_hour_rejected", !bad_hour.is_ok, "hour 25 rejected");

    let bad_offset = Offset.fromStr("+24:00");
    try report.record("datetime.invalid_offset_rejected", !bad_offset.is_ok, "offset +24:00 rejected");
}

/// Runs TOML 1.0/1.1 valid & invalid document parser compliance checks.
@cfg(FEATURE_TOML_COMPLIANCE)
pub fn runParserCompliance(allocator: std.mem.Allocator, report: *ComplianceReport): !void {
    let valid_doc =
        "# Header comment\n"
        ++ "title = \"TOML Example\"\n"
        ++ "hex = 0xdead_beef\n"
        ++ "oct = 0o755\n"
        ++ "bin = 0b1101_0110\n"
        ++ "flt = 3.14159\n"
        ++ "inf_val = inf\n"
        ++ "flag = true\n"
        ++ "\n"
        ++ "[owner]\n"
        ++ "name = 'Tom Preston-Werner'\n"
        ++ "dob = 1979-05-27T07:32:00-08:00\n"
        ++ "\n"
        ++ "[[products]]\n"
        ++ "name = \"Hammer\"\n"
        ++ "sku = 738594937\n"
        ++ "\n"
        ++ "[[products]]\n"
        ++ "name = \"Nail\"\n"
        ++ "sku = 284758393\n";

    let res = try fromStr(allocator, valid_doc);
    let ok_valid = res.is_ok;
    if (res.is_ok) {
        let tbl = res.table;
        let has_title = tbl.containsKey("title");
        let has_owner = tbl.containsKey("owner");
        let has_products = tbl.containsKey("products");
        ok_valid = has_title and has_owner and has_products;
        tbl.deinit(allocator);
    }
    try report.record("parser.valid_full_document", ok_valid, "full document parse");

    // Duplicate key must be rejected
    let dup_res = try fromStr(allocator, "a = 1\na = 2\n");
    if (dup_res.is_ok) {
        let t = dup_res.table;
        t.deinit(allocator);
    }
    try report.record("parser.reject_duplicate_key", !dup_res.is_ok, "duplicate key rejected");

    // Duplicate table header must be rejected
    let dup_tbl = try fromStr(allocator, "[a]\nx = 1\n[a]\ny = 2\n");
    if (dup_tbl.is_ok) {
        let t = dup_tbl.table;
        t.deinit(allocator);
    }
    try report.record("parser.reject_duplicate_table", !dup_tbl.is_ok, "duplicate table rejected");

    // Inline table immutability must be enforced
    let inline_ext = try fromStr(allocator, "a = { b = 1 }\na.c = 2\n");
    if (inline_ext.is_ok) {
        let t = inline_ext.table;
        t.deinit(allocator);
    }
    try report.record("parser.reject_inline_table_extension", !inline_ext.is_ok, "inline table extension rejected");

    // Leading zero integer must be rejected
    let lead_zero = try fromStr(allocator, "n = 0123\n");
    if (lead_zero.is_ok) {
        let t = lead_zero.table;
        t.deinit(allocator);
    }
    try report.record("parser.reject_leading_zero_int", !lead_zero.is_ok, "leading zero integer rejected");
}

/// Runs lossless `toml_edit` round-trip and `toml::ser` semantic round-trip compliance checks.
@cfg(FEATURE_TOML_COMPLIANCE)
pub fn runRoundtripCompliance(allocator: std.mem.Allocator, report: *ComplianceReport): !void {
    let sample =
        "# Top comment\n"
        ++ "name = \"cap\"\n"
        ++ "version = \"1.0.0\"\n"
        ++ "\n"
        ++ "[build]\n"
        ++ "opt = 3\n"
        ++ "targets = [\"linux\", \"macos\"]\n";

    // CST lossless round-trip check
    let doc_res = try parseDocumentMut(allocator, sample);
    let cst_ok = false;
    if (doc_res.is_ok) {
        let doc = doc_res.doc;
        defer doc.deinit(allocator);
        let rendered = try doc.toTomlString(allocator);
        defer unsafe { allocator.free(rendered); }
        cst_ok = std.mem.eql(u8, sample, rendered);
    }
    try report.record("roundtrip.cst_lossless", cst_ok, "DocumentMut preserves comments and formatting");

    // High-level serialize -> re-parse semantic equivalence check
    let t1_res = try fromStr(allocator, sample);
    let ser_ok = false;
    if (t1_res.is_ok) {
        let t1 = t1_res.table;
        defer t1.deinit(allocator);
        let serialized = try toStringPretty(allocator, &t1);
        defer unsafe { allocator.free(serialized); }
        let t2_res = try fromStr(allocator, serialized);
        if (t2_res.is_ok) {
            let t2 = t2_res.table;
            defer t2.deinit(allocator);
            let diff = try diffTables(allocator, &t1, &t2);
            defer diff.deinit();
            ser_ok = diff.isEmpty();
        }
    }
    try report.record("roundtrip.serializer_semantic_eq", ser_ok, "toStringPretty -> fromStr semantic equality");
}

/// Runs the full compliance verification suite across datetime, parser, round-trip, and linter subsystems.
@cfg(FEATURE_TOML_COMPLIANCE)
pub fn runFullComplianceSuite(allocator: std.mem.Allocator): !ComplianceReport {
    let report = ComplianceReport.init(allocator);
    errdefer report.deinit();

    try runDatetimeCompliance(&report);
    try runParserCompliance(allocator, &report);
    try runRoundtripCompliance(allocator, &report);

    let linter = TomlLinter.init(allocator, TomlLintConfig.standard11());
    defer linter.deinit();
    try linter.lint("a = 1\n");
    try report.record("linter.clean_document", linter.isValid() and linter.diagnostics.items.len == 0, "clean doc has 0 diagnostics");

    return report;
}

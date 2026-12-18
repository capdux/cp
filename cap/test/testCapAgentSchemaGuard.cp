// Comprehensive end-to-end test suite for @cap/agent-schema-guard
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. LLM dirty output extraction & auto-repair: Markdown code fences, leading/trailing chatter,
//      trailing commas, single-quoted strings, unescaped newlines, comments, Python literals,
//      unquoted keys, and streamed truncation auto-closing `}`/`]`
//   2. Recursive JSON Schema validation: `type` (including union & strict integer vs float),
//      `required`, `properties`, `additionalProperties: false`, `enum`, `minLength`/`maxLength`
//      (UTF-8 codepoints), `minimum`/`maximum`, `minItems`/`maxItems`, and nested arrays/objects
//   3. Exact JSONPath violation diagnostics (e.g. `$.steps[1].action`) & `renderRepairPrompt`
//      self-healing retry prompt generation
//   4. `SchemaGuardHub` multi-tenant versioned schema isolation, `Strict` vs `AutoRepair` mode
//      behavior, metrics telemetry, and Markdown status reporting
//   5. RFC 8878 Zstd ("SCG1") archive compression, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant export, cross-instance lossless cold restore & real compression ratio

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SCG_MAGIC,
    SCG_HEADER_SIZE,
    SchemaGuardError,
    ValidationMode,
    GuardOutcome,
    RepairActionKind,
    JsonType,
    ViolationKind,
    RepairOptions,
    ValidationOptions,
    RepairPromptOptions,
    HubConfig,
    SchemaGuardHub,
    parseStrictJson,
    extractAndRepairJson,
    validateSchemaJson,
    validateJsonAgainstSchema,
    renderRepairPrompt,
    inspectArchiveHeader,
    computeFnv1a64,
    countUtf8Codepoints,
} from "@cap/agent-schema-guard";

// ============================================================================
// Scenario 1: Dirty LLM JSON Extraction & Auto-Repair
// ============================================================================

test("1. @cap/agent-schema-guard — LLM dirty output extraction & auto-repair", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        // 1a. Markdown fence + leading/trailing chatter + single quotes + trailing commas + unescaped newline + comment + Python literals
        const dirty_llm =
            "Sure! Here is the structured action plan you requested:\n\n" ++
            "```json\n" ++
            "{\n" ++
            "  // CapSurf browser step plan\n" ++
            "  task_id: 'plan-001',\n" ++
            "  'dry_run': False,\n" ++
            "  'note': \"line1\nline2\",\n" ++
            "  'steps': [\n" ++
            "    { 'action': 'navigate', 'url': 'https://example.com', },\n" ++
            "    { 'action': 'click', 'ref': 12, },\n" ++
            "  ],\n" ++
            "}\n" ++
            "```\n\n" ++
            "Let me know if you want me to execute this plan!\n";

        let rep = extractAndRepairJson(alloc, dirty_llm, RepairOptions {})?;
        defer rep.deinit();

        expect(rep.was_repaired);
        expect(rep.had_markdown_fence);
        expect(!rep.was_truncated);
        expect(rep.hasAction(RepairActionKind.StrippedCodeFence));
        expect(rep.hasAction(RepairActionKind.RemovedComment));
        expect(rep.hasAction(RepairActionKind.QuotedUnquotedKey));
        expect(rep.hasAction(RepairActionKind.ConvertedSingleQuotes));
        expect(rep.hasAction(RepairActionKind.NormalizedLiteral));
        expect(rep.hasAction(RepairActionKind.EscapedControlChar));
        expect(rep.hasAction(RepairActionKind.RemovedTrailingComma));

        // Repaired output must be 100% strictly valid RFC 8259 JSON
        let parsed = parseStrictJson(alloc, rep.repaired_json, 32)?;
        defer parsed.deinit();
        expect_eq(parsed.rootType(), JsonType.Object);
        expect(std.mem.indexOf(u8, rep.repaired_json, "\"task_id\":\"plan-001\"") != null);
        expect(std.mem.indexOf(u8, rep.repaired_json, "\"dry_run\":false") != null);
        expect(std.mem.indexOf(u8, rep.repaired_json, "\"note\":\"line1\\nline2\"") != null);

        // 1b. Streamed truncation: unclosed fence + unclosed string + dangling comma + missing ] and }
        const truncated_llm =
            "Here is the partial response:\n" ++
            "```json\n" ++
            "{\"agent\":\"capcode\",\"files\":[\"src/main.cp\",\"src/util.cp\"],\"summary\":\"Refactored parser";

        let rep_trunc = extractAndRepairJson(alloc, truncated_llm, RepairOptions {})?;
        defer rep_trunc.deinit();

        expect(rep_trunc.was_repaired);
        expect(rep_trunc.was_truncated);
        expect(rep_trunc.hasAction(RepairActionKind.ClosedTruncatedString));
        expect(rep_trunc.hasAction(RepairActionKind.ClosedTruncatedContainer));

        let parsed_trunc = parseStrictJson(alloc, rep_trunc.repaired_json, 32)?;
        defer parsed_trunc.deinit();
        expect_eq(parsed_trunc.rootType(), JsonType.Object);

        // 1c. Truncated inside nested array & dangling object property key
        const truncated_nested =
            "{\"plan\":[{\"step\":1,\"cmd\":\"build\"},{\"step\":2,\"cmd\":";
        let rep_nested = extractAndRepairJson(alloc, truncated_nested, RepairOptions {})?;
        defer rep_nested.deinit();

        expect(rep_nested.was_truncated);
        expect(rep_nested.hasAction(RepairActionKind.DroppedDanglingProperty));
        expect(rep_nested.hasAction(RepairActionKind.ClosedTruncatedContainer));

        let parsed_nested = parseStrictJson(alloc, rep_nested.repaired_json, 32)?;
        defer parsed_nested.deinit();
        expect_eq(parsed_nested.rootType(), JsonType.Object);

        // 1d. Already clean JSON fast path reports was_repaired = false
        const clean_json = "{\"ok\":true,\"count\":3}";
        let rep_clean = extractAndRepairJson(alloc, clean_json, RepairOptions {})?;
        defer rep_clean.deinit();
        expect(!rep_clean.was_repaired);
        expect_eq(rep_clean.actionCount(), 0);
        expect(std.mem.eql(u8, rep_clean.repaired_json, clean_json));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Recursive JSON Schema Validation
// ============================================================================

test("2. @cap/agent-schema-guard — recursive JSON Schema constraints", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        const schema_json =
            "{" ++
            "\"type\":\"object\"," ++
            "\"additionalProperties\":false," ++
            "\"required\":[\"task_id\",\"priority\",\"confidence\",\"steps\"]," ++
            "\"properties\":{" ++
            "  \"task_id\":{\"type\":\"string\",\"minLength\":3,\"maxLength\":16}," ++
            "  \"priority\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":5}," ++
            "  \"confidence\":{\"type\":\"number\",\"minimum\":0.0,\"maximum\":1.0}," ++
            "  \"tag\":{\"type\":[\"string\",\"null\"]}," ++
            "  \"steps\":{" ++
            "    \"type\":\"array\"," ++
            "    \"minItems\":1," ++
            "    \"maxItems\":3," ++
            "    \"items\":{" ++
            "      \"type\":\"object\"," ++
            "      \"additionalProperties\":false," ++
            "      \"required\":[\"action\",\"target\"]," ++
            "      \"properties\":{" ++
            "        \"action\":{\"type\":\"string\",\"enum\":[\"navigate\",\"click\",\"type\",\"extract\"]}," ++
            "        \"target\":{\"type\":\"string\",\"minLength\":2}" ++
            "      }" ++
            "    }" ++
            "  }" ++
            "}" ++
            "}";

        validateSchemaJson(alloc, schema_json, 32)?;

        // Valid payload (with CJK 3-codepoint task_id)
        expect_eq(countUtf8Codepoints("任务一"), 3);
        const valid_payload =
            "{" ++
            "\"task_id\":\"任务一\"," ++
            "\"priority\":3," ++
            "\"confidence\":0.92," ++
            "\"tag\":null," ++
            "\"steps\":[" ++
            "  {\"action\":\"navigate\",\"target\":\"https://cap.dev\"}," ++
            "  {\"action\":\"click\",\"target\":\"#submit\"}" ++
            "]" ++
            "}";

        let ok_res = validateJsonAgainstSchema(alloc, valid_payload, schema_json, ValidationOptions {})?;
        defer ok_res.deinit();
        expect(ok_res.valid);
        expect_eq(ok_res.violationCount(), 0);
        expect(ok_res.checked_nodes >= 10);

        // Payload violating multiple constraints simultaneously
        const invalid_payload =
            "{" ++
            "\"task_id\":\"ab\"," ++
            "\"priority\":9," ++
            "\"confidence\":1.5," ++
            "\"extra_field\":\"forbidden\"," ++
            "\"steps\":[" ++
            "  {\"action\":\"navigate\",\"target\":\"ok\"}," ++
            "  {\"action\":\"drop_table\",\"target\":\"x\",\"unknown\":true}" ++
            "]" ++
            "}";

        let bad_res = validateJsonAgainstSchema(alloc, invalid_payload, schema_json, ValidationOptions {})?;
        defer bad_res.deinit();
        expect(!bad_res.valid);
        expect(bad_res.hasViolationAt("$.task_id", ViolationKind.MinLengthViolation));
        expect(bad_res.hasViolationAt("$.priority", ViolationKind.MaximumViolation));
        expect(bad_res.hasViolationAt("$.confidence", ViolationKind.MaximumViolation));
        expect(bad_res.hasViolationAt("$.extra_field", ViolationKind.AdditionalPropertyForbidden));
        expect(bad_res.hasViolationAt("$.steps[1].action", ViolationKind.EnumMismatch));
        expect(bad_res.hasViolationAt("$.steps[1].target", ViolationKind.MinLengthViolation));
        expect(bad_res.hasViolationAt("$.steps[1].unknown", ViolationKind.AdditionalPropertyForbidden));

        // Empty steps + missing required field + float passed to integer
        const missing_payload = "{\"task_id\":\"valid-id\",\"priority\":2.5,\"steps\":[]}";
        let miss_res = validateJsonAgainstSchema(alloc, missing_payload, schema_json, ValidationOptions {})?;
        defer miss_res.deinit();
        expect(!miss_res.valid);
        expect(miss_res.hasViolationAt("$.confidence", ViolationKind.MissingRequired));
        expect(miss_res.hasViolationAt("$.priority", ViolationKind.TypeMismatch));
        expect(miss_res.hasViolationAt("$.steps", ViolationKind.MinItemsViolation));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Exact JSONPath Diagnostics & Self-Healing Repair Prompt
// ============================================================================

test("3. @cap/agent-schema-guard — JSONPath error paths & renderRepairPrompt", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        const schema_json =
            "{" ++
            "\"type\":\"object\"," ++
            "\"required\":[\"steps\"]," ++
            "\"properties\":{" ++
            "  \"steps\":{" ++
            "    \"type\":\"array\"," ++
            "    \"items\":{" ++
            "      \"type\":\"object\"," ++
            "      \"required\":[\"action\"]," ++
            "      \"properties\":{" ++
            "        \"action\":{\"type\":\"string\",\"enum\":[\"read\",\"edit\",\"test\"]}" ++
            "      }" ++
            "    }" ++
            "  }" ++
            "}" ++
            "}";

        const bad_json = "{\"steps\":[{\"action\":\"read\"},{\"action\":\"destroy\"}]}";
        let vres = validateJsonAgainstSchema(alloc, bad_json, schema_json, ValidationOptions {})?;
        defer vres.deinit();

        expect(!vres.valid);
        expect_eq(vres.violationCount(), 1);
        expect(std.mem.eql(u8, vres.violations[0].path, "$.steps[1].action"));
        expect_eq(vres.violations[0].kind, ViolationKind.EnumMismatch);

        const prompt = renderRepairPrompt(alloc, bad_json, schema_json, vres.violations, RepairPromptOptions {})?;
        defer alloc.free(prompt);

        expect(std.mem.indexOf(u8, prompt, "$.steps[1].action") != null);
        expect(std.mem.indexOf(u8, prompt, "enum_mismatch") != null);
        expect(std.mem.indexOf(u8, prompt, "Target JSON Schema") != null);
        expect(std.mem.indexOf(u8, prompt, "Previous Invalid Output") != null);
        expect(std.mem.indexOf(u8, prompt, "ONLY a single strictly valid RFC 8259 JSON") != null);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Multi-Tenant Versioned Registry, Strict vs AutoRepair & Telemetry
// ============================================================================

test("4. @cap/agent-schema-guard — SchemaGuardHub multi-tenant isolation & Strict vs AutoRepair", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = SchemaGuardHub.init(alloc);
        defer hub.deinit();

        const tool_schema_v1 =
            "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"tool\",\"args\"]," ++
            "\"properties\":{\"tool\":{\"type\":\"string\",\"minLength\":1},\"args\":{\"type\":\"object\"}}}";
        const tool_schema_v2 =
            "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"tool\",\"args\",\"trace_id\"]," ++
            "\"properties\":{\"tool\":{\"type\":\"string\",\"minLength\":1},\"args\":{\"type\":\"object\"}," ++
            "\"trace_id\":{\"type\":\"string\",\"minLength\":4}}}";

        const h1 = hub.registerSchema("tenant-alpha", "tool_call", "1.0.0", tool_schema_v1, ValidationMode.AutoRepair, "v1 tool call")?;
        const h2 = hub.registerSchema("tenant-alpha", "tool_call", "2.0.0", tool_schema_v2, ValidationMode.Strict, "v2 strict tool call")?;
        * = hub.registerSchema("tenant-beta", "tool_call", "1.0.0", tool_schema_v1, ValidationMode.Strict, "beta strict v1")?;

        expect(h1 != h2);
        expect_eq(hub.tenantCount(), 2);
        expect_eq(hub.schemaCount(), 2);
        expect_eq(hub.versionCount(), 3);

        // Duplicate version rejected
        const dup_err = hub.registerSchema("tenant-alpha", "tool_call", "1.0.0", tool_schema_v1, ValidationMode.Strict, "dup");
        expect(dup_err == error.DuplicateSchemaVersion);

        // Tenant isolation: tenant-beta does not have v2.0.0
        expect(!hub.hasSchema("tenant-beta", "tool_call", "2.0.0"));

        // Dirty output passes under tenant-alpha v1.0.0 (AutoRepair)
        const fenced_output = "```json\n{'tool': 'search_docs', 'args': {'q': 'cp'},}\n```";
        let g1 = hub.guardOutput(alloc, "tenant-alpha", "tool_call", "1.0.0", fenced_output)?;
        defer g1.deinit();
        expect(g1.valid);
        expect_eq(g1.outcome, GuardOutcome.PassedAfterRepair);
        expect(g1.was_repaired);
        expect_eq(g1.repair_prompt.len, 0);

        // Same dirty output is rejected under tenant-beta v1.0.0 (Strict) with repair prompt
        let g2 = hub.guardOutput(alloc, "tenant-beta", "tool_call", "1.0.0", fenced_output)?;
        defer g2.deinit();
        expect(!g2.valid);
        expect_eq(g2.outcome, GuardOutcome.Rejected);
        expect_eq(g2.violations[0].kind, ViolationKind.RepairRequiredInStrictMode);
        expect(g2.repair_prompt.len > 0);

        // Clean output passes v2.0.0 Strict
        const clean_v2 = "{\"tool\":\"run_test\",\"args\":{\"suite\":\"all\"},\"trace_id\":\"tr-9981\"}";
        let g3 = hub.guardOutput(alloc, "tenant-alpha", "tool_call", "2.0.0", clean_v2)?;
        defer g3.deinit();
        expect(g3.valid);
        expect_eq(g3.outcome, GuardOutcome.PassedClean);
        expect(!g3.was_repaired);

        // Missing trace_id rejected on v2.0.0 with exact JSONPath in repair_prompt
        const missing_trace = "{\"tool\":\"run_test\",\"args\":{}}";
        let g4 = hub.guardOutput(alloc, "tenant-alpha", "tool_call", "2.0.0", missing_trace)?;
        defer g4.deinit();
        expect(!g4.valid);
        expect_eq(g4.outcome, GuardOutcome.Rejected);
        expect(std.mem.indexOf(u8, g4.repair_prompt, "$.trace_id") != null);

        // Verify telemetry counters
        const alpha_stats = hub.getTenantStats("tenant-alpha")?;
        expect_eq(alpha_stats.total_requests, 3);
        expect_eq(alpha_stats.clean_pass_count, 1);
        expect_eq(alpha_stats.repaired_pass_count, 1);
        expect_eq(alpha_stats.rejected_count, 1);
        expect(alpha_stats.total_repairs_applied >= 3);

        const metrics = hub.getMetrics();
        expect_eq(metrics.tenant_count, 2);
        expect_eq(metrics.total_requests, 4);
        expect_eq(metrics.rejected_count, 2);

        const md = hub.renderMarkdownReport(alloc)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "# SchemaGuardHub Report") != null);
        expect(std.mem.indexOf(u8, md, "tenant-alpha") != null);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("SCG1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-schema-guard — SCG1 Zstd archive, single-bit tamper detection & lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = SchemaGuardHub.init(alloc);
        defer hub.deinit();

        const rich_schema =
            "{" ++
            "\"type\":\"object\"," ++
            "\"additionalProperties\":false," ++
            "\"required\":[\"agent_id\",\"plan_id\",\"confidence\",\"steps\"]," ++
            "\"properties\":{" ++
            "  \"agent_id\":{\"type\":\"string\",\"minLength\":3,\"maxLength\":64}," ++
            "  \"plan_id\":{\"type\":\"string\",\"minLength\":4,\"maxLength\":64}," ++
            "  \"confidence\":{\"type\":\"number\",\"minimum\":0.0,\"maximum\":1.0}," ++
            "  \"steps\":{" ++
            "    \"type\":\"array\"," ++
            "    \"minItems\":1," ++
            "    \"maxItems\":16," ++
            "    \"items\":{" ++
            "      \"type\":\"object\"," ++
            "      \"additionalProperties\":false," ++
            "      \"required\":[\"action\",\"selector\",\"rationale\"]," ++
            "      \"properties\":{" ++
            "        \"action\":{\"type\":\"string\",\"enum\":[\"navigate\",\"click\",\"type\",\"wait\",\"extract\"]}," ++
            "        \"selector\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":256}," ++
            "        \"rationale\":{\"type\":\"string\",\"minLength\":4,\"maxLength\":512}" ++
            "      }" ++
            "    }" ++
            "  }" ++
            "}" ++
            "}";

        // Populate multiple tenants and versioned schemas to exercise Zstd compression
        let i: usize = 0;
        while (i < 6) {
            let ver_buf: [16]u8 = undefined;
            const ver = std.fmt.bufPrint(&ver_buf, "1.{d}.0", .{i}) catch unreachable;
            * = hub.registerSchema("tenant-one", "browser_plan", ver, rich_schema, ValidationMode.AutoRepair, "CapSurf browser action plan schema")?;
            i += 1;
        }
        * = hub.registerSchema("tenant-two", "code_patch", "1.0.0", rich_schema, ValidationMode.Strict, "CapCode structured patch schema")?;

        // Record some traffic so telemetry round-trips losslessly
        const sample_dirty =
            "```json\n" ++
            "{'agent_id':'surf-1','plan_id':'pl-01','confidence':0.88," ++
            "'steps':[{'action':'navigate','selector':'body','rationale':'load landing page',},],}\n" ++
            "```";
        let g = hub.guardOutput(alloc, "tenant-one", "browser_plan", "1.0.0", sample_dirty)?;
        defer g.deinit();
        expect(g.valid);
        expect_eq(g.outcome, GuardOutcome.PassedAfterRepair);

        // 1. Export full SCG1 Zstd archive
        const full_archive = hub.exportArchive(alloc)?;
        defer alloc.free(full_archive);

        expect(full_archive.len > SCG_HEADER_SIZE);
        expect(std.mem.eql(u8, full_archive[0..4], SCG_MAGIC));

        const hdr = inspectArchiveHeader(full_archive)?;
        expect_eq(hdr.schema_count, 7);
        expect(hdr.compressed_len < hdr.raw_len);
        const ratio_bps = hdr.compressionRatioBps();
        expect(ratio_bps < 3500); // > 65% compression savings on versioned JSON schemas

        std.debug.print(
            "[SCG1 Archive] raw={d}B compressed={d}B frame={d}B ratio={d}.{d:0>2}% versions={d}\n",
            .{
                hdr.raw_len,
                hdr.compressed_len,
                full_archive.len,
                ratio_bps / 100,
                ratio_bps % 100,
                hdr.schema_count,
            },
        );

        // 2. Single-bit tamper detection must return ChecksumMismatch
        let tampered = alloc.alloc(u8, full_archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, full_archive);
        tampered[full_archive.len - 1] ^= 0x01;

        const tamper_hdr = inspectArchiveHeader(tampered);
        expect(tamper_hdr == error.ChecksumMismatch);

        // 3. Lossless cross-instance full restore
        let restored = SchemaGuardHub.init(alloc);
        defer restored.deinit();

        const tamper_imp = restored.importArchive(tampered);
        expect(tamper_imp == error.ChecksumMismatch);
        expect_eq(restored.tenantCount(), 0);

        const imp = restored.importArchive(full_archive)?;
        expect_eq(imp.tenants_imported, 2);
        expect_eq(imp.schemas_imported, 2);
        expect_eq(imp.versions_imported, 7);
        expect_eq(restored.tenantCount(), 2);
        expect_eq(restored.versionCount(), 7);

        // Verify telemetry and schema metadata preserved identically
        let info = restored.getSchemaInfo(alloc, "tenant-one", "browser_plan", "1.0.0")?;
        defer info.deinit();
        expect_eq(info.total_requests, 1);
        expect_eq(info.repaired_pass_count, 1);
        expect_eq(info.default_mode, ValidationMode.AutoRepair);
        expect_eq(info.schema_hash, computeFnv1a64(rich_schema));

        // 4. Single-tenant export & restore into isolated hub
        const t2_archive = hub.exportTenantArchive(alloc, "tenant-two")?;
        defer alloc.free(t2_archive);

        let isolated = SchemaGuardHub.init(alloc);
        defer isolated.deinit();
        const t2_imp = isolated.importArchive(t2_archive)?;
        expect_eq(t2_imp.tenants_imported, 1);
        expect_eq(t2_imp.versions_imported, 1);
        expect(isolated.hasTenant("tenant-two"));
        expect(!isolated.hasTenant("tenant-one"));
        expect(isolated.hasSchema("tenant-two", "code_patch", "1.0.0"));
    }

    expect(gpa.deinit() == .ok);
});

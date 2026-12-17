// End-to-end test suite for @cap/json-schema
// (JSON Schema Draft 2020-12 validator, JSONPath diagnostics, LLM self-healing formatter,
//  malformed JSON / depth-limit guards, and zero-leak DebugAllocator RAII verification)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MAX_DEPTH,
    DEFAULT_MAX_ERRORS,
    JsonSchemaError,
    ValidationOptions,
    ValidationErrorItem,
    ValidationReport,
    checkJsonNestingDepth,
    jsonValuesEqual,
    validateValueAgainstSchema,
    validateJsonAgainstSchemaWithOptions,
    validateJsonAgainstSchema,
} from "@cap/json-schema";

test("1. @cap/json-schema — object type, required, properties, additionalProperties (false & schema), nested paths", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(MAX_DEPTH, 64 as usize);
    expect_eq(DEFAULT_MAX_ERRORS, 32 as usize);

    const schema =
        "{" ++
        "\"type\":\"object\"," ++
        "\"required\":[\"user\",\"action\"]," ++
        "\"additionalProperties\":false," ++
        "\"properties\":{" ++
        "  \"action\":{\"type\":\"string\"}," ++
        "  \"user\":{" ++
        "    \"type\":\"object\"," ++
        "    \"required\":[\"name\",\"age\"]," ++
        "    \"additionalProperties\":false," ++
        "    \"properties\":{" ++
        "      \"name\":{\"type\":\"string\",\"minLength\":1}," ++
        "      \"age\":{\"type\":\"integer\",\"minimum\":0}" ++
        "    }" ++
        "  }," ++
        "  \"meta\":{" ++
        "    \"type\":\"object\"," ++
        "    \"additionalProperties\":{\"type\":\"integer\",\"minimum\":1}" ++
        "  }" ++
        "}" ++
        "}";

    // 1a. Valid object passes cleanly
    const valid_json = "{\"action\":\"create\",\"user\":{\"name\":\"Alice\",\"age\":30},\"meta\":{\"retries\":3,\"priority\":1}}";
    let ok_rep = validateJsonAgainstSchema(alloc, schema, valid_json)?;
    defer ok_rep.deinit();
    expect(ok_rep.isValid()).toBe(true);
    expect_eq(ok_rep.errorCount(), 0 as usize);

    // 1b. Multiple nested violations: missing required `action`, wrong type at `$.user.age`,
    //     disallowed additional property `$.user.role`, invalid schema-validated additional property `$.meta.bad`
    const invalid_json = "{\"user\":{\"name\":\"Alice\",\"age\":\"thirty\",\"role\":\"admin\"},\"meta\":{\"bad\":0}}";
    let bad_rep = validateJsonAgainstSchema(alloc, schema, invalid_json)?;
    defer bad_rep.deinit();
    expect(bad_rep.isValid()).toBe(false);
    expect_eq(bad_rep.errorCount(), 4 as usize);

    let saw_required = false;
    let saw_age_type = false;
    let saw_add_prop = false;
    let saw_meta_min = false;
    let i: usize = 0;
    while (i < bad_rep.items().len) {
        const it = bad_rep.items()[i];
        if (std.mem.eql(u8, it.path, "$") && std.mem.eql(u8, it.keyword, "required")) {
            saw_required = true;
        }
        if (std.mem.eql(u8, it.path, "$.user.age") && std.mem.eql(u8, it.keyword, "type")) {
            saw_age_type = true;
        }
        if (std.mem.eql(u8, it.path, "$.user.role") && std.mem.eql(u8, it.keyword, "additionalProperties")) {
            saw_add_prop = true;
        }
        if (std.mem.eql(u8, it.path, "$.meta.bad") && std.mem.eql(u8, it.keyword, "minimum")) {
            saw_meta_min = true;
        }
        i += 1;
    }
    expect(saw_required).toBe(true);
    expect(saw_age_type).toBe(true);
    expect(saw_add_prop).toBe(true);
    expect(saw_meta_min).toBe(true);
});

test("2. @cap/json-schema — array items/minItems/maxItems, numeric bounds (incl/excl), string minLength/maxLength", () => {
    const alloc = std.heap.page_allocator;

    const schema =
        "{" ++
        "\"type\":\"object\"," ++
        "\"properties\":{" ++
        "  \"items\":{" ++
        "    \"type\":\"array\"," ++
        "    \"minItems\":2," ++
        "    \"maxItems\":3," ++
        "    \"items\":{" ++
        "      \"type\":\"object\"," ++
        "      \"properties\":{" ++
        "        \"label\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":5}," ++
        "        \"count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":100}," ++
        "        \"score\":{\"type\":\"number\",\"exclusiveMinimum\":0.0,\"exclusiveMaximum\":1.0}" ++
        "      }" ++
        "    }" ++
        "  }" ++
        "}" ++
        "}";

    // 2a. Valid boundary values (including UTF-8 multi-byte string of 2 codepoints "你好")
    const valid_json =
        "{\"items\":[" ++
        "  {\"label\":\"你好\",\"count\":1,\"score\":0.5}," ++
        "  {\"label\":\"abcde\",\"count\":100,\"score\":0.99}" ++
        "]}";
    let ok_rep = validateJsonAgainstSchema(alloc, schema, valid_json)?;
    defer ok_rep.deinit();
    expect(ok_rep.isValid()).toBe(true);

    // 2b. Violations on array length + element index paths ($.items[2].count, etc.)
    const bad_json =
        "{\"items\":[" ++
        "  {\"label\":\"x\",\"count\":0,\"score\":0.0}," ++
        "  {\"label\":\"toolongstr\",\"count\":101,\"score\":1.0}," ++
        "  {\"label\":\"ok\",\"count\":-5,\"score\":0.5}," ++
        "  {\"label\":\"ok\",\"count\":5,\"score\":0.5}" ++
        "]}";
    let bad_rep = validateJsonAgainstSchema(alloc, schema, bad_json)?;
    defer bad_rep.deinit();
    expect(bad_rep.isValid()).toBe(false);

    let saw_max_items = false;
    let saw_min_len = false;
    let saw_max_len = false;
    let saw_excl_min = false;
    let saw_excl_max = false;
    let saw_idx2_count = false;
    let saw_idx1_max = false;

    let i: usize = 0;
    while (i < bad_rep.items().len) {
        const it = bad_rep.items()[i];
        if (std.mem.eql(u8, it.path, "$.items") && std.mem.eql(u8, it.keyword, "maxItems")) {
            saw_max_items = true;
        }
        if (std.mem.eql(u8, it.path, "$.items[0].label") && std.mem.eql(u8, it.keyword, "minLength")) {
            saw_min_len = true;
        }
        if (std.mem.eql(u8, it.path, "$.items[1].label") && std.mem.eql(u8, it.keyword, "maxLength")) {
            saw_max_len = true;
        }
        if (std.mem.eql(u8, it.path, "$.items[0].score") && std.mem.eql(u8, it.keyword, "exclusiveMinimum")) {
            saw_excl_min = true;
        }
        if (std.mem.eql(u8, it.path, "$.items[1].score") && std.mem.eql(u8, it.keyword, "exclusiveMaximum")) {
            saw_excl_max = true;
        }
        if (std.mem.eql(u8, it.path, "$.items[2].count") && std.mem.eql(u8, it.keyword, "minimum")) {
            saw_idx2_count = true;
        }
        if (std.mem.eql(u8, it.path, "$.items[1].count") && std.mem.eql(u8, it.keyword, "maximum")) {
            saw_idx1_max = true;
        }
        i += 1;
    }
    expect(saw_max_items).toBe(true);
    expect(saw_min_len).toBe(true);
    expect(saw_max_len).toBe(true);
    expect(saw_excl_min).toBe(true);
    expect(saw_excl_max).toBe(true);
    expect(saw_idx2_count).toBe(true);
    expect(saw_idx1_max).toBe(true);

    // 2c. minItems violation
    let too_few = validateJsonAgainstSchema(alloc, schema, "{\"items\":[{\"label\":\"ok\",\"count\":1,\"score\":0.5}]}")?;
    defer too_few.deinit();
    expect(too_few.isValid()).toBe(false);
    expect(std.mem.eql(u8, too_few.items()[0].keyword, "minItems")).toBe(true);
});

test("3. @cap/json-schema — enum, const, anyOf, oneOf, allOf, union type [\"string\", \"null\"]", () => {
    const alloc = std.heap.page_allocator;

    const schema =
        "{" ++
        "\"type\":\"object\"," ++
        "\"properties\":{" ++
        "  \"version\":{\"const\":2}," ++
        "  \"mode\":{\"enum\":[\"fast\",\"safe\",{\"preset\":1}]}," ++
        "  \"note\":{\"type\":[\"string\",\"null\"]}," ++
        "  \"target\":{\"anyOf\":[{\"type\":\"string\",\"minLength\":3},{\"type\":\"integer\",\"minimum\":10}]}," ++
        "  \"exclusive\":{\"oneOf\":[{\"type\":\"integer\",\"minimum\":0,\"maximum\":10},{\"type\":\"integer\",\"minimum\":5,\"maximum\":20}]}," ++
        "  \"combined\":{\"allOf\":[{\"type\":\"string\",\"minLength\":4},{\"maxLength\":6}]}" ++
        "}" ++
        "}";

    // 3a. Valid: const matches 2.0 == 2, deep object enum matches, nullable string accepts null,
    //     anyOf matches integer >= 10, oneOf matches exactly 1 branch (3 is in [0,10] only), allOf matches length 5
    const valid_json =
        "{" ++
        "\"version\":2.0," ++
        "\"mode\":{\"preset\":1}," ++
        "\"note\":null," ++
        "\"target\":42," ++
        "\"exclusive\":3," ++
        "\"combined\":\"hello\"" ++
        "}";
    let ok_rep = validateJsonAgainstSchema(alloc, schema, valid_json)?;
    defer ok_rep.deinit();
    expect(ok_rep.isValid()).toBe(true);

    // 3b. Valid nullable string with string value
    let ok_str = validateJsonAgainstSchema(alloc, schema, "{\"note\":\"hi\"}")?;
    defer ok_str.deinit();
    expect(ok_str.isValid()).toBe(true);

    // 3c. Violations across all 6 features (note=true fails union type, exclusive=7 matches BOTH oneOf branches)
    const bad_json =
        "{" ++
        "\"version\":3," ++
        "\"mode\":\"turbo\"," ++
        "\"note\":true," ++
        "\"target\":5," ++
        "\"exclusive\":7," ++
        "\"combined\":\"abcdefg\"" ++
        "}";
    let bad_rep = validateJsonAgainstSchema(alloc, schema, bad_json)?;
    defer bad_rep.deinit();
    expect(bad_rep.isValid()).toBe(false);
    expect_eq(bad_rep.errorCount(), 6 as usize);

    let saw_const = false;
    let saw_enum = false;
    let saw_union_type = false;
    let saw_anyof = false;
    let saw_oneof = false;
    let saw_allof_maxlen = false;

    let i: usize = 0;
    while (i < bad_rep.items().len) {
        const it = bad_rep.items()[i];
        if (std.mem.eql(u8, it.path, "$.version") && std.mem.eql(u8, it.keyword, "const")) {
            saw_const = true;
        }
        if (std.mem.eql(u8, it.path, "$.mode") && std.mem.eql(u8, it.keyword, "enum")) {
            saw_enum = true;
        }
        if (std.mem.eql(u8, it.path, "$.note") && std.mem.eql(u8, it.keyword, "type")) {
            saw_union_type = true;
        }
        if (std.mem.eql(u8, it.path, "$.target") && std.mem.eql(u8, it.keyword, "anyOf")) {
            saw_anyof = true;
        }
        if (std.mem.eql(u8, it.path, "$.exclusive") && std.mem.eql(u8, it.keyword, "oneOf")) {
            saw_oneof = true;
        }
        if (std.mem.eql(u8, it.path, "$.combined") && std.mem.eql(u8, it.keyword, "maxLength")) {
            saw_allof_maxlen = true;
        }
        i += 1;
    }
    expect(saw_const).toBe(true);
    expect(saw_enum).toBe(true);
    expect(saw_union_type).toBe(true);
    expect(saw_anyof).toBe(true);
    expect(saw_oneof).toBe(true);
    expect(saw_allof_maxlen).toBe(true);

    // 3d. Boolean schemas: `true` accepts anything, `false` rejects anything
    let b_true = validateJsonAgainstSchema(alloc, "true", "{\"anything\":123}")?;
    defer b_true.deinit();
    expect(b_true.isValid()).toBe(true);

    let b_false = validateJsonAgainstSchema(alloc, "false", "123")?;
    defer b_false.deinit();
    expect(b_false.isValid()).toBe(false);
    expect(std.mem.eql(u8, b_false.items()[0].keyword, "false")).toBe(true);
});

test("4. @cap/json-schema — formatErrorsForLlm compact output + malformed JSON & depth-limit resilience", () => {
    const alloc = std.heap.page_allocator;

    const schema =
        "{" ++
        "\"type\":\"object\"," ++
        "\"required\":[\"path\",\"limit\"]," ++
        "\"properties\":{" ++
        "  \"path\":{\"type\":\"string\",\"minLength\":1}," ++
        "  \"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":50}" ++
        "}" ++
        "}";

    // 4a. Valid report formats as empty string
    let valid_rep = validateJsonAgainstSchema(alloc, schema, "{\"path\":\"/tmp\",\"limit\":10}")?;
    defer valid_rep.deinit();
    const empty_msg = valid_rep.formatErrorsForLlm(alloc, 256)?;
    defer alloc.free(empty_msg);
    expect_eq(empty_msg.len, 0 as usize);

    // 4b. Compact bullet list + max_errors truncation + max_chars cap
    let rep = validateJsonAgainstSchemaWithOptions(
        alloc,
        schema,
        "{\"path\":\"\",\"limit\":999}",
        ValidationOptions { max_errors: 1, max_depth: MAX_DEPTH },
    )?;
    defer rep.deinit();
    expect(rep.isValid()).toBe(false);
    expect_eq(rep.errorCount(), 1 as usize);
    expect_eq(rep.totalErrorCount(), 2 as usize);
    expect(rep.isTruncated()).toBe(true);

    const full_llm = rep.formatErrorsForLlm(alloc, 0)?;
    defer alloc.free(full_llm);
    expect(std.mem.indexOf(u8, full_llm, "Validation failed (2 errors):") != null).toBe(true);
    expect(std.mem.indexOf(u8, full_llm, "\n- $.") != null).toBe(true);
    expect(std.mem.indexOf(u8, full_llm, "(+1 more errors)") != null).toBe(true);

    const capped_llm = rep.formatErrorsForLlm(alloc, 48)?;
    defer alloc.free(capped_llm);
    expect(capped_llm.len <= 48).toBe(true);
    expect(std.mem.endsWith(u8, capped_llm, "...")).toBe(true);

    // 4c. Malformed schema JSON returns InvalidSchemaJson
    let got_bad_schema = false;
    let _r1 = validateJsonAgainstSchema(alloc, "{broken_schema", "{}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidSchemaJson")) {
            got_bad_schema = true;
        }
        ValidationReport.init(alloc, 1)
    };
    _r1.deinit();
    expect(got_bad_schema).toBe(true);

    // 4d. Malformed instance JSON returns InvalidInstanceJson
    let got_bad_inst = false;
    let _r2 = validateJsonAgainstSchema(alloc, schema, "{\"path\": [unterminated") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidInstanceJson")) {
            got_bad_inst = true;
        }
        ValidationReport.init(alloc, 1)
    };
    _r2.deinit();
    expect(got_bad_inst).toBe(true);

    // 4e. Depth limit guard rejects nesting > MAX_DEPTH (65 nested arrays),
    //     while brackets inside string literals do NOT trigger false positives
    let deep_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer deep_buf.deinit(alloc);
    let d: usize = 0;
    while (d < MAX_DEPTH + 1) {
        deep_buf.append(alloc, '[')?;
        d += 1;
    }
    d = 0;
    while (d < MAX_DEPTH + 1) {
        deep_buf.append(alloc, ']')?;
        d += 1;
    }

    let got_max_depth = false;
    let _r3 = validateJsonAgainstSchema(alloc, "{}", deep_buf.items) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "MaxDepthExceeded")) {
            got_max_depth = true;
        }
        ValidationReport.init(alloc, 1)
    };
    _r3.deinit();
    expect(got_max_depth).toBe(true);

    // Brackets inside a JSON string must not count toward nesting depth
    const str_brackets = "{\"text\":\"[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[\"}";
    checkJsonNestingDepth(str_brackets, 4)?;
    let str_ok = validateJsonAgainstSchema(alloc, "{\"type\":\"object\"}", str_brackets)?;
    defer str_ok.deinit();
    expect(str_ok.isValid()).toBe(true);
});

test("5. @cap/json-schema — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    {
        const alloc: std.mem.Allocator = gpa.allocator();

        const schema =
            "{" ++
            "\"type\":\"object\"," ++
            "\"required\":[\"id\",\"items\"]," ++
            "\"additionalProperties\":false," ++
            "\"properties\":{" ++
            "  \"id\":{\"type\":\"string\",\"minLength\":2}," ++
            "  \"items\":{" ++
            "    \"type\":\"array\"," ++
            "    \"items\":{\"anyOf\":[{\"type\":\"integer\",\"minimum\":0},{\"type\":\"string\"}]}" ++
            "  }" ++
            "}" ++
            "}";

        // 5a. Automatic scope-exit ~init() cleans up owned error items with zero leaks
        {
            let auto_rep = validateJsonAgainstSchema(
                alloc,
                schema,
                "{\"id\":\"a\",\"items\":[-1,true,\"ok\"],\"extra\":42}",
            )?;
            expect(auto_rep.isValid()).toBe(false);
            expect(auto_rep.errorCount() >= 4).toBe(true);

            const llm_text = auto_rep.formatErrorsForLlm(alloc, 200)?;
            alloc.free(llm_text);
            // No explicit auto_rep.deinit() — rely on deterministic ~init() at scope exit
        }

        // 5b. Explicit deinit() followed by automatic ~init() is idempotent (no double-free)
        {
            let manual_rep = validateJsonAgainstSchema(
                alloc,
                schema,
                "{\"items\":[1,\"two\"]}",
            )?;
            expect(manual_rep.isValid()).toBe(false);
            expect_eq(manual_rep.errorCount(), 1 as usize);
            manual_rep.deinit();
            manual_rep.deinit();
        }

        // 5c. Error paths (malformed JSON) leave zero leaked allocations
        let caught = false;
        let fallback = validateJsonAgainstSchema(alloc, schema, "{bad") catch |_| {
            caught = true;
            ValidationReport.init(alloc, 4)
        };
        fallback.deinit();
        expect(caught).toBe(true);
    }
    expect(gpa.deinit() == .ok).toBe(true);
});

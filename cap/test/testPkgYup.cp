// Comprehensive test suite for packages/yup (yup@1.7.1 pure CP migration).
import {
    YupValue,
    YupEntry,
    YupDate,
    printValue,
    parseJsonValue,
    ValidationError,
    LocaleOverride,
    setLocale,
    resetLocale,
    issuesFromValidationError,
    Reference,
    MaybeRef,
    createRef,
    refWithMap,
    parseIsoDate,
    Schema,
    SchemaKind,
    SchemaPtr,
    ObjectField,
    ValidateOptions,
    TestContext,
    Condition,
    MatchesOptions,
    DateTimeOptions,
    mixed,
    stringSchema,
    number,
    boolean,
    boolSchema,
    date,
    object,
    objectWithShape,
    array,
    arrayOf,
    tuple,
    lazy,
    getIn,
    reach,
    validateAtPath,
    addMethod,
    invokeMethod,
    isSchema,
} from "../../packages/yup/src/index.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn startsWithStr(s: string, prefix: string): bool {
    return s.len >= prefix.len && strEq(s[0..prefix.len], prefix);
}

fn testContainsStr(hay: string, needle: string): bool {
    return std.mem.indexOf(u8, hay, needle) != null;
}

fn isEvenTest(val: YupValue, ctx: *const TestContext): bool {
    * = ctx;
    if (!val.isNumber()) return false;
    let iv: i64 = @intFromFloat(val.num_val);
    return @mod(iv, 2) == 0;
}

fn doubleTransform(allocator: std.mem.Allocator, cur: YupValue, raw: YupValue): YupValue {
    * = allocator;
    * = raw;
    if (cur.isNumber()) return YupValue.fromNumber(cur.num_val * 2.0);
    return cur;
}

fn makeRequiredBranch(allocator: std.mem.Allocator, base: *Schema): SchemaPtr ! anyerror {
    return try base.required(allocator, "required when big");
}

fn makeOptionalBranch(allocator: std.mem.Allocator, base: *Schema): SchemaPtr ! anyerror {
    return try base.optional(allocator);
}

fn lazyNumberOrString(allocator: std.mem.Allocator, val: YupValue, opts: ValidateOptions): SchemaPtr ! anyerror {
    * = opts;
    if (val.isNumber()) {
        let ns = try number(allocator);
        return try ns.positive(allocator, null);
    }
    let ss = try stringSchema(allocator);
    return try ss.min(allocator, 3.0, null);
}

fn customStartsWithMethod(allocator: std.mem.Allocator, schema: *Schema, arg: YupValue): SchemaPtr ! anyerror {
    if (!arg.isString()) return schema;
    return try schema.matches(allocator, arg.str_val, MatchesOptions{ name: "startsWith", message: "must match prefix" });
}

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    // 1. MixedSchema: required, optional, nullable, default, oneOf, notOneOf, meta, label, clone, concat, test, transform
    {
        let m0 = try mixed(alloc);
        try expect(isSchema(m0), "isSchema(mixed)");
        try expect(m0.isValidSync(alloc, YupValue.undef(), ValidateOptions{}), "mixed optional by default");
        try expect(!m0.isValidSync(alloc, YupValue.nil(), ValidateOptions{}), "mixed non-nullable by default");

        let m_null = try m0.nullable(alloc);
        try expect(m_null.isValidSync(alloc, YupValue.nil(), ValidateOptions{}), "mixed nullable accepts null");

        let m_req = try m0.required(alloc, null);
        try expect(!m_req.isValidSync(alloc, YupValue.undef(), ValidateOptions{}), "mixed required rejects undefined");
        try expect(!m_req.isValidSync(alloc, YupValue.nil(), ValidateOptions{}), "mixed required rejects null");

        let m_def = try m0.defaultVal(alloc, YupValue.fromString("fallback"));
        let cast_def = try m_def.cast(alloc, YupValue.undef(), ValidateOptions{});
        try expect(cast_def.isString() && strEq(cast_def.str_val, "fallback"), "mixed defaultVal");

        const allowed: []const MaybeRef = [
            MaybeRef.fromValue(YupValue.fromString("red")),
            MaybeRef.fromValue(YupValue.fromString("green")),
        ];
        let m_one = try m0.oneOf(alloc, allowed, null);
        try expect(m_one.isValidSync(alloc, YupValue.fromString("red"), ValidateOptions{}), "oneOf accepts red");
        try expect(!m_one.isValidSync(alloc, YupValue.fromString("blue"), ValidateOptions{}), "oneOf rejects blue");

        const banned: []const MaybeRef = [MaybeRef.fromValue(YupValue.fromString("admin"))];
        let m_not = try m0.notOneOf(alloc, banned, null);
        try expect(m_not.isValidSync(alloc, YupValue.fromString("user"), ValidateOptions{}), "notOneOf accepts user");
        try expect(!m_not.isValidSync(alloc, YupValue.fromString("admin"), ValidateOptions{}), "notOneOf rejects admin");

        let m_lbl = try m0.label(alloc, "MyField");
        let m_meta = try m_lbl.meta(alloc, "version", YupValue.fromInt(2));
        let mv = m_meta.getMeta("version") ?? YupValue.undef();
        try expect(mv.isNumber() && mv.num_val == 2.0, "meta get/set");
        let desc = try m_meta.describe(alloc, null);
        try expect(strEq(desc.label, "MyField") && strEq(desc.schema_type, "mixed"), "describe mixed");
    }

    // 2. StringSchema: coercion, required, min, max, length, matches, email, url, uuid, datetime, trim, lowercase, uppercase, ensure
    {
        let s = try stringSchema(alloc);
        let cast_num = try s.cast(alloc, YupValue.fromInt(123), ValidateOptions{});
        try expect(cast_num.isString() && strEq(cast_num.str_val, "123"), "string coerces number");

        let s_req = try s.required(alloc, null);
        try expect(!s_req.isValidSync(alloc, YupValue.fromString(""), ValidateOptions{}), "string required rejects empty");
        try expect(s_req.isValidSync(alloc, YupValue.fromString("ok"), ValidateOptions{}), "string required accepts non-empty");

        let s_len = try s.length(alloc, 4, null);
        try expect(s_len.isValidSync(alloc, YupValue.fromString("abcd"), ValidateOptions{}), "string length 4");
        try expect(!s_len.isValidSync(alloc, YupValue.fromString("abc"), ValidateOptions{}), "string length 3 fails");

        let s_min = try s.min(alloc, 2.0, null);
        let s_rng = try s_min.max(alloc, 5.0, null);
        try expect(s_rng.isValidSync(alloc, YupValue.fromString("hi"), ValidateOptions{}), "string min 2");
        try expect(!s_rng.isValidSync(alloc, YupValue.fromString("abcdef"), ValidateOptions{}), "string max 5 fails");

        let s_match = try s.matches(alloc, "^[a-z]+\\d{2}$", MatchesOptions{});
        try expect(s_match.isValidSync(alloc, YupValue.fromString("abc42"), ValidateOptions{}), "string matches regex");
        try expect(!s_match.isValidSync(alloc, YupValue.fromString("ABC42"), ValidateOptions{}), "string matches regex rejects");

        let s_email = try s.email(alloc, null);
        try expect(s_email.isValidSync(alloc, YupValue.fromString("alice@example.com"), ValidateOptions{}), "valid email");
        try expect(!s_email.isValidSync(alloc, YupValue.fromString("not-an-email"), ValidateOptions{}), "invalid email");

        let s_url = try s.url(alloc, null);
        try expect(s_url.isValidSync(alloc, YupValue.fromString("https://example.com/path?a=1"), ValidateOptions{}), "valid url");
        try expect(!s_url.isValidSync(alloc, YupValue.fromString("not_a_url"), ValidateOptions{}), "invalid url");

        let s_uuid = try s.uuid(alloc, null);
        try expect(s_uuid.isValidSync(alloc, YupValue.fromString("550e8400-e29b-41d4-a716-446655440000"), ValidateOptions{}), "valid uuid v4");
        try expect(s_uuid.isValidSync(alloc, YupValue.fromString("00000000-0000-0000-0000-000000000000"), ValidateOptions{}), "valid nil uuid");
        try expect(!s_uuid.isValidSync(alloc, YupValue.fromString("550e8400-e29b-91d4-a716-446655440000"), ValidateOptions{}), "invalid uuid version");

        let s_dt = try s.datetime(alloc, DateTimeOptions{ allow_offset: false, precision: 3 });
        try expect(s_dt.isValidSync(alloc, YupValue.fromString("2025-05-01T12:30:00.123Z"), ValidateOptions{}), "valid UTC datetime precision 3");
        try expect(!s_dt.isValidSync(alloc, YupValue.fromString("2025-05-01T12:30:00.123+02:00"), ValidateOptions{}), "rejects offset when allow_offset=false");
        let s_dt_off = try s.datetime(alloc, DateTimeOptions{ allow_offset: true });
        try expect(s_dt_off.isValidSync(alloc, YupValue.fromString("2025-05-01T12:30:00+02:00"), ValidateOptions{}), "accepts offset when allow_offset=true");

        let s_t1 = try s.trim(alloc, null);
        let s_tr = try s_t1.lowercase(alloc, null);
        let tr_res = s_tr.validateSync(alloc, YupValue.fromString("  HeLLo  "), ValidateOptions{});
        try expect(tr_res.ok && strEq(tr_res.value.str_val, "hello"), "trim + lowercase transform");

        let s_up = try s.uppercase(alloc, null);
        let up_res = s_up.validateSync(alloc, YupValue.fromString("hi"), ValidateOptions{});
        try expect(up_res.ok && strEq(up_res.value.str_val, "HI"), "uppercase transform");

        let s_ens = try s.ensure(alloc);
        let ens_null = try s_ens.cast(alloc, YupValue.nil(), ValidateOptions{});
        try expect(ens_null.isString() && ens_null.str_val.len == 0, "string ensure null -> empty");
    }

    // 3. NumberSchema: coercion, min, max, lessThan, moreThan, positive, negative, integer, truncate, round, custom test/transform
    {
        let n = try number(alloc);
        let cast_n = try n.cast(alloc, YupValue.fromString("  42.5 "), ValidateOptions{});
        try expect(cast_n.isNumber() && cast_n.num_val == 42.5, "number coerces spaced string");
        try expect(!n.isValidSync(alloc, YupValue.fromString("   "), ValidateOptions{}), "empty string -> NaN fails number");

        let n_p1 = try n.positive(alloc, null);
        let n_p2 = try n_p1.integer(alloc, null);
        let n_pos = try n_p2.max(alloc, 100.0, null);
        try expect(n_pos.isValidSync(alloc, YupValue.fromInt(10), ValidateOptions{}), "positive integer <= 100");
        try expect(!n_pos.isValidSync(alloc, YupValue.fromInt(0), ValidateOptions{}), "0 fails positive");
        try expect(!n_pos.isValidSync(alloc, YupValue.fromNumber(3.5), ValidateOptions{}), "3.5 fails integer");

        let n_neg = try n.negative(alloc, null);
        try expect(n_neg.isValidSync(alloc, YupValue.fromInt(-5), ValidateOptions{}), "negative accepts -5");
        try expect(!n_neg.isValidSync(alloc, YupValue.fromInt(1), ValidateOptions{}), "negative rejects 1");

        let n_rnd = try n.round(alloc, "ceil");
        let r_val = try n_rnd.cast(alloc, YupValue.fromNumber(2.1), ValidateOptions{});
        try expect(r_val.num_val == 3.0, "number round ceil");

        let n_trunc = try n.truncate(alloc);
        let t_val = try n_trunc.cast(alloc, YupValue.fromNumber(-2.9), ValidateOptions{});
        try expect(t_val.num_val == -2.0, "number truncate");

        let n_tr = try n.transform(alloc, doubleTransform);
        let n_custom = try n_tr.testFn(alloc, "even", "must be even", isEvenTest);
        let c_res = n_custom.validateSync(alloc, YupValue.fromInt(3), ValidateOptions{});
        try expect(c_res.ok && c_res.value.num_val == 6.0, "custom transform + testFn");
    }

    // 4. BooleanSchema: coercion, isTrue, isFalse
    {
        let b = try boolSchema(alloc);
        let bt = try b.cast(alloc, YupValue.fromString("TRUE"), ValidateOptions{});
        let bf = try b.cast(alloc, YupValue.fromString("0"), ValidateOptions{});
        try expect(bt.isBool() && bt.bool_val, "boolean coerces TRUE");
        try expect(bf.isBool() && !bf.bool_val, "boolean coerces 0");

        let b_true = try b.isTrue(alloc, null);
        try expect(b_true.isValidSync(alloc, YupValue.fromBool(true), ValidateOptions{}), "isTrue accepts true");
        try expect(!b_true.isValidSync(alloc, YupValue.fromBool(false), ValidateOptions{}), "isTrue rejects false");

        let b_false = try b.isFalse(alloc, null);
        try expect(b_false.isValidSync(alloc, YupValue.fromBool(false), ValidateOptions{}), "isFalse accepts false");
    }

    // 5. DateSchema: ISO parsing, minIso, maxIso
    {
        let d0 = try date(alloc);
        let d1 = try d0.minIso(alloc, "2020-01-01T00:00:00Z", null);
        let d = try d1.maxIso(alloc, "2030-12-31T23:59:59Z", null);
        let d_ok = d.validateSync(alloc, YupValue.fromString("2025-06-15T10:00:00Z"), ValidateOptions{});
        try expect(d_ok.ok && d_ok.value.isValidDate(), "date accepts valid ISO in range");
        try expect(!d.isValidSync(alloc, YupValue.fromString("2019-01-01T00:00:00Z"), ValidateOptions{}), "date rejects before min");
        try expect(!d.isValidSync(alloc, YupValue.fromString("not-a-date"), ValidateOptions{}), "date rejects invalid string");
    }

    // 6. ArraySchema: of, min, max, length, ensure, compact, json
    {
        let n_el = try number(alloc);
        let elem_s = try n_el.positive(alloc, null);
        let a0 = try arrayOf(alloc, elem_s);
        let a1 = try a0.min(alloc, 1.0, null);
        let arr_s = try a1.max(alloc, 3.0, null);
        const arr_in: []const YupValue = [YupValue.fromString("10"), YupValue.fromInt(20)];
        let arr_res = arr_s.validateSync(alloc, YupValue.fromArray(arr_in), ValidateOptions{});
        try expect(arr_res.ok && arr_res.value.arr_val[0].num_val == 10.0, "array.of casts elements");

        const bad_arr: []const YupValue = [YupValue.fromInt(5), YupValue.fromInt(-2)];
        let bad_res = arr_s.validateSync(alloc, YupValue.fromArray(bad_arr), ValidateOptions{});
        try expect(!bad_res.ok, "array.of rejects negative element");
        if (e := bad_res.err) {
            try expect(strEq(e.path, "[1]"), "array error path is [1]");
        }

        let c0 = try array(alloc);
        let compact_s = try c0.compact(alloc, null);
        const raw_c: []const YupValue = [YupValue.fromInt(0), YupValue.fromInt(1), YupValue.fromString(""), YupValue.fromString("ok")];
        let c_out = try compact_s.cast(alloc, YupValue.fromArray(raw_c), ValidateOptions{});
        try expect(c_out.arr_val.len == 2, "array.compact removes falsy values");

        let e0 = try array(alloc);
        let ensure_s = try e0.ensure(alloc);
        let e_out = try ensure_s.cast(alloc, YupValue.fromString("solo"), ValidateOptions{});
        try expect(e_out.isArray() && e_out.arr_val.len == 1, "array.ensure wraps scalar");
    }

    // 7. ObjectSchema: shape, noUnknown, abortEarly true/false, pick, omit, partial, deepPartial, from, camelCase, snakeCase, constantCase, stripUnknown, concat, json
    {
        let ns0 = try stringSchema(alloc);
        let name_s = try ns0.required(alloc, null);
        let as0 = try number(alloc);
        let age_s = try as0.min(alloc, 18.0, null);
        const fields: []const ObjectField = [
            ObjectField.fromSchema("name", name_s),
            ObjectField.fromSchema("age", age_s),
        ];
        let usr0 = try objectWithShape(alloc, fields);
        let user_s = try usr0.noUnknown(alloc, true, null);

        const good_entries: []const YupEntry = [
            YupEntry{ key: "name", value: YupValue.fromString("Alice") },
            YupEntry{ key: "age", value: YupValue.fromString("25") },
        ];
        let good_res = user_s.validateSync(alloc, YupValue.fromObject(good_entries), ValidateOptions{});
        try expect(good_res.ok, "object valid");
        let cast_age = good_res.value.getField("age") ?? YupValue.undef();
        try expect(cast_age.num_val == 25.0, "object casts nested number");

        // abortEarly: false collects multiple errors
        const bad_entries: []const YupEntry = [
            YupEntry{ key: "name", value: YupValue.fromString("") },
            YupEntry{ key: "age", value: YupValue.fromInt(12) },
        ];
        let early_res = user_s.validateSync(alloc, YupValue.fromObject(bad_entries), ValidateOptions{ abort_early: true });
        try expect(!early_res.ok, "abortEarly true fails");
        if (e := early_res.err) {
            try expect(e.errors.len == 1, "abortEarly true returns 1 error");
        }

        let all_res = user_s.validateSync(alloc, YupValue.fromObject(bad_entries), ValidateOptions{ abort_early: false });
        try expect(!all_res.ok, "abortEarly false fails");
        if (e := all_res.err) {
            try expect(e.errors.len == 2 && e.inner.len == 2, "abortEarly false collects both errors");
            try expect(strEq(e.message, "2 errors occurred"), "summary message for 2 errors");
            let issues = try issuesFromValidationError(alloc, e, "");
            try expect(issues.len == 2, "issuesFromValidationError returns 2 issues");
        }

        // noUnknown rejects unspecified keys in strict mode
        const unk_entries: []const YupEntry = [
            YupEntry{ key: "name", value: YupValue.fromString("Bob") },
            YupEntry{ key: "age", value: YupValue.fromInt(30) },
            YupEntry{ key: "extra", value: YupValue.fromInt(1) },
        ];
        let unk_res = user_s.validateSync(alloc, YupValue.fromObject(unk_entries), ValidateOptions{ strict: true });
        try expect(!unk_res.ok, "noUnknown rejects extra key in strict mode");

        // pick, omit, partial, from, camelCase, snakeCase, constantCase, json
        const pick_keys: []const string = ["name"];
        let picked = try user_s.pick(alloc, pick_keys);
        try expect(picked.findField("name") != null && picked.findField("age") == null, "object pick");
        const omit_keys: []const string = ["age"];
        let omitted = try user_s.omit(alloc, omit_keys);
        try expect(omitted.findField("name") != null && omitted.findField("age") == null, "object omit");
        let part = try user_s.partial(alloc);
        const empty_entries: []const YupEntry = [];
        try expect(part.isValidSync(alloc, YupValue.fromObject(empty_entries), ValidateOptions{}), "object partial makes fields optional");

        let obj0 = try object(alloc);
        let from_s = try obj0.from(alloc, "first_name", "firstName", false);
        const from_in: []const YupEntry = [YupEntry{ key: "first_name", value: YupValue.fromString("Jane") }];
        let from_out = try from_s.cast(alloc, YupValue.fromObject(from_in), ValidateOptions{});
        try expect(!from_out.hasField("first_name") && strEq((from_out.getField("firstName") ?? YupValue.undef()).str_val, "Jane"), "object from moves key");

        let cc_s = try obj0.camelCase(alloc);
        let cc_out = try cc_s.cast(alloc, YupValue.fromObject(from_in), ValidateOptions{});
        try expect(cc_out.hasField("firstName"), "object camelCase");

        let sc_s = try obj0.snakeCase(alloc);
        const sc_in: []const YupEntry = [YupEntry{ key: "firstName", value: YupValue.fromString("Jane") }];
        let sc_out = try sc_s.cast(alloc, YupValue.fromObject(sc_in), ValidateOptions{});
        try expect(sc_out.hasField("first_name"), "object snakeCase");

        let const_s = try obj0.constantCase(alloc);
        let const_out = try const_s.cast(alloc, YupValue.fromObject(sc_in), ValidateOptions{});
        try expect(const_out.hasField("FIRST_NAME"), "object constantCase");

        let json_s = try obj0.json(alloc);
        let json_out = try json_s.cast(alloc, YupValue.fromString("{\"x\": 7}"), ValidateOptions{});
        try expect(json_out.isObject() && (json_out.getField("x") ?? YupValue.undef()).num_val == 7.0, "object json parse");
    }

    // 8. TupleSchema
    {
        const t_elems: []const SchemaPtr = [try stringSchema(alloc), try number(alloc)];
        let tup_s = try tuple(alloc, t_elems);
        const t_in: []const YupValue = [YupValue.fromString("score"), YupValue.fromString("99")];
        let t_res = tup_s.validateSync(alloc, YupValue.fromArray(t_in), ValidateOptions{});
        try expect(t_res.ok && t_res.value.arr_val[1].num_val == 99.0, "tuple casts and validates");

        const t_short: []const YupValue = [YupValue.fromString("only_one")];
        let t_bad = tup_s.validateSync(alloc, YupValue.fromArray(t_short), ValidateOptions{});
        try expect(!t_bad.ok, "tuple rejects too few items");
        if (e := t_bad.err) {
            try expect(testContainsStr(e.message, "too few items"), "tuple notType message");
        }
    }

    // 9. Reference (ref): confirm password with oneOf([ref("password")]) + context ref
    {
        let pw0 = try stringSchema(alloc);
        let pw_s = try pw0.required(alloc, null);
        const confirm_refs: []const MaybeRef = [MaybeRef.fromRef(createRef("password"))];
        let cf0 = try stringSchema(alloc);
        let confirm_s = try cf0.oneOf(alloc, confirm_refs, "passwords must match");
        const auth_fields: []const ObjectField = [
            ObjectField.fromSchema("password", pw_s),
            ObjectField.fromSchema("confirm", confirm_s),
        ];
        let auth_s = try objectWithShape(alloc, auth_fields);

        const ok_auth: []const YupEntry = [
            YupEntry{ key: "password", value: YupValue.fromString("secret") },
            YupEntry{ key: "confirm", value: YupValue.fromString("secret") },
        ];
        try expect(auth_s.isValidSync(alloc, YupValue.fromObject(ok_auth), ValidateOptions{}), "ref confirm matches");

        const bad_auth: []const YupEntry = [
            YupEntry{ key: "password", value: YupValue.fromString("secret") },
            YupEntry{ key: "confirm", value: YupValue.fromString("other") },
        ];
        try expect(!auth_s.isValidSync(alloc, YupValue.fromObject(bad_auth), ValidateOptions{}), "ref confirm mismatch fails");

        // Context ref $maxLimit
        let cn0 = try number(alloc);
        let ctx_num = try cn0.maxRef(alloc, MaybeRef.fromRef(createRef("$maxLimit")), null);
        const ctx_entries: []const YupEntry = [YupEntry{ key: "maxLimit", value: YupValue.fromInt(50) }];
        let ctx_obj = YupValue.fromObject(ctx_entries);
        try expect(ctx_num.isValidSync(alloc, YupValue.fromInt(40), ValidateOptions{ context: ctx_obj }), "context ref accepts 40 <= 50");
        try expect(!ctx_num.isValidSync(alloc, YupValue.fromInt(60), ValidateOptions{ context: ctx_obj }), "context ref rejects 60 > 50");
    }

    // 10. Condition (when)
    {
        let is_big_s = try boolean(alloc);
        const cond_refs: []const Reference = [createRef("isBig")];
        let cnt0 = try number(alloc);
        let count_s = try cnt0.when(alloc, Condition.fromValue(
            cond_refs,
            YupValue.fromBool(true),
            makeRequiredBranch,
            makeOptionalBranch,
        ));
        const w_fields: []const ObjectField = [
            ObjectField.fromSchema("isBig", is_big_s),
            ObjectField.fromSchema("count", count_s),
        ];
        let w_obj = try objectWithShape(alloc, w_fields);

        const small_v: []const YupEntry = [YupEntry{ key: "isBig", value: YupValue.fromBool(false) }];
        try expect(w_obj.isValidSync(alloc, YupValue.fromObject(small_v), ValidateOptions{}), "when false -> count optional");

        const big_v: []const YupEntry = [YupEntry{ key: "isBig", value: YupValue.fromBool(true) }];
        try expect(!w_obj.isValidSync(alloc, YupValue.fromObject(big_v), ValidateOptions{}), "when true -> count required");
    }

    // 11. LazySchema
    {
        let lz = try lazy(alloc, lazyNumberOrString);
        try expect(lz.isValidSync(alloc, YupValue.fromInt(5), ValidateOptions{}), "lazy positive number");
        try expect(!lz.isValidSync(alloc, YupValue.fromInt(-1), ValidateOptions{}), "lazy negative number fails");
        try expect(lz.isValidSync(alloc, YupValue.fromString("hello"), ValidateOptions{}), "lazy string >= 3");
        try expect(!lz.isValidSync(alloc, YupValue.fromString("hi"), ValidateOptions{}), "lazy string < 3 fails");
    }

    // 12. reach / getIn / validateAtPath & describe
    {
        let ic0 = try stringSchema(alloc);
        let inner_city = try ic0.min(alloc, 2.0, null);
        const addr_fields: []const ObjectField = [ObjectField.fromSchema("city", inner_city)];
        let addr_s = try objectWithShape(alloc, addr_fields);
        const root_fields: []const ObjectField = [ObjectField.fromSchema("address", addr_s)];
        let root_s = try objectWithShape(alloc, root_fields);

        let reached = try reach(alloc, root_s, "address.city", YupValue.undef(), YupValue.undef());
        try expect(reached.kind == .String, "reach finds nested String schema");

        const city_entries: []const YupEntry = [YupEntry{ key: "city", value: YupValue.fromString("NYC") }];
        const doc_entries: []const YupEntry = [YupEntry{ key: "address", value: YupValue.fromObject(city_entries) }];
        let doc = YupValue.fromObject(doc_entries);
        let at_res = validateAtPath(alloc, root_s, "address.city", doc, ValidateOptions{});
        try expect(at_res.ok, "validateAtPath valid");

        let root_desc = try root_s.describe(alloc, null);
        try expect(strEq(root_desc.schema_type, "object") && root_desc.fields.len == 1, "object describe");
    }

    // 13. addMethod / invokeMethod
    {
        try addMethod(.String, "startsWith", customStartsWithMethod);
        let s = try stringSchema(alloc);
        let s_sw = try invokeMethod(alloc, s, "startsWith", YupValue.fromString("^foo"));
        try expect(s_sw.isValidSync(alloc, YupValue.fromString("foobar"), ValidateOptions{}), "addMethod custom rule accepts");
        try expect(!s_sw.isValidSync(alloc, YupValue.fromString("barfoo"), ValidateOptions{}), "addMethod custom rule rejects");
    }

    // 14. setLocale / resetLocale
    {
        setLocale(LocaleOverride{ number_min: "${path} must be >= ${min}!" });
        let nl0 = try number(alloc);
        let n_loc = try nl0.min(alloc, 10.0, null);
        let loc_res = n_loc.validateSync(alloc, YupValue.fromInt(5), ValidateOptions{ path: "score" });
        try expect(!loc_res.ok, "setLocale validation fails");
        if (e := loc_res.err) {
            try expect(strEq(e.message, "score must be >= 10!"), "setLocale custom interpolated message");
        }
        resetLocale();
    }

    std.debug.print("ALL YUP TESTS PASSED!\n", .{});
}

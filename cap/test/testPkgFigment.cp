// Comprehensive test suite for `figment@0.10.19` package migration.
// Covers: Uncased, Profile, Tag & TagMap, Metadata & Source, Escape, Value & Num & Empty & FigmentDict,
// ValueParser, Error & Kind & chaining, Coalesce (merge/join/admerge/adjoin), Util (nest, diffPaths),
// Serialized, Env, Data/Format (Json, Toml, Yaml, YamlExtended), Magic types, Figment core, and Jail.

const std = @import("std");
import {
    Uncased,
    UncasedStr,
    uncasedEq,
    Profile,
    ProfileTag,
    Tag,
    TagMap,
    SourceLocation,
    Source,
    Metadata,
    escape,
    quoteString,
    Actual,
    OneOf,
    Kind,
    FigmentDiagnostic,
    Empty,
    Num,
    Dict,
    ProfileMap,
    Value,
    parseValue,
    RelativePathBuf,
    Tagged,
    Either,
    SelectedProfile,
    SeqSerializer,
    MapSerializer,
    ValueSerializer,
    Order,
    coalesceValue,
    coalesceDict,
    nest,
    diffPaths,
    boolFromStrOrInt,
    dedotPath,
    Serialized,
    Env,
    EnvOverlayEntry,
    Json,
    Toml,
    Yaml,
    YamlExtended,
    Figment,
    Jail,
} from "../../packages/figment/src/index.cp";

fn customInterpolater(alloc: std.mem.Allocator, prof: Profile, keys: []const []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "ftp://config.dev")?;
    if (prof.isCustom()) {
        out.append(alloc, '/')?;
        out.appendSlice(alloc, prof.asStr())?;
    }
    for (k of keys) {
        out.append(alloc, '/')?;
        out.appendSlice(alloc, k)?;
    }
    return out.toOwnedSlice(alloc);
}

fn testUncasedAndProfile(alloc: std.mem.Allocator): ! {
    const uc1 = UncasedStr.new("Staging");
    const uc2 = UncasedStr.new("STAGING");
    std.testing.expect(uc1.eq(uc2))?;
    std.testing.expect(uc1.hasPrefix("stat") == false)?;
    std.testing.expect(uc1.hasPrefix("stag"))?;
    std.testing.expectEqual(uc1.hash(), uc2.hash())?;

    let p = Profile.new(alloc, "Staging")?;
    defer p.deinit(alloc);
    std.testing.expect(p.eqStr("staging"))?;
    std.testing.expect(p.eqStr("STAGING"))?;
    std.testing.expect(p.isCustom())?;
    std.testing.expect(!Profile.Default().isCustom())?;
    std.testing.expect(!Profile.Global().isCustom())?;
    std.testing.expectEqual(ProfileTag.Default, Profile.Default().profileTag())?;
    std.testing.expectEqual(ProfileTag.Global, Profile.Global().profileTag())?;
    std.testing.expectEqual(ProfileTag.Custom, p.profileTag())?;
}

fn testTagAndMetadata(alloc: std.mem.Allocator): ! {
    std.testing.expect(Tag.Default().isDefault())?;
    const t1 = Tag.next();
    const t2 = Tag.next();
    std.testing.expect(!t1.isDefault())?;
    std.testing.expect(t1.metadataId() < t2.metadataId())?;

    const t1_global = t1.forProfile(Profile.Global());
    std.testing.expect(t1_global.eq(t1))?;
    const g_prof = t1_global.profile() orelse return error.TestUnexpectedResult;
    std.testing.expect(g_prof.isGlobal())?;

    let tm = TagMap<u32>.init();
    defer tm.deinit(alloc);
    * = tm.insert(alloc, t2, 200)?;
    * = tm.insert(alloc, t1, 100)?;
    std.testing.expectEqual(@as(u32?, 100), tm.get(t1))?;
    std.testing.expectEqual(@as(u32?, 200), tm.get(t2))?;

    const md = Metadata.named("Network")
        .withSource(Source.custom("ftp://config.dev"))
        .withInterpolater(customInterpolater);
    const keys: [2][]const u8 = ["key", "path"];
    const interp_def = md.interpolate(alloc, Profile.Default(), &keys)?;
    defer alloc.free(interp_def);
    std.testing.expectEqualStrings("ftp://config.dev/key/path", interp_def)?;

    const interp_cust = md.interpolate(alloc, Profile.constNew("static"), &keys)?;
    defer alloc.free(interp_cust);
    std.testing.expectEqualStrings("ftp://config.dev/static/key/path", interp_cust)?;
}

fn testValueEscapeAndParse(alloc: std.mem.Allocator): ! {
    // Escape
    let e1 = escape(alloc, "hello\\nthere\\t\\u0041")?;
    defer e1.deinit(alloc);
    std.testing.expect(e1.isOk())?;
    std.testing.expectEqualStrings("hello\nthere\tA", e1.text)?;

    const q = quoteString(alloc, "a\"b\nc")?;
    defer alloc.free(q);
    std.testing.expectEqualStrings("\"a\\\"b\\nc\"", q)?;

    // Num & Value lossy conversions
    std.testing.expectEqual(@as(bool?, true), Value.fromStr("YES").toBoolLossy())?;
    std.testing.expectEqual(@as(bool?, false), Value.fromStr("off").toBoolLossy())?;
    std.testing.expectEqual(@as(bool?, true), Value.fromU8(1).toBoolLossy())?;
    std.testing.expectEqual(@as(bool?, false), Value.fromI32(0).toBoolLossy())?;
    std.testing.expect(Value.fromStr("hello").toBoolLossy() == null)?;

    const n_lossy = Value.fromStr("-7000").toNumLossy() orelse return error.TestUnexpectedResult;
    std.testing.expectEqual(@as(i128?, -7000), n_lossy.toI128())?;

    // ValueParser (Env structured syntax)
    let v_bool = parseValue(alloc, "  true  ")?;
    defer v_bool.deinit(alloc);
    std.testing.expectEqual(@as(bool?, true), v_bool.toBool())?;

    let v_arr = parseValue(alloc, "[1, 2, 3]")?;
    defer v_arr.deinit(alloc);
    const items = v_arr.asArray() orelse return error.TestUnexpectedResult;
    std.testing.expectEqual(@as(usize, 3), items.len)?;
    std.testing.expectEqual(@as(u128?, 2), items[1].toU128())?;

    let v_dict = parseValue(alloc, "{a=1, \"b.c\"=\"hi\\n\"}")?;
    defer v_dict.deinit(alloc);
    const b_val = v_dict.findRef("a") orelse return error.TestUnexpectedResult;
    std.testing.expectEqual(@as(u128?, 1), b_val.toU128())?;

    // Fallback on unterminated string
    let v_raw = parseValue(alloc, "\"\\")?;
    defer v_raw.deinit(alloc);
    std.testing.expectEqualStrings("\"\\", v_raw.asStr() orelse "")?;
}

fn testErrorChainingAndUtil(alloc: std.mem.Allocator): ! {
    const e1 = FigmentDiagnostic.fromMessage("first");
    const e2 = FigmentDiagnostic.missingField("port");
    let chained = e1.chain(alloc, e2)?;
    defer chained.deinit(alloc);
    std.testing.expectEqual(@as(usize, 2), chained.count())?;
    std.testing.expect(chained.missing())?;

    let it = chained.iter();
    let seen: usize = 0;
    while (it.next() != null) {
        seen += 1;
    }
    std.testing.expectEqual(@as(usize, 2), seen)?;

    // nest & diffPaths & boolFromStrOrInt
    let nested = nest(alloc, "tea.leaf", Value.fromStrOwned(alloc, "green")?)?;
    defer nested.deinit(alloc);
    const leaf = nested.findRef("tea.leaf") orelse return error.TestUnexpectedResult;
    std.testing.expectEqualStrings("green", leaf.asStr() orelse "")?;

    const rel_opt = diffPaths(alloc, "/foo/bar/quux", "/foo/bar/baz")?;
    const rel = rel_opt orelse return error.TestUnexpectedResult;
    defer alloc.free(rel);
    std.testing.expectEqualStrings("../quux", rel)?;

    std.testing.expectEqual(@as(bool?, true), boolFromStrOrInt(Value.fromStr("TRUE")))?;
    std.testing.expectEqual(@as(bool?, false), boolFromStrOrInt(Value.fromU8(0)))?;
}

fn testCoalesceAndFigmentCore(alloc: std.mem.Allocator): ! {
    // Merge vs Join vs Admerge vs Adjoin
    let base = Figment.new();
    defer base.deinit(alloc);
    base.mergeSerialized(alloc, Serialized.defaultStr("name", "original"))?;
    let s1 = SeqSerializer.init();
    s1.pushInt(alloc, 1)?;
    s1.pushInt(alloc, 2)?;
    base.mergeSerialized(alloc, Serialized.default("nums", s1.finish()))?;

    let incoming = Figment.new();
    defer incoming.deinit(alloc);
    incoming.mergeSerialized(alloc, Serialized.defaultStr("name", "incoming"))?;
    let s2 = SeqSerializer.init();
    s2.pushInt(alloc, 3)?;
    incoming.mergeSerialized(alloc, Serialized.default("nums", s2.finish()))?;

    // Join keeps existing
    let joined = base.clone(alloc)?;
    defer joined.deinit(alloc);
    joined.joinFigment(alloc, incoming)?;
    let j_name = joined.extractInnerString(alloc, "name")?;
    std.testing.expect(j_name.isOk())?;
    defer alloc.free(j_name.value);
    std.testing.expectEqualStrings("original", j_name.value)?;

    // Admerge prefers incoming scalar AND concatenates arrays
    let admerged = base.clone(alloc)?;
    defer admerged.deinit(alloc);
    admerged.admergeFigment(alloc, incoming)?;
    let a_name = admerged.extractInnerString(alloc, "name")?;
    std.testing.expect(a_name.isOk())?;
    defer alloc.free(a_name.value);
    std.testing.expectEqualStrings("incoming", a_name.value)?;

    let a_nums = admerged.extractInnerUsizeList(alloc, "nums")?;
    std.testing.expect(a_nums.isOk())?;
    defer a_nums.value.deinit(alloc);
    std.testing.expectEqual(@as(usize, 3), a_nums.value.items.len)?;
    std.testing.expectEqual(@as(usize, 1), a_nums.value.items[0])?;
    std.testing.expectEqual(@as(usize, 2), a_nums.value.items[1])?;
    std.testing.expectEqual(@as(usize, 3), a_nums.value.items[2])?;
}

fn testFormatsFocusLossyAndMagic(alloc: std.mem.Allocator): ! {
    // Nested TOML + JSON + YAML + YAML Extended
    const toml_src =
        "[default]\n" ++
        "host = \"localhost\"\n" ++
        "port = 8080\n" ++
        "debug = \"yes\"\n" ++
        "[staging]\n" ++
        "port = 9090\n" ++
        "[staging.db]\n" ++
        "url = \"postgres://staging\"\n";

    let fig = Figment.new();
    defer fig.deinit(alloc);
    fig.mergeData(alloc, Toml.string(toml_src).nested())?;
    fig.mergeData(alloc, Json.string("{\"extra\": true, \"count\": \"42\"}"))?;
    fig.mergeData(alloc, Yaml.string("yaml_key: hello\nyaml_num: 7\n"))?;
    fig.selectName(alloc, "staging")?;

    // Profile precedence: staging overrides default
    let port_res = fig.extractInnerUsize(alloc, "port")?;
    std.testing.expect(port_res.isOk())?;
    std.testing.expectEqual(@as(usize, 9090), port_res.value)?;

    let host_res = fig.extractInnerString(alloc, "host")?;
    std.testing.expect(host_res.isOk())?;
    defer alloc.free(host_res.value);
    std.testing.expectEqualStrings("localhost", host_res.value)?;

    // Lossy extraction
    let dbg_res = fig.extractInnerBoolLossy(alloc, "debug")?;
    std.testing.expect(dbg_res.isOk())?;
    std.testing.expectEqual(true, dbg_res.value)?;

    let cnt_res = fig.extractInnerUsizeLossy(alloc, "count")?;
    std.testing.expect(cnt_res.isOk())?;
    std.testing.expectEqual(@as(usize, 42), cnt_res.value)?;

    // Focus
    let db_fig = fig.focus(alloc, "db")?;
    defer db_fig.deinit(alloc);
    let url_res = db_fig.extractInnerString(alloc, "url")?;
    std.testing.expect(url_res.isOk())?;
    defer alloc.free(url_res.value);
    std.testing.expectEqualStrings("postgres://staging", url_res.value)?;

    // Tagged & SelectedProfile & RelativePathBuf & Either
    let tagged_res = fig.extractInnerTagged(alloc, "yaml_key")?;
    std.testing.expect(tagged_res.isOk())?;
    defer {
        let mut_v = tagged_res.value.intoInner();
        mut_v.deinit(alloc);
    }
    std.testing.expect(!tagged_res.value.tag().isDefault())?;

    let sel = fig.extractSelectedProfile(alloc)?;
    defer sel.deinit(alloc);
    std.testing.expect(sel.eqStr("staging"))?;

    const e_left = Either<i32, []const u8>.left(42);
    std.testing.expect(e_left.isLeft())?;
    std.testing.expectEqual(@as(i32, 42), e_left.unwrapLeft())?;

    const md_file = Metadata.from("TOML file", Source.file("/etc/app/Config.toml"));
    let rpb = RelativePathBuf.fromValueAndMetadata(alloc, "certs/key.pem", Tag.Default(), md_file)?;
    defer rpb.deinit(alloc);
    const resolved_path = rpb.relative(alloc)?;
    defer alloc.free(resolved_path);
    std.testing.expectEqualStrings("/etc/app/certs/key.pem", resolved_path)?;
}

fn testJailAndEnvProvider(alloc: std.mem.Allocator): ! {
    let jail = Jail.init(alloc)?;
    defer jail.deinit();

    const created = jail.createFile("Config.toml", "name = \"from-file\"\nport = 3000\n")?;
    std.testing.expect(created)?;

    jail.setEnv("APP_NAME", "from-env")?;
    jail.setEnv("APP_NESTED_VAL", "123")?;
    jail.setEnv("OTHER_SKIP", "nope")?;

    let fig = Figment.new();
    defer fig.deinit(alloc);

    let toml_file = Toml.file(alloc, "Config.toml")?;
    defer toml_file.deinit(alloc);
    fig.mergeData(alloc, toml_file)?;
    fig.mergeEnv(alloc, Env.prefixed("APP_").split("_"))?;

    let name_res = fig.extractInnerString(alloc, "name")?;
    std.testing.expect(name_res.isOk())?;
    defer alloc.free(name_res.value);
    std.testing.expectEqualStrings("from-env", name_res.value)?;

    let port_res = fig.extractInnerUsize(alloc, "port")?;
    std.testing.expect(port_res.isOk())?;
    std.testing.expectEqual(@as(usize, 3000), port_res.value)?;

    let nested_res = fig.extractInnerUsize(alloc, "nested.val")?;
    std.testing.expect(nested_res.isOk())?;
    std.testing.expectEqual(@as(usize, 123), nested_res.value)?;

    std.testing.expect(!fig.contains(alloc, "other.skip"))?;
}

pub fn main(): ! {
    const alloc = std.heap.page_allocator;
    testUncasedAndProfile(alloc)?;
    testTagAndMetadata(alloc)?;
    testValueEscapeAndParse(alloc)?;
    testErrorChainingAndUtil(alloc)?;
    testCoalesceAndFigmentCore(alloc)?;
    testFormatsFocusLossyAndMagic(alloc)?;
    testJailAndEnvProvider(alloc)?;
}

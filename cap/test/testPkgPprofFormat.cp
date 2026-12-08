const std = @import("std");
import {
    StringTable,
    ValueType,
    Label,
    Sample,
    Mapping,
    Line,
    Location,
    PprofFunction,
    Profile,
    AnyValue,
    KeyValue,
    KeyValueAndUnit,
    InstrumentationScope,
    Resource,
    OtelValueType,
    OtelLink,
    OtelLine,
    OtelFunction,
    OtelMapping,
    OtelLocation,
    OtelStack,
    OtelSample,
    ProfilesDictionary,
    OtelProfile,
    ScopeProfiles,
    ResourceProfiles,
    ProfilesData,
    ExportProfilesPartialSuccess,
    ExportProfilesServiceResponse,
    encodeVarintI64,
    decodeVarintI64,
    encodeDouble,
    decodeDouble,
} from "../../packages/pprof-format/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Negative signed varint & IEEE-754 double round-trip
    let vbuf: [16]u8 = undefined;
    const vend = encodeVarintI64(&vbuf, 0, -42);
    try std.testing.expectEqual(@as(usize, 10), vend);
    try std.testing.expectEqual(@as(i64, -42), try decodeVarintI64(&vbuf, 0, vend));

    let dbuf: [8]u8 = undefined;
    const dend = encodeDouble(&dbuf, 0, 3.141592653589793);
    try std.testing.expectEqual(@as(usize, 8), dend);
    try std.testing.expectEqual(@as(f64, 3.141592653589793), try decodeDouble(&dbuf, 0, 8));

    // 2. StringTable deduplication (index 0 is always "")
    let st = try StringTable.init(alloc);
    defer st.deinit();
    try std.testing.expectEqual(@as(i64, 0), try st.dedup(""));
    const i_cpu = try st.dedup("cpu");
    const i_ns = try st.dedup("nanoseconds");
    try std.testing.expectEqual(@as(i64, 1), i_cpu);
    try std.testing.expectEqual(@as(i64, 2), i_ns);
    try std.testing.expectEqual(@as(i64, 1), try st.dedup("cpu"));
    try std.testing.expectEqualStrings("nanoseconds", st.get(2).?);

    // 3. Full Google pprof Profile encode -> decode round-trip
    let prof = try Profile.init(alloc);
    defer prof.deinit();

    const s_samples = try prof.string_table.dedup("samples");
    const s_count = try prof.string_table.dedup("count");
    const s_cpu = try prof.string_table.dedup("cpu");
    const s_ns = try prof.string_table.dedup("nanoseconds");
    const s_fn = try prof.string_table.dedup("handleRequest");
    const s_file = try prof.string_table.dedup("server.cp");
    const s_bin = try prof.string_table.dedup("/usr/bin/app");
    const s_lbl_k = try prof.string_table.dedup("endpoint");
    const s_lbl_v = try prof.string_table.dedup("/api/v1");
    const s_comment = try prof.string_table.dedup("captured-by-cp");

    try prof.sample_type.append(alloc, ValueType.init(s_samples, s_count));
    try prof.sample_type.append(alloc, ValueType.init(s_cpu, s_ns));
    prof.period_type = ValueType.init(s_cpu, s_ns);
    prof.period = 10000000;
    prof.time_nanos = 1700000000000000000;
    prof.duration_nanos = 5000000000;
    prof.default_sample_type = 1;
    try prof.comment.append(alloc, s_comment);

    try prof.mapping.append(alloc, Mapping {
        id: 1,
        memory_start: 0x400000,
        memory_limit: 0x800000,
        file_offset: 0,
        filename: s_bin,
        has_functions: true,
        has_filenames: true,
        has_line_numbers: true,
    });

    try prof.function.append(alloc, PprofFunction {
        id: 1,
        name: s_fn,
        system_name: s_fn,
        filename: s_file,
        start_line: 10,
    });

    let loc = Location.init(1, 1, 0x401234);
    try loc.line.append(alloc, Line.init(1, 42, 8));
    try prof.location.append(alloc, loc);

    let smp = Sample.init();
    try smp.location_id.append(alloc, 1);
    try smp.value.append(alloc, 5);
    try smp.value.append(alloc, 50000000);
    try smp.label.append(alloc, Label.strLabel(s_lbl_k, s_lbl_v));
    try prof.sample.append(alloc, smp);

    const wire = try prof.encode(alloc);
    defer alloc.free(wire);
    try std.testing.expect(wire.len > 30);

    let decoded = try Profile.decode(alloc, wire);
    defer decoded.deinit();

    try std.testing.expectEqual(@as(usize, 2), decoded.sample_type.items.len);
    try std.testing.expectEqual(@as(i64, 1700000000000000000), decoded.time_nanos);
    try std.testing.expectEqual(@as(i64, 5000000000), decoded.duration_nanos);
    try std.testing.expectEqual(@as(i64, 10000000), decoded.period);
    try std.testing.expectEqual(@as(usize, 1), decoded.sample.items.len);
    try std.testing.expectEqual(@as(i64, 50000000), decoded.sample.items[0].value.items[1]);
    try std.testing.expectEqual(@as(usize, 1), decoded.location.items.len);
    try std.testing.expectEqual(@as(i64, 42), decoded.location.items[0].line.items[0].line);
    try std.testing.expectEqualStrings("handleRequest", decoded.string_table.get(decoded.function.items[0].name).?);
    try std.testing.expectEqualStrings("/api/v1", decoded.string_table.get(decoded.sample.items[0].label.items[0].str).?);
    try std.testing.expectEqualStrings("captured-by-cp", decoded.string_table.get(decoded.comment.items[0]).?);

    // 4. OpenTelemetry ProfilesData (OTLP) encode -> decode round-trip
    let pd = ProfilesData.init(alloc);
    defer pd.deinit();

    let dict = try ProfilesDictionary.init(alloc);
    const o_cpu = try dict.string_table.dedup("cpu");
    const o_ns = try dict.string_table.dedup("ns");
    const o_fn = try dict.string_table.dedup("workerLoop");
    const o_env = try dict.string_table.dedup("env");
    try dict.function_table.append(alloc, OtelFunction { name_strindex: o_fn, start_line: 99 });
    try dict.link_table.append(alloc, try OtelLink.init(alloc, "0123456789abcdef", "01234567"));
    try dict.attribute_table.append(alloc, KeyValueAndUnit {
        key_strindex: o_env,
        value: AnyValue.fromString(try alloc.dupe(u8, "prod")),
    });
    let o_stack = OtelStack.init();
    try o_stack.location_indices.append(alloc, 0);
    try dict.stack_table.append(alloc, o_stack);
    pd.dictionary = dict;

    let rp = try ResourceProfiles.init(alloc);
    let res_obj = Resource.init();
    try res_obj.attributes.append(alloc, try KeyValue.init(alloc, "service.name", AnyValue.fromString(try alloc.dupe(u8, "cp-agent"))));
    rp.resource = res_obj;

    let sp = try ScopeProfiles.init(alloc);
    sp.scope = try InstrumentationScope.init(alloc, "cp.profiler", "1.0.0");

    let op = try OtelProfile.init(alloc);
    op.sample_type = OtelValueType { type_strindex: o_cpu, unit_strindex: o_ns, aggregation_temporality: 1 };
    op.time_unix_nano = 1700000000123456789;
    op.duration_nano = 1000000000;
    let osmp = OtelSample.init();
    osmp.stack_index = 0;
    try osmp.values.append(alloc, 12345);
    try osmp.timestamps_unix_nano.append(alloc, 1700000000123456789);
    try op.samples.append(alloc, osmp);
    try sp.profiles.append(alloc, op);
    try rp.scope_profiles.append(alloc, sp);
    try pd.resource_profiles.append(alloc, rp);

    const otel_wire = try pd.encode(alloc);
    defer alloc.free(otel_wire);

    let pd_dec = try ProfilesData.decode(alloc, otel_wire);
    defer pd_dec.deinit();
    try std.testing.expectEqual(@as(usize, 1), pd_dec.resource_profiles.items.len);
    const dec_res = pd_dec.resource_profiles.items[0].resource.?;
    try std.testing.expectEqualStrings("service.name", dec_res.attributes.items[0].key);
    try std.testing.expectEqualStrings("cp-agent", dec_res.attributes.items[0].value.string_value);
    const dec_op = pd_dec.resource_profiles.items[0].scope_profiles.items[0].profiles.items[0];
    try std.testing.expectEqual(@as(u64, 1700000000123456789), dec_op.time_unix_nano);
    try std.testing.expectEqual(@as(i64, 12345), dec_op.samples.items[0].values.items[0]);
    try std.testing.expectEqualStrings("workerLoop", pd_dec.dictionary.?.string_table.get(pd_dec.dictionary.?.function_table.items[0].name_strindex).?);

    // 5. ExportProfilesServiceResponse round-trip
    let resp = ExportProfilesServiceResponse.init();
    defer resp.deinit(alloc);
    resp.partial_success = try ExportProfilesPartialSuccess.init(alloc, 2, "dropped 2 profiles");
    const resp_wire = try resp.encode(alloc);
    defer alloc.free(resp_wire);
    let resp_dec = try ExportProfilesServiceResponse.decode(alloc, resp_wire);
    defer resp_dec.deinit(alloc);
    try std.testing.expectEqual(@as(i64, 2), resp_dec.partial_success.?.rejected_profiles);
    try std.testing.expectEqualStrings("dropped 2 profiles", resp_dec.partial_success.?.error_message);
}

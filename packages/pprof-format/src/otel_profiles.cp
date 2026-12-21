// OpenTelemetry Profiles container & OTLP export messages (dist/esm/otel.js part 2)
const std = @import("std");
import {
    K_TYPE_VARINT,
    K_TYPE_FIXED64,
    K_TYPE_LENGTH_DELIM,
    EncodeContext,
    FieldReader,
    measureTag,
    varintLengthU64,
    decodeVarintU64,
    decodeVarintI64,
    decodeFixed64,
    decodePackedI64,
    measureU64Field,
    encodeU64Field,
    measureI64Field,
    encodeI64Field,
    measureFixed64Field,
    encodeFixed64Field,
    measureBytesField,
    encodeBytesField,
    measureStringField,
    encodeStringField,
    measurePackedI64Field,
    encodePackedI64Field,
    measureSubmessage,
    encodeSubmessageHeader,
    verifyEncodedLength,
} from "./protobuf.cp";
import { StringTable } from "./string_table.cp";
import {
    KeyValueAndUnit,
    InstrumentationScope,
    Resource,
    OtelValueType,
    OtelLink,
    OtelFunction,
    OtelMapping,
    OtelLocation,
    OtelStack,
    OtelSample,
} from "./otel_common.cp";

pub const OTEL_STRING_TABLE_FIELD: u32 = 5;

/// OpenTelemetry `ProfilesDictionary` (fields 1..7).
pub struct ProfilesDictionary {
    pub alloc: std.mem.Allocator,
    pub mapping_table: std.ArrayListUnmanaged(OtelMapping),
    pub location_table: std.ArrayListUnmanaged(OtelLocation),
    pub function_table: std.ArrayListUnmanaged(OtelFunction),
    pub link_table: std.ArrayListUnmanaged(OtelLink),
    pub string_table: StringTable,
    pub attribute_table: std.ArrayListUnmanaged(KeyValueAndUnit),
    pub stack_table: std.ArrayListUnmanaged(OtelStack),

    pub static fn init(alloc: std.mem.Allocator): !ProfilesDictionary {
        return ProfilesDictionary {
            alloc: alloc,
            mapping_table: std.ArrayListUnmanaged(OtelMapping).empty,
            location_table: std.ArrayListUnmanaged(OtelLocation).empty,
            function_table: std.ArrayListUnmanaged(OtelFunction).empty,
            link_table: std.ArrayListUnmanaged(OtelLink).empty,
            string_table: try StringTable.init(alloc),
            attribute_table: std.ArrayListUnmanaged(KeyValueAndUnit).empty,
            stack_table: std.ArrayListUnmanaged(OtelStack).empty,
        };
    }

    pub static fn initEmpty(alloc: std.mem.Allocator): ProfilesDictionary {
        return ProfilesDictionary {
            alloc: alloc,
            mapping_table: std.ArrayListUnmanaged(OtelMapping).empty,
            location_table: std.ArrayListUnmanaged(OtelLocation).empty,
            function_table: std.ArrayListUnmanaged(OtelFunction).empty,
            link_table: std.ArrayListUnmanaged(OtelLink).empty,
            string_table: StringTable.initEmpty(alloc),
            attribute_table: std.ArrayListUnmanaged(KeyValueAndUnit).empty,
            stack_table: std.ArrayListUnmanaged(OtelStack).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.mapping_table.items.len) _.mapping_table.items[i].deinit(_.alloc);
        _.mapping_table.deinit(_.alloc);
        for (i of 0.._.location_table.items.len) _.location_table.items[i].deinit(_.alloc);
        _.location_table.deinit(_.alloc);
        _.function_table.deinit(_.alloc);
        for (i of 0.._.link_table.items.len) _.link_table.items[i].deinit(_.alloc);
        _.link_table.deinit(_.alloc);
        _.string_table.deinit();
        for (i of 0.._.attribute_table.items.len) _.attribute_table.items[i].deinit(_.alloc);
        _.attribute_table.deinit(_.alloc);
        for (i of 0.._.stack_table.items.len) _.stack_table.items[i].deinit(_.alloc);
        _.stack_table.deinit(_.alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total: usize = 0;
        for (i of 0.._.mapping_table.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.mapping_table.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(1) + varintLengthU64(@intCast(sub)) + sub;
        }
        for (i of 0.._.location_table.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.location_table.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(2) + varintLengthU64(@intCast(sub)) + sub;
        }
        for (f of _.function_table.items) total += try measureSubmessage(3, f.measure(), ctx);
        for (lnk of _.link_table.items) total += try measureSubmessage(4, lnk.measure(), ctx);
        total += _.string_table.measure(OTEL_STRING_TABLE_FIELD);
        for (i of 0.._.attribute_table.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.attribute_table.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(6) + varintLengthU64(@intCast(sub)) + sub;
        }
        for (i of 0.._.stack_table.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.stack_table.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(7) + varintLengthU64(@intCast(sub)) + sub;
        }
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = offset;
        for (i of 0.._.mapping_table.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 1, ctx);
            pos = try _.mapping_table.items[i].encodeToBuffer(buf, pos, ctx);
        }
        for (i of 0.._.location_table.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 2, ctx);
            pos = try _.location_table.items[i].encodeToBuffer(buf, pos, ctx);
        }
        for (f of _.function_table.items) {
            pos = try encodeSubmessageHeader(buf, pos, 3, ctx);
            pos = f.encodeToBuffer(buf, pos);
        }
        for (lnk of _.link_table.items) {
            pos = try encodeSubmessageHeader(buf, pos, 4, ctx);
            pos = lnk.encodeToBuffer(buf, pos);
        }
        pos = _.string_table.encodeToBuffer(buf, pos, OTEL_STRING_TABLE_FIELD);
        for (i of 0.._.attribute_table.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 6, ctx);
            pos = try _.attribute_table.items[i].encodeToBuffer(buf, pos, ctx);
        }
        for (i of 0.._.stack_table.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 7, ctx);
            pos = try _.stack_table.items[i].encodeToBuffer(buf, pos, ctx);
        }
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !ProfilesDictionary {
        let dict = ProfilesDictionary.initEmpty(alloc);
        errdefer dict.deinit();
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_LENGTH_DELIM) continue;
            if (span.field == 1) try dict.mapping_table.append(alloc, try OtelMapping.decode(alloc, buf, span.start, span.end))
            else if (span.field == 2) try dict.location_table.append(alloc, try OtelLocation.decode(alloc, buf, span.start, span.end))
            else if (span.field == 3) try dict.function_table.append(alloc, try OtelFunction.decode(buf, span.start, span.end))
            else if (span.field == 4) try dict.link_table.append(alloc, try OtelLink.decode(alloc, buf, span.start, span.end))
            else if (span.field == 5) try dict.string_table.appendRaw(buf[span.start..span.end])
            else if (span.field == 6) try dict.attribute_table.append(alloc, try KeyValueAndUnit.decode(alloc, buf, span.start, span.end))
            else if (span.field == 7) try dict.stack_table.append(alloc, try OtelStack.decode(alloc, buf, span.start, span.end));
        }
        return dict;
    }
}

/// OpenTelemetry `Profile` (fields 1..11).
pub struct OtelProfile {
    pub sample_type: OtelValueType?,
    pub samples: std.ArrayListUnmanaged(OtelSample),
    pub time_unix_nano: u64,
    pub duration_nano: u64,
    pub period_type: OtelValueType?,
    pub period: i64,
    pub profile_id: []const u8,
    pub dropped_attributes_count: u64,
    pub original_payload_format: []const u8,
    pub original_payload: []const u8,
    pub attribute_indices: std.ArrayListUnmanaged(i64),

    pub static fn init(alloc: std.mem.Allocator): !OtelProfile {
        return OtelProfile {
            sample_type: null,
            samples: std.ArrayListUnmanaged(OtelSample).empty,
            time_unix_nano: 0,
            duration_nano: 0,
            period_type: null,
            period: 0,
            profile_id: try unsafe { alloc.dupe(u8, "") },
            dropped_attributes_count: 0,
            original_payload_format: try unsafe { alloc.dupe(u8, "") },
            original_payload: try unsafe { alloc.dupe(u8, "") },
            attribute_indices: std.ArrayListUnmanaged(i64).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.samples.items.len) _.samples.items[i].deinit(alloc);
        _.samples.deinit(alloc);
        unsafe { alloc.free(_.profile_id); }
        unsafe { alloc.free(_.original_payload_format); }
        unsafe { alloc.free(_.original_payload); }
        _.attribute_indices.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total: usize = 0;
        if (st := _.sample_type) total += try measureSubmessage(1, st.measure(), ctx);
        for (i of 0.._.samples.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.samples.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(2) + varintLengthU64(@intCast(sub)) + sub;
        }
        total += measureFixed64Field(3, _.time_unix_nano, false);
        total += measureU64Field(4, _.duration_nano, false);
        if (pt := _.period_type) total += try measureSubmessage(5, pt.measure(), ctx);
        total += measureI64Field(6, _.period, false);
        total += measureBytesField(7, _.profile_id, false);
        total += measureU64Field(8, _.dropped_attributes_count, false);
        total += measureStringField(9, _.original_payload_format, false);
        total += measureBytesField(10, _.original_payload, false);
        total += try measurePackedI64Field(11, _.attribute_indices.items, ctx);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = offset;
        if (st := _.sample_type) {
            pos = try encodeSubmessageHeader(buf, pos, 1, ctx);
            pos = st.encodeToBuffer(buf, pos);
        }
        for (i of 0.._.samples.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 2, ctx);
            pos = try _.samples.items[i].encodeToBuffer(buf, pos, ctx);
        }
        pos = encodeFixed64Field(buf, pos, 3, _.time_unix_nano, false);
        pos = encodeU64Field(buf, pos, 4, _.duration_nano, false);
        if (pt := _.period_type) {
            pos = try encodeSubmessageHeader(buf, pos, 5, ctx);
            pos = pt.encodeToBuffer(buf, pos);
        }
        pos = encodeI64Field(buf, pos, 6, _.period, false);
        pos = encodeBytesField(buf, pos, 7, _.profile_id, false);
        pos = encodeU64Field(buf, pos, 8, _.dropped_attributes_count, false);
        pos = encodeStringField(buf, pos, 9, _.original_payload_format, false);
        pos = encodeBytesField(buf, pos, 10, _.original_payload, false);
        pos = try encodePackedI64Field(buf, pos, 11, _.attribute_indices.items, ctx);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !OtelProfile {
        let p = try OtelProfile.init(alloc);
        errdefer p.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                p.sample_type = try OtelValueType.decode(buf, span.start, span.end);
            } else if (span.field == 2 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try p.samples.append(alloc, try OtelSample.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 3 && span.wire_type == K_TYPE_FIXED64) {
                p.time_unix_nano = try decodeFixed64(buf, span.start, span.end);
            } else if (span.field == 4 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                p.duration_nano = dv.value;
            } else if (span.field == 5 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                p.period_type = try OtelValueType.decode(buf, span.start, span.end);
            } else if (span.field == 6 && span.wire_type == K_TYPE_VARINT) {
                p.period = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 7 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(p.profile_id); }
                p.profile_id = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 8 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                p.dropped_attributes_count = dv.value;
            } else if (span.field == 9 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(p.original_payload_format); }
                p.original_payload_format = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 10 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(p.original_payload); }
                p.original_payload = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 11) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &p.attribute_indices);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try p.attribute_indices.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            }
        }
        return p;
    }
}

/// OpenTelemetry `ScopeProfiles` (fields 1..3).
pub struct ScopeProfiles {
    pub scope: InstrumentationScope?,
    pub profiles: std.ArrayListUnmanaged(OtelProfile),
    pub schema_url: []const u8,

    pub static fn init(alloc: std.mem.Allocator): !ScopeProfiles {
        return ScopeProfiles {
            scope: null,
            profiles: std.ArrayListUnmanaged(OtelProfile).empty,
            schema_url: try unsafe { alloc.dupe(u8, "") },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.scope != null) _.scope.?.deinit(alloc);
        for (i of 0.._.profiles.items.len) _.profiles.items[i].deinit(alloc);
        _.profiles.deinit(alloc);
        unsafe { alloc.free(_.schema_url); }
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total: usize = 0;
        if (sc := _.scope) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try sc.measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(1) + varintLengthU64(@intCast(sub)) + sub;
        }
        for (i of 0.._.profiles.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.profiles.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(2) + varintLengthU64(@intCast(sub)) + sub;
        }
        total += measureStringField(3, _.schema_url, false);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = offset;
        if (sc := _.scope) {
            pos = try encodeSubmessageHeader(buf, pos, 1, ctx);
            pos = try sc.encodeToBuffer(buf, pos, ctx);
        }
        for (i of 0.._.profiles.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 2, ctx);
            pos = try _.profiles.items[i].encodeToBuffer(buf, pos, ctx);
        }
        pos = encodeStringField(buf, pos, 3, _.schema_url, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !ScopeProfiles {
        let sp = try ScopeProfiles.init(alloc);
        errdefer sp.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_LENGTH_DELIM) continue;
            if (span.field == 1) {
                if (sp.scope != null) sp.scope.?.deinit(alloc);
                sp.scope = try InstrumentationScope.decode(alloc, buf, span.start, span.end);
            } else if (span.field == 2) {
                try sp.profiles.append(alloc, try OtelProfile.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 3) {
                unsafe { alloc.free(sp.schema_url); }
                sp.schema_url = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            }
        }
        return sp;
    }
}

/// OpenTelemetry `ResourceProfiles` (fields 1..3).
pub struct ResourceProfiles {
    pub resource: Resource?,
    pub scope_profiles: std.ArrayListUnmanaged(ScopeProfiles),
    pub schema_url: []const u8,

    pub static fn init(alloc: std.mem.Allocator): !ResourceProfiles {
        return ResourceProfiles {
            resource: null,
            scope_profiles: std.ArrayListUnmanaged(ScopeProfiles).empty,
            schema_url: try unsafe { alloc.dupe(u8, "") },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.resource != null) _.resource.?.deinit(alloc);
        for (i of 0.._.scope_profiles.items.len) _.scope_profiles.items[i].deinit(alloc);
        _.scope_profiles.deinit(alloc);
        unsafe { alloc.free(_.schema_url); }
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total: usize = 0;
        if (r := _.resource) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try r.measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(1) + varintLengthU64(@intCast(sub)) + sub;
        }
        for (i of 0.._.scope_profiles.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.scope_profiles.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(2) + varintLengthU64(@intCast(sub)) + sub;
        }
        total += measureStringField(3, _.schema_url, false);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = offset;
        if (r := _.resource) {
            pos = try encodeSubmessageHeader(buf, pos, 1, ctx);
            pos = try r.encodeToBuffer(buf, pos, ctx);
        }
        for (i of 0.._.scope_profiles.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 2, ctx);
            pos = try _.scope_profiles.items[i].encodeToBuffer(buf, pos, ctx);
        }
        pos = encodeStringField(buf, pos, 3, _.schema_url, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !ResourceProfiles {
        let rp = try ResourceProfiles.init(alloc);
        errdefer rp.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_LENGTH_DELIM) continue;
            if (span.field == 1) {
                if (rp.resource != null) rp.resource.?.deinit(alloc);
                rp.resource = try Resource.decode(alloc, buf, span.start, span.end);
            } else if (span.field == 2) {
                try rp.scope_profiles.append(alloc, try ScopeProfiles.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 3) {
                unsafe { alloc.free(rp.schema_url); }
                rp.schema_url = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            }
        }
        return rp;
    }
}

/// Top-level OpenTelemetry `ProfilesData` / `ExportProfilesServiceRequest` (fields 1..2).
pub struct ProfilesData {
    pub alloc: std.mem.Allocator,
    pub resource_profiles: std.ArrayListUnmanaged(ResourceProfiles),
    pub dictionary: ProfilesDictionary?,

    pub static fn init(alloc: std.mem.Allocator): ProfilesData {
        return ProfilesData {
            alloc: alloc,
            resource_profiles: std.ArrayListUnmanaged(ResourceProfiles).empty,
            dictionary: null,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.resource_profiles.items.len) _.resource_profiles.items[i].deinit(_.alloc);
        _.resource_profiles.deinit(_.alloc);
        if (_.dictionary != null) _.dictionary.?.deinit();
    }

    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        let ctx = EncodeContext.init(alloc);
        defer ctx.deinit();

        let total: usize = 0;
        for (i of 0.._.resource_profiles.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try _.resource_profiles.items[i].measure(&ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(1) + varintLengthU64(@intCast(sub)) + sub;
        }
        if (dict := _.dictionary) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub = try dict.measure(&ctx);
            ctx.lengths.items[slot] = sub;
            total += measureTag(2) + varintLengthU64(@intCast(sub)) + sub;
        }

        let buf = try unsafe { alloc.alloc(u8, total) };
        errdefer { unsafe { alloc.free(buf); } }
        ctx.resetCursor();

        let pos: usize = 0;
        for (i of 0.._.resource_profiles.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 1, &ctx);
            pos = try _.resource_profiles.items[i].encodeToBuffer(buf, pos, &ctx);
        }
        if (dict := _.dictionary) {
            pos = try encodeSubmessageHeader(buf, pos, 2, &ctx);
            pos = try dict.encodeToBuffer(buf, pos, &ctx);
        }
        try verifyEncodedLength(pos, total);
        return buf;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8): !ProfilesData {
        let pd = ProfilesData.init(alloc);
        errdefer pd.deinit();
        let reader = FieldReader.init(buf, 0, buf.len);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_LENGTH_DELIM) continue;
            if (span.field == 1) {
                try pd.resource_profiles.append(alloc, try ResourceProfiles.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 2) {
                if (pd.dictionary != null) pd.dictionary.?.deinit();
                pd.dictionary = try ProfilesDictionary.decode(alloc, buf, span.start, span.end);
            }
        }
        return pd;
    }
}

/// OpenTelemetry `ExportProfilesPartialSuccess` (fields 1..2).
pub struct ExportProfilesPartialSuccess {
    pub rejected_profiles: i64,
    pub error_message: []const u8,

    pub static fn init(alloc: std.mem.Allocator, rejected: i64, msg: []const u8): !ExportProfilesPartialSuccess {
        return ExportProfilesPartialSuccess {
            rejected_profiles: rejected,
            error_message: try unsafe { alloc.dupe(u8, msg) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.error_message); }
    }

    pub fn measure(): usize {
        return measureI64Field(1, _.rejected_profiles, false) + measureStringField(2, _.error_message, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeI64Field(buf, offset, 1, _.rejected_profiles, false);
        pos = encodeStringField(buf, pos, 2, _.error_message, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !ExportProfilesPartialSuccess {
        let ps = try ExportProfilesPartialSuccess.init(alloc, 0, "");
        errdefer ps.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_VARINT) {
                ps.rejected_profiles = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(ps.error_message); }
                ps.error_message = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            }
        }
        return ps;
    }
}

/// OpenTelemetry `ExportProfilesServiceResponse` (field 1: partial_success).
pub struct ExportProfilesServiceResponse {
    pub partial_success: ExportProfilesPartialSuccess?,

    pub static fn init(): ExportProfilesServiceResponse {
        return ExportProfilesServiceResponse { partial_success: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.partial_success != null) _.partial_success.?.deinit(alloc);
    }

    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        let ctx = EncodeContext.init(alloc);
        defer ctx.deinit();
        let total: usize = 0;
        if (ps := _.partial_success) total += try measureSubmessage(1, ps.measure(), &ctx);
        let buf = try unsafe { alloc.alloc(u8, total) };
        ctx.resetCursor();
        let pos: usize = 0;
        if (ps := _.partial_success) {
            pos = try encodeSubmessageHeader(buf, pos, 1, &ctx);
            pos = ps.encodeToBuffer(buf, pos);
        }
        try verifyEncodedLength(pos, total);
        return buf;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8): !ExportProfilesServiceResponse {
        let resp = ExportProfilesServiceResponse.init();
        errdefer resp.deinit(alloc);
        let reader = FieldReader.init(buf, 0, buf.len);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                if (resp.partial_success != null) resp.partial_success.?.deinit(alloc);
                resp.partial_success = try ExportProfilesPartialSuccess.decode(alloc, buf, span.start, span.end);
            }
        }
        return resp;
    }
}

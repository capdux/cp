// Reference-hardened against tychedelia/kafka-protocol-rs (MIT/Apache-2.0)
// Source: cp/lib/kafka_wire/protocol.cp (Kafka Wire Protocol frames, headers, ApiVersions, Metadata & StreamFramer)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    KAFKA_MAX_FRAME_LEN,
    KAFKA_MAX_ARRAY_LEN,
    KafkaError,
    KafkaReader,
    KafkaWriter,
    simdKafkaCopyBytes,
} from "./kafkaWire.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ApiKey: i16 {
    Produce = 0,
    Fetch = 1,
    ListOffsets = 2,
    Metadata = 3,
    OffsetCommit = 8,
    OffsetFetch = 9,
    FindCoordinator = 10,
    JoinGroup = 11,
    Heartbeat = 12,
    LeaveGroup = 13,
    SyncGroup = 14,
    DescribeGroups = 15,
    ListGroups = 16,
    SaslHandshake = 17,
    ApiVersions = 18,
    CreateTopics = 19,
    DeleteTopics = 20,
    SaslAuthenticate = 36,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RequestHeader {
    api_key: i16,
    api_version: i16,
    correlation_id: i32,
    client_id: ([]const u8)?,
    header_version: u8,

    pub fn encode(w: *KafkaWriter): KafkaError!void {
        w.writeI16(_.api_key)?;
        w.writeI16(_.api_version)?;
        w.writeI32(_.correlation_id)?;
        w.writeNullableString(_.client_id)?;
        if (_.header_version >= 2) {
            w.writeEmptyTaggedFields()?;
        }
    }

    pub static fn decode(r: *KafkaReader, header_version: u8): KafkaError!RequestHeader {
        const api_key = r.readI16()?;
        const api_version = r.readI16()?;
        const correlation_id = r.readI32()?;
        const client_id = r.readNullableString() catch (e) { return e; };
        if (header_version >= 2) {
            r.skipTaggedFields()?;
        }
        return RequestHeader{
            .api_key = api_key,
            .api_version = api_version,
            .correlation_id = correlation_id,
            .client_id = client_id,
            .header_version = header_version,
        };
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResponseHeader {
    correlation_id: i32,
    header_version: u8,

    pub fn encode(w: *KafkaWriter): KafkaError!void {
        w.writeI32(_.correlation_id)?;
        if (_.header_version >= 1) {
            w.writeEmptyTaggedFields()?;
        }
    }

    pub static fn decode(r: *KafkaReader, header_version: u8): KafkaError!ResponseHeader {
        const correlation_id = r.readI32()?;
        if (header_version >= 1) {
            r.skipTaggedFields()?;
        }
        return ResponseHeader{
            .correlation_id = correlation_id,
            .header_version = header_version,
        };
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ApiVersionRange {
    api_key: i16,
    min_version: i16,
    max_version: i16,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ApiVersionsReq {
    client_software_name: ([]const u8)?,
    client_software_version: ([]const u8)?,

    pub fn encode(w: *KafkaWriter, api_version: i16): KafkaError!void {
        if (api_version >= 3) {
            w.writeCompactString(_.client_software_name)?;
            w.writeCompactString(_.client_software_version)?;
            w.writeEmptyTaggedFields()?;
        }
    }

    pub static fn decode(r: *KafkaReader, api_version: i16): KafkaError!ApiVersionsReq {
        if (api_version >= 3) {
            const name = r.readCompactString() catch (e) { return e; };
            const ver = r.readCompactString() catch (e) { return e; };
            r.skipTaggedFields()?;
            return ApiVersionsReq{
                .client_software_name = name,
                .client_software_version = ver,
            };
        }
        return ApiVersionsReq{
            .client_software_name = null,
            .client_software_version = null,
        };
    }
}

pub struct ApiVersionsResp {
    error_code: i16,
    api_keys: []const ApiVersionRange,
    throttle_time_ms: i32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.api_keys);
        }
    }

    pub fn encode(w: *KafkaWriter, api_version: i16): KafkaError!void {
        w.writeI16(_.error_code)?;
        if (api_version >= 3) {
            w.writeCompactArrayLen(_.api_keys.len)?;
            for (item of _.api_keys) {
                w.writeI16(item.api_key)?;
                w.writeI16(item.min_version)?;
                w.writeI16(item.max_version)?;
                w.writeEmptyTaggedFields()?;
            }
            w.writeI32(_.throttle_time_ms)?;
            w.writeEmptyTaggedFields()?;
        } else {
            w.writeI32(@as(i32, @intCast(_.api_keys.len)))?;
            for (item of _.api_keys) {
                w.writeI16(item.api_key)?;
                w.writeI16(item.min_version)?;
                w.writeI16(item.max_version)?;
            }
            if (api_version >= 1) {
                w.writeI32(_.throttle_time_ms)?;
            }
        }
    }

    pub static fn decode(alloc: std.mem.Allocator, r: *KafkaReader, api_version: i16): KafkaError!ApiVersionsResp {
        const error_code = r.readI16()?;
        let count: usize = 0;
        if (api_version >= 3) {
            const c_opt = r.readCompactArrayLen() catch (e) { return e; };
            count = c_opt orelse @as(usize, 0);
        } else {
            const raw_len = r.readI32()?;
            if (raw_len < 0) {
                return KafkaError.InvalidLength;
            }
            count = @as(usize, @intCast(raw_len));
        }
        if (count > KAFKA_MAX_ARRAY_LEN) {
            return KafkaError.InvalidLength;
        }

        let list = ManagedVec<ApiVersionRange>.init(alloc);

        let i: usize = 0;
        while (i < count) {
            const k = r.readI16()?;
            const min_v = r.readI16()?;
            const max_v = r.readI16()?;
            if (api_version >= 3) {
                r.skipTaggedFields()?;
            }
            list.push(ApiVersionRange{
                .api_key = k,
                .min_version = min_v,
                .max_version = max_v,
            }) catch return KafkaError.OutOfMemory;
            i += 1;
        }

        let throttle: i32 = 0;
        if (api_version >= 1) {
            throttle = r.readI32()?;
        }
        if (api_version >= 3) {
            r.skipTaggedFields()?;
        }

        const owned = unsafe { alloc.alloc(ApiVersionRange, list.length()) } catch return KafkaError.OutOfMemory;
        if (list.length() > 0) {
            @memcpy(owned, list.asSlice());
        }
        return ApiVersionsResp{
            .error_code = error_code,
            .api_keys = owned,
            .throttle_time_ms = throttle,
        };
    }
}

pub struct MetadataReq {
    topics: ([]const []const u8)?,
    allow_auto_topic_creation: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ts := _.topics) {
            unsafe {
                alloc.free(ts);
            }
        }
    }

    pub fn encode(w: *KafkaWriter, api_version: i16): KafkaError!void {
        if (api_version >= 9) {
            if (ts := _.topics) {
                w.writeCompactArrayLen(ts.len)?;
                for (name of ts) {
                    w.writeCompactString(name)?;
                    w.writeEmptyTaggedFields()?;
                }
            } else {
                w.writeCompactArrayLen(null)?;
            }
            w.writeU8(if (_.allow_auto_topic_creation) 1 else 0)?;
            w.writeEmptyTaggedFields()?;
        } else {
            if (ts := _.topics) {
                w.writeI32(@as(i32, @intCast(ts.len)))?;
                for (name of ts) {
                    w.writeString(name)?;
                }
            } else {
                w.writeI32(-1)?;
            }
            if (api_version >= 4) {
                w.writeU8(if (_.allow_auto_topic_creation) 1 else 0)?;
            }
        }
    }

    pub static fn decode(alloc: std.mem.Allocator, r: *KafkaReader, api_version: i16): KafkaError!MetadataReq {
        let topics: ([]const []const u8)? = null;
        if (api_version >= 9) {
            const raw_n = r.readUVarint()?;
            if (raw_n > 0) {
                const count: usize = @as(usize, raw_n - 1);
                if (count > KAFKA_MAX_ARRAY_LEN) {
                    return KafkaError.InvalidLength;
                }
                let list = ManagedVec<string>.init(alloc);
                let i: usize = 0;
                while (i < count) {
                    const name = r.readCompactString() catch (e) { return e; };
                    r.skipTaggedFields()?;
                    list.push(name orelse "") catch return KafkaError.OutOfMemory;
                    i += 1;
                }
                const owned = unsafe { alloc.alloc(string, list.length()) } catch return KafkaError.OutOfMemory;
                if (list.length() > 0) {
                    @memcpy(owned, list.asSlice());
                }
                topics = owned;
            }
        } else {
            const raw_len = r.readI32()?;
            if (raw_len == -1) {
                topics = null;
            } else if (raw_len < -1) {
                return KafkaError.InvalidLength;
            } else {
                const count = @as(usize, @intCast(raw_len));
                let list = ManagedVec<string>.init(alloc);
                let i: usize = 0;
                while (i < count) {
                    const name = r.readString()?;
                    list.push(name) catch return KafkaError.OutOfMemory;
                    i += 1;
                }
                const owned = unsafe { alloc.alloc(string, list.length()) } catch return KafkaError.OutOfMemory;
                if (list.length() > 0) {
                    @memcpy(owned, list.asSlice());
                }
                topics = owned;
            }
        }

        let allow_auto = true;
        if (api_version >= 4) {
            allow_auto = (r.readU8()? != 0);
        }
        if (api_version >= 9) {
            r.skipTaggedFields()?;
        }

        return MetadataReq{
            .topics = topics,
            .allow_auto_topic_creation = allow_auto,
        };
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BrokerMeta {
    node_id: i32,
    host: []const u8,
    port: i32,
    rack: ([]const u8)?,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PartitionMeta {
    error_code: i16,
    partition_index: i32,
    leader_id: i32,
    replica_nodes: []const i32,
    isr_nodes: []const i32,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TopicMeta {
    error_code: i16,
    name: ([]const u8)?,
    is_internal: bool,
    partitions: []const PartitionMeta,
}

pub struct MetadataResp {
    throttle_time_ms: i32,
    brokers: []const BrokerMeta,
    cluster_id: ([]const u8)?,
    controller_id: i32,
    topics: []const TopicMeta,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.brokers);
            for (t of _.topics) {
                for (p of t.partitions) {
                    alloc.free(p.replica_nodes);
                    alloc.free(p.isr_nodes);
                }
                alloc.free(t.partitions);
            }
            alloc.free(_.topics);
        }
    }

    pub fn encode(w: *KafkaWriter, api_version: i16): KafkaError!void {
        if (api_version >= 3) {
            w.writeI32(_.throttle_time_ms)?;
        }
        if (api_version >= 9) {
            w.writeCompactArrayLen(_.brokers.len)?;
            for (b of _.brokers) {
                w.writeI32(b.node_id)?;
                w.writeCompactString(b.host)?;
                w.writeI32(b.port)?;
                w.writeCompactString(b.rack)?;
                w.writeEmptyTaggedFields()?;
            }
            w.writeCompactString(_.cluster_id)?;
            w.writeI32(_.controller_id)?;
            w.writeCompactArrayLen(_.topics.len)?;
            for (t of _.topics) {
                w.writeI16(t.error_code)?;
                w.writeCompactString(t.name)?;
                w.writeU8(if (t.is_internal) 1 else 0)?;
                w.writeCompactArrayLen(t.partitions.len)?;
                for (p of t.partitions) {
                    w.writeI16(p.error_code)?;
                    w.writeI32(p.partition_index)?;
                    w.writeI32(p.leader_id)?;
                    w.writeI32(0)?;
                    w.writeCompactArrayLen(p.replica_nodes.len)?;
                    for (rn of p.replica_nodes) {
                        w.writeI32(rn)?;
                    }
                    w.writeCompactArrayLen(p.isr_nodes.len)?;
                    for (in_node of p.isr_nodes) {
                        w.writeI32(in_node)?;
                    }
                    w.writeCompactArrayLen(0)?;
                    w.writeEmptyTaggedFields()?;
                }
                w.writeEmptyTaggedFields()?;
            }
            w.writeEmptyTaggedFields()?;
        } else {
            w.writeI32(@as(i32, @intCast(_.brokers.len)))?;
            for (b of _.brokers) {
                w.writeI32(b.node_id)?;
                w.writeString(b.host)?;
                w.writeI32(b.port)?;
                if (api_version >= 1) {
                    w.writeNullableString(b.rack)?;
                }
            }
            if (api_version >= 2) {
                w.writeNullableString(_.cluster_id)?;
            }
            if (api_version >= 1) {
                w.writeI32(_.controller_id)?;
            }
            w.writeI32(@as(i32, @intCast(_.topics.len)))?;
            for (t of _.topics) {
                w.writeI16(t.error_code)?;
                w.writeString(t.name orelse "")?;
                if (api_version >= 1) {
                    w.writeU8(if (t.is_internal) 1 else 0)?;
                }
                w.writeI32(@as(i32, @intCast(t.partitions.len)))?;
                for (p of t.partitions) {
                    w.writeI16(p.error_code)?;
                    w.writeI32(p.partition_index)?;
                    w.writeI32(p.leader_id)?;
                    w.writeI32(@as(i32, @intCast(p.replica_nodes.len)))?;
                    for (rn of p.replica_nodes) {
                        w.writeI32(rn)?;
                    }
                    w.writeI32(@as(i32, @intCast(p.isr_nodes.len)))?;
                    for (in_node of p.isr_nodes) {
                        w.writeI32(in_node)?;
                    }
                }
            }
        }
    }

    pub static fn decode(alloc: std.mem.Allocator, r: *KafkaReader, api_version: i16): KafkaError!MetadataResp {
        let throttle_time_ms: i32 = 0;
        if (api_version >= 3) {
            throttle_time_ms = r.readI32()?;
        }

        let brokers_count: usize = 0;
        if (api_version >= 9) {
            brokers_count = (r.readCompactArrayLen()?) orelse @as(usize, 0);
        } else {
            const raw_b = r.readI32()?;
            if (raw_b < 0) {
                return KafkaError.InvalidLength;
            }
            brokers_count = @as(usize, @intCast(raw_b));
        }

        let brokers = ManagedVec<BrokerMeta>.init(alloc);

        let bi: usize = 0;
        while (bi < brokers_count) {
            const node_id = r.readI32()?;
            let host: []const u8 = "";
            let port: i32 = 0;
            let rack: ([]const u8)? = null;
            if (api_version >= 9) {
                const h_opt = r.readCompactString() catch (e) { return e; };
                host = h_opt orelse "";
                port = r.readI32()?;
                rack = r.readCompactString() catch (e) { return e; };
                r.skipTaggedFields()?;
            } else {
                host = r.readString()?;
                port = r.readI32()?;
                if (api_version >= 1) {
                    rack = r.readNullableString() catch (e) { return e; };
                }
            }
            brokers.push(BrokerMeta{
                .node_id = node_id,
                .host = host,
                .port = port,
                .rack = rack,
            }) catch return KafkaError.OutOfMemory;
            bi += 1;
        }

        let cluster_id: ([]const u8)? = null;
        if (api_version >= 9) {
            cluster_id = r.readCompactString() catch (e) { return e; };
        } else if (api_version >= 2) {
            cluster_id = r.readNullableString() catch (e) { return e; };
        }

        let controller_id: i32 = -1;
        if (api_version >= 1) {
            controller_id = r.readI32()?;
        }

        let topics_count: usize = 0;
        if (api_version >= 9) {
            topics_count = (r.readCompactArrayLen()?) orelse @as(usize, 0);
        } else {
            const raw_t = r.readI32()?;
            if (raw_t < 0) {
                return KafkaError.InvalidLength;
            }
            topics_count = @as(usize, @intCast(raw_t));
        }

        let topics = ManagedVec<TopicMeta>.init(alloc);
        errdefer {
            unsafe {
                for (t of topics.asSlice()) {
                    for (p of t.partitions) {
                        alloc.free(p.replica_nodes);
                        alloc.free(p.isr_nodes);
                    }
                    alloc.free(t.partitions);
                }
            }
        }

        let ti: usize = 0;
        while (ti < topics_count) {
            const t_err = r.readI16()?;
            let t_name: ([]const u8)? = null;
            let is_internal = false;
            if (api_version >= 9) {
                t_name = r.readCompactString()?;
                is_internal = (r.readU8()? != 0);
            } else {
                t_name = r.readString()?;
                if (api_version >= 1) {
                    is_internal = (r.readU8()? != 0);
                }
            }

            let part_count: usize = 0;
            if (api_version >= 9) {
                part_count = (r.readCompactArrayLen()?) orelse @as(usize, 0);
            } else {
                const raw_p = r.readI32()?;
                if (raw_p < 0) {
                    return KafkaError.InvalidLength;
                }
                part_count = @as(usize, @intCast(raw_p));
            }

            let parts = ManagedVec<PartitionMeta>.init(alloc);
            errdefer {
                unsafe {
                    for (p of parts.asSlice()) {
                        alloc.free(p.replica_nodes);
                        alloc.free(p.isr_nodes);
                    }
                }
            }

            let pi: usize = 0;
            while (pi < part_count) {
                const p_err = r.readI16()?;
                const p_idx = r.readI32()?;
                const p_leader = r.readI32()?;
                if (api_version >= 7) {
                    * = r.readI32()?;
                }
                const rep_nodes = decodeI32Array(alloc, r, api_version >= 9)?;
                errdefer unsafe {
                    alloc.free(rep_nodes);
                }
                const isr_nodes = decodeI32Array(alloc, r, api_version >= 9)?;
                errdefer unsafe {
                    alloc.free(isr_nodes);
                }
                if (api_version >= 5) {
                    const off_nodes = decodeI32Array(alloc, r, api_version >= 9)?;
                    unsafe {
                        alloc.free(off_nodes);
                    }
                }
                if (api_version >= 9) {
                    r.skipTaggedFields()?;
                }
                parts.push(PartitionMeta{
                    .error_code = p_err,
                    .partition_index = p_idx,
                    .leader_id = p_leader,
                    .replica_nodes = rep_nodes,
                    .isr_nodes = isr_nodes,
                }) catch return KafkaError.OutOfMemory;
                pi += 1;
            }

            if (api_version >= 9) {
                r.skipTaggedFields()?;
            }

            const owned_parts = unsafe { alloc.alloc(PartitionMeta, parts.length()) } catch return KafkaError.OutOfMemory;
            if (parts.length() > 0) {
                @memcpy(owned_parts, parts.asSlice());
            }
            topics.push(TopicMeta{
                .error_code = t_err,
                .name = t_name,
                .is_internal = is_internal,
                .partitions = owned_parts,
            }) catch {
                unsafe {
                    alloc.free(owned_parts);
                }
                return KafkaError.OutOfMemory;
            };
            ti += 1;
        }

        if (api_version >= 9) {
            r.skipTaggedFields()?;
        }

        const owned_brokers = unsafe { alloc.alloc(BrokerMeta, brokers.length()) } catch return KafkaError.OutOfMemory;
        if (brokers.length() > 0) {
            @memcpy(owned_brokers, brokers.asSlice());
        }
        errdefer unsafe {
            alloc.free(owned_brokers);
        }
        const owned_topics = unsafe { alloc.alloc(TopicMeta, topics.length()) } catch return KafkaError.OutOfMemory;
        if (topics.length() > 0) {
            @memcpy(owned_topics, topics.asSlice());
        }

        return MetadataResp{
            .throttle_time_ms = throttle_time_ms,
            .brokers = owned_brokers,
            .cluster_id = cluster_id,
            .controller_id = controller_id,
            .topics = owned_topics,
        };
    }
}

fn decodeI32Array(alloc: std.mem.Allocator, r: *KafkaReader, compact: bool): KafkaError![]const i32 {
    let count: usize = 0;
    if (compact) {
        count = (r.readCompactArrayLen()?) orelse @as(usize, 0);
    } else {
        const raw = r.readI32()?;
        if (raw < 0) {
            return KafkaError.InvalidLength;
        }
        count = @as(usize, @intCast(raw));
    }
    if (count > KAFKA_MAX_ARRAY_LEN) {
        return KafkaError.InvalidLength;
    }
    let list = ManagedVec<i32>.init(alloc);
    let i: usize = 0;
    while (i < count) {
        const v = r.readI32()?;
        list.push(v) catch return KafkaError.OutOfMemory;
        i += 1;
    }
    const owned = unsafe { alloc.alloc(i32, list.length()) } catch return KafkaError.OutOfMemory;
    if (list.length() > 0) {
        @memcpy(owned, list.asSlice());
    }
    return owned;
}

pub struct KafkaStreamFramer {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
    max_frame_bytes: usize,

    pub static fn init(alloc: std.mem.Allocator, max_frame_bytes: usize): KafkaStreamFramer {
        return KafkaStreamFramer{
            .alloc = alloc,
            .buf = OwnedBytes.init(alloc),
            .max_frame_bytes = max_frame_bytes,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn push(*_, chunk: []const u8): KafkaError!void {
        if (chunk.len == 0) return;
        const cur_len = _.buf.length();
        const max_buf = if (_.max_frame_bytes <= (0xFFFFFFFF - 65536)) (_.max_frame_bytes + 65536) else _.max_frame_bytes;
        if (cur_len > _.max_frame_bytes + 4 && cur_len + chunk.len > max_buf) {
            return KafkaError.FrameTooLarge;
        }
        _.buf.appendSlice(chunk) catch return KafkaError.OutOfMemory;
    }

    pub fn nextFrame(*_): KafkaError!([]u8)? {
        const cur_len = _.buf.length();
        if (cur_len < 4) {
            return null;
        }
        const slice = _.buf.asSlice();
        const raw_len = std.mem.readInt(i32, slice[0..4], .big);
        if (raw_len < 0) {
            return KafkaError.InvalidLength;
        }
        const frame_len: usize = @as(usize, @intCast(raw_len));
        if (frame_len > _.max_frame_bytes || frame_len > KAFKA_MAX_FRAME_LEN) {
            return KafkaError.FrameTooLarge;
        }
        if (cur_len - 4 < frame_len) {
            return null;
        }
        const out = unsafe { _.alloc.alloc(u8, frame_len) } catch return KafkaError.OutOfMemory;
        if (frame_len > 0) {
            simdKafkaCopyBytes(out, slice[4 .. 4 + frame_len]);
        }
        const rem = cur_len - (4 + frame_len);
        if (rem > 0) {
            const mut_slice = _.buf.asMutSlice();
            std.mem.copyForwards(u8, mut_slice[0..rem], mut_slice[4 + frame_len .. cur_len]);
        }
        _.buf.len = rem;
        _.buf.items = if (rem == 0) _.buf.buf[0..0] else _.buf.buf[0..rem];
        return out;
    }

    pub static fn framePayload(alloc: std.mem.Allocator, payload: []const u8): KafkaError![]u8 {
        if (payload.len > KAFKA_MAX_FRAME_LEN) {
            return KafkaError.FrameTooLarge;
        }
        let out = OwnedBytes.init(alloc);
        let hdr: [4]u8 = undefined;
        std.mem.writeInt(i32, &hdr, @as(i32, @intCast(payload.len)), .big);
        out.appendSlice(&hdr) catch return KafkaError.OutOfMemory;
        out.appendSlice(payload) catch return KafkaError.OutOfMemory;
        return out.toOwnedSlice() catch return KafkaError.OutOfMemory;
    }
}

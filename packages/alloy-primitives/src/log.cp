// Ethereum EVM `LogData`, `Log`, and `logsBloom`
// Ported from alloy-primitives/src/log/{mod,serde}.rs
const std = @import("std");
import { AlloyErr, rlpEncodeLength, rlpEncodeBytes } from "./errors.cp";
import { B256 } from "./fixed_bytes.cp";
import { Bytes } from "./bytes.cp";
import { Address } from "./address.cp";
import { Bloom, BloomInput } from "./bloom.cp";

pub const MAX_LOG_TOPICS: usize = 4;

pub struct LogData {
    pub topics_buf: [MAX_LOG_TOPICS]B256 = [B256.ZERO, B256.ZERO, B256.ZERO, B256.ZERO];
    pub topic_count: usize = 0;
    pub data: Bytes = Bytes.empty();

    pub static fn empty(): LogData {
        return LogData{};
    }

    pub static fn init(topic_list: []const B256, data: Bytes): !LogData {
        if (topic_list.len > MAX_LOG_TOPICS) {
            return AlloyErr.TooManyTopics;
        }
        let ld = LogData{
            topic_count: topic_list.len,
            data: data,
        };
        let i: usize = 0;
        while (i < topic_list.len) {
            ld.topics_buf[i] = topic_list[i];
            i += 1;
        }
        return ld;
    }

    pub static fn initUnchecked(topic_list: []const B256, data: Bytes): LogData {
        const n = if (topic_list.len > MAX_LOG_TOPICS) MAX_LOG_TOPICS else topic_list.len;
        let ld = LogData{
            topic_count: n,
            data: data,
        };
        let i: usize = 0;
        while (i < n) {
            ld.topics_buf[i] = topic_list[i];
            i += 1;
        }
        return ld;
    }

    pub fn deinit(*_) {
        _.data.deinit();
        _.topic_count = 0;
    }

    pub fn clone(alloc: std.mem.Allocator): !LogData {
        let ld = LogData{
            topics_buf: _.topics_buf,
            topic_count: _.topic_count,
            data: _.data.clone(alloc)?,
        };
        return ld;
    }

    pub fn topics(*_): []const B256 {
        return _.topics_buf[0.._.topic_count];
    }

    pub fn topicCount(): usize {
        return _.topic_count;
    }

    pub fn topic0(): B256? {
        if (_.topic_count >= 1) { return _.topics_buf[0]; }
        return null;
    }

    pub fn topic1(): B256? {
        if (_.topic_count >= 2) { return _.topics_buf[1]; }
        return null;
    }

    pub fn topic2(): B256? {
        if (_.topic_count >= 3) { return _.topics_buf[2]; }
        return null;
    }

    pub fn topic3(): B256? {
        if (_.topic_count >= 4) { return _.topics_buf[3]; }
        return null;
    }

    pub fn isEmpty(): bool {
        return _.topic_count == 0 && _.data.isEmpty();
    }

    pub fn eql(other: LogData): bool {
        if (_.topic_count != other.topic_count) {
            return false;
        }
        let i: usize = 0;
        while (i < _.topic_count) {
            if (!_.topics_buf[i].eql(other.topics_buf[i])) {
                return false;
            }
            i += 1;
        }
        return _.data.eql(other.data);
    }

    pub fn pushTopic(*_, topic: B256): !void {
        if (_.topic_count >= MAX_LOG_TOPICS) {
            return AlloyErr.TooManyTopics;
        }
        _.topics_buf[_.topic_count] = topic;
        _.topic_count += 1;
    }
}

pub struct Log {
    pub address: Address = Address.ZERO;
    pub data: LogData = LogData.empty();

    pub static fn init(address: Address, topic_list: []const B256, data: Bytes): !Log {
        return Log{
            address: address,
            data: LogData.init(topic_list, data)?,
        };
    }

    pub static fn fromLogData(address: Address, data: LogData): Log {
        return Log{
            address: address,
            data: data,
        };
    }

    pub static fn empty(): Log {
        return Log{};
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !Log {
        return Log{
            address: _.address,
            data: _.data.clone(alloc)?,
        };
    }

    pub fn topics(*_): []const B256 {
        return _.data.topics();
    }

    pub fn topic0(): B256? {
        return _.data.topic0();
    }

    pub fn eql(other: Log): bool {
        return _.address.eql(other.address) && _.data.eql(other.data);
    }

    // Accrue this log's address and all topics into a Bloom filter
    pub fn accrueIntoBloom(*_, bloom: *Bloom) {
        bloom.accrueRaw(_.address.asSlice());
        let i: usize = 0;
        while (i < _.data.topic_count) {
            bloom.accrueRaw(&_.data.topics_buf[i].bytes);
            i += 1;
        }
    }

    // RLP encode log as [address, [topic0, ...], data]
    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let topics_body: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        defer topics_body.deinit(alloc);
        let i: usize = 0;
        while (i < _.data.topic_count) {
            rlpEncodeBytes(&_.data.topics_buf[i].bytes, &topics_body, alloc)?;
            i += 1;
        }

        let body: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        defer body.deinit(alloc);
        rlpEncodeBytes(&_.address.bytes, &body, alloc)?;
        rlpEncodeLength(topics_body.items.len, 0xc0, &body, alloc)?;
        body.appendSlice(alloc, topics_body.items)?;
        rlpEncodeBytes(_.data.data.asSlice(), &body, alloc)?;

        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        rlpEncodeLength(body.items.len, 0xc0, &out, alloc)?;
        out.appendSlice(alloc, body.items)?;
        return out.toOwnedSlice(alloc);
    }
}

// Compute aggregated Ethereum Bloom filter across a slice of logs
pub fn logsBloom(logs: []const Log): Bloom {
    let bloom = Bloom.zero();
    let i: usize = 0;
    while (i < logs.len) {
        bloom.accrueRaw(&logs[i].address.bytes);
        let j: usize = 0;
        while (j < logs[i].data.topic_count) {
            bloom.accrueRaw(&logs[i].data.topics_buf[j].bytes);
            j += 1;
        }
        i += 1;
    }
    return bloom;
}

pub fn bloomContainsLog(bloom: Bloom, log_item: Log): bool {
    if (!bloom.containsRaw(&log_item.address.bytes)) {
        return false;
    }
    let j: usize = 0;
    while (j < log_item.data.topic_count) {
        if (!bloom.containsRaw(&log_item.data.topics_buf[j].bytes)) {
            return false;
        }
        j += 1;
    }
    return true;
}

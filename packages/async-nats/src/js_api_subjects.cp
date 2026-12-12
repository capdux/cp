// NATS JetStream $JS.API.*, $JS.ACK.*, and $SRV.* subject builders & parsers
// Ported from crates.io/async-nats@0.53.0 src/jetstream/{message,context,stream,consumer/mod}.rs
const std = @import("std");
import { NatsErr } from "./errors.cp";

pub const JS_API_INFO: string = "$JS.API.INFO";
pub const JS_API_STREAM_LIST: string = "$JS.API.STREAM.LIST";
pub const JS_API_STREAM_NAMES: string = "$JS.API.STREAM.NAMES";
pub const JS_API_STREAM_CREATE_PREFIX: string = "$JS.API.STREAM.CREATE.";
pub const JS_API_STREAM_INFO_PREFIX: string = "$JS.API.STREAM.INFO.";
pub const JS_API_STREAM_UPDATE_PREFIX: string = "$JS.API.STREAM.UPDATE.";
pub const JS_API_STREAM_DELETE_PREFIX: string = "$JS.API.STREAM.DELETE.";
pub const JS_API_STREAM_PURGE_PREFIX: string = "$JS.API.STREAM.PURGE.";
pub const JS_API_STREAM_MSG_GET_PREFIX: string = "$JS.API.STREAM.MSG.GET.";
pub const JS_API_STREAM_MSG_DELETE_PREFIX: string = "$JS.API.STREAM.MSG.DELETE.";
pub const JS_API_DIRECT_GET_PREFIX: string = "$JS.API.DIRECT.GET.";
pub const JS_API_CONSUMER_CREATE_PREFIX: string = "$JS.API.CONSUMER.CREATE.";
pub const JS_API_CONSUMER_DURABLE_CREATE_PREFIX: string = "$JS.API.CONSUMER.DURABLE.CREATE.";
pub const JS_API_CONSUMER_INFO_PREFIX: string = "$JS.API.CONSUMER.INFO.";
pub const JS_API_CONSUMER_DELETE_PREFIX: string = "$JS.API.CONSUMER.DELETE.";
pub const JS_API_CONSUMER_MSG_NEXT_PREFIX: string = "$JS.API.CONSUMER.MSG.NEXT.";
pub const SRV_PING: string = "$SRV.PING";
pub const SRV_INFO: string = "$SRV.INFO";
pub const SRV_STATS: string = "$SRV.STATS";

// Parsed JetStream message ACK reply subject:
// $JS.ACK.<stream>.<consumer>.<num_delivered>.<stream_seq>.<consumer_seq>.<timestamp>.<num_pending>
// or with domain/account:
// $JS.ACK.<domain>.<acc_hash>.<stream>.<consumer>.<num_delivered>.<stream_seq>.<consumer_seq>.<timestamp>.<num_pending>
pub struct JetStreamMessageInfo {
    pub domain: ([]const u8)? = null;
    pub acc_hash: ([]const u8)? = null;
    pub stream: []const u8;
    pub consumer: []const u8;
    pub delivered: u64;
    pub stream_sequence: u64;
    pub consumer_sequence: u64;
    pub published_ns: i64;
    pub pending: u64;

    pub static fn parseReplySubject(reply: string): !JetStreamMessageInfo {
        if (!std.mem.startsWith(u8, reply, "$JS.ACK.")) {
            return NatsErr.InvalidSubject;
        }
        let tokens: [12][]const u8 = [ "", "", "", "", "", "", "", "", "", "", "", "" ];
        let count: usize = 0;
        let it = std.mem.splitScalar(u8, reply, '.');
        while (tok := it.next()) {
            if (count >= 12) { return NatsErr.InvalidSubject; }
            tokens[count] = tok;
            count += 1;
        }
        if (count == 9) {
            return JetStreamMessageInfo{
                stream: tokens[2],
                consumer: tokens[3],
                delivered: std.fmt.parseInt(u64, tokens[4], 10) catch return NatsErr.InvalidSubject,
                stream_sequence: std.fmt.parseInt(u64, tokens[5], 10) catch return NatsErr.InvalidSubject,
                consumer_sequence: std.fmt.parseInt(u64, tokens[6], 10) catch return NatsErr.InvalidSubject,
                published_ns: std.fmt.parseInt(i64, tokens[7], 10) catch return NatsErr.InvalidSubject,
                pending: std.fmt.parseInt(u64, tokens[8], 10) catch return NatsErr.InvalidSubject,
            };
        }
        if (count == 11) {
            return JetStreamMessageInfo{
                domain: if (std.mem.eql(u8, tokens[2], "_")) null else tokens[2],
                acc_hash: if (std.mem.eql(u8, tokens[3], "_")) null else tokens[3],
                stream: tokens[4],
                consumer: tokens[5],
                delivered: std.fmt.parseInt(u64, tokens[6], 10) catch return NatsErr.InvalidSubject,
                stream_sequence: std.fmt.parseInt(u64, tokens[7], 10) catch return NatsErr.InvalidSubject,
                consumer_sequence: std.fmt.parseInt(u64, tokens[8], 10) catch return NatsErr.InvalidSubject,
                published_ns: std.fmt.parseInt(i64, tokens[9], 10) catch return NatsErr.InvalidSubject,
                pending: std.fmt.parseInt(u64, tokens[10], 10) catch return NatsErr.InvalidSubject,
            };
        }
        return NatsErr.InvalidSubject;
    }
}

pub fn buildJsApiSubject(alloc: std.mem.Allocator, prefix: string, suffix: string): ![]u8 {
    return std.fmt.allocPrint(alloc, "{s}.{s}", .{ prefix, suffix });
}

pub fn buildConsumerNextSubject(alloc: std.mem.Allocator, prefix: string, stream: string, consumer: string): ![]u8 {
    return std.fmt.allocPrint(alloc, "{s}.CONSUMER.MSG.NEXT.{s}.{s}", .{ prefix, stream, consumer });
}

pub fn buildDirectGetSubject(alloc: std.mem.Allocator, prefix: string, stream: string, subject: string): ![]u8 {
    return std.fmt.allocPrint(alloc, "{s}.DIRECT.GET.{s}.{s}", .{ prefix, stream, subject });
}

// Source: cp/lib/mqtt/stream.cp (Incremental Streaming MQTT Frame Decoder)
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { MqttError, MqttPacket } from "./types.cp";
import { decodeVarByteInt, decodePacket } from "./codec.cp";

pub struct MqttStreamDecoder {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
    read_pos: usize,
    max_packet_bytes: usize,

    pub static fn init(alloc: std.mem.Allocator, max_packet_bytes: usize): MqttStreamDecoder {
        return MqttStreamDecoder{
            .alloc = alloc,
            .buf = OwnedBytes.init(alloc),
            .read_pos = 0,
            .max_packet_bytes = max_packet_bytes,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
        _.read_pos = 0;
    }

    fn compact(*_) {
        if (_.read_pos == 0) {
            return;
        }
        const rem = _.buf.length() - _.read_pos;
        if (rem == 0) {
            _.buf.clearRetainingCapacity();
        } else {
            const slice = _.buf.asMutSlice();
            std.mem.copyForwards(u8, slice[0..rem], slice[_.read_pos..]);
            _.buf.len = rem;
            _.buf.items = _.buf.buf[0..rem];
        }
        _.read_pos = 0;
    }

    pub fn feed(*_, chunk: []const u8): void ! MqttError {
        if (_.read_pos > 0) {
            _.compact();
        }
        if (_.buf.length() + chunk.len > _.max_packet_bytes * 4 and _.buf.length() > _.max_packet_bytes) {
            return MqttError.PacketTooLarge;
        }
        _.buf.appendSlice(chunk) catch return MqttError.OutOfMemory;
    }

    pub fn nextPacket(*_): (MqttPacket?) ! MqttError {
        const available = _.buf.asSlice()[_.read_pos..];
        if (available.len < 2) {
            return null;
        }

        const var_res = decodeVarByteInt(available[1..]) catch |e| {
            if (e == MqttError.IncompletePacket) {
                return null;
            }
            return e;
        };

        const total_len = 1 + var_res.bytes_read + var_res.value;
        if (total_len > _.max_packet_bytes) {
            return MqttError.PacketTooLarge;
        }

        if (available.len < total_len) {
            return null;
        }

        const pkt = try decodePacket(_.alloc, available[0..total_len]);
        _.read_pos += total_len;
        return pkt;
    }
}

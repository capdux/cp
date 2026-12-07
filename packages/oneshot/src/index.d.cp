// Type definitions for CP

import { Channel } from "./channel.cp";
import { Sender } from "./sender.cp";
import { Receiver, AsyncReceiver } from "./receiver.cp";
import { RecvResult } from "./errors.cp";
export fn ChannelPair(comptime T: type): type;
export fn AsyncChannelPair(comptime T: type): type;
export fn channel(comptime T: type): !ChannelPair(T);
export fn channelWith(comptime T: type, alloc: std.mem.Allocator): !ChannelPair(T);
export fn asyncChannel(comptime T: type): !AsyncChannelPair(T);
export fn asyncChannelWith(comptime T: type, alloc: std.mem.Allocator): !AsyncChannelPair(T);
export fn readyReceiver(comptime T: type, val: T): !Receiver(T);
export fn closedReceiver(comptime T: type): !Receiver(T);
export fn SelectTwoResult(comptime A: type, comptime B: type): type;
export fn selectTwo(comptime A: type, comptime B: type, rx_a: &mut Receiver(A), rx_b: &mut Receiver(B)): SelectTwoResult(A, B);

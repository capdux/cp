// Tests for stream-events (npm/stream-events@1.0.5)
const std = @import("std");
import { StreamEvent, StreamEvents } from "../../packages/stream-events/src/index.cp";

struct MockStream {
    reading_events: usize = 0,
    writing_events: usize = 0,
    read_calls: usize = 0,
    write_calls: usize = 0,
    bytes_written: usize = 0,
}

fn onRead(s: *MockStream, size: usize): usize {
    s.read_calls += 1;
    return size;
}

fn onWrite(s: *MockStream, chunk: []const u8): usize {
    s.write_calls += 1;
    s.bytes_written += chunk.len;
    return chunk.len;
}

fn onEvent(s: *MockStream, ev: StreamEvent) {
    switch (ev) {
        .reading => s.reading_events += 1,
        .writing => s.writing_events += 1,
    }
}

fn main(): !void {
    let mock = MockStream{};
    let se = StreamEvents<*MockStream>.attach(&mock, &onRead, &onWrite, &onEvent);

    // First read emits 'reading' once and calls through
    try std.testing.expectEqual(@as(usize, 16), se.read(16));
    try std.testing.expectEqual(@as(usize, 1), mock.reading_events);
    try std.testing.expectEqual(@as(usize, 1), mock.read_calls);

    // Second read does NOT emit 'reading' again, still calls through
    try std.testing.expectEqual(@as(usize, 32), se.read(32));
    try std.testing.expectEqual(@as(usize, 1), mock.reading_events);
    try std.testing.expectEqual(@as(usize, 2), mock.read_calls);

    // First write emits 'writing' once and calls through
    try std.testing.expectEqual(@as(usize, 5), se.write("hello"));
    try std.testing.expectEqual(@as(usize, 1), mock.writing_events);
    try std.testing.expectEqual(@as(usize, 1), mock.write_calls);
    try std.testing.expectEqual(@as(usize, 5), mock.bytes_written);

    // Second write does NOT emit 'writing' again, still calls through
    try std.testing.expectEqual(@as(usize, 6), se.write(" world"));
    try std.testing.expectEqual(@as(usize, 1), mock.writing_events);
    try std.testing.expectEqual(@as(usize, 2), mock.write_calls);
    try std.testing.expectEqual(@as(usize, 11), mock.bytes_written);
}

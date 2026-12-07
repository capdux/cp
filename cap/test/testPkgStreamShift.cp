// Tests for stream-shift (npm/stream-shift@1.0.3)
import { test, expect } from "cap:test";
import { ReadableState, ReadableStream, getStateLength, shift } from "stream-shift";

test("stream-shift: returns null when readable_state is missing", () => {
    let stream = ReadableStream{};
    expect(shift(&stream) == null).toBe(true);
});

test("stream-shift: shifts buffered byte chunks in FIFO order", () => {
    let rs = ReadableState{ buffer_len: 2, length: 10 };
    rs.buffer[0] = "hello";
    rs.buffer[1] = "world";
    let stream = ReadableStream{ readable_state: rs };

    expect(getStateLength(&stream.readable_state.?)).toBe(5);
    const c1 = shift(&stream);
    expect(c1 != null).toBe(true);
    expect(c1.?).toBe("hello");

    const c2 = shift(&stream);
    expect(c2 != null).toBe(true);
    expect(c2.?).toBe("world");

    expect(shift(&stream) == null).toBe(true);
});

test("stream-shift: object mode and duplex stream read full item", () => {
    let rs = ReadableState{ object_mode: true, buffer_len: 1, length: 1 };
    rs.buffer[0] = "object-item";
    let stream = ReadableStream{ readable_state: rs };
    const item = shift(&stream);
    expect(item.?).toBe("object-item");

    let rs2 = ReadableState{ object_mode: false, buffer_len: 1, length: 4 };
    rs2.buffer[0] = "duplex-chunk";
    let duplex = ReadableStream{ readable_state: rs2, is_duplex: true };
    expect(shift(&duplex).?).toBe("duplex-chunk");
});

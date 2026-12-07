// Tests for isstream (npm/isstream@0.1.2)
import { test, expect } from "cap:test";
import { StreamObject, isStream, isReadable, isWritable, isDuplex } from "isstream";

test("isstream: non-stream and base stream objects", () => {
    const plain = StreamObject {};
    expect(isStream(plain)).toBe(false);
    expect(isReadable(plain)).toBe(false);
    expect(isWritable(plain)).toBe(false);
    expect(isDuplex(plain)).toBe(false);

    const base = StreamObject { is_stream: true };
    expect(isStream(base)).toBe(true);
    expect(isReadable(base)).toBe(false);
    expect(isWritable(base)).toBe(false);
    expect(isDuplex(base)).toBe(false);
});

test("isstream: readable, writable, and duplex classification", () => {
    const readable = StreamObject {
        is_stream: true,
        has_read_fn: true,
        has_readable_state: true,
    };
    expect(isStream(readable)).toBe(true);
    expect(isReadable(readable)).toBe(true);
    expect(isWritable(readable)).toBe(false);
    expect(isDuplex(readable)).toBe(false);

    const writable = StreamObject {
        is_stream: true,
        has_write_fn: true,
        has_writable_state: true,
    };
    expect(isStream(writable)).toBe(true);
    expect(isReadable(writable)).toBe(false);
    expect(isWritable(writable)).toBe(true);
    expect(isDuplex(writable)).toBe(false);

    const duplex = StreamObject {
        is_stream: true,
        has_read_fn: true,
        has_readable_state: true,
        has_write_fn: true,
        has_writable_state: true,
    };
    expect(isStream(duplex)).toBe(true);
    expect(isReadable(duplex)).toBe(true);
    expect(isWritable(duplex)).toBe(true);
    expect(isDuplex(duplex)).toBe(true);

    // Partial capabilities without is_stream must return false
    const fake = StreamObject {
        is_stream: false,
        has_read_fn: true,
        has_readable_state: true,
        has_write_fn: true,
        has_writable_state: true,
    };
    expect(isDuplex(fake)).toBe(false);
});

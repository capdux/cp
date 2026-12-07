// Tests for exit (npm/exit@0.1.2)
import { test, expect } from "cap:test";
import { ExitStream, ExitState, exitWithStreams } from "exit";

test("exit: drains all already-empty streams and exits immediately", () => {
    let streams: [2]ExitStream = [
        ExitStream{ buffer_size: 0 },
        ExitStream{ buffer_size: 0 },
    ];
    let slice: []ExitStream = streams[0..];
    let state = ExitState{};
    const exited = exitWithStreams(0, &slice, &state);
    expect(exited).toBe(true);
    expect(state.exited).toBe(true);
    expect(state.exit_code).toBe(0);
    expect(state.drain_count).toBe(2);
    expect(streams[0].writable).toBe(false);
    expect(streams[1].writable).toBe(false);
});

test("exit: flushes buffered streams, blocks further writes, preserves exit code", () => {
    let streams: [2]ExitStream = [
        ExitStream{ buffer_size: 128 },
        ExitStream{ buffer_size: 64 },
    ];
    let slice: []ExitStream = streams[0..];
    let state = ExitState{};
    const exited = exitWithStreams(42, &slice, &state);
    expect(exited).toBe(true);
    expect(state.exit_code).toBe(42);
    expect(state.drain_count).toBe(2);
    expect(streams[0].buffer_size).toBe(0);
    expect(streams[1].buffer_size).toBe(0);
    expect(streams[0].drained).toBe(true);
    expect(streams[1].drained).toBe(true);
    expect(streams[0].write("more")).toBe(0);
});

test("exit: empty stream list exits cleanly", () => {
    let streams: [0]ExitStream = [];
    let slice: []ExitStream = streams[0..];
    let state = ExitState{};
    const exited = exitWithStreams(7, &slice, &state);
    expect(exited).toBe(true);
    expect(state.exit_code).toBe(7);
    expect(state.total_streams).toBe(0);
});

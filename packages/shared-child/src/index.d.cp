// Type definitions for CP

import {  } from "cap:sync/mutex";
import {  } from "cap:sync/condition";
import {  } from "./sys/index.cp";
import {  } from "./unix.cp";
export class ExitStatus {
    kind: Kind,
    code_val: u8,
    signal_val: i32,
    raw_val: u32,
    fn fromTerm(term: std.process.Child.Term): ExitStatus;
    fn success(): bool;
    fn code(): i32?;
    fn signal(): i32?;
    fn eql(other: ExitStatus): bool;
}

export class CommandSpec {
    argv: &[]&[]u8,
    stdin: StdioMode,
    stdout: StdioMode,
    stderr: StdioMode,
    cwd: (&[]u8)?,
}

export class SharedChild {
    mutex: Mutex,
    condvar: Condition,
    child: std.process.Child,
    state: ChildState,
    io: std.Io,
    fn spawn(io: std.Io, spec: CommandSpec): !SharedChild;
    fn fromChild(io: std.Io, child_in: std.process.Child): !SharedChild;
    fn id(_: auto): u32;
    fn wait(_: auto): !ExitStatus;
    fn waitTimeout(_: auto, timeout_ns: u64): !ExitStatus?;
    fn waitDeadline(_: auto, deadline_ns: u64): !ExitStatus?;
    fn tryWait(_: auto): !ExitStatus?;
    fn tryWaitLocked(_: auto): !ExitStatus?;
    fn kill(_: auto): !void;
    fn sendSignal(_: auto, signal: i32): !void;
    fn intoInner(_: auto): std.process.Child;
    fn takeStdin(_: auto): std.Io.File?;
    fn takeStdout(_: auto): std.Io.File?;
    fn takeStderr(_: auto): std.Io.File?;
}


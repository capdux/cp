// Type definitions for CP

import {  } from "cap:sync/mutex";
import { Condition } from "cap:sync/condition";
import { Duration, WallClock } from "cap:time/clock";
import { AcquireEvent, ReleaseEvent, CheckoutEvent, TimeoutEvent, CheckinEvent } from "./event.cp";
import { Extensions } from "./extensions.cp";
import { Config, Builder } from "./config.cp";
export enum PoolError {
    TimedOut,
    InvalidConfig,
    ConnectFailed,
    PoolClosed,
    OutOfMemory
}

export class Error {
    kind: PoolError,
    detail_msg: (&[]u8)?,
    fn timedOut(detail: (&[]u8)?): Error;
    fn fromKind(kind: PoolError, detail: (&[]u8)?): Error;
    fn description(): &[]u8;
    fn detail(): (&[]u8)?;
}

export class State {
    connections: u32,
    idle_connections: u32,
    fn init(connections: u32, idle_connections: u32): State;
}

export fn Conn(comptime C: type): type;
export fn IdleConn(comptime C: type): type;
export fn PooledConnection(comptime M: type): type;
export fn Pool(comptime M: type): type;

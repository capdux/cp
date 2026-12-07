// Type definitions for CP

import { fillRandom } from "cap:crypto";
export enum OsRngErrorKind {
    None,
    Unavailable,
    Unexpected
}

export class OsRngError {
    kind: OsRngErrorKind,
    code: u32,
    fn unavailable(code: u32): OsRngError;
    fn unexpected(code: u32): OsRngError;
    fn isUnavailable(): bool;
    fn rawOsError(): u32?;
}

export fn getrandom(dest: []u8): OsRngError?;
export fn nextU32ViaFill(rng: &mut OsRng): u32;
export fn nextU64ViaFill(rng: &mut OsRng): u64;
export class OsRng {
    fn new(): OsRng;
    fn default(): OsRng;
    fn isCryptoRng(): bool;
    fn nextU32(_: auto): u32;
    fn nextU64(_: auto): u64;
    fn fillBytes(_: auto, dest: []u8);
    fn tryFillBytes(_: auto, dest: []u8): OsRngError?;
}


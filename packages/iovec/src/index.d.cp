// Type definitions for CP

import { UNIX_MAX_LENGTH, PosixIoVec, PosixIoVecConst, UnixIoVec, UnixIoVecMut, asOsSlice, asOsSliceMut } from "./sys_unix.cp";
import { WINDOWS_MAX_LENGTH, WsaBuf, WsaBufConst, WindowsIoVec, WindowsIoVecMut } from "./sys_windows.cp";
import { UNKNOWN_MAX_LENGTH, WasmIoVec, WasmIoVecMut, UnknownIoVec, UnknownIoVecMut } from "./sys_unknown.cp";
export class IoVec {
    sys: UnixIoVec,
    fn fromBytes(slice: &[]u8): IoVec?;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn subslice(start: usize, end: usize): IoVec?;
}

export class IoVecMut {
    sys: UnixIoVecMut,
    fn fromBytesMut(slice: []u8): IoVecMut?;
    fn asBytes(): &[]u8;
    fn asMutBytes(): []u8;
    fn asReadOnly(): IoVec;
    fn len(): usize;
}

export fn iovecsAsOsSlice(iov: &[]IoVec): &[]PosixIoVecConst;
export fn iovecsAsOsSliceMut(iov: []IoVecMut): []PosixIoVec;
export fn totalBytes(iovs: &[]IoVec): usize;
export fn gatherInto(iovs: &[]IoVec, dst: []u8): usize;
export fn scatterFrom(src: &[]u8, iovs: []IoVecMut): usize;

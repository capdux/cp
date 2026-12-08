// Type definitions for CP

import { RawFd, RawHandle, RawSocket, INVALID_RAW_FD, INVALID_RAW_HANDLE, INVALID_RAW_SOCKET, STDIN_FD, STDOUT_FD, STDERR_FD, IoErrorKind, IoError, IoCountResult, IoUnitResult, IoSlice, IoSliceMut, SeekFromTag, SeekFrom, ShutdownHow, DescriptorFlags, VirtualChannel, VirtualFdTable } from "./types.cp";
import { StdioKind, RawHandleOrSocketKind, RawHandleOrSocket, BorrowedHandleOrSocket, OwnedHandleOrSocket, Utf16EncodeResult, Utf8DecodeResult, encodeUtf8ToUtf16, decodeUtf16ToUtf8, WinConsoleBuffer } from "./windows.cp";
import { GripPlatform, RawGrip, BorrowedGrip, OwnedGrip, RawReadWriteGrip, BorrowedReadWriteGrip } from "./grip.cp";
import { RawReadable, RawWriteable } from "./raw.cp";
import { BorrowedReadable, BorrowedWriteable } from "./borrowed.cp";
import { OwnedReadable, OwnedWriteable } from "./owned.cp";
import { ReadHalf, WriteHalf, SplitHalves, splitReadWrite, ReadWriteStream, PipePair, copyBetweenGrips, copyLimitedBetweenGrips, BufferedGripReader, BufferedGripWriter } from "./read_write.cp";
import { FileGrip, TcpStreamGrip, ChildStdioSet, StdioHandle, StdioLock, LineWriterGrip, TakeGripReader, ChainGripReader } from "./adapters.cp";

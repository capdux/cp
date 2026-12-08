// Source: crates.io/io-extras@0.19.1 (https://github.com/sunfishcode/io-extras, Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT) | Upstream LOC: 3996 -> CP LOC: 3382 (84.6%)
// Pure CP port of sunfishcode/io-extras — unified cross-platform Grip, Raw/Borrowed/Owned Readable & Writeable,
// ReadHalf/WriteHalf, and Windows RawHandleOrSocket / Console UTF-8<->UTF-16 support.

pub import {
    RawFd,
    RawHandle,
    RawSocket,
    INVALID_RAW_FD,
    INVALID_RAW_HANDLE,
    INVALID_RAW_SOCKET,
    STDIN_FD,
    STDOUT_FD,
    STDERR_FD,
    IoErrorKind,
    IoError,
    IoCountResult,
    IoUnitResult,
    IoSlice,
    IoSliceMut,
    SeekFromTag,
    SeekFrom,
    ShutdownHow,
    DescriptorFlags,
    VirtualChannel,
    VirtualFdTable,
} from "./types.cp";

pub import {
    StdioKind,
    RawHandleOrSocketKind,
    RawHandleOrSocket,
    BorrowedHandleOrSocket,
    OwnedHandleOrSocket,
    Utf16EncodeResult,
    Utf8DecodeResult,
    encodeUtf8ToUtf16,
    decodeUtf16ToUtf8,
    WinConsoleBuffer,
} from "./windows.cp";

pub import {
    GripPlatform,
    RawGrip,
    BorrowedGrip,
    OwnedGrip,
    RawReadWriteGrip,
    BorrowedReadWriteGrip,
} from "./grip.cp";

pub import {
    RawReadable,
    RawWriteable,
} from "./raw.cp";

pub import {
    BorrowedReadable,
    BorrowedWriteable,
} from "./borrowed.cp";

pub import {
    OwnedReadable,
    OwnedWriteable,
} from "./owned.cp";

pub import {
    ReadHalf,
    WriteHalf,
    SplitHalves,
    splitReadWrite,
    ReadWriteStream,
    PipePair,
    copyBetweenGrips,
    copyLimitedBetweenGrips,
    BufferedGripReader,
    BufferedGripWriter,
} from "./read_write.cp";

pub import {
    FileGrip,
    TcpStreamGrip,
    ChildStdioSet,
    StdioHandle,
    StdioLock,
    LineWriterGrip,
    TakeGripReader,
    ChainGripReader,
} from "./adapters.cp";

// Type definitions for CP

import { cc_t, speed_t, tcflag_t, RawTermios, NCCS, VEOF, VEOL, VERASE, VINTR, VKILL, VMIN, VQUIT, VSTART, VSTOP, VSUSP, VTIME, BRKINT, ICRNL, IGNBRK, IGNCR, IGNPAR, INLCR, INPCK, ISTRIP, IXANY, IXOFF, IXON, PARMRK, OPOST, ONLCR, OCRNL, ONOCR, ONLRET, B0, B50, B75, B110, B134, B150, B200, B300, B600, B1200, B1800, B2400, B4800, B9600, B19200, B38400, CSIZE, CS5, CS6, CS7, CS8, CSTOPB, CREAD, PARENB, PARODD, HUPCL, CLOCAL, ECHO, ECHOE, ECHOK, ECHONL, ICANON, IEXTEN, ISIG, NOFLSH, TOSTOP, TCSANOW, TCSADRAIN, TCSAFLUSH, TCIFLUSH, TCIOFLUSH, TCOFLUSH, TCIOFF, TCION, TCOOFF, TCOON } from "./os/linux.cp";
import { RawFd, Pid, ffiTcgetattr, ffiTcsetattr, ffiTcsendbreak, ffiTcdrain, ffiTcflush, ffiTcflow, ffiTcgetsid, ffiCfmakeraw, ffiCfgetispeed, ffiCfgetospeed, ffiCfsetispeed, ffiCfsetospeed, ffiCfsetspeed } from "./ffi.cp";
export enum TermiosErrorKind {
    None,
    BadFileDescriptor,
    NotATty,
    InvalidArgument,
    Interrupted,
    IoFailure
}

export class TermiosError {
    kind: TermiosErrorKind,
    errno_code: i32,
    fn ok(): TermiosError;
    fn fromCode(rc: i32): TermiosError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class Termios {
    inner: RawTermios,
    fn zeroed(): Termios;
    fn defaultCooked(): Termios;
    fn fromFd(fd: RawFd): TermiosResult;
    fn eql(other: Termios): bool;
}

export class TermiosResult {
    ok: bool,
    value: Termios,
    err: TermiosError,
    fn success(v: Termios): TermiosResult;
    fn failure(e: TermiosError): TermiosResult;
}

export fn cfgetispeed(termios: &Termios): speed_t;
export fn cfgetospeed(termios: &Termios): speed_t;
export fn cfsetispeed(termios: &mut Termios, speed: speed_t): TermiosError;
export fn cfsetospeed(termios: &mut Termios, speed: speed_t): TermiosError;
export fn cfsetspeed(termios: &mut Termios, speed: speed_t): TermiosError;
export fn cfmakeraw(termios: &mut Termios);
export fn tcdrain(fd: RawFd): TermiosError;
export fn tcflow(fd: RawFd, action: i32): TermiosError;
export fn tcflush(fd: RawFd, queue_selector: i32): TermiosError;
export fn tcgetattr(fd: RawFd, termios: &mut Termios): TermiosError;
export fn tcsetattr(fd: RawFd, action: i32, termios: &Termios): TermiosError;
export fn tcgetsid(fd: RawFd): Pid;
export fn tcsendbreak(fd: RawFd, duration: i32): TermiosError;

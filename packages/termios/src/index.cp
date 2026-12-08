// Source: crates.io/termios@0.3.3 (https://github.com/dcuddeback/termios-rs, MIT) | Upstream LOC: 2076 -> CP LOC: 2124 (102.3%)
//
// Safe bindings for the POSIX termios API (`Termios`, `tcgetattr`, `tcsetattr`,
// `cfgetispeed`, `cfgetospeed`, `cfsetispeed`, `cfsetospeed`, `cfsetspeed`,
// `cfmakeraw`, `tcdrain`, `tcflow`, `tcflush`, `tcgetsid`, `tcsendbreak`).

const std = @import("std");

import {
    cc_t,
    speed_t,
    tcflag_t,
    RawTermios,
    NCCS,
    VEOF,
    VEOL,
    VERASE,
    VINTR,
    VKILL,
    VMIN,
    VQUIT,
    VSTART,
    VSTOP,
    VSUSP,
    VTIME,
    BRKINT,
    ICRNL,
    IGNBRK,
    IGNCR,
    IGNPAR,
    INLCR,
    INPCK,
    ISTRIP,
    IXANY,
    IXOFF,
    IXON,
    PARMRK,
    OPOST,
    ONLCR,
    OCRNL,
    ONOCR,
    ONLRET,
    B0,
    B50,
    B75,
    B110,
    B134,
    B150,
    B200,
    B300,
    B600,
    B1200,
    B1800,
    B2400,
    B4800,
    B9600,
    B19200,
    B38400,
    CSIZE,
    CS5,
    CS6,
    CS7,
    CS8,
    CSTOPB,
    CREAD,
    PARENB,
    PARODD,
    HUPCL,
    CLOCAL,
    ECHO,
    ECHOE,
    ECHOK,
    ECHONL,
    ICANON,
    IEXTEN,
    ISIG,
    NOFLSH,
    TOSTOP,
    TCSANOW,
    TCSADRAIN,
    TCSAFLUSH,
    TCIFLUSH,
    TCIOFLUSH,
    TCOFLUSH,
    TCIOFF,
    TCION,
    TCOOFF,
    TCOON,
} from "./os/linux.cp";

import {
    RawFd,
    Pid,
    ffiTcgetattr,
    ffiTcsetattr,
    ffiTcsendbreak,
    ffiTcdrain,
    ffiTcflush,
    ffiTcflow,
    ffiTcgetsid,
    ffiCfmakeraw,
    ffiCfgetispeed,
    ffiCfgetospeed,
    ffiCfsetispeed,
    ffiCfsetospeed,
    ffiCfsetspeed,
} from "./ffi.cp";

// Re-export POSIX root types and constants
export {
    cc_t,
    speed_t,
    tcflag_t,
    RawTermios,
    NCCS,
    VEOF,
    VEOL,
    VERASE,
    VINTR,
    VKILL,
    VMIN,
    VQUIT,
    VSTART,
    VSTOP,
    VSUSP,
    VTIME,
    BRKINT,
    ICRNL,
    IGNBRK,
    IGNCR,
    IGNPAR,
    INLCR,
    INPCK,
    ISTRIP,
    IXANY,
    IXOFF,
    IXON,
    PARMRK,
    OPOST,
    ONLCR,
    OCRNL,
    ONOCR,
    ONLRET,
    B0,
    B50,
    B75,
    B110,
    B134,
    B150,
    B200,
    B300,
    B600,
    B1200,
    B1800,
    B2400,
    B4800,
    B9600,
    B19200,
    B38400,
    CSIZE,
    CS5,
    CS6,
    CS7,
    CS8,
    CSTOPB,
    CREAD,
    PARENB,
    PARODD,
    HUPCL,
    CLOCAL,
    ECHO,
    ECHOE,
    ECHOK,
    ECHONL,
    ICANON,
    IEXTEN,
    ISIG,
    NOFLSH,
    TOSTOP,
    TCSANOW,
    TCSADRAIN,
    TCSAFLUSH,
    TCIFLUSH,
    TCIOFLUSH,
    TCOFLUSH,
    TCIOFF,
    TCION,
    TCOOFF,
    TCOON,
} from "./os/linux.cp";

export {
    RawFd,
    Pid,
    IOCTL_TCGETS,
    IOCTL_TCSETS,
    IOCTL_TCSETSW,
    IOCTL_TCSETSF,
    IOCTL_TCSBRK,
    IOCTL_TCXONC,
    IOCTL_TCFLSH,
    IOCTL_TIOCGSID,
} from "./ffi.cp";

/// Error set returned by POSIX termios operations.
pub enum TermiosErrorKind {
    None,
    BadFileDescriptor,
    NotATty,
    InvalidArgument,
    Interrupted,
    IoFailure,
}

/// Structured result for fallible termios operations.
pub struct TermiosError {
    pub kind: TermiosErrorKind,
    pub errno_code: i32,

    pub static fn ok(): TermiosError {
        return TermiosError{ kind: TermiosErrorKind.None, errno_code: 0 };
    }

    pub static fn fromCode(rc: i32): TermiosError {
        if (rc == 0) return TermiosError.ok();
        const code = if (rc < 0) -rc else rc;
        let kind = TermiosErrorKind.IoFailure;
        if (code == 9) {
            kind = TermiosErrorKind.BadFileDescriptor;
        } else if (code == 25) {
            kind = TermiosErrorKind.NotATty;
        } else if (code == 22) {
            kind = TermiosErrorKind.InvalidArgument;
        } else if (code == 4) {
            kind = TermiosErrorKind.Interrupted;
        }
        return TermiosError{ kind: kind, errno_code: code };
    }

    pub fn isOk(): bool {
        return _.kind == TermiosErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != TermiosErrorKind.None;
    }
}

/// Unix terminal I/O control structure wrapping the OS-specific `RawTermios`.
pub struct Termios {
    pub inner: RawTermios,

    pub static fn zeroed(): Termios {
        return Termios{ inner: RawTermios.zeroed() };
    }

    /// Creates a `Termios` structure with typical cooked-mode defaults.
    pub static fn defaultCooked(): Termios {
        let t = Termios.zeroed();
        t.inner.c_iflag = ICRNL | IXON;
        t.inner.c_oflag = OPOST | ONLCR;
        t.inner.c_cflag = CS8 | CREAD | HUPCL | B38400;
        t.inner.c_lflag = ISIG | ICANON | ECHO | ECHOE | ECHOK | IEXTEN;
        t.inner.c_cc[VINTR] = 3;
        t.inner.c_cc[VQUIT] = 28;
        t.inner.c_cc[VERASE] = 127;
        t.inner.c_cc[VKILL] = 21;
        t.inner.c_cc[VEOF] = 4;
        t.inner.c_cc[VSTART] = 17;
        t.inner.c_cc[VSTOP] = 19;
        t.inner.c_cc[VSUSP] = 26;
        t.inner.c_cc[VMIN] = 1;
        t.inner.c_cc[VTIME] = 0;
        t.inner.c_ispeed = B38400;
        t.inner.c_ospeed = B38400;
        return t;
    }

    /// Creates a `Termios` structure from an open terminal file descriptor.
    pub static fn fromFd(fd: RawFd): TermiosResult {
        let t = Termios.zeroed();
        const err = tcgetattr(fd, &t);
        if (err.isErr()) return TermiosResult.failure(err);
        return TermiosResult.success(t);
    }

    pub fn eql(other: Termios): bool {
        if (_.inner.c_iflag != other.inner.c_iflag) return false;
        if (_.inner.c_oflag != other.inner.c_oflag) return false;
        if (_.inner.c_cflag != other.inner.c_cflag) return false;
        if (_.inner.c_lflag != other.inner.c_lflag) return false;
        for (i of 0..NCCS) {
            if (_.inner.c_cc[i] != other.inner.c_cc[i]) return false;
        }
        return true;
    }
}

pub struct TermiosResult {
    pub ok: bool,
    pub value: Termios,
    pub err: TermiosError,

    pub static fn success(v: Termios): TermiosResult {
        return TermiosResult{ ok: true, value: v, err: TermiosError.ok() };
    }

    pub static fn failure(e: TermiosError): TermiosResult {
        return TermiosResult{ ok: false, value: Termios.zeroed(), err: e };
    }
}

/// Gets the input baud rate stored in a `Termios` structure.
pub fn cfgetispeed(termios: *const Termios): speed_t {
    return ffiCfgetispeed(&termios.inner);
}

/// Gets the output baud rate stored in a `Termios` structure.
pub fn cfgetospeed(termios: *const Termios): speed_t {
    return ffiCfgetospeed(&termios.inner);
}

/// Sets the input baud rate on a `Termios` structure.
pub fn cfsetispeed(termios: *Termios, speed: speed_t): TermiosError {
    return TermiosError.fromCode(ffiCfsetispeed(&termios.inner, speed));
}

/// Sets the output baud rate on a `Termios` structure.
pub fn cfsetospeed(termios: *Termios, speed: speed_t): TermiosError {
    return TermiosError.fromCode(ffiCfsetospeed(&termios.inner, speed));
}

/// Sets both input and output baud rates on a `Termios` structure.
pub fn cfsetspeed(termios: *Termios, speed: speed_t): TermiosError {
    return TermiosError.fromCode(ffiCfsetspeed(&termios.inner, speed));
}

/// Sets flags to disable all input and output processing (raw mode).
pub fn cfmakeraw(termios: *Termios) {
    ffiCfmakeraw(&termios.inner);
}

/// Blocks until all output written to the file descriptor is transmitted.
pub fn tcdrain(fd: RawFd): TermiosError {
    return TermiosError.fromCode(ffiTcdrain(fd));
}

/// Suspends or restarts transmission or reception of data.
pub fn tcflow(fd: RawFd, action: i32): TermiosError {
    return TermiosError.fromCode(ffiTcflow(fd, action));
}

/// Discards data waiting in the terminal device's buffers.
pub fn tcflush(fd: RawFd, queue_selector: i32): TermiosError {
    return TermiosError.fromCode(ffiTcflush(fd, queue_selector));
}

/// Populates a `Termios` structure with parameters associated with a terminal.
pub fn tcgetattr(fd: RawFd, termios: *Termios): TermiosError {
    return TermiosError.fromCode(ffiTcgetattr(fd, &termios.inner));
}

/// Sets a terminal device's parameters.
pub fn tcsetattr(fd: RawFd, action: i32, termios: *const Termios): TermiosError {
    return TermiosError.fromCode(ffiTcsetattr(fd, action, &termios.inner));
}

/// Returns the process group ID of the controlling terminal's session.
pub fn tcgetsid(fd: RawFd): Pid {
    return ffiTcgetsid(fd);
}

/// Transmits data to generate a break condition.
pub fn tcsendbreak(fd: RawFd, duration: i32): TermiosError {
    return TermiosError.fromCode(ffiTcsendbreak(fd, duration));
}

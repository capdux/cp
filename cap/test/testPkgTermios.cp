// Tests for termios (crates.io/termios@0.3.3)
const std = @import("std");
import {
    Termios,
    TermiosErrorKind,
    B0,
    B9600,
    B19200,
    B38400,
    CSIZE,
    CS8,
    CREAD,
    CLOCAL,
    PARENB,
    ICANON,
    ECHO,
    ECHOE,
    ECHOK,
    ECHONL,
    ISIG,
    IEXTEN,
    OPOST,
    ICRNL,
    IXON,
    VMIN,
    VTIME,
    TCSANOW,
    TCIFLUSH,
    TCOON,
    cfgetispeed,
    cfgetospeed,
    cfsetispeed,
    cfsetospeed,
    cfsetspeed,
    cfmakeraw,
    tcgetattr,
    tcsetattr,
    tcflush,
    tcflow,
    tcdrain,
    tcsendbreak,
    tcgetsid,
} from "termios";

fn main(): !void {
    // 1. Default cooked mode and baud rate getters/setters
    let t = Termios.defaultCooked();
    if (cfgetispeed(&t) != B38400) return error.WrongInitialISpeed;
    if (cfgetospeed(&t) != B38400) return error.WrongInitialOSpeed;

    if (cfsetispeed(&t, B9600).isErr()) return error.SetISpeedFailed;
    if (cfgetispeed(&t) != B9600) return error.GetISpeedMismatch;

    if (cfsetospeed(&t, B19200).isErr()) return error.SetOSpeedFailed;
    if (cfgetospeed(&t) != B19200) return error.GetOSpeedMismatch;

    if (cfsetspeed(&t, B9600).isErr()) return error.SetSpeedFailed;
    if (cfgetispeed(&t) != B9600 || cfgetospeed(&t) != B9600) return error.SetSpeedMismatch;

    // Invalid baud rate should return InvalidArgument
    const bad_speed = cfsetspeed(&t, 0x7fff_ffff);
    if (!bad_speed.isErr() || bad_speed.kind != TermiosErrorKind.InvalidArgument) {
        return error.ExpectedInvalidSpeed;
    }

    // 2. cfmakeraw disables canonical/echo/output processing and sets CS8 + VMIN=1, VTIME=0
    let raw = Termios.defaultCooked();
    cfmakeraw(&raw);
    if ((raw.inner.c_iflag & (ICRNL | IXON)) != 0) return error.RawIFlagNotCleared;
    if ((raw.inner.c_oflag & OPOST) != 0) return error.RawOFlagNotCleared;
    if ((raw.inner.c_lflag & (ICANON | ECHO | ECHONL | ISIG | IEXTEN)) != 0) return error.RawLFlagNotCleared;
    if ((raw.inner.c_cflag & CSIZE) != CS8) return error.RawNotCS8;
    if ((raw.inner.c_cflag & PARENB) != 0) return error.RawParityNotCleared;
    if (raw.inner.c_cc[VMIN] != 1 || raw.inner.c_cc[VTIME] != 0) return error.RawVminVtimeWrong;

    // 3. Serial port flag manipulation + equality
    let s1 = Termios.zeroed();
    s1.inner.c_cflag |= CREAD | CLOCAL | CS8;
    s1.inner.c_cc[VMIN] = 0;
    s1.inner.c_cc[VTIME] = 0;
    let s2 = s1;
    if (!s1.eql(s2)) return error.TermiosEqlFailed;
    s2.inner.c_cc[VMIN] = 1;
    if (s1.eql(s2)) return error.TermiosNeqFailed;

    // 4. Error handling on invalid fd (-1)
    const r_from = Termios.fromFd(-1);
    if (r_from.ok || r_from.err.kind != TermiosErrorKind.BadFileDescriptor) {
        return error.ExpectedBadFd;
    }
    if (!tcsetattr(-1, TCSANOW, &raw).isErr()) return error.ExpectedTcsetattrErr;
    if (!tcsetattr(0, 999, &raw).isErr()) return error.ExpectedInvalidAction;
    if (!tcflush(-1, TCIFLUSH).isErr()) return error.ExpectedTcflushErr;
    if (!tcflow(-1, TCOON).isErr()) return error.ExpectedTcflowErr;
    if (!tcdrain(-1).isErr()) return error.ExpectedTcdrainErr;
    if (!tcsendbreak(-1, 0).isErr()) return error.ExpectedTcsendbreakErr;
    if (tcgetsid(-1) != -1) return error.ExpectedTcgetsidNeg1;
}

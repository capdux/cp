// Low-level POSIX/Linux termios ioctl & speed/raw helpers (crates.io/termios@0.3.3)
const std = @import("std");
import {
    cc_t,
    speed_t,
    tcflag_t,
    RawTermios,
    NCCS,
    CBAUD,
    CBAUDEX,
    CSIZE,
    CS8,
    PARENB,
    IGNBRK,
    BRKINT,
    PARMRK,
    ISTRIP,
    INLCR,
    IGNCR,
    ICRNL,
    IXON,
    OPOST,
    ECHO,
    ECHONL,
    ICANON,
    ISIG,
    IEXTEN,
    VMIN,
    VTIME,
    TCSANOW,
    TCSADRAIN,
    TCSAFLUSH,
    TCIFLUSH,
    TCOFLUSH,
    TCIOFLUSH,
    TCOOFF,
    TCOON,
    TCIOFF,
    TCION,
    B0,
    B38400,
    B57600,
    B4000000,
} from "./os/linux.cp";

pub type RawFd = i32;
pub type Pid = i32;

// Linux termios ioctl request codes
pub const IOCTL_TCGETS: u32 = 0x5401;
pub const IOCTL_TCSETS: u32 = 0x5402;
pub const IOCTL_TCSETSW: u32 = 0x5403;
pub const IOCTL_TCSETSF: u32 = 0x5404;
pub const IOCTL_TCSBRK: u32 = 0x5409;
pub const IOCTL_TCXONC: u32 = 0x540A;
pub const IOCTL_TCFLSH: u32 = 0x540B;
pub const IOCTL_TIOCGSID: u32 = 0x5429;

fn isValidSpeed(speed: speed_t): bool {
    if (speed <= B38400) return true;
    if (speed >= B57600 && speed <= B4000000) return true;
    return false;
}

fn ioctlResult(rc: usize): i32 {
    const signed: isize = @bitCast(rc);
    if (signed < 0 && signed >= -4095) {
        return @intCast(signed);
    }
    return 0;
}

pub fn ffiTcgetattr(fd: RawFd, termios_p: *RawTermios): i32 {
    if (fd < 0) return -9; // EBADF
    const ptr: usize = unsafe { @intFromPtr(termios_p) };
    const rc = std.os.linux.ioctl(fd, IOCTL_TCGETS, ptr);
    return ioctlResult(rc);
}

pub fn ffiTcsetattr(fd: RawFd, optional_actions: i32, termios_p: *const RawTermios): i32 {
    if (fd < 0) return -9; // EBADF
    let req: u32 = IOCTL_TCSETS;
    if (optional_actions == TCSANOW) {
        req = IOCTL_TCSETS;
    } else if (optional_actions == TCSADRAIN) {
        req = IOCTL_TCSETSW;
    } else if (optional_actions == TCSAFLUSH) {
        req = IOCTL_TCSETSF;
    } else {
        return -22; // EINVAL
    }
    const ptr: usize = unsafe { @intFromPtr(termios_p) };
    const rc = std.os.linux.ioctl(fd, req, ptr);
    return ioctlResult(rc);
}

pub fn ffiTcsendbreak(fd: RawFd, duration: i32): i32 {
    if (fd < 0) return -9;
    const arg: usize = if (duration <= 0) 0 else @intCast(duration);
    const rc = std.os.linux.ioctl(fd, IOCTL_TCSBRK, arg);
    return ioctlResult(rc);
}

pub fn ffiTcdrain(fd: RawFd): i32 {
    if (fd < 0) return -9;
    const rc = std.os.linux.ioctl(fd, IOCTL_TCSBRK, 1);
    return ioctlResult(rc);
}

pub fn ffiTcflush(fd: RawFd, queue_selector: i32): i32 {
    if (fd < 0) return -9;
    if (queue_selector != TCIFLUSH && queue_selector != TCOFLUSH && queue_selector != TCIOFLUSH) {
        return -22; // EINVAL
    }
    const rc = std.os.linux.ioctl(fd, IOCTL_TCFLSH, @intCast(queue_selector));
    return ioctlResult(rc);
}

pub fn ffiTcflow(fd: RawFd, action: i32): i32 {
    if (fd < 0) return -9;
    if (action != TCOOFF && action != TCOON && action != TCIOFF && action != TCION) {
        return -22; // EINVAL
    }
    const rc = std.os.linux.ioctl(fd, IOCTL_TCXONC, @intCast(action));
    return ioctlResult(rc);
}

pub fn ffiTcgetsid(fd: RawFd): Pid {
    if (fd < 0) return -1;
    let sid: i32 = 0;
    const ptr: usize = unsafe { @intFromPtr(&sid) };
    const rc = std.os.linux.ioctl(fd, IOCTL_TIOCGSID, ptr);
    if (ioctlResult(rc) != 0) return -1;
    return sid;
}

/// Equivalent of glibc `cfmakeraw()`.
pub fn ffiCfmakeraw(t: *RawTermios) {
    const iflag_mask: tcflag_t = IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON;
    const lflag_mask: tcflag_t = ECHO | ECHONL | ICANON | ISIG | IEXTEN;
    const cflag_mask: tcflag_t = CSIZE | PARENB;
    t.c_iflag &= ~iflag_mask;
    t.c_oflag &= ~OPOST;
    t.c_lflag &= ~lflag_mask;
    t.c_cflag &= ~cflag_mask;
    t.c_cflag |= CS8;
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
}

pub fn ffiCfgetispeed(t: *const RawTermios): speed_t {
    return t.c_cflag & (CBAUD | CBAUDEX);
}

pub fn ffiCfgetospeed(t: *const RawTermios): speed_t {
    return t.c_cflag & (CBAUD | CBAUDEX);
}

pub fn ffiCfsetispeed(t: *RawTermios, speed: speed_t): i32 {
    if (!isValidSpeed(speed)) return -22; // EINVAL
    t.c_ispeed = speed;
    if (speed != B0) {
        t.c_cflag &= ~(CBAUD | CBAUDEX);
        t.c_cflag |= speed;
    }
    return 0;
}

pub fn ffiCfsetospeed(t: *RawTermios, speed: speed_t): i32 {
    if (!isValidSpeed(speed)) return -22; // EINVAL
    t.c_ospeed = speed;
    t.c_cflag &= ~(CBAUD | CBAUDEX);
    t.c_cflag |= speed;
    return 0;
}

pub fn ffiCfsetspeed(t: *RawTermios, speed: speed_t): i32 {
    const r = ffiCfsetospeed(t, speed);
    if (r != 0) return r;
    t.c_ispeed = speed;
    return 0;
}

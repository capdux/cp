// packages/unenv/src/os.cp
// Node.js `os` module polyfill & POSIX errno/signal/priority constants (runtime/node/os).

const std = @import("std");

pub const EOL: []const u8 = "\n";
pub const DEV_NULL: []const u8 = "/dev/null";

pub const OsErrno = struct {
    pub const E2BIG: i32 = 7;
    pub const EACCES: i32 = 13;
    pub const EADDRINUSE: i32 = 98;
    pub const EADDRNOTAVAIL: i32 = 99;
    pub const EAFNOSUPPORT: i32 = 97;
    pub const EAGAIN: i32 = 11;
    pub const EALREADY: i32 = 114;
    pub const EBADF: i32 = 9;
    pub const EBADMSG: i32 = 74;
    pub const EBUSY: i32 = 16;
    pub const ECANCELED: i32 = 125;
    pub const ECHILD: i32 = 10;
    pub const ECONNABORTED: i32 = 103;
    pub const ECONNREFUSED: i32 = 111;
    pub const ECONNRESET: i32 = 104;
    pub const EDEADLK: i32 = 35;
    pub const EDESTADDRREQ: i32 = 89;
    pub const EDOM: i32 = 33;
    pub const EDQUOT: i32 = 122;
    pub const EEXIST: i32 = 17;
    pub const EFAULT: i32 = 14;
    pub const EFBIG: i32 = 27;
    pub const EHOSTUNREACH: i32 = 113;
    pub const EIDRM: i32 = 43;
    pub const EILSEQ: i32 = 84;
    pub const EINPROGRESS: i32 = 115;
    pub const EINTR: i32 = 4;
    pub const EINVAL: i32 = 22;
    pub const EIO: i32 = 5;
    pub const EISCONN: i32 = 106;
    pub const EISDIR: i32 = 21;
    pub const ELOOP: i32 = 40;
    pub const EMFILE: i32 = 24;
    pub const EMLINK: i32 = 31;
    pub const EMSGSIZE: i32 = 90;
    pub const EMULTIHOP: i32 = 72;
    pub const ENAMETOOLONG: i32 = 36;
    pub const ENETDOWN: i32 = 100;
    pub const ENETRESET: i32 = 102;
    pub const ENETUNREACH: i32 = 101;
    pub const ENFILE: i32 = 23;
    pub const ENOBUFS: i32 = 105;
    pub const ENODATA: i32 = 61;
    pub const ENODEV: i32 = 19;
    pub const ENOENT: i32 = 2;
    pub const ENOEXEC: i32 = 8;
    pub const ENOLCK: i32 = 37;
    pub const ENOLINK: i32 = 67;
    pub const ENOMEM: i32 = 12;
    pub const ENOMSG: i32 = 42;
    pub const ENOPROTOOPT: i32 = 92;
    pub const ENOSPC: i32 = 28;
    pub const ENOSR: i32 = 63;
    pub const ENOSTR: i32 = 60;
    pub const ENOSYS: i32 = 38;
    pub const ENOTCONN: i32 = 107;
    pub const ENOTDIR: i32 = 20;
    pub const ENOTEMPTY: i32 = 39;
    pub const ENOTSOCK: i32 = 88;
    pub const ENOTSUP: i32 = 95;
    pub const ENOTTY: i32 = 25;
    pub const ENXIO: i32 = 6;
    pub const EOPNOTSUPP: i32 = 95;
    pub const EOVERFLOW: i32 = 75;
    pub const EPERM: i32 = 1;
    pub const EPIPE: i32 = 32;
    pub const EPROTO: i32 = 71;
    pub const EPROTONOSUPPORT: i32 = 93;
    pub const EPROTOTYPE: i32 = 91;
    pub const ERANGE: i32 = 34;
    pub const EROFS: i32 = 30;
    pub const ESPIPE: i32 = 29;
    pub const ESRCH: i32 = 3;
    pub const ESTALE: i32 = 116;
    pub const ETIME: i32 = 62;
    pub const ETIMEDOUT: i32 = 110;
    pub const ETXTBSY: i32 = 26;
    pub const EWOULDBLOCK: i32 = 11;
    pub const EXDEV: i32 = 18;
};

pub const OsSignals = struct {
    pub const SIGHUP: i32 = 1;
    pub const SIGINT: i32 = 2;
    pub const SIGQUIT: i32 = 3;
    pub const SIGILL: i32 = 4;
    pub const SIGTRAP: i32 = 5;
    pub const SIGABRT: i32 = 6;
    pub const SIGBUS: i32 = 7;
    pub const SIGFPE: i32 = 8;
    pub const SIGKILL: i32 = 9;
    pub const SIGUSR1: i32 = 10;
    pub const SIGSEGV: i32 = 11;
    pub const SIGUSR2: i32 = 12;
    pub const SIGPIPE: i32 = 13;
    pub const SIGALRM: i32 = 14;
    pub const SIGTERM: i32 = 15;
    pub const SIGCHLD: i32 = 17;
    pub const SIGCONT: i32 = 18;
    pub const SIGSTOP: i32 = 19;
    pub const SIGTSTP: i32 = 20;
    pub const SIGTTIN: i32 = 21;
    pub const SIGTTOU: i32 = 22;
    pub const SIGURG: i32 = 23;
    pub const SIGXCPU: i32 = 24;
    pub const SIGXFSZ: i32 = 25;
    pub const SIGVTALRM: i32 = 26;
    pub const SIGPROF: i32 = 27;
    pub const SIGWINCH: i32 = 28;
    pub const SIGIO: i32 = 29;
    pub const SIGPWR: i32 = 30;
    pub const SIGSYS: i32 = 31;
};

pub const OsPriority = struct {
    pub const PRIORITY_LOW: i32 = 19;
    pub const PRIORITY_BELOW_NORMAL: i32 = 10;
    pub const PRIORITY_NORMAL: i32 = 0;
    pub const PRIORITY_ABOVE_NORMAL: i32 = -7;
    pub const PRIORITY_HIGH: i32 = -14;
    pub const PRIORITY_HIGHEST: i32 = -20;
};

pub const OsDlopen = struct {
    pub const RTLD_LAZY: i32 = 1;
    pub const RTLD_NOW: i32 = 2;
    pub const RTLD_GLOBAL: i32 = 256;
    pub const RTLD_LOCAL: i32 = 0;
    pub const RTLD_DEEPBIND: i32 = 8;
};

pub const CpuTimes = struct {
    user: u64 = 0,
    nice: u64 = 0,
    sys: u64 = 0,
    idle: u64 = 0,
    irq: u64 = 0,
};

pub const CpuInfo = struct {
    model: []const u8 = "unenv-virtual-cpu",
    speed: u32 = 2400,
    times: CpuTimes = .{},
};

pub const UserInfo = struct {
    uid: i32 = -1,
    gid: i32 = -1,
    username: []const u8 = "",
    homedir: []const u8 = "/",
    shell: ([]const u8)? = null,
};

pub fn platform(): []const u8 {
    return "linux";
}

pub fn arch(): []const u8 {
    return "x64";
}

pub fn machine(): []const u8 {
    return "x86_64";
}

pub fn endianness(): []const u8 {
    return "LE";
}

pub fn osType(): []const u8 {
    return "Linux";
}

pub fn release(): []const u8 {
    return "0.0.0";
}

pub fn version(): []const u8 {
    return "unenv";
}

pub fn hostname(): []const u8 {
    return "localhost";
}

pub fn homedir(): []const u8 {
    return "/";
}

pub fn tmpdir(): []const u8 {
    return "/tmp";
}

pub fn totalmem(): u64 {
    return 0;
}

pub fn freemem(): u64 {
    return 0;
}

pub fn uptime(): u64 {
    return 0;
}

pub fn availableParallelism(): usize {
    return 1;
}

pub fn loadavg(): [3]f64 {
    return [0.0, 0.0, 0.0];
}

pub fn userInfo(): UserInfo {
    return .{};
}

pub fn signalName(sig: i32): []const u8 {
    return switch (sig) {
        1 => "SIGHUP",
        2 => "SIGINT",
        3 => "SIGQUIT",
        6 => "SIGABRT",
        9 => "SIGKILL",
        11 => "SIGSEGV",
        13 => "SIGPIPE",
        14 => "SIGALRM",
        15 => "SIGTERM",
        else => "SIGUNKNOWN",
    };
}

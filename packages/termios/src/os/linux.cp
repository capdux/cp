// OS-specific termios definitions for linux (crates.io/termios@0.3.3)


pub type cc_t = u8;
pub type speed_t = u32;
pub type tcflag_t = u32;

pub struct RawTermios {
    pub c_iflag: tcflag_t,
    pub c_oflag: tcflag_t,
    pub c_cflag: tcflag_t,
    pub c_lflag: tcflag_t,
    pub c_line: cc_t,
    pub c_cc: [NCCS]cc_t,
    pub c_ispeed: speed_t,
    pub c_ospeed: speed_t,

    pub static fn zeroed(): RawTermios {
        return RawTermios{
            c_iflag: 0,
            c_oflag: 0,
            c_cflag: 0,
            c_lflag: 0,
            c_line: 0,
            c_cc: @splat(0),
            c_ispeed: 0,
            c_ospeed: 0,
        };
    }
}

pub const NCCS: usize = 32;

// c_cc characters
pub const VINTR: usize = 0;
pub const VQUIT: usize = 1;
pub const VERASE: usize = 2;
pub const VKILL: usize = 3;
pub const VEOF: usize = 4;
pub const VTIME: usize = 5;
pub const VMIN: usize = 6;
pub const VSWTC: usize = 7;
pub const VSTART: usize = 8;
pub const VSTOP: usize = 9;
pub const VSUSP: usize = 10;
pub const VEOL: usize = 11;
pub const VREPRINT: usize = 12;
pub const VDISCARD: usize = 13;
pub const VWERASE: usize = 14;
pub const VLNEXT: usize = 15;
pub const VEOL2: usize = 16;

// c_iflag bits
pub const IGNBRK: tcflag_t = 0x0001;
pub const BRKINT: tcflag_t = 0x0002;
pub const IGNPAR: tcflag_t = 0x0004;
pub const PARMRK: tcflag_t = 0x0008;
pub const INPCK: tcflag_t = 0x0010;
pub const ISTRIP: tcflag_t = 0x0020;
pub const INLCR: tcflag_t = 0x0040;
pub const IGNCR: tcflag_t = 0x0080;
pub const ICRNL: tcflag_t = 0x0100;
pub const IUCLC: tcflag_t = 0x0200;
pub const IXON: tcflag_t = 0x0400;
pub const IXANY: tcflag_t = 0x0800;
pub const IXOFF: tcflag_t = 0x1000;
pub const IMAXBEL: tcflag_t = 0x2000;
pub const IUTF8: tcflag_t = 0x4000;

// c_oflag bits
pub const OPOST: tcflag_t = 0x0001;
pub const OLCUC: tcflag_t = 0x0002;
pub const ONLCR: tcflag_t = 0x0004;
pub const OCRNL: tcflag_t = 0x0008;
pub const ONOCR: tcflag_t = 0x0010;
pub const ONLRET: tcflag_t = 0x0020;
pub const OFILL: tcflag_t = 0x0040;
pub const OFDEL: tcflag_t = 0x0080;
pub const NLDLY: tcflag_t = 0x0100;
pub const NL0: tcflag_t = 0x0000;
pub const NL1: tcflag_t = 0x0100;
pub const CRDLY: tcflag_t = 0x0600;
pub const CR0: tcflag_t = 0x0000;
pub const CR1: tcflag_t = 0x0200;
pub const CR2: tcflag_t = 0x0400;
pub const CR3: tcflag_t = 0x0600;
pub const TABDLY: tcflag_t = 0x1800;
pub const TAB0: tcflag_t = 0x0000;
pub const TAB1: tcflag_t = 0x0800;
pub const TAB2: tcflag_t = 0x1000;
pub const TAB3: tcflag_t = 0x1800;
pub const BSDLY: tcflag_t = 0x2000;
pub const BS0: tcflag_t = 0x0000;
pub const BS1: tcflag_t = 0x2000;
pub const FFDLY: tcflag_t = 0x8000;
pub const FF0: tcflag_t = 0x0000;
pub const FF1: tcflag_t = 0x8000;
pub const VTDLY: tcflag_t = 0x4000;
pub const VT0: tcflag_t = 0x0000;
pub const VT1: tcflag_t = 0x4000;
pub const XTABS: tcflag_t = 0x1800;

// c_cflag bits
pub const CBAUD: tcflag_t = 0x100f;
pub const CSIZE: tcflag_t = 0x0030;
pub const CS5: tcflag_t = 0x0000;
pub const CS6: tcflag_t = 0x0010;
pub const CS7: tcflag_t = 0x0020;
pub const CS8: tcflag_t = 0x0030;
pub const CSTOPB: tcflag_t = 0x0040;
pub const CREAD: tcflag_t = 0x0080;
pub const PARENB: tcflag_t = 0x0100;
pub const PARODD: tcflag_t = 0x0200;
pub const HUPCL: tcflag_t = 0x0400;
pub const CLOCAL: tcflag_t = 0x0800;
pub const CBAUDEX: tcflag_t = 0x1000;
pub const CIBAUD: tcflag_t = 0x100f0000;
pub const CMSPAR: tcflag_t = 0x40000000;
pub const CRTSCTS: tcflag_t = 0x80000000;

// c_lflag bits
pub const ISIG: tcflag_t = 0x0001;
pub const ICANON: tcflag_t = 0x0002;
pub const XCASE: tcflag_t = 0x0004;
pub const ECHO: tcflag_t = 0x0008;
pub const ECHOE: tcflag_t = 0x0010;
pub const ECHOK: tcflag_t = 0x0020;
pub const ECHONL: tcflag_t = 0x0040;
pub const NOFLSH: tcflag_t = 0x0080;
pub const TOSTOP: tcflag_t = 0x0100;
pub const ECHOCTL: tcflag_t = 0x0200;
pub const ECHOPRT: tcflag_t = 0x0400;
pub const ECHOKE: tcflag_t = 0x0800;
pub const FLUSHO: tcflag_t = 0x1000;
pub const PENDIN: tcflag_t = 0x4000;
pub const IEXTEN: tcflag_t = 0x8000;
pub const EXTPROC: tcflag_t = 0x00010000;

// baud rates
pub const B0: speed_t = 0x0000;
pub const B50: speed_t = 0x0001;
pub const B75: speed_t = 0x0002;
pub const B110: speed_t = 0x0003;
pub const B134: speed_t = 0x0004;
pub const B150: speed_t = 0x0005;
pub const B200: speed_t = 0x0006;
pub const B300: speed_t = 0x0007;
pub const B600: speed_t = 0x0008;
pub const B1200: speed_t = 0x0009;
pub const B1800: speed_t = 0x000a;
pub const B2400: speed_t = 0x000b;
pub const B4800: speed_t = 0x000c;
pub const B9600: speed_t = 0x000d;
pub const B19200: speed_t = 0x000e;
pub const B38400: speed_t = 0x000f;
pub const EXTA: speed_t = B19200;
pub const EXTB: speed_t = B38400;
pub const B57600: speed_t = 0x1001;
pub const B115200: speed_t = 0x1002;
pub const B230400: speed_t = 0x1003;
pub const B460800: speed_t = 0x1004;
pub const B500000: speed_t = 0x1005;
pub const B576000: speed_t = 0x1006;
pub const B921600: speed_t = 0x1007;
pub const B1000000: speed_t = 0x1008;
pub const B1152000: speed_t = 0x1009;
pub const B1500000: speed_t = 0x100a;
pub const B2000000: speed_t = 0x100b;
pub const B2500000: speed_t = 0x100c;
pub const B3000000: speed_t = 0x100d;
pub const B3500000: speed_t = 0x100e;
pub const B4000000: speed_t = 0x100f;

// tcflow()
pub const TCOOFF: i32 = 0;
pub const TCOON: i32 = 1;
pub const TCIOFF: i32 = 2;
pub const TCION: i32 = 3;

// tcflush()
pub const TCIFLUSH: i32 = 0;
pub const TCOFLUSH: i32 = 1;
pub const TCIOFLUSH: i32 = 2;

// tcsetattr()
pub const TCSANOW: i32 = 0;
pub const TCSADRAIN: i32 = 1;
pub const TCSAFLUSH: i32 = 2;

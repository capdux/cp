# termios@0.3.3 (Agent Quickref)

> Safe bindings for the POSIX termios API across Unix operating systems | License: MIT
> Import: `import { ... } from "termios";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TermiosErrorKind`

## Functions
- `export fn cfgetispeed(termios: &Termios): speed_t;`
- `export fn cfgetospeed(termios: &Termios): speed_t;`
- `export fn cfsetispeed(termios: &mut Termios, speed: speed_t): TermiosError;`
- `export fn cfsetospeed(termios: &mut Termios, speed: speed_t): TermiosError;`
- `export fn cfsetspeed(termios: &mut Termios, speed: speed_t): TermiosError;`
- `export fn cfmakeraw(termios: &mut Termios);`
- `export fn tcdrain(fd: RawFd): TermiosError;`
- `export fn tcflow(fd: RawFd, action: i32): TermiosError;`
- `export fn tcflush(fd: RawFd, queue_selector: i32): TermiosError;`
- `export fn tcgetattr(fd: RawFd, termios: &mut Termios): TermiosError;`
- `export fn tcsetattr(fd: RawFd, action: i32, termios: &Termios): TermiosError;`
- `export fn tcgetsid(fd: RawFd): Pid;`
- `export fn tcsendbreak(fd: RawFd, duration: i32): TermiosError;`

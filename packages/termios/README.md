[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# termios

> Version: `0.3.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safe bindings for the POSIX termios API across Unix operating systems

## Install & Import

```bash
cap add termios
```

```cp
import { cfgetispeed } from "termios";
```

## Core Exported API

- `export enum TermiosErrorKind`
- `export class TermiosError`
- `export class Termios`
- `export class TermiosResult`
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

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`termios@0.3.3`) (https://github.com/dcuddeback/termios-rs), License: MIT

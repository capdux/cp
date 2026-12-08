[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# termios

> 版本：`0.3.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe bindings for the POSIX termios API across Unix operating systems

## 安装与导入

```bash
cap add termios
```

```cp
import { cfgetispeed } from "termios";
```

## 核心导出 API

- `export enum TermiosErrorKind`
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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`termios@0.3.3`)，许可证：MIT

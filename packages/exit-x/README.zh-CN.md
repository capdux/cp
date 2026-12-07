[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# exit-x

> 版本：`0.2.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A replacement for process.exit that ensures stdio are fully drained before exiting (npm exit-x 1:1 port in pure CP)

## 安装与导入

```bash
cap add exit-x
```

```cp
import { drainAndExit } from "exit-x";
```

## 核心导出 API

- `export fn drainAndExit(exit_code: u8, streams: &mut []ExitStream, ctx: &mut ExitXContext): bool;`
- `export fn exitDefaultStdio(exit_code: u8, ctx: &mut ExitXContext): bool;`
- `export fn exitWithHook(exit_code: u8, streams: &mut []ExitStream, ctx: &mut ExitXContext): u8;`
- `export fn isAllDrained(streams: &[]ExitStream): bool;`
- `export fn exitNow(exit_code: u8): noreturn;`

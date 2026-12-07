[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# exit

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A replacement for process.exit that ensures stdio are fully drained before exiting (npm exit 1:1 port in pure CP)

## 安装与导入

```bash
cap add exit
```

```cp
import { exitWithStreams } from "exit";
```

## 核心导出 API

- `export fn exitWithStreams(exit_code: u8, streams: &mut []ExitStream, state: &mut ExitState): bool;`
- `export fn exit(exit_code: u8): noreturn;`

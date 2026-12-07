[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# vtparse

> 版本：`0.7.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

DEC ANSI / ECMA-48 virtual terminal escape sequence parser state machine with UTF-8 support

## 安装与导入

```bash
cap add vtparse
```

```cp
import { lookup } from "vtparse";
```

## 核心导出 API

- `export fn lookup(state: VTParseState, b: u8): LookupResult;`
- `export fn lookupEntry(state: VTParseState): VTParseAction;`
- `export fn lookupExit(state: VTParseState): VTParseAction;`

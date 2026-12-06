[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# w3c-keyname

> 版本：`2.2.8` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get a KeyboardEvent.key-style string from a key event (npm w3c-keyname 1:1 port in pure CP)

## 安装与导入

```bash
cap add w3c-keyname
```

```cp
import { buildBaseTable } from "w3c-keyname";
```

## 核心导出 API

- `export fn buildBaseTable(): [256](&[]u8)?;`
- `export fn buildShiftTable(): [256](&[]u8)?;`
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn baseKeyName(code: u16): (&[]u8)?;`
- `export fn shiftKeyName(code: u16): (&[]u8)?;`
- `export fn keyNameWithPlatform(event: KeyEvent, platform: PlatformFlags): &[]u8;`
- `export fn keyName(event: KeyEvent): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`w3c-keyname@2.2.8`)，许可证：MIT

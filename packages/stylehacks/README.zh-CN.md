[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# stylehacks

> 版本：`9.0.8` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CSS browser hack detector for IE/Firefox/Safari/Opera selector, property, value, and media query hacks

## 安装与导入

```bash
cap add stylehacks
```

```cp
import { makeRule } from "stylehacks";
```

## 核心导出 API

- `export fn makeRule(selector: &[]u8, raw_selector: (&[]u8)?): CssNode;`
- `export fn makeDecl(prop: &[]u8, value: &[]u8, raw_before: (&[]u8)?): CssNode;`
- `export fn makeAtRule(name: &[]u8, params: &[]u8): CssNode;`
- `export fn freeFindings(allocator: std.mem.Allocator, findings: []HackFinding);`
- `export fn parseTargetBrowser(target: &[]u8): struct { name: []const u8, maj: u32, min: u32 };`
- `export fn targetMatchesBrowserSpec(target: &[]u8, browser_spec: &[]u8): bool;`
- `export fn isPluginDisjointFromBrowsers(id: HackPluginId, browsers: &[]&[]u8): bool;`
- `export fn detect(allocator: std.mem.Allocator, node: CssNode): !bool;`

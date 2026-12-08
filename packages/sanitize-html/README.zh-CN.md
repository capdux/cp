[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sanitize-html

> 版本：`2.18.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Clean up user-submitted HTML, preserving allowlisted elements, attributes, URL schemes, classes, and CSS styles

## 安装与导入

```bash
cap add sanitize-html
```

```cp
import { isTagAllowed } from "sanitize-html";
```

## 核心导出 API

- `export fn isTagAllowed(name: &[]u8, options: SanitizeOptions): bool;`
- `export fn findTransform(name: &[]u8, options: SanitizeOptions): TagTransform?;`
- `export fn isAttrAllowedForTag(tag_name: &[]u8, attr_name: &[]u8, attr_val: &[]u8, options: SanitizeOptions): bool;`
- `export fn isUrlAttribute(attr_name: &[]u8, options: SanitizeOptions): bool;`
- `export fn parseTagAt(alloc: std.mem.Allocator, input: &[]u8, start: usize, options: SanitizeOptions): ParseTagResult ! SanitizeError;`
- `export fn findClosingTag(input: &[]u8, start_pos: usize, tag_name: &[]u8): usize?;`
- `export fn sanitizeHtml(alloc: std.mem.Allocator, dirty: &[]u8, options: SanitizeOptions): []u8 ! SanitizeError;`
- `export fn sanitizeHtmlInternal(alloc: std.mem.Allocator, dirty: &[]u8, options: SanitizeOptions, base_depth: usize, iframe_fallback_depth: usize): []u8 ! SanitizeError;`

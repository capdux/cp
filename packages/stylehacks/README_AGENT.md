# stylehacks@9.0.8 (Agent Quickref)

> CSS browser hack detector for IE/Firefox/Safari/Opera selector, property, value, and media query hacks | License: MIT
> Import: `import { ... } from "stylehacks";` | Full types: `src/index.d.cp`

## Functions
- `export fn makeRule(selector: &[]u8, raw_selector: (&[]u8)?): CssNode;`
- `export fn makeDecl(prop: &[]u8, value: &[]u8, raw_before: (&[]u8)?): CssNode;`
- `export fn makeAtRule(name: &[]u8, params: &[]u8): CssNode;`
- `export fn freeFindings(allocator: std.mem.Allocator, findings: []HackFinding);`
- `export fn parseTargetBrowser(target: &[]u8): struct { name: []const u8, maj: u32, min: u32 };`
- `export fn targetMatchesBrowserSpec(target: &[]u8, browser_spec: &[]u8): bool;`
- `export fn isPluginDisjointFromBrowsers(id: HackPluginId, browsers: &[]&[]u8): bool;`
- `export fn detect(allocator: std.mem.Allocator, node: CssNode): !bool;`

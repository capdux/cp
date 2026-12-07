# caniuse-api@4.0.0 (Agent Quickref)

> Browser feature support query engine: isSupported, getSupport, find, setBrowserScope, getLatestStableBrowsers | License: MIT
> Import: `import { ... } from "caniuse-api";` | Full types: `src/index.d.cp`

## Functions
- `export fn contains(haystack: &[]u8, needle: &[]u8): bool;`
- `export fn parseLeftVersion(ver: &[]u8): f64?;`
- `export fn parseMajorMinor(ver: &[]u8): struct { maj: u32, min: u32 };`
- `export fn parseCaniuseData(allocator: std.mem.Allocator, feat: FeatureData, scope: &[]&[]u8): ![]BrowserSupport;`
- `export fn getLatestStableBrowsers(): [4]&[]u8;`

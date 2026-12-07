# pkg-up@5.0.0 (Agent Quickref)

> Find the closest package.json file by walking up parent directories (reuses find-up) | License: MIT
> Import: `import { ... } from "pkg-up";` | Full types: `src/index.d.cp`
> Deps: `find-up`

## Functions
- `export fn pkgUp(opts: FindUpOptions, existing_paths: []string, out: []u8): usize?;`
- `export fn pkgUpSync(cwd: string, existing_paths: []string, out: []u8): usize?;`

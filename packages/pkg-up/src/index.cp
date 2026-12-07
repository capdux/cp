// Source: npm/pkg-up@5.0.0 (https://github.com/sindresorhus/pkg-up, MIT) | Upstream LOC: 9 -> CP LOC: 9 (100.0%)
import { FindUpOptions, findUpInList } from "../../find-up/src/index.cp";
pub const PKG_JSON: string = "package.json";
pub fn pkgUp(opts: FindUpOptions, existing_paths: []string, out: []u8): usize? {
    return findUpInList(opts, PKG_JSON, existing_paths, out);
}
pub fn pkgUpSync(cwd: string, existing_paths: []string, out: []u8): usize? {
    return findUpInList(FindUpOptions.defaults(cwd), PKG_JSON, existing_paths, out);
}

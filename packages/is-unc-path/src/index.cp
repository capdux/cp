// Source: npm/is-unc-path@1.0.0 (https://github.com/jonschlinkert/is-unc-path, MIT) | Upstream LOC: 10 -> CP LOC: 10 (100.0%)
import { testUncPath } from "../../unc-path-regex/src/index.cp";
pub err UncPathError { ExpectedString }
pub fn isUncPath(filepath: []const u8): bool {
    return testUncPath(filepath);
}
pub fn isUncPathOpt(filepath: ([]const u8)?): !bool {
    const s = filepath ?? return UncPathError.ExpectedString;
    return testUncPath(s);
}

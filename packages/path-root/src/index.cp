// Source: npm/path-root@0.1.1 (https://github.com/jonschlinkert/path-root, MIT) | Upstream LOC: 21 -> CP LOC: 21 (100.0%)
import { execPathRoot, matchPathRoot, PathRootMatch } from "../../path-root-regex/src/index.cp";

pub err PathRootError {
    ExpectedString,
}

pub fn pathRoot(filepath: []const u8): []const u8 {
    return execPathRoot(filepath);
}

pub fn pathRootOpt(filepath: ([]const u8)?): ![]const u8 {
    const s = filepath ?? return PathRootError.ExpectedString;
    return execPathRoot(s);
}

pub fn pathRootParts(filepath: []const u8): PathRootMatch {
    return matchPathRoot(filepath);
}

pub fn hasPathRoot(filepath: []const u8): bool { return execPathRoot(filepath).len > 0; }

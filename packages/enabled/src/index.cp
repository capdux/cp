// Source: npm/enabled@2.0.0 (https://github.com/3rd-Eden/enabled, MIT) | Upstream LOC: 34 -> CP LOC: 39 (114.7%)
fn isDelim(ch: u8): bool {
    return ch == ',' or ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == 0x0b or ch == 0x0c;
}

pub fn matchPattern(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star: usize? = null;
    let matched: usize = 0;
    while (ti < text.len) {
        if (pi < pattern.len and pattern[pi] == text[ti]) {
            pi += 1; ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            star = pi; matched = ti; pi += 1;
        } else if (star != null) {
            pi = star.? + 1; matched += 1; ti = matched;
        } else {
            return false;
        }
    }
    while (pi < pattern.len and pattern[pi] == '*') pi += 1;
    return pi == pattern.len;
}

pub fn enabled(name: []const u8, variable: []const u8): bool {
    let pos: usize = 0;
    while (pos < variable.len) {
        while (pos < variable.len and isDelim(variable[pos])) pos += 1;
        if (pos >= variable.len) break;
        const start = pos;
        while (pos < variable.len and !isDelim(variable[pos])) pos += 1;
        const tok = variable[start..pos];
        if (tok[0] == '-') {
            if (matchPattern(tok[1..], name)) return false;
        } else if (matchPattern(tok, name)) return true;
    }
    return false;
}

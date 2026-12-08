import * as tsl from "../../packages/tree-sitter-language/src/index.cp";
import { print } from "cap:io";

const dummy_lang_tag: u64 = 0x54534C414E47;

fn dummyLangFn() callconv(.c): *const anyopaque {
    return unsafe { @ptrCast(&dummy_lang_tag) };
}

pub fn main() !void {
    const lf = tsl.LanguageFn.fromRaw(&dummyLangFn);
    const raw = lf.intoRaw();
    const lang_ptr = lf.call();
    const same_ptr = unsafe { @intFromPtr(lang_ptr) == @intFromPtr(&dummy_lang_tag) };
    if (!same_ptr) return error.PointerMismatch;
    const lf2 = tsl.LanguageFn.fromRaw(raw);
    if (!lf.eql(lf2)) return error.EqualityFailed;
    print("testPkgTreeSitterLanguage: ALL PASSED\n");
}

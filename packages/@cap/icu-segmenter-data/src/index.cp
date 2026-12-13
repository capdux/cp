// Source: crates.io/icu_segmenter_data@2.4.0 (https://github.com/unicode-org/icu4x, Unicode-3.0) | Class B Native Rust cdylib
import { cp_icu_segmenter_data_version, cp_icu_segmenter_data_has_baked_provider } from "./_icu_segmenter_data.cp";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_icu_segmenter_data_version(&ptr, &len); }
    if (p := ptr) return p[0..len];
    return "icu_segmenter_data";
}

pub fn hasBakedProvider(): bool {
    return unsafe { cp_icu_segmenter_data_has_baked_provider() } != 0;
}

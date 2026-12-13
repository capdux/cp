// finl-unicode/src/gp_data.cp — O(1) multistage table lookup dispatcher for gp.
// 1:1 port of crates.io/finl_unicode@1.5.1.

import { GP_TABLE_0 } from "./gp_table_0.cp";
import { GP_TABLE_1 } from "./gp_table_1.cp";
import { GP_PAGES_00 } from "./gp_pages_00.cp";
import { GP_PAGES_01 } from "./gp_pages_01.cp";
import { GP_PAGES_02 } from "./gp_pages_02.cp";
import { GP_PAGES_03 } from "./gp_pages_03.cp";
import { GP_PAGES_04 } from "./gp_pages_04.cp";
import { GP_PAGES_05 } from "./gp_pages_05.cp";
import { GP_PAGES_06 } from "./gp_pages_06.cp";
import { GP_PAGES_07 } from "./gp_pages_07.cp";
import { GP_PAGES_08 } from "./gp_pages_08.cp";
import { GP_PAGES_09 } from "./gp_pages_09.cp";
import { GP_PAGES_10 } from "./gp_pages_10.cp";
import { GP_PAGES_11 } from "./gp_pages_11.cp";
import { GP_PAGES_12 } from "./gp_pages_12.cp";
import { GP_PAGES_13 } from "./gp_pages_13.cp";

pub fn lookupGpPage(hi: usize): usize {
    if (hi < 2176) { return usize(GP_TABLE_0[hi]); }
    if (hi < 4352) { return usize(GP_TABLE_1[hi - 2176]); }
    return 0;
}

pub fn lookupGpValue(cp: u32): u8 {
    if (cp > 0x10FFFF) { return 0; }
    const hi = usize(cp >> 8);
    const lo = usize(cp & 0xFF);
    const page = lookupGpPage(hi);
    const shard = page / 8;
    const sub = page % 8;
    match (shard) {
        0 => return GP_PAGES_00[sub][lo],
        1 => return GP_PAGES_01[sub][lo],
        2 => return GP_PAGES_02[sub][lo],
        3 => return GP_PAGES_03[sub][lo],
        4 => return GP_PAGES_04[sub][lo],
        5 => return GP_PAGES_05[sub][lo],
        6 => return GP_PAGES_06[sub][lo],
        7 => return GP_PAGES_07[sub][lo],
        8 => return GP_PAGES_08[sub][lo],
        9 => return GP_PAGES_09[sub][lo],
        10 => return GP_PAGES_10[sub][lo],
        11 => return GP_PAGES_11[sub][lo],
        12 => return GP_PAGES_12[sub][lo],
        13 => return GP_PAGES_13[sub][lo],
        _ => return 0,
    }
}

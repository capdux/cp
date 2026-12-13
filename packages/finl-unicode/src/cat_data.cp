// finl-unicode/src/cat_data.cp — O(1) multistage table lookup dispatcher for cat.
// 1:1 port of crates.io/finl_unicode@1.5.1.

import { CAT_TABLE_0 } from "./cat_table_0.cp";
import { CAT_TABLE_1 } from "./cat_table_1.cp";
import { CAT_PAGES_00 } from "./cat_pages_00.cp";
import { CAT_PAGES_01 } from "./cat_pages_01.cp";
import { CAT_PAGES_02 } from "./cat_pages_02.cp";
import { CAT_PAGES_03 } from "./cat_pages_03.cp";
import { CAT_PAGES_04 } from "./cat_pages_04.cp";
import { CAT_PAGES_05 } from "./cat_pages_05.cp";
import { CAT_PAGES_06 } from "./cat_pages_06.cp";
import { CAT_PAGES_07 } from "./cat_pages_07.cp";
import { CAT_PAGES_08 } from "./cat_pages_08.cp";
import { CAT_PAGES_09 } from "./cat_pages_09.cp";
import { CAT_PAGES_10 } from "./cat_pages_10.cp";
import { CAT_PAGES_11 } from "./cat_pages_11.cp";
import { CAT_PAGES_12 } from "./cat_pages_12.cp";
import { CAT_PAGES_13 } from "./cat_pages_13.cp";
import { CAT_PAGES_14 } from "./cat_pages_14.cp";
import { CAT_PAGES_15 } from "./cat_pages_15.cp";
import { CAT_PAGES_16 } from "./cat_pages_16.cp";
import { CAT_PAGES_17 } from "./cat_pages_17.cp";
import { CAT_PAGES_18 } from "./cat_pages_18.cp";
import { CAT_PAGES_19 } from "./cat_pages_19.cp";
import { CAT_PAGES_20 } from "./cat_pages_20.cp";

pub fn lookupCatPage(hi: usize): usize {
    if (hi < 2176) { return usize(CAT_TABLE_0[hi]); }
    if (hi < 4352) { return usize(CAT_TABLE_1[hi - 2176]); }
    return 0;
}

pub fn lookupCatValue(cp: u32): u8 {
    if (cp > 0x10FFFF) { return 0; }
    const hi = usize(cp >> 8);
    const lo = usize(cp & 0xFF);
    const page = lookupCatPage(hi);
    const shard = page / 8;
    const sub = page % 8;
    match (shard) {
        0 => return CAT_PAGES_00[sub][lo],
        1 => return CAT_PAGES_01[sub][lo],
        2 => return CAT_PAGES_02[sub][lo],
        3 => return CAT_PAGES_03[sub][lo],
        4 => return CAT_PAGES_04[sub][lo],
        5 => return CAT_PAGES_05[sub][lo],
        6 => return CAT_PAGES_06[sub][lo],
        7 => return CAT_PAGES_07[sub][lo],
        8 => return CAT_PAGES_08[sub][lo],
        9 => return CAT_PAGES_09[sub][lo],
        10 => return CAT_PAGES_10[sub][lo],
        11 => return CAT_PAGES_11[sub][lo],
        12 => return CAT_PAGES_12[sub][lo],
        13 => return CAT_PAGES_13[sub][lo],
        14 => return CAT_PAGES_14[sub][lo],
        15 => return CAT_PAGES_15[sub][lo],
        16 => return CAT_PAGES_16[sub][lo],
        17 => return CAT_PAGES_17[sub][lo],
        18 => return CAT_PAGES_18[sub][lo],
        19 => return CAT_PAGES_19[sub][lo],
        20 => return CAT_PAGES_20[sub][lo],
        _ => return 0,
    }
}

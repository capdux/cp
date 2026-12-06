// Type definitions for CP

import { KString } from "./string.cp";
import { KStringRef } from "./stringRef.cp";
import { KStringCow } from "./stringCow.cp";
export fn kstringRefToOwned(r: KStringRef): KString;
export fn kstringToCow(ks: KString): KStringCow;

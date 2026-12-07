// Type definitions for CP

import { hasAnsi as capHasAnsi, hasOsc8 } from "cap:ansi";
export fn hasAnsi(input: &[]u8): bool;

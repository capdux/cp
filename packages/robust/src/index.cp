// Source: crates.io/robust@1.2.0 (https://github.com/georust/robust, MIT OR Apache-2.0) | Upstream LOC: 2637 -> CP LOC: 2331 (88.4%)
//
// Pure CP 1:1 port of crates.io/robust@1.2.0 (Jonathan Richard Shewchuk's
// adaptive-precision floating-point geometry predicates: orient2d, orient3d,
// incircle, and insphere).

export {
    Coord, Coord3D, F2, F3, F4,
    SPLITTER, EPSILON, RESULTERRBOUND,
    CCWERRBOUND_B, CCWERRBOUND_C,
    O3DERRBOUND_A, O3DERRBOUND_B, O3DERRBOUND_C,
    ICCERRBOUND_A, ICCERRBOUND_B, ICCERRBOUND_C,
    ISPERRBOUND_A, ISPERRBOUND_B, ISPERRBOUND_C,
    absF64, split, twoProduct, twoProductTail, twoProductPresplit,
    twoDiff, twoDiffTail, twoSum, twoSumTail, fastTwoSum, fastTwoSumTail,
    square, squareTail, twoOneDiff, twoTwoDiff, twoOneSum, twoTwoSum,
    twoOneProduct, estimate, scaleExpansionZeroelim, fastExpansionSumZeroelim,
} from "./expansion.cp";
export { orient2d, orient3d } from "./orient.cp";
export { incircle } from "./incircle.cp";
export { insphere } from "./insphere.cp";

/*
 * Minimal ap_axiu<> for g++ C simulation only (see hls_stream.h).
 * Only the fields used by this design are modelled.
 */
#ifndef SIM_SHIM_AP_AXI_SDATA_H
#define SIM_SHIM_AP_AXI_SDATA_H
#include <stdint.h>
template <int D, int U, int TI, int TD> struct ap_axiu {
    uint64_t data = 0;
    uint32_t keep = 0, strb = 0;
    bool last = false;
};
#endif
